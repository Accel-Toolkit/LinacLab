#pragma once
#include "engine.h"
#include <array>
#include <algorithm>
#include <vector>
#include <limits>
#include <complex>

// The reference trajectory, phase derivatives, and both voltage quadratures
// advance through the same cubic field, using a local RF phase in radians.
// Energies are MeV per particle, lengths are metres, and times are seconds.
namespace ll::rf {
constexpr double Tau = 2 * Pi, Deg = 180 / Pi, Rad = Pi / 180;
constexpr double inf = std::numeric_limits<double>::infinity();
struct Resolution : std::runtime_error { using std::runtime_error::runtime_error; };
using Matrix = std::array<double,4>;
inline Matrix product(const Matrix &m,const Matrix &n) {
    return {m[0]*n[0]+m[1]*n[2], m[0]*n[1]+m[1]*n[3],
            m[2]*n[0]+m[3]*n[2], m[2]*n[1]+m[3]*n[3]};
}
inline double sq(double x){return x*x;}
inline double cube(double x){return x*x*x;}

struct Mesh {
    QVector<std::array<double,3>> cells;
    QVector<double> slopes;
    explicit Mesh(const Field &f, int substeps) {
        const auto &v=f.values;
        int n=int(v.size())-1;
        if(n<1 || f.length<=0 || substeps<1 || n>200000/substeps)
            fail("Use a positive RF map length with at most 200,000 integration steps per cavity.");
        slopes.resize(n+1);
        slopes[0]=v[1]-v[0];
        for(int i=1;i<n;i++) slopes[i]=(v[i+1]-v[i-1])/2;
        slopes[n]=v[n]-v[n-1];
        cells.reserve(n*substeps);
        for(int i=0;i<n;i++){
            double delta=v[i+1]-v[i], l=slopes[i]-delta, r=slopes[i+1]-delta;
            auto sample=[&](double t){
                return v[i]+t*delta+t*(1-t)*((1-t)*l-t*r);
            };
            double start=v[i];
            for(int j=0;j<substeps;j++){
                double end=(j+1==substeps) ? v[i+1] : sample((j+1.)/substeps);
                cells.append({start,sample((j+.5)/substeps),end});
                start=end;
            }
        }
    }
};

// (RF phase, work, sine integral, 2×2 Jacobian, d(sine integral)/d(entry phase)).
using State = std::array<double,8>;
inline State track(double w0,double phase,double m,double qScale,double k,
                   double length,const Mesh &mesh,Context &ctx){
    double h=length/mesh.cells.size(),kh=k*h,qh=qScale*h,slip=-kh*m*m;
    auto stage=[&](const State &z,double e)->State{
        double w=w0+z[1];
        if(!(w>0 && w<inf)) fail("Reference particle stopped inside the RF field.");
        double pc=std::sqrt(w*(w+2*m));
        if(!(pc>0 && pc<inf)) fail("Momentum outside the numerical range.");
        if(kh*(w+m)>=Pi*pc) fail("RF phase step reached half a cycle. Increase the substeps.");
        double u=e*std::cos(z[0]), v=e*std::sin(z[0]), r=slip/pc/pc/pc;
        return {kh*(w+m)/pc,u,v,r*z[5],r*z[6],-v*z[3],-v*z[4],u*z[3]};
    };
    State z={phase,0,0,1,0,0,1,0};
    auto offset=[&](const State &delta,double scale){
        State trial;
        for(int j=0;j<8;j++) trial[j]=z[j]+scale*delta[j];
        return trial;
    };
    int step=0;
    for(auto &cell:mesh.cells) {
        if((step++&1023)==0) ctx.check();
        auto a=stage(z,cell[0]*qh);
        auto b=stage(offset(a,.5),cell[1]*qh);
        auto c=stage(offset(b,.5),cell[1]*qh);
        auto d=stage(offset(c,1),cell[2]*qh);
        for(int j=0;j<8;j++) z[j]+=(a[j]+2*(b[j]+c[j])+d[j])/6;
        if(w0+z[1]<=0) fail("Reference particle stopped inside the RF field.");
    }
    for(double u:z) if(!std::isfinite(u)) fail("Unresolved trajectory. Check units and integration resolution.");
    return z;
}

struct Solution {
    double energy,entryDeg,seconds,voltage;
    Matrix map;
    double workDeg,slopeDeg,slopeVoltage;
};
struct PhaseTrial {double error,derivative;State z;};

template<class Evaluate>
std::pair<double,State> findPhase(Evaluate evaluate,double seed){
    constexpr double tol=1e-11;
    double t=seed;
    for(int i=0;i<9;i++){
        try {
            auto [err,deriv,z]=evaluate(t);
            if(std::abs(err)<tol) return {t,z};
            if(std::abs(deriv)<1e-8 || std::abs(err/deriv)>Pi/2) break;
            t-=err/deriv;
        }catch(const Cancelled &){throw;}
        catch(const std::runtime_error &){break;}
    }
    // Avoid bracketing across a stop, phasor null or phase wrap.
    struct Range {double lo,hi,err;};
    std::vector<Range> brackets;
    bool first=true;
    double last=0,prev=0;
    for(int j=-24;j<=24;j++){
        t=seed+Pi*j/24;
        try{
            auto a=evaluate(t);
            if(std::abs(a.error)<tol) return {t,a.z};
            if(!first && a.error*prev<0 && std::abs(a.error-prev)<Pi)
                brackets.push_back({last,t,prev});
            first=false; last=t; prev=a.error;
        }catch(const Cancelled &){throw;}
        catch(const std::runtime_error &){first=true;}
    }
    std::stable_sort(brackets.begin(),brackets.end(),[&](Range x,Range y){
        return std::abs(.5*(x.lo+x.hi)-seed)<std::abs(.5*(y.lo+y.hi)-seed);
    });
    for(auto [lo,hi,e]:brackets){
        for(int j=0;j<45;j++){
            t=.5*(lo+hi);
            try{
                auto a=evaluate(t);
                if(std::abs(a.error)<tol) return {t,a.z};
                if(a.error*e<0) hi=t;
                else {lo=t;e=a.error;}
            }catch(const Cancelled &){throw;}
            catch(const std::runtime_error &){break;}
        }
    }
    fail("No traversable entry phase found. Check beam energy, map, field scale and target phase.");
}

inline Solution solve(double w,double m,double q,double k,const Field &f,const Mesh &mesh,
                      double scale,double targetDeg,bool slope,Context &ctx){
    int n=int(f.values.size())-1;
    double target=std::remainder(targetDeg,360.)*Rad;
    double step=k*f.length/(beta(w,m)*n);
    if(!(step>0 && step<Pi*(mesh.cells.size()/n)))
        throw Resolution("RF phase at injection is under-resolved. Increase the substeps.");
    double re=0,im=0;
    for(int j=0;j<=n;j++){
        re+=f.values[j]*std::cos(step*j);
        im+=f.values[j]*std::sin(step*j);
    }
    double seed=target-std::atan2(q*im,q*re);
    bool first=true;
    double last=0,prev=0;
    auto evaluate=[&](double t)->PhaseTrial{
        auto z=track(w,t,m,q*scale,k,f.length,mesh,ctx);
        double x=z[1],y=z[2],u=slope?-z[5]:y;
        double amp2=x*x+u*u;
        if(amp2<1e-24) fail("Synchronous phase undefined at zero effective voltage.");
        double error=std::remainder(std::atan2(u,x)-target,Tau);
        double derivative=(x*z[7]-y*z[5])/amp2;
        if(slope){
            derivative=(!first && std::abs(t-last)>1e-12)
                ? std::remainder(error-prev,Tau)/(t-last) : 1.;
            first=false; last=t; prev=error;
        }
        return {error,derivative,z};
    };
    auto [entry,z]=findPhase(evaluate,seed);
    if(!(std::abs(z[3]*z[6]-z[4]*z[5]-1.)<.001))
        throw Resolution("Cavity matrix determinant differs from unity. Increase the substeps.");
    double seconds=(z[0]-entry)/(k*C);
    if(!(seconds>0 && seconds<inf)) fail("Transit time outside the numerical range.");
    return {w+z[1],Deg*std::remainder(entry,Tau),seconds,std::hypot(z[1],z[2])/std::abs(q),
            {z[3],z[4],z[5],z[6]},Deg*std::atan2(z[2],z[1]),Deg*std::atan2(-z[5],z[1]),
            std::hypot(z[1],z[5])/std::abs(q)};
}
} // namespace ll::rf
