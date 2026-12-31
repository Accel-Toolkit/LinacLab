#pragma once
#include "synphysics.h"
#include <map>
#include <optional>
#include <tuple>

namespace ll::rf {
struct Orbit {
    double energy,s=0.,time=0.;
    void drift(double length,double mass) {
        s+=length;
        time+=length/(C*beta(energy,mass));
    }
};
struct Period {
    Orbit point{};
    Obj record;
    QVector<Obj> rows;
    std::optional<double> area;
    QStringList failed,notes;
    QString reason() const {return failed.join(" / ");}
    double peak(const QString &key) const {
        double result=0;
        for(const auto &c:rows) result=std::max(result,c[key].toDouble());
        return result;
    }
};
using Line=QVector<Period>;
using Values=QVector<double>;
inline double tolerance(double target){return std::max(1.e-8,1.e-11*target);}

inline Obj sample(const Obj &program,int number,double pos,double energy,double velocity){
    if(program.isEmpty()) return {};
    const Arr columns=program["columns"].toArray(),rows=program["rows"].toArray();
    if(columns.size()<2 || rows.isEmpty()) fail("Expected nonempty section program with controls.");
    QString axis=columns[0].toString();
    double x=(axis=="period" ? number : axis=="s_m" ? pos : axis=="energy_mev" ? energy : velocity);
    auto knot=[&](int i){return rows[i].toArray().at(0).toDouble();};
    int j=0,n=int(rows.size());
    while(j<n && knot(j)<=x) j++;
    if(j<n && (!j || x!=knot(j-1)) && knot(j)-x<=4*(std::nextafter(x,inf)-x)) {
        x=knot(j);j++;
    }
    const Arr a=rows[std::max(0,j-1)].toArray();
    Obj result;
    if(j==0 || j==n || program["interpolation"]=="hold"){
        for(int k=1;k<columns.size();k++) result.insert(columns[k].toString(),a.at(k));
    }else{
        const Arr b=rows[j].toArray();
        double u=(x-knot(j-1))/(knot(j)-knot(j-1));
        for(int k=1;k<columns.size();k++)
            result.insert(columns[k].toString(),(1-u)*a.at(k).toDouble()+u*b.at(k).toDouble());
    }
    return result;
}
inline double fraction(const Obj &s,int period){
    return 1+(s["acceptance_pct"].toDouble(100)/100-1)*std::min(period/10.,1.);
}
inline Values phases(const Obj &s,double mass,double entry,double w,int total,int offset,int count){
    Values p(count);
    const auto settings=s["settings"].toArray();
    double first=s["phase_start_deg"].toDouble(),last=s["phase_end_deg"].toDouble();
    if(!settings.isEmpty()){
        for(int j=0;j<count;j++)
            p[j]=settings.at(offset+j).toObject()["phase_deg"].toDouble();
    }else if(s["phase_law"]=="acceptance"){
        double ratio2=entry*(entry+2*mass)/(w*(w+2*mass));
        double desired=first*std::pow(ratio2,.375)*fraction(s,total);
        p.fill(std::max(-89.9999,std::min(s["phase_max_deg"].toDouble(last),desired)));
    }else{
        double sign=last>=first ? 1. : -1.,step=s["phase_step_deg"].toDouble();
        for(int i=0;i<count;i++) p[i]=first+sign*std::min(std::abs(last-first),(offset+i)*step);
    }
    return p;
}

inline double sineRemainder(double x){
    if(std::abs(x)>=.03) return std::sin(x)-x;
    double z=x*x;
    return x*z*(-1./6+z*(1./120+z*(-1./5040+z/362880)));
}
// Frozen-gradient smooth separatrix. Use the square-root endpoint
// substitution and a Simpson quadrature for the projected bucket area.
inline void describe(Period &p,double mass,double charge,double omega){
    double re=0.,im=0.;
    for(auto &c:p.rows){
        double v=c["effective_voltage_mv"].toDouble(),phi=c["phase_deg"].toDouble()*Rad;
        re+=v*std::cos(phi);
        im+=v*std::sin(phi);
    }
    double right=-std::atan2(im,re);
    double gradient=std::abs(charge)*std::hypot(re,im)/p.record["length_m"].toDouble();
    if(!(right>=0 && right<Pi/2 && gradient>0)) fail("The RF bucket requires a stable phase and positive gradient.");
    p.record.insert("effective_phase_deg",-right*Deg);
    double span=0.,height=0.,area=0.;
    if(right!=0.){
        double energy=p.rows.first()["energy_in_mev"].toDouble();
        double pc=std::sqrt(energy*(energy+2*mass)),slip=omega/C*mass*mass/cube(pc);
        double factor=2*gradient/slip,cm=2*sq(std::sin(right/2)),rem=sineRemainder(right);
        auto well=[&](double x){return rem-sineRemainder(x)+(right-x)*cm;};
        double lo=std::max(-2.1*right,right-Tau),hi=-right;
        if(well(lo)>0) lo=right-Tau;
        for(int j=0;j<51;j++){
            double x=.5*(lo+hi);
            if(well(x)>0) hi=x;
            else lo=x;
        }
        double left=.5*(lo+hi);
        span=right-left;
        height=std::sqrt(std::max(0.,factor*well(-right)));
        constexpr int n=64;
        double h=Pi/(2*n),sum=0.;
        for(int j=1;j<n;j++){
            double t=j*h,x=left+span*sq(std::sin(t));
            sum+=(j%2 ? 4. : 2.)*std::sin(2*t)*std::sqrt(std::max(0.,factor*well(x)));
        }
        area=2*span*sum*h/3*(1e9/omega);
    }
    p.record.insert("phase_width_deg",span*Deg);
    p.record.insert("half_height_mev",height);
    p.record.insert("acceptance_mev_ns",area);
}
template<class Evaluate>
Period solveArea(Evaluate solve,double target,double start,double maxPhase){
    if(!(target>0)) fail("A nonzero reference bucket area is required.");
    const double left=std::max(1e-4,-maxPhase);
    double lower=left,upper=89.9999;
    double x=std::max(lower,std::min(upper,-start)),u=0.,v=0.,bestError=inf;
    Period best;
    for(int i=0;i<18;i++){
        Period p=solve(-x);
        double area=p.record["acceptance_mev_ns"].toDouble(),error=area/target-1;
        if(std::abs(error)<std::abs(bestError)) {best=std::move(p);bestError=error;}
        if(std::abs(error)<=2e-5) break;
        if(error<0) lower=x; else upper=x;
        if(upper-lower<1e-7) break;
        double value=std::pow(area/target,.4)-1;
        double trial;
        if(!i) trial=value>-1 ? std::clamp(x/(1+value),lower,upper) : upper;
        else{
            trial=value!=v ? x-value*(x-u)/(value-v) : std::numeric_limits<double>::quiet_NaN();
            if(!(lower<trial && trial<upper)){
                if(trial<=lower && lower==left) trial=lower;
                else if(trial>=upper && upper==89.9999) trial=upper;
                else trial=(lower+upper)/2;
            }
        }
        u=x;v=value;x=trial;
    }
    if(!std::isfinite(bestError)) fail("Unable to resolve the longitudinal acceptance.");
    best.record.insert("acceptance_target_mev_ns",target);
    best.record.insert("acceptance_error_pct",100*bestError);
    return best;
}

// Follow the upper edge of the allowed drive interval. A reflection or
// detuning bound can leave a very narrow feasible interval away from zero.
template<class Trial>
Period choose(const Obj &s,int offset,int count,double upper,double cap,Trial trial){
    if(s["mode"]=="fixed"){
        const auto settings=s["settings"].toArray();
        Values scale(count,cap);
        if(!settings.isEmpty()){
            for(int i=0;i<count;i++)
                scale[i]=settings.at(offset+i).toObject()["scale"].toDouble();
        }
        auto p=trial(scale);
        p.record.insert("limit",settings.isEmpty()?"Fixed":"Replay");
        return p;
    }
    QString limit="Scale cap";
    const Obj rf=s["rf"].toObject();
    bool sensitive=rf.contains("reflected_limit_kw") ||
                  (rf.contains("forward_limit_kw") && rf["detune_hz"].toDouble()!=0.);
    std::map<double,double> scores;
    auto severity=[&](const Period &p){
        if(!p.record["advance_deg"].isDouble()) return inf;
        double v=std::max(p.record["advance_deg"].toDouble()/upper,
                          p.record["peak_kw"].toDouble()/s["power_limit_kw"].toDouble());
        for(QString quantity:{"forward_kw","reflected_kw","surface_mv_m"}){
            QString key=quantity;
            key.insert(key.indexOf('_'),"_limit");
            if(rf.contains(key)) v=std::max(v,p.peak(quantity)/rf[key].toDouble());
        }
        return v;
    };
    Period best;
    auto evaluate=[&](double scale){
        try{
            auto p=trial(Values(count,scale));
            if(sensitive) scores[scale]=severity(p);
            if(!p.failed.isEmpty()){
                limit=p.failed.join(" + ");
                return false;
            }
            best=std::move(p);
            return true;
        }catch(const Resolution &){throw;}
        catch(const Cancelled &){throw;}
        catch(const std::runtime_error &e){
            limit=QString::fromUtf8(e.what());
            scores[scale]=inf;
            return false;
        }
    };
    double high=cap,low=0.;
    if(!evaluate(high)){
        int divisions=sensitive?8:1;
        double previous=0.;
        bool found=false;
        for(int j=1;j<=20*divisions;j++){
            low=std::max(1.e-6,cap*std::pow(.5,double(j)/divisions));
            if(low>=high) break;
            if(evaluate(low)){found=true;break;}
            if(sensitive && std::isfinite(scores[high]) && scores[high]<scores[low] &&
                (!previous || scores[high]<=scores[previous])){
                double a=low,b=previous ? previous : high,hi=b;
                for(int l=0;l<24;l++){
                    double x=(2*a+b)/3,y=(a+2*b)/3;
                    for(double k:{y,x}) if(evaluate(k)){low=k;high=hi;found=true;break;}
                    if(found) break;
                    if(scores[x]<scores[y]) b=y;
                    else a=x;
                }
                if(found) break;
            }
            previous=high;high=low;
        }
        if(!found) fail(QString("No feasible field found below kE = %1. Last limit was %2.").arg(cap).arg(limit));
        for(int i=0;i<17;i++){
            double mid=(high+low)/2;
            if(evaluate(mid)) low=mid;
            else high=mid;
        }
    }
    limit=limit.toLower();
    if(!limit.isEmpty()) limit[0]=limit[0].toUpper();
    best.record.insert("limit",limit);
    return best;
}

template<class Trial>
void trim(Trial trial,int count,double target,Period &best){
    double lo=1e-6,hi=best.record["scale"].toDouble();
    for(int i=0;i<42 && best.point.energy-target>tolerance(target);i++){
        double mid=.5*(lo+hi);
        Period p=trial(Values(count,mid));
        if(p.point.energy>=target){best=std::move(p);hi=mid;}
        else lo=mid;
    }
    if(!best.failed.isEmpty() || hi<1.e-6 || best.point.energy-target>tolerance(target))
        fail("Could not trim the final RF period within the selected limits.");
    best.record.insert("limit","Target energy");
}
} // namespace ll::rf
