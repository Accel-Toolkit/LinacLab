#include "synphysics.h"
#include <random>

namespace ll {
Obj rephase(const Obj &project,const QString &model,Context &ctx){
    if(model!="work" && model!="slope") fail("Choose work or slope.");
    const Obj old=run(project,ctx);
    const auto periods=old["periods"].toArray(),cavities=old["cavities"].toArray();
    Obj next=project;
    next.insert("phase_model",model);
    if(project.contains("optics")){
        Obj optics=project["optics"].toObject();
        const Obj initial=old["optics"].toObject()["initial"].toObject();
        for(auto it=initial.begin();it!=initial.end();++it) optics.insert(it.key(),it.value());
        optics.insert("initial","manual");
        next.insert("optics",optics);
    }
    Arr sections;
    int n=0;
    for(const auto &item:project["sections"].toArray()){
        ++n;
        Obj s=item.toObject();
        // Replaying a solved trajectory bypasses the original synthesis laws.
        for(auto key:{"program","finish","balance_goal","phase_law","phase_continuity",
                      "acceptance_continuity","acceptance_pct","phase_max_deg"})
            s.remove(key);
        Arr settings,magnets;
        int count=0;
        for(const auto &value:cavities){
            const auto c=value.toObject();
            if(c["section"].toInt()!=n) continue;
            double phi=c[model+"_phase_deg"].toDouble();
            if(!(phi>=-89.9999 && phi<=1e-9))
                fail(QString("Cavity %1 has a %2 phase of %3° outside the supported accelerating range.")
                     .arg(c["index"].toInt()).arg(model).arg(phi));
            settings.append(Obj{{"phase_deg",std::min(phi,0.)},{"scale",c["scale"]}});
        }
        for(const auto &value:periods){
            const auto p=value.toObject();
            if(p["section"].toInt()!=n) continue;
            ++count;
            if(project.contains("optics"))
                magnets.append(Obj{{"quad1_tm",p["quad1_tm"]},{"quad2_tm",p["quad2_tm"]},{"solenoid_t",p["solenoid_t"]}});
        }
        if(settings.isEmpty()) fail("The section has no solved RF drives.");
        s.insert("mode","fixed");
        s.insert("period_count",count);
        s.insert("settings",settings);
        s.insert("phase_start_deg",settings.first().toObject()["phase_deg"]);
        s.insert("phase_end_deg",settings.last().toObject()["phase_deg"]);
        s.insert("phase_step_deg",0.);
        if(project.contains("optics")){
            Obj focus=s.value("focusing").toObject();
            focus.insert("mode","fixed");
            s.insert("focusing",focus);
            s.insert("magnet_settings",magnets);
        }
        sections.append(s);
    }
    next.insert("sections",sections);
    // Inverting the other definition of synchronous phase can select a different
    // branch. Require the same RF drives and reference orbit at every cavity.
    const auto replay=run(next,ctx)["cavities"].toArray();
    if(replay.size()!=cavities.size()) fail("Cavity count changed on phase conversion.");
    for(int i=0;i<replay.size();i++){
        const Obj a=cavities[i].toObject(),b=replay[i].toObject();
        auto delta=[&](const QString &key){return a[key].toDouble()-b[key].toDouble();};
        if(std::abs(std::remainder(delta("offset_deg"),360.))>1.e-5 ||
           std::abs(delta("energy_mev"))>1.e-6 || std::abs(delta("time_ns"))>1.e-5)
            fail("Phase conversion did not preserve the trajectory. Check the phase branch and resolution.");
    }
    return next;
}

namespace {
// Match the legacy MT19937 stream for a single integer seed. The standard
// C++ seed_seq scrambles inputs differently, so initialize all 624 words
// using the single-key init_by_array recurrence.
struct MachineSeed {
    using result_type=std::uint32_t;
    result_type key;
    template<class Iter>
    void generate(Iter first,Iter last){
        using Word=result_type;
        const int n=int(last-first);
        first[0]=19650218;
        for(int i=1;i<n;i++){
            Word x=first[i-1];
            first[i]=Word(1812433253u*(x^(x>>30))+i);
        }
        int i=1;
        auto mix=[&](Word multiplier,Word add){
            Word x=first[i-1];
            first[i]=Word((first[i]^Word((x^(x>>30))*multiplier))+add);
            if(++i==n){first[0]=first[n-1];i=1;}
        };
        for(int j=0;j<n;j++) mix(1664525u,key);
        for(int j=1;j<n;j++) mix(1566083941u,-Word(i));
        first[0]=0x80000000u;
    }
};
struct Noise {
    std::mt19937 gen;
    bool cached=false;
    double other=0.;
    explicit Noise(int seed){
        MachineSeed words{std::uint32_t(std::abs(qint64(seed)))};
        gen.seed(words);
    }
    double unit(){
        const auto a=gen()>>5;
        const auto b=gen()>>6;
        return (a*67108864.+b)/9007199254740992.;
    }
    double draw(bool uniform,double sigma){
        if(uniform){
            double half=std::sqrt(3.)*sigma;
            return -half+(2*half)*unit();
        }
        if(cached){cached=false;return sigma*other;}
        double angle=rf::Tau*unit();
        double radius=std::sqrt(-2.*std::log(1.-unit()));
        cached=true;
        other=radius*std::sin(angle);
        return sigma*(std::cos(angle)*radius);
    }
};
struct Drive {
    double drift,omega,length,offset,entry,scale;
    int section;
};
struct Stats {
    double mean=0.,sum=0.;
    int n=0;
    void add(double x){
        double delta=x-mean;
        mean+=delta/++n;
        sum+=delta*(x-mean);
    }
    void write(Obj &dest,const QString &key) const {
        dest.insert("mean_"+key,n?QJsonValue(mean):QJsonValue());
        dest.insert("std_"+key,n>1?QJsonValue(std::sqrt(std::max(0.,sum/(n-1)))):QJsonValue());
    }
};
} // namespace

Obj errorStudy(const Obj &project,int trials,double rmsPct,const QString &distribution,int seed,Context &ctx){
    using namespace rf;
    if(trials<1 || trials>100000) fail("Use 1 to 100000 integer trials.");
    if(!(rmsPct>=0 && rmsPct<=100)) fail("RMS error must be between 0 and 100 percent.");
    if(distribution!="gaussian" && distribution!="uniform") fail("Choose gaussian or uniform.");
    const auto nominal=run(project,ctx);
    const Obj beam=project["beam"].toObject();
    double mass=beam["mass_mev"].toDouble(),charge=beam["charge"].toDouble();
    double w0=beam["energy_mev"].toDouble(),wNom=nominal["energy_mev"].toDouble(),tNom=nominal["time_ns"].toDouble();
    const Arr sections=project["sections"].toArray();
    std::vector<Mesh> meshes;
    std::vector<Drive> line;
    double previous=0.,length=0.;
    for(const auto &value:nominal["cavities"].toArray()){
        ctx.check();
        const Obj c=value.toObject();
        int n=c["section"].toInt()-1;
        if(n==int(meshes.size())){
            const auto field=fieldFor(sections.at(n).toObject());
            length=field.length;
            meshes.emplace_back(field,project["substeps"].toInt());
        }
        double start=c["start_m"].toDouble(),drift=start-previous;
        previous=c["end_m"].toDouble();
        if(drift<0 || std::abs(previous-start-length)>1e-9*std::max(1.,length))
            fail("Nominal cavity locations disagree with field lengths.");
        line.push_back({drift,Tau*c["frequency_mhz"].toDouble()*1e6,length,c["offset_deg"].toDouble(),
                        c["entry_deg"].toDouble(),c["scale"].toDouble(),n});
    }
    const double tail=nominal["length_m"].toDouble()-previous;
    Noise rng(seed);
    std::vector<double> errors(line.size(),0.);
    auto trial=[&](int index){
        ctx.check();
        // Consume the full random sample first, even if a particle stops.
        double maximum=0.;
        if(index) for(auto &error:errors){
            error=rng.draw(distribution=="uniform",rmsPct/100.);
            maximum=std::max(maximum,std::abs(error));
        }
        double w=w0,t=0.,slip=0.;
        int cavity=0;
        QString error;
        try{
            for(auto &drive:line){
                double perturb=errors[cavity++];
                if(!(perturb>-1. && perturb<inf)) fail("Nonpositive or invalid RF amplitude");
                t+=drive.drift/(C*beta(w,mass));
                double deg=std::remainder(drive.offset+Deg*(drive.omega*t),360.);
                slip=std::max(slip,std::abs(std::remainder(deg-drive.entry,360.)));
                double phase=Rad*deg;
                auto z=track(w,phase,mass,charge*drive.scale*(1.+perturb),drive.omega/C,
                             drive.length,meshes.at(drive.section),ctx);
                if(!(std::abs(z[3]*z[6]-z[4]*z[5]-1.)<.001))
                    fail("Cavity matrix failed its determinant check. Increase substeps.");
                double flight=(z[0]-phase)/drive.omega;
                if(!(flight>0 && flight<inf)) fail("Invalid cavity transit time");
                w+=z[1];
                t+=flight;
            }
            t+=tail/(C*beta(w,mass));
            if(!std::isfinite(t)) fail("Invalid final arrival time");
        }catch(const Cancelled &){throw;}
        catch(const std::runtime_error &e){error=QString::fromUtf8(e.what());}
        bool ok=error.isEmpty();
        auto measured=[&](double value){return ok?QJsonValue(value):QJsonValue();};
        return Obj{{"trial",index},{"seed",seed},{"distribution",index?distribution:"nominal"},
                   {"rms_pct",index?rmsPct:0.},{"cavities",int(line.size())},{"max_abs_error_pct",100.*maximum},
                   {"status",ok?"ok":"failed"},{"failed_cavity",ok?QJsonValue():QJsonValue(cavity)},{"error",error},
                   {"energy_mev",measured(w)},{"time_ns",measured(t*1e9)},{"max_entry_slip_deg",slip},
                   {"delta_energy_mev",measured(w-wNom)},{"delta_time_ps",measured((t*1e9-tNom)*1e3)}};
    };
    const auto baseline=trial(0);
    if(baseline["status"]!="ok")
        fail(QString("Unperturbed tracking failed at cavity %1. %2").arg(baseline["failed_cavity"].toInt()).arg(baseline["error"].toString()));
    if(std::abs(baseline["delta_energy_mev"].toDouble())>std::max(1.e-8,1.e-9*wNom) ||
       std::abs(baseline["delta_time_ps"].toDouble())>std::max(1.e-5,1.e-6*tNom) ||
       baseline["max_entry_slip_deg"].toDouble()>1.e-5)
        fail("Unperturbed tracking disagrees with the design. Verify phase and time resolution.");
    Arr rows;
    Stats energy,time;
    for(int i=1;i<=trials;i++){
        const Obj row=trial(i);
        if(row["status"]=="ok"){
            energy.add(row["delta_energy_mev"].toDouble());
            time.add(row["delta_time_ps"].toDouble());
        }
        rows.append(row);
        if(ctx.progress) ctx.progress(i,trials);
    }
    Obj summary{{"completed",energy.n},{"failed",trials-energy.n}};
    energy.write(summary,"delta_energy_mev");
    time.write(summary,"delta_time_ps");
    return {{"nominal",baseline},{"trials",rows},{"summary",summary},{"warnings",nominal["warnings"]},{"notes",nominal["notes"]}};
}
} // namespace ll
