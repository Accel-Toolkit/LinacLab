#pragma once
#include "synphysics.h"
#include <map>

// Integrate the same piecewise cubic interpolant used by the tracker.
// Keep calibration independent of the accelerating phase convention.
namespace ll::rf {
inline double absoluteCell(double a,double end,double left,double right){
    double b=left,c=3*(end-a)-2*left-right,d=2*(a-end)+left+right;
    auto primitive=[&](double t){return t*(a+t*(b/2+t*(c/3+t*d/4)));};
    auto value=[&](double t){return a+t*(b+t*(c+t*d));};
    const auto controls={a,a+left/3,end-right/3,end};
    if(std::min(controls)>=0 || std::max(controls)<=0)
        return std::abs(primitive(1.));
    std::vector<double> cuts={0.,1.};
    auto cut=[&](double v){if(v>0 && v<1) cuts.push_back(v);};
    double disc=c*c-3*b*d;
    if(d && disc>0){
        double q=-c-std::copysign(std::sqrt(disc),c);
        cut(q/(3*d)); cut(b/q);
    }else if(!d && c) cut(-b/(2*c));
    std::sort(cuts.begin(),cuts.end());
    double total=0.;
    for(size_t i=1;i<cuts.size();i++){
        double low=cuts[i-1],high=cuts[i],first=value(low),last=value(high);
        if(first*last>=0){total+=std::abs(primitive(high)-primitive(low));continue;}
        double lo=low,hi=high;
        for(int j=0;j<48;j++){
            double mid=(lo+hi)/2;
            if(first*value(mid)>0) lo=mid;
            else hi=mid;
        }
        double atZero=primitive((lo+hi)/2);
        total+=std::abs(atZero-primitive(low))+std::abs(primitive(high)-atZero);
    }
    return total;
}
inline double absoluteVoltage(const Field &field,const Mesh &mesh){
    double area=0.,corr=0.;
    auto &e=field.values;
    int n=int(e.size())-1;
    for(int i=0;i<n;i++){
        double raw=absoluteCell(e[i],e[i+1],mesh.slopes[i],mesh.slopes[i+1]);
        double x=raw-corr,y=area+x;
        corr=(y-area)-x;
        area=y;
    }
    double v=field.length*area/n;
    if(!(v>0 && v<inf)) fail("The absolute RF field integral must be positive and finite.");
    return v;
}
// The four low-order moments of exp(i t u) on [0,1]. A bounded Taylor
// series avoids subtractive cancellation for small cell transit angles.
inline double transit(const Field &field,double f,double v){
    using Z=std::complex<double>;
    const auto &e=field.values;
    int n=int(e.size())-1;
    double h=field.length/n,t=Tau*f*1e6*h/(C*v);
    if(!(t>0 && t<inf && v>0 && v<=1)) fail("Invalid transit angle or reference velocity.");
    Z it(0.,t),phase=std::exp(it);
    Z j[4]{};
    if(std::abs(t)<1){
        Z term(1.,0.);
        for(int i=0;i<=18;i++){
            for(int l=0;l<4;l++) j[l]+=term/double(i+l+1);
            term*=it;term/=double(i+1);
        }
    }else{
        j[0]=(phase-1.)/it;
        for(int i=1;i<4;i++) j[i]=(phase-double(i)*j[i-1])/it;
    }
    Z left{};
    for(int i=n-1;i>=0;i--) left=left*phase+e[i];
    Z end=std::pow(phase,n),right=(left-e[0]+e[n]*end)/phase;
    double m0=e[1]-e[0],mn=e[n]-e[n-1];
    Z dl=m0+(right-e[1]-phase*left+e[n-1]*end)/2.;
    Z dr=(dl-m0+mn*end)/phase;
    Z amp=left*j[0]+(right-left)*(3.*j[2]-2.*j[3])+dl*(j[1]-2.*j[2]+j[3])+dr*(j[3]-j[2]);
    return h*std::abs(amp);
}

inline void appendTransitCurve(const Obj &s,const Field &field,int index,Arr &profiles,
                               const QVector<double> &grid={},Context *ctx=nullptr){
    double f=s["frequency_mhz"].toDouble(),bg=s["beta_g"].toDouble();
    double pitch=s["mode_rf"]=="zero" ? 2 : 1;
    double span=1+pitch*(s["cells"].toInt(2)-1);
    double active=span*bg*C/(2e6*f);
    double area=absoluteVoltage(field,Mesh(field,1));
    auto volt=[&](double v){
        if(ctx) ctx->check();
        return transit(field,f,v);
    };
    auto append=[&](double v,double u){
        const double ttf=u/area,e0t=u/active;
        if(!std::isfinite(u) || !std::isfinite(ttf) || !std::isfinite(e0t))
            fail("Non-finite transit curve. Check the field map and β range.");
        profiles.append(Obj{{"section",index},{"beta",v},{"voltage_mv",u},{"ttf",ttf},{"e0t_mv_m",e0t}});
    };
    if(!grid.isEmpty()){
        for(double v:grid) append(v,volt(v));
        return;
    }
    double lo=.3*bg,hi=std::min(1.,2*bg);
    std::map<double,double> curve;
    for(double v:{lo,hi,bg}) curve[v]=volt(v);
    for(int i=1;i<128;i++){
        double v=lo+(hi-lo)*i/128;
        curve[v]=volt(v);
    }
    auto peak=std::max_element(curve.begin(),curve.end(),[](auto a,auto b){return a.second<b.second;});
    if(peak!=curve.begin() && std::next(peak)!=curve.end()){
        double a=std::prev(peak)->first,b=std::next(peak)->first;
        for(int j=0;j<18;j++){
            double x=(2*a+b)/3,y=(a+2*b)/3;
            if(volt(x)<volt(y)) a=x;
            else b=y;
        }
        double v=(a+b)/2;
        curve[v]=volt(v);
    }
    for(auto [v,u]:curve) append(v,u);
}

inline void appendProfiles(const Obj &s,const Field &field,int index,Arr &profiles,Arr &axis){
    appendTransitCurve(s,field,index,profiles);
    const auto &e=field.values;
    int n=int(e.size())-1,step=std::max(1,(n+1023)/1024);
    auto emitPoint=[&](int j){
        axis.append(Obj{{"section",index},{"z_m",field.length*j/n},{"ez_mv_m",e[j]}});
    };
    emitPoint(0);
    int previous=0;
    for(int j=0;j<n;j+=step){
        int minj=j,maxj=j;
        for(int l=j;l<=std::min(n,j+step);l++){
            if(e[l]<e[minj]) minj=l;
            if(e[l]>e[maxj]) maxj=l;
        }
        for(int k:{std::min(minj,maxj),std::max(minj,maxj)})
            if(k>previous){emitPoint(k);previous=k;}
    }
    if(previous<n) emitPoint(n);
}

struct Calibration {
    Obj rf;
    double ratio=0.,betaRef=0.,voltageRef=0.,omega=0.,u0=0.,detune=0.,detuneTerm=0.;
    QVector<double> qGrid;
    Calibration(const Obj &s,const Field &field,double absMV):rf(s["rf"].toObject()){
        if(rf.isEmpty()) return;
        double bg=s["beta_g"].toDouble();
        ratio=rf.contains("k1") ? rf["k1"].toDouble()/bg+rf["k2"].toDouble()*bg-1.02 :
                                    rf["peak_ratio"].toDouble();
        if(!rf.contains("stored_j") && !rf.contains("rq_ohm")) return;
        double f=s["frequency_mhz"].toDouble();
        betaRef=rf["beta_ref"].toDouble(bg);
        voltageRef=transit(field,f,betaRef);
        omega=Tau*f*1e6;
        if(rf.contains("stored_j")) u0=rf["stored_j"].toDouble();
        else {
            if(voltageRef/absMV<1e-10) fail("Reference velocity lies at a transit null. Change the calibration.");
            u0=sq(voltageRef*1e6)/(omega*rf["rq_ohm"].toDouble());
        }
        detune=rf["detune_hz"].toDouble();
        detuneTerm=2*detune/(f*1e6);
        if(rf["ql_mode"]=="scan"){
            double lo=rf["ql_min"].toDouble(),hi=rf["ql_max"].toDouble();
            int count=rf["ql_steps"].toInt();
            qGrid.append(lo);
            for(int i=1;i<count-1;i++) qGrid.append(lo*std::pow(hi/lo,double(i)/(count-1)));
            qGrid.append(hi);
        }else qGrid.append(rf["ql"].toDouble());
    }
    void apply(Obj &row,double current,QStringList &failed) const {
        auto cap=[&](double val,const QString &key,const QString &reason){
            if(val>rf[key].toDouble(inf) && !failed.contains(reason)) failed.append(reason);
        };
        if(ratio>0){
            double surface=ratio*row["gradient_mv_m"].toDouble();
            row.insert("surface_mv_m",surface); row.insert("peak_ratio",ratio);
            cap(surface,"surface_limit_mv_m","peak surface field");
        }
        if(qGrid.isEmpty()) return;
        double stored=u0*sq(row["scale"].toDouble()),rate=omega*stored;
        if(!(rate>0 && rate<inf)) fail("Invalid RF energy normalization.");
        double voltage=row["voltage_mv"].toDouble()*1e6,rq=sq(voltage)/rate;
        double phi=Rad*row["work_phase_deg"].toDouble(),loading=voltage*(current*1e-3)/rate;
        double active=loading*std::cos(phi),reactive=detuneTerm+loading*std::sin(phi);
        auto cost=[&](double q){return q*(sq(active-1/q)+sq(reactive));};
        double ql=qGrid.first();
        for(double q:qGrid) if(cost(q)<cost(ql)) ql=q;
        double factor=rate*ql/4000;
        double forward=factor*(sq(active+1/ql)+sq(reactive));
        double reflected=factor*(sq(active-1/ql)+sq(reactive));
        if(!(std::isfinite(rq)&&std::isfinite(forward)&&std::isfinite(reflected)))
            fail("RF result outside numerical range. Check calibration and units.");
        row.insert("beta_ref",betaRef); row.insert("voltage_ref_mv",voltageRef);
        row.insert("stored_j",stored); row.insert("rq_ohm",rq); row.insert("ql",ql);
        row.insert("detune_hz",detune); row.insert("forward_kw",forward); row.insert("reflected_kw",reflected);
        cap(forward,"forward_limit_kw","forward RF power");
        cap(reflected,"reflected_limit_kw","reflected RF power");
    }
};
} // namespace ll::rf
