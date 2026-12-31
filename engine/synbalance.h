#pragma once
#include "syncontrols.h"

// Solve a replacement suffix on the accelerating branch. The profile factor
// controls only field scale. Phase, acceptance, and all constraints are
// computed again on the replacement orbit before accepting any candidate.
namespace ll::rf {
template<class Make>
Line balanceRoot(const Line &nominal,int n,double target,const QString &shape,Make make){
    int start=int(nominal.size())-n;
    Values weights(n),ratios(n);
    double low=0.,high=1.,err=nominal.last().point.energy-target;
    double slope=0.,peak=0.,tol=tolerance(target);
    for(int i=0;i<n;i++){
        const auto &p=nominal[start+i].record;
        double w=shape=="taper" ? (i+1.)/n : 1.;
        weights[i]=w;
        low=std::max(low,1.-(1.-1.e-6/p["scale"].toDouble())/w);
        slope+=w*p["gain_mev"].toDouble();
        peak=std::max(peak,p["peak_kw"].toDouble());
    }
    if(shape=="level"){
        low=0.;
        for(int i=0;i<n;i++){
            const auto &p=nominal[start+i].record;
            ratios[i]=p["peak_kw"].toDouble()/peak;
            low=std::max(low,1.e-6*ratios[i]/p["scale"].toDouble());
        }
    }
    double guess=1.-(err-.5*tol)/slope,prevX=high,prevY=err;
    for(int iter=0;iter<44;iter++){
        if(!(low<guess && guess<high) || (iter && iter%7==0)) guess=(high+low)/2;
        Line tail;
        tail.reserve(n);
        const Period *prev=start?&nominal[start-1]:nullptr;
        for(int i=0;i<n;i++){
            double factor=shape=="level" ? std::min(1.,guess/ratios[i]) : 1.-(1.-guess)*weights[i];
            tail.append(make(start+i,prev,factor));
            prev=&tail.last();
        }
        double residual=tail.last().point.energy-target;
        if(0.<=residual && residual<=tol) return tail;
        if(residual<0) low=guess;
        else high=guess;
        double slope2=guess!=prevX ? (residual-prevY)/(guess-prevX) : 0.;
        prevX=guess;prevY=residual;
        guess=slope2>0 ? guess-(residual-.5*tol)/slope2 : (low+high)/2;
        if(high-low<2.e-14) break;
    }
    fail("No resolved energy crossing in the allowed drive range.");
}

struct Profile {
    int notes,count,n;
    double power;
    Line line;
    QString shape;
};
template<class Make,class Screen>
Line balance(const Line &nominal,double target,int suffix,bool minimizePeak,Make make,Screen screen,Obj &summary){
    QStringList rejected;
    auto accept=[&](Profile &p){
        summary={{"balanced_periods",p.count},{"balance_shape",p.shape},
            {"untrimmed_mev",nominal.last().point.energy},{"balance_rejections",rejected.join(" | ")}};
        for(int j=0;j<p.line.size();j++){
            auto &record=p.line[j].record;
            if(!record.contains("balance_factor")) record.insert("balance_factor",1.);
            record.insert("untrimmed_scale",nominal[j].record["scale"]);
        }
        return std::move(p.line);
    };
    auto passes=[&](const Profile &p){
        QString reason=screen(p.line);
        if(reason.isEmpty()) return true;
        rejected.append(QString("%1 %2: %3").arg(p.n).arg(p.shape,reason));
        return false;
    };
    auto check=[](const Line &line){
        for(const Period &p:line) if(!p.failed.isEmpty()) return p.reason();
        return QString{};
    };
    if(nominal.last().point.energy-target<=tolerance(target)){
        QString failed=check(nominal);
        if(!failed.isEmpty()) fail(failed);
        Profile p{0,0,0,0.,nominal,"unchanged"};
        return accept(p);
    }
    std::vector<Profile> candidates;
    for(int n=1;n<=std::min(suffix,int(nominal.size()));n++){
        int start=int(nominal.size())-n;
        auto prefix=nominal.mid(0,start);
        QString failed=check(prefix);
        if(!failed.isEmpty()){
            rejected.append(QString("%1 periods, earlier constraint: %2").arg(n).arg(failed));
            continue;
        }
        QStringList shapes={"uniform"};
        if(n>1){
            shapes.append("taper");
            if(minimizePeak && std::all_of(nominal.begin()+start,nominal.end(),
                  [](const Period &p){return p.record["peak_kw"].toDouble()>0;})) shapes.append("level");
        }
        for(const auto &shape:shapes){
            Line tail;
            try {
                tail=balanceRoot(nominal,n,target,shape,make);
                failed=check(tail);
            }catch(const Resolution &){throw;}
            catch(const Cancelled &){throw;}
            catch(const std::runtime_error &e){failed=QString::fromUtf8(e.what());}
            if(!failed.isEmpty()){
                rejected.append(QString("%1 %2: %3").arg(n).arg(shape,failed));
                continue;
            }
            Profile p{0,0,n,0.,prefix+tail,shape};
            for(int j=0;j<p.line.size();j++){
                const auto &entry=p.line.at(j);
                if(j>=p.line.size()-suffix) p.notes+=int(entry.notes.size());
                if(entry.record["balance_factor"].toDouble(1.)<1.) p.count++;
                if(minimizePeak) p.power=std::max(p.power,entry.record["peak_kw"].toDouble());
            }
            if(p.notes==0 && (!minimizePeak || p.power==0.)){
                if(passes(p)) return accept(p);
            }else candidates.emplace_back(std::move(p));
        }
    }
    std::stable_sort(candidates.begin(),candidates.end(),[](const Profile &a,const Profile &b){
        return std::tie(a.notes,a.power,a.count)<std::tie(b.notes,b.power,b.count);
    });
    for(auto &p:candidates) if(passes(p)) return accept(p);
    fail("Cannot balance the final RF periods. "+rejected.join(" | "));
}
} // namespace ll::rf
