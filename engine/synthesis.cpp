#include "synbalance.h"
#include "synpower.h"
#include "field_detail.h"

namespace ll {
double beta(double energy,double mass) {
    if(!(energy>0 && mass>0 && std::isfinite(mass+energy)))
        fail("Kinetic and rest energies must be positive and finite.");
    double r=energy/(mass+energy);
    return std::sqrt(r*(2.-r));
}

Arr transitCurve(const Obj &s,int sectionNumber,double betaMin,double betaMax,double betaStep,Context *ctx){
    if(ctx) ctx->check();
    QVector<double> grid;
    if(betaMin!=0 || betaMax!=0 || betaStep!=0){
        if(!(0<betaMin && betaMin<betaMax && betaMax<=1 && betaStep>0 && std::isfinite(betaStep)))
            fail("Use 0 < β minimum < β maximum ≤ 1 and a finite, positive β step.");
        grid.append(betaMin);
        // Evaluate from the origin to avoid cumulative drift. Snap a rounded
        // final sample to the exact upper bound instead of showing it twice.
        const double tol=std::min(.25*betaStep,4*std::numeric_limits<double>::epsilon()*betaMax);
        for(int i=1;;++i){
            if(i>4096) fail("Transit curve exceeds 4097 points. Increase the β step or narrow the range.");
            const double v=std::fma(i,betaStep,betaMin);
            if(v>=betaMax-tol) break;
            if(v<=grid.last()) fail("The β step is too small to resolve. Increase the step.");
            grid.append(v);
        }
        grid.append(betaMax);
    }
    const Field field=detail::profileField(s,sectionNumber);
    Arr curve;
    rf::appendTransitCurve(s,field,sectionNumber,curve,grid,ctx);
    if(ctx) ctx->check();
    return curve;
}

void addProfiles(const Obj &project,Obj &result){
    if(result.contains("profiles")) return;
    Arr profiles,axis;
    int number=0;
    for(const auto &entry:project["sections"].toArray()){
        const Obj s=entry.toObject();
        rf::appendProfiles(s,fieldFor(s),++number,profiles,axis);
    }
    result.insert("profiles",profiles);
    result.insert("axis",axis);
}

namespace rf {
constexpr int maxCavities=1024;
static QJsonValue angle(double trace){
    return std::abs(trace)<2 ? QJsonValue(Deg*std::acos(trace/2)) : QJsonValue();
}
static QString signedNumber(double x,char format='g',int width=5){
    return (std::signbit(x) ? "-" : "+")+QString::number(std::abs(x),format,width);
}

// Cache the geometry of one repetition. Prefixes give the correct drive
// index and program position even when a trial replaces a suffix of a line.
struct Geometry {
    QVector<Element> elements;
    int count=0,offset=0;
    double length=0,position=0;
};

struct Section {
    const Obj &s;
    Context &ctx;
    double mass,charge,current,frequency,omega,gradient,target;
    bool slope,automatic,warn;
    int index,grouping,multiple;
    Field field;
    Mesh mesh;
    QVector<Geometry> cycle;
    int cycleCount=0;
    double absoluteMV,moduleM,cycleLength=0,shift=0;
    Calibration calibration;

    Section(const Obj &project,const Obj &section,int i,Context &context):
        s(section),ctx(context),
        mass(project["beam"].toObject()["mass_mev"].toDouble()),
        charge(project["beam"].toObject()["charge"].toDouble()),
        current(project["beam"].toObject()["current_ma"].toDouble()),
        frequency(s["frequency_mhz"].toDouble()),omega(Tau*frequency*1e6),
        gradient(s["gradient_mv_m"].toDouble()),target(s["target_mev"].toDouble()),
        slope(project["phase_model"]=="slope"),automatic(s["mode"]=="auto"),
        warn(s["continuity_policy"]=="warn"),index(i),
        grouping(s["periods_per_module"].toInt(1)),multiple(s["period_multiple"].toInt(grouping)),
        field(fieldFor(s)),mesh(field,project["substeps"].toInt()),
        absoluteMV(absoluteVoltage(field,mesh)),
        moduleM(moduleLength(s,field.length)),calibration(s,field,absoluteMV){
        double limit=s["max_module_m"].toDouble();
        if(limit && moduleM>limit+1.e-10)
            fail(QString("Section %1 module length %2 m exceeds the limit.").arg(index).arg(moduleM,0,'f',4));
        const int size=std::max(1,int(s["cavity_pattern"].toArray().size()));
        for(int j=0;j<size;j++){
            const Obj resolved=periodSection(s,j);
            Geometry g{components(resolved,field.length),0,cycleCount,0.,cycleLength};
            double corr=0.;
            for(const Element &e:g.elements){
                if(e.name=="RF") g.count++;
                double t=e.length-corr,next=g.length+t;
                corr=(next-g.length)-t;
                g.length=next;
            }
            if(g.count!=cavityCount(resolved,1) || g.count<=0 || !(g.length>0) || grouping<=0 || multiple<=0)
                fail(QString("Section %1 has an inconsistent period layout.").arg(index));
            if(project.contains("optics") && g.count*mesh.cells.size()>400000)
                fail(QString("Section %1 exceeds 400,000 RF steps per optics period.").arg(index));
            cycleCount+=g.count;
            cycleLength+=g.length;
            cycle.append(std::move(g));
        }
        const Obj f=focusing(s);
        if(f["kind"]=="doublet" && !s["in_module"].toBool() && !s["mirror_period"].toBool())
            shift=f["length_m"].toDouble()+.5*f["spacing_m"].toDouble();
    }

    Period trial(const Geometry &g,Orbit start,const Values &phase,const Values &scale,double upper) const {
        Period p;
        p.rows.reserve(g.count);
        Orbit &orbit=p.point;
        orbit=start;
        Matrix matrix{1.,0.,0.,1.};
        for(const Element &e:g.elements){
            double w=orbit.energy;
            if(e.name!="RF"){
                double pc=std::sqrt(w*(w+2*mass)),shear=-omega/C*e.length*sq(mass)/cube(pc);
                matrix=product({1.,shear,0.,1.},matrix);
                orbit.drift(e.length,mass);
                continue;
            }
            ctx.check();
            int j=int(p.rows.size());
            auto sol=solve(w,mass,charge,omega/C,field,mesh,scale[j],phase[j],slope,ctx);
            double gain=sol.energy-w;
            if(!(gain>0)) fail("Cavity failed to accelerate the reference particle.");
            double offset=std::remainder(sol.entryDeg-Deg*(omega*orbit.time),360.);
            matrix=product(sol.map,matrix);
            Obj row{{"module",e.module},{"start_m",orbit.s},{"end_m",orbit.s+field.length},
                {"time_ns",(orbit.time+sol.seconds)*1e9},{"energy_in_mev",w},{"energy_mev",sol.energy},
                {"gain_mev",gain},{"beta",beta(sol.energy,mass)},{"frequency_mhz",frequency},
                {"phase_deg",phase[j]},{"entry_deg",sol.entryDeg},{"work_phase_deg",sol.workDeg},
                {"slope_phase_deg",sol.slopeDeg},{"slope_voltage_mv",sol.slopeVoltage},
                {"effective_voltage_mv",slope?sol.slopeVoltage:sol.voltage},{"offset_deg",offset},
                {"scale",scale[j]},{"voltage_mv",sol.voltage},{"power_kw",gain*current/std::abs(charge)},
                {"gradient_mv_m",scale[j]*gradient}};
            calibration.apply(row,current,p.failed);
            p.rows.append(std::move(row));
            orbit={sol.energy,orbit.s+field.length,orbit.time+sol.seconds};
        }
        auto [a,b,c,d]=matrix;
        double determinant=a*d-b*c;
        if(!std::isfinite(determinant) || std::abs(determinant-1.)>.001)
            throw Resolution("Longitudinal matrix failed its determinant check. Increase substeps.");
        QJsonValue advance=angle(a+d);
        double peak=p.peak("power_kw"),distance=orbit.s-start.s,gain=orbit.energy-start.energy;
        if(advance.isNull()) p.failed.append("unstable trace");
        else if(advance.toDouble()>upper) p.failed.append("phase advance");
        if(peak>s["power_limit_kw"].toDouble()) p.failed.append("beam power");
        bool common=std::all_of(scale.cbegin(),scale.cend(),[&](double x){return x==scale.first();});
        p.record={{"start_m",start.s},{"end_m",orbit.s},{"energy_mev",orbit.energy},{"advance_deg",advance},
            {"advance_deg_m",advance.isNull()?QJsonValue():QJsonValue(advance.toDouble()/distance)},
            {"matrix",Arr{a,b,c,d}},{"determinant",determinant},{"peak_kw",peak},
            {"scale",common?QJsonValue(scale.first()):QJsonValue()},{"length_m",distance},{"cavities",g.count},
            {"beta",beta(orbit.energy,mass)},{"gain_mev",gain},{"gain_per_m",gain/distance}};
        return p;
    }

    void diagnostics(Obj &record) const {
        const Arr matrix=record.value("matrix").toArray();
        double a=matrix[0].toDouble(),c=matrix[2].toDouble(),d=matrix[3].toDouble();
        double wf=record.value("energy_mev").toDouble(),wi=wf-record.value("gain_mev").toDouble();
        double pi=std::sqrt(wi*(wi+2*mass)),pf=std::sqrt(wf*(wf+2*mass));
        double ratio=(pf/(wf+mass))/(pi/(wi+mass));
        record.insert("advance_zp_deg",angle(ratio*a+d/ratio));
        record.insert("advance_midpoint_deg",shift ?
            angle(a+d+shift*c*(omega/C)*sq(mass)*(1./cube(pi)-1./cube(pf))) : QJsonValue());
    }

    template<class Screen>
    Line build(Orbit entry,const Obj &previous,int first,int remaining,Screen screen,Obj &summary) const {
        bool balancing=s["finish"]=="balance",fixedCount=s.contains("period_count");
        const int suffix=std::max(4,multiple);
        bool areaLaw=s["phase_law"]=="longitudinal" && !s.contains("settings");
        std::optional<double> initialArea;
        if(s["acceptance_continuity"].toBool()){
            if(previous.isEmpty()) fail("Acceptance continuity requires a preceding period.");
            initialArea=previous["acceptance_mev_ns"].toDouble();
        }
        Line nominal;
        auto make=[&](int total,const Period *prev,std::optional<double> factor={}){
            const int repeat=total/int(cycle.size());
            const auto &g=cycle.at(total%cycle.size());
            const int count=g.count,offset=repeat*cycleCount+g.offset;
            const double length=g.length,position=repeat*cycleLength+g.position;
            if(offset+count>remaining) fail("Exceeded 1024 cavities. Check target and accelerating fields.");
            const auto &state=prev?prev->point:entry;
            auto area=prev?prev->area:initialArea;
            const auto &last=prev?prev->record:previous;
            int number=first+total;
            auto angles=phases(s,mass,entry.energy,state.energy,total,offset,count);
            double prior=total?0.:s["entry_advance_deg_m"].toDouble();
            if(!prior && (total || s["advance_continuity"].toBool(true)))
                prior=last["advance_deg_m"].toDouble();
            double step=s["advance_step_deg_m"].toDouble();
            bool boundary=!total && s["advance_continuity"].toBool();
            if(boundary && !prior) fail("Advance continuity requires a stable preceding period.");
            const Obj program=s["program"].toObject();
            const Obj requested=sample(program,total+1,position,state.energy,beta(state.energy,mass));
            double upper=s["advance_limit_deg"].toDouble(),cap=s["scale"].toDouble();
            if(prior && (step || boundary) && automatic)
                upper=std::min(upper,(boundary?prior:prior+step)*length);
            if(requested.contains("advance_deg_m")) upper=std::min(upper,requested["advance_deg_m"].toDouble()*length);
            if(requested.contains("gradient_mv_m") && automatic){
                cap=std::min(cap,requested["gradient_mv_m"].toDouble()/gradient);
                if(cap<1.e-6) fail("Program requires a field below the minimum scale.");
            }
            auto evaluate=[&](std::optional<double> common={}){
                Values use=common ? Values(count,*common) : angles;
                auto trackTrial=[&](const Values &scales){return trial(g,state,use,scales,upper);};
                Period p;
                if(factor){
                    double scale=nominal.at(total).record["scale"].toDouble()**factor;
                    if(scale<1.e-6) fail("Balanced drive is below the minimum scale.");
                    p=trackTrial(Values(count,scale));
                    p.record.insert("limit",*factor<1 ? "Target energy" : "Unchanged scale");
                    p.record.insert("balance_factor",*factor);
                }else{
                    p=choose(s,offset,count,upper,cap,trackTrial);
                    if(!fixedCount && s["finish"]=="trim" && (total+1)%multiple==0 &&
                       state.energy<target && p.point.energy>target)
                        trim(trackTrial,count,target,p);
                }
                describe(p,mass,charge,omega);
                return p;
            };
            Period p;
            if(areaLaw && area){
                double guess=prev ? prev->rows.last()["phase_deg"].toDouble() : s["phase_start_deg"].toDouble();
                p=solveArea(evaluate,*area*fraction(s,total),guess,s["phase_max_deg"].toDouble(s["phase_end_deg"].toDouble()));
            }else if(areaLaw){
                p=evaluate(s["phase_start_deg"].toDouble());
                area=p.record["acceptance_mev_ns"].toDouble();
                p.record.insert("acceptance_target_mev_ns",*area);
                p.record.insert("acceptance_error_pct",0.);
            }else p=evaluate();
            p.area=area;
            auto mismatch=[&](const QString &message,const QString &brief){
                if(warn) p.notes.append(QString("Period %1. ").arg(number)+message);
                else p.failed.append(automatic ? message : brief);
            };
            auto &r=p.record;
            for(auto it=requested.begin();it!=requested.end();++it) r.insert("program_"+it.key(),it.value());
            if(requested.contains("transverse_deg_m")){
                const double desired=requested["transverse_deg_m"].toDouble()*length;
                if(desired<1. || desired>175.)
                    fail(QString("Transverse program requests %1° for a %2 m period. Use 1–175° per period.")
                         .arg(desired).arg(length));
                r.insert("program_transverse_deg",desired);
            }
            if(requested.contains("gradient_mv_m")){
                if(p.peak("gradient_mv_m")>requested["gradient_mv_m"].toDouble()+1.e-10)
                    p.failed.append("programmed gradient");
                if(cap<s["scale"].toDouble() && r.value("limit")=="Scale cap")
                    r.insert("limit","Programmed gradient");
            }
            if(requested.contains("advance_deg_m")){
                double desired=requested["advance_deg_m"].toDouble();
                if(r.value("limit")=="Phase advance" && std::abs(upper-desired*length)<1.e-9)
                    r.insert("limit","Programmed advance");
                if(program["match_advance"].toBool() && r.value("advance_deg_m").isDouble()){
                    double diff=r.value("advance_deg_m").toDouble()-desired;
                    r.insert("program_error_deg_m",diff);
                    if(std::abs(diff)>.01+1.e-8)
                        mismatch(QString("Programmed longitudinal advance missed by %1°/m.").arg(signedNumber(diff)),
                                 "programmed advance target");
                }
            }
            double error=r.value("acceptance_error_pct").toDouble();
            if(std::abs(error)>.002){
                auto msg=QString("Period %1 bucket area differs from target by %2% at the constrained solution.")
                          .arg(number).arg(signedNumber(error,'f',3));
                if(warn) p.notes.append(msg);
                else if(automatic) p.failed.append(msg);
                else fail(msg);
            }
            if(prior && r.value("advance_deg_m").isDouble()){
                double change=r.value("advance_deg_m").toDouble()-prior,limit=boundary?.01:step;
                r.insert("advance_change_deg_m",change);
                if((boundary || step) && std::abs(change)>limit+1.e-8)
                    mismatch(QString("Longitudinal advance per metre outside the allowed transition band "
                                     "(%1°/m with a %2°/m limit).").arg(signedNumber(change,'g',4)).arg(limit),
                             "longitudinal advance change");
            }
            if(boundary) r.insert("advance_target_deg_m",prior);
            if(p.point.energy-state.energy<1.e-9) fail(QString("Negligible gain at period %1. Check map and phase.").arg(number));
            return p;
        };
        int total=0;
        double energy=entry.energy;
        while(fixedCount ? total<s["period_count"].toInt() : energy<target || total%multiple){
            ctx.check();
            try{
                auto p=make(total,total?&nominal.last():nullptr);
                if(automatic && !balancing && !p.failed.isEmpty()) fail(p.reason());
                energy=p.point.energy;
                nominal.append(std::move(p));
            }catch(const Resolution &){throw;}
            catch(const Cancelled &){throw;}
            catch(const std::runtime_error &e){
                fail(QString("Section %1, period %2. ").arg(index).arg(first+total)+QString::fromUtf8(e.what()));
            }
            total++;
            const int locked=total-suffix-1;
            if(balancing && locked>=0 && !nominal.at(locked).failed.isEmpty())
                fail(QString("Section %1, period %2. ").arg(index).arg(first+locked)+nominal.at(locked).reason());
        }
        try{
            if(balancing) return balance(nominal,target,suffix,s["balance_goal"]=="peak_kw",make,screen,summary);
            // If the beam reached its target before the last required period,
            // all periods of the final group must remain active. Reduce their
            // nominal drives together and recheck each period on the new orbit.
            if(!fixedCount && s["finish"]=="trim" && multiple>1 && energy-target>tolerance(target)){
                auto tail=balanceRoot(nominal,multiple,target,"uniform",make);
                for(const auto &p:tail) if(!p.failed.isEmpty()) fail("Group trim failed. "+p.reason());
                summary={{"balanced_periods",multiple},{"balance_shape","uniform"},{"untrimmed_mev",energy}};
                for(int j=total-multiple;j<total;j++){
                    auto &p=tail[j-total+multiple];
                    p.record.insert("untrimmed_scale",nominal[j].record["scale"]);
                    nominal[j]=std::move(p);
                }
            }
            return nominal;
        }catch(const Resolution &){throw;}
        catch(const Cancelled &){throw;}
        catch(const std::runtime_error &e){fail(QString("Section %1. ").arg(index)+QString::fromUtf8(e.what()));}
    }
};
} // namespace rf

Obj run(const Obj &project,Context &ctx) {
    using namespace rf;
    ctx.check();
    validate(project);
    double initial=project["beam"].toObject()["energy_mev"].toDouble();
    Orbit state{initial};
    Arr sections,periods,cavities;
    QStringList notes,warnings;
    double power=0.,corr=0.,peak=0.;
    int index=0,modules=0;
    for(const auto &value:project["sections"].toArray()){
        ctx.check();
        ++index;
        Obj section=value.toObject();
        const Obj &s=section;
        Orbit start=state;
        if(!s.contains("period_count") && start.energy>=s["target_mev"].toDouble())
            fail(QString("Section %1 target was reached in an earlier section. Increase the target or reduce the earlier period gain.").arg(index));
        if(s["phase_continuity"].toBool() && !s.contains("settings")){
            if(cavities.isEmpty()) fail("Phase continuity requires a preceding section.");
            const Obj last=cavities.last().toObject();
            double scaled=last["phase_deg"].toDouble();
            if(s["phase_reference"].toString("time")=="time")
                scaled*=s["frequency_mhz"].toDouble()/last["frequency_mhz"].toDouble();
            double phase=std::max(-89.9999,std::min(s["phase_max_deg"].toDouble(),scaled));
            if(std::abs(phase-scaled)>1.e-8){
                auto message=QString("Section %1 cannot preserve the requested phase within the phase bounds.").arg(index);
                if(s["continuity_policy"]!="warn") fail(message);
                notes.append(message);
            }
            section.insert("phase_start_deg",phase);
            if((s["phase_law"]=="acceptance" || s["phase_law"]=="longitudinal") && !s.contains("phase_max_deg"))
                section.insert("phase_max_deg",std::max(phase,s["phase_end_deg"].toDouble()));
        }
        Section model(project,s,index,ctx);
        auto screen=[&](const Line &line)->QString{
            if(!project.contains("optics")) return {};
            // Rebuild the full entrance covariance, without allowing rejected
            // candidate annotations to alter any of the committed periods.
            Arr sec=sections,per=periods,cav=cavities;
            sec.append(Obj{{"periods",int(line.size())}});
            for(const auto &item:line){
                Obj record=item.record;
                record.insert("index",int(per.size())+1);
                record.insert("section",index);
                per.append(record);
                for(const auto &c:item.rows) cav.append(c);
            }
            Obj trial{{"sections",sec},{"periods",per},{"cavities",cav},{"warnings",Arr{}}};
            try{analyze(project,trial,ctx);}
            catch(const Resolution &){throw;}
            catch(const Cancelled &){throw;}
            catch(const std::runtime_error &e){return QString::fromUtf8(e.what());}
            const auto prefix=QString("Section %1, period ").arg(index);
            for(const auto &msg:trial["warnings"].toArray())
                if(msg.toString().startsWith(prefix)) return msg.toString();
            return {};
        };
        Obj summary;
        const Obj previous=periods.isEmpty()?Obj{}:periods.last().toObject();
        auto line=model.build(start,previous,int(periods.size())+1,maxCavities-int(cavities.size()),screen,summary);
        const int before=int(cavities.size());
        int total=0;
        for(auto &p:line){
            notes+=p.notes;
            int number=int(periods.size())+1;
            if(!p.failed.isEmpty()) warnings.append(QString("Period %1 at supplied fields. Check %2.").arg(number).arg(p.failed.join(", ")));
            p.record.insert("index",number);
            p.record.insert("section",index);
            model.diagnostics(p.record);
            periods.append(p.record);
            for(auto &c:p.rows){
                c.insert("ttf",c.value("voltage_mv").toDouble()/(c.value("scale").toDouble()*model.absoluteMV));
                c.insert("index",int(cavities.size())+1);
                c.insert("section",index);
                c.insert("period",number);
                c.insert("module",c.value("module").toInt()+modules+1);
                cavities.append(c);
                double kw=c.value("power_kw").toDouble(),x=kw-corr,y=power+x;
                corr=(y-power)-x;
                power=y;
                peak=std::max(peak,kw);
            }
            if(++total%model.grouping==0) modules+=modulesPerPeriod(s);
            state=p.point;
        }
        if(total%model.multiple) warnings.append(QString("Section %1 violates the requested period multiple.").arg(index));
        state.drift(s["tail_m"].toDouble(),model.mass);
        if(state.energy+1.e-6<model.target) warnings.append(QString("Section %1 fixed period count ends below its target.").arg(index));
        Obj info{{"index",index},{"name",s["name"]},{"start_m",start.s},{"end_m",state.s},
            {"energy_mev",state.energy},{"target_mev",model.target},{"cavities",int(cavities.size())-before},
            {"periods",total},{"module_m",model.moduleM},{"modules",(total/model.grouping)*modulesPerPeriod(s)},
            {"target_beta",beta(model.target,model.mass)},{"actual_beta",beta(state.energy,model.mass)}};
        for(auto it=summary.constBegin();it!=summary.constEnd();++it) info.insert(it.key(),it.value());
        sections.append(info);
    }
    Obj result{{"energy_mev",state.energy},{"length_m",state.s},{"time_ns",state.time*1e9},
        {"power_kw",power},{"peak_kw",peak},{"modules",modules},{"warnings",Arr::fromStringList(warnings)},
        {"sections",sections},{"periods",periods},{"cavities",cavities},{"candidates",Arr{}},
        {"notes",Arr::fromStringList(notes)},{"gain_per_m",(state.energy-initial)/state.s},
        {"phase_model",project["phase_model"].toString("work")}};
    if(project.contains("optics")) analyze(project,result,ctx);
    return result;
}
} // namespace ll
