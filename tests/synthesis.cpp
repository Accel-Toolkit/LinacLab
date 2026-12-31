// Numerical regression against the reference LinacLab examples. These tests
// check the port and internal identities. Hardware validation is independent.
#include "engine.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <iostream>
#include <limits>

namespace {
using namespace ll;
void check(bool ok,QString message){if(!ok)fail(message);}
void near(const Obj &record,QString key,double expected,double tolerance=1.e-6) {
    auto v=record[key];
    if(!(v.isDouble() && std::abs(v.toDouble()-expected)<=tolerance))
        fail(QString("%1 expected %2, got %3").arg(key).arg(expected,0,'g',14)
             .arg(v.isDouble()?QString::number(v.toDouble(),'g',14):"missing"));
}
Obj load(const QDir &dir,QString name){
    QFile f(dir.filePath(name+".json"));
    check(f.open(QIODevice::ReadOnly),"Cannot open "+f.fileName());
    return QJsonDocument::fromJson(f.readAll()).object();
}
void examples(const QDir &dir,Context &ctx){
    struct Reference {QString name;int cavities,periods,modules;double energy,length,peak,time;};
    const Reference cases[]={
        {"bucket",26,13,13,99.85986157568,21.43584916,19.45341210,193.16060990485},
        {"proton",32,13,13,59.1651675867,23.5062096927,9.0130304147,342.7829603541},
        {"ion",76,19,23,5054.491378,53.082774014,0.574586969,1475.37603273},
        {"families",13,8,8,24.,11.448339664,7.469953037,211.539025166},
        {"balance",51,21,21,350.,97.233548794,386.999441342,613.47043412},
        {"trim-design",51,21,21,350.,97.233548794,331.095535273,613.66292398},
        {"mixed",33,13,13,55.,24.174575443,9.014489338,336.409034655},
        {"programmed",20,10,10,22.7535059742,16.327703995,4.755715821,312.564561091},
        {"hminus",16,8,8,81.823548082,13.229753329,20.291954562,125.55684546},
        {"transitions",35,14,14,55.587890958,25.497345842,8.543156276,374.258457564},
        {"balanced-power",51,21,21,350.,97.233548794,312.832533318,613.89921473},
        {"compare",32,13,13,55.,23.506209693,9.014847282,348.299078587},
        {"tubes",6,3,3,13.385836457,7.534583497,3.011315808,162.368158244}
    };
    for(const auto &ref:cases){
        try{
            const Obj project=load(dir,ref.name),before=project;
            Obj output=run(project,ctx);
            addProfiles(project,output);
            const auto &r=output;
            const auto periods=r["periods"].toArray(),cavities=r["cavities"].toArray();
            check(project==before,"Calculation changed its inputs");
            check(periods.size()==ref.periods && cavities.size()==ref.cavities,"Wrong lattice size");
            near(r,"modules",ref.modules);
            near(r,"energy_mev",ref.energy,1.e-5);
            near(r,"length_m",ref.length);
            near(r,"peak_kw",ref.peak,1.e-5);
            near(r,"time_ns",ref.time,1.e-5);
            check(!r["axis"].toArray().isEmpty()&&!r["profiles"].toArray().isEmpty(),"Missing profiles");
            const auto beam=project["beam"].toObject();
            near(r,"power_kw",(r["energy_mev"].toDouble()-beam["energy_mev"].toDouble())
                 *beam["current_ma"].toDouble()/std::abs(beam["charge"].toDouble()),1.e-8);
            for(auto period:periods)near(period.toObject(),"determinant",1.,.001);
            for(auto item:cavities){
                const auto c=item.toObject();
                near(c,"gain_mev",std::abs(beam["charge"].toDouble())*c["voltage_mv"].toDouble()
                     *std::cos(c["work_phase_deg"].toDouble()*Pi/180.),1.e-8);
                if(c.contains("forward_kw"))
                    near(c,"forward_kw",c["reflected_kw"].toDouble()+c["power_kw"].toDouble(),1.e-7);
            }
            if(ref.name=="bucket"){
                auto last=periods.last().toObject();
                near(last,"advance_deg",25.78959467);
                near(last,"advance_zp_deg",25.66840366);
                near(last,"advance_midpoint_deg",25.66739306);
                near(last,"acceptance_mev_ns",1.582939165);
                near(last,"phase_width_deg",72.448470844);
                near(cavities.last().toObject(),"ttf",.73993905);
            }else if(ref.name=="families"){
                auto last=cavities.last().toObject();
                near(last,"ql",1995262.31496888,.001);
                near(last,"forward_kw",5.73254257);
                near(last,"reflected_kw",.237292601);
            }else if(ref.name=="programmed"){
                near(periods.at(1).toObject(),"program_advance_deg_m",32.);
                near(periods.at(4).toObject(),"program_advance_deg_m",28.);
                near(periods.last().toObject(),"program_advance_deg_m",24.);
            }else if(ref.name=="balanced-power"){
                auto last=r["sections"].toArray().last().toObject();
                near(last,"balanced_periods",4);
                near(last,"untrimmed_mev",370.583629589);
                check(last["balance_shape"]=="level","Expected power leveling");
                Arr previews;
                int section=0;
                for(const auto &entry:project["sections"].toArray()){
                    const auto rows=transitCurve(entry.toObject(),++section);
                    check(rows.size()==131,"Missing automatic transit samples");
                    near(rows.first().toObject(),"beta",section==1 ? .132 : .18,1.e-14);
                    near(rows.last().toObject(),"beta",section==1 ? .88 : 1.,1.e-14);
                    for(const auto &row:rows) previews.append(row);
                }
                check(previews==r["profiles"].toArray(),"Preview and solved transit curves differ");
            }
        }catch(const std::exception &e){fail(ref.name+"  "+QString::fromUtf8(e.what()));}
    }
}
void transitSweeps(const QDir &dir){
    // A uniform gap of length L has T = |sin(x)/x|, x = pi f L / (beta c).
    // Use a one-metre wavelength so the sweep crosses two transit nulls.
    auto s=load(dir,"proton")["sections"].toArray().first().toObject();
    s["frequency_mhz"]=C/1.e6;
    s["beta_g"]=.3;
    s["cells"]=2;
    s["gradient_mv_m"]=4.;
    Arr field;
    for(int i=0;i<=40;++i)field.append(4.);
    s["map"]=Obj{{"length",.2},{"values",field}};
    const auto rows=transitCurve(s,7,.1,1.,.1);
    check(rows.size()==10,"Decimal step duplicated or missed an endpoint");
    for(int i=0;i<rows.size();++i){
        const auto row=rows.at(i).toObject();
        const double beta=.1*(i+1),x=Pi*.2/beta;
        const double t=std::abs(std::sin(x)/x),voltage=4.*.2*t;
        near(row,"section",7,0.);
        near(row,"beta",beta,1.e-14);
        near(row,"ttf",t,1.e-12);
        near(row,"voltage_mv",voltage,1.e-12);
        near(row,"e0t_mv_m",voltage/.3,1.e-11);
    }
    const auto partial=transitCurve(s,1,.13,.57,.1);
    check(partial.size()==6,"Nonintegral sweep changed the grid");
    near(partial.at(4).toObject(),"beta",.53,1.e-14);
    near(partial.last().toObject(),"beta",.57,0.);
    check(transitCurve(s,1,.25,.75,1./8192).size()==4097,"Maximum sweep was rejected");
    auto reject=[&](double lo,double hi,double step){
        try{transitCurve(s,1,lo,hi,step);}
        catch(const std::runtime_error &){return;}
        fail(QString("Accepted invalid transit sweep %1 to %2 by %3").arg(lo).arg(hi).arg(step));
    };
    reject(0.,.8,.1);
    reject(.8,.8,.1);
    reject(.8,.1,.1);
    reject(.1,1.1,.1);
    reject(.1,.8,0.);
    reject(.1,.8,-.1);
    reject(.1,.8,std::numeric_limits<double>::quiet_NaN());
    reject(.25,.75001,1./8192); // Last partial interval adds a 4098th sample.
    Context cancelled;
    cancelled.stop=true;
    try{transitCurve(s,1,.1,.8,.1,&cancelled);}
    catch(const Cancelled &){return;}
    fail("Transit sweep ignored cancellation");
}
void studies(const QDir &dir,Context &ctx){
    const auto h=load(dir,"hminus");
    auto uniform=errorStudy(h,16,.5,"uniform",17,ctx);
    near(uniform["summary"].toObject(),"mean_delta_energy_mev",.0056971216);
    near(uniform["summary"].toObject(),"std_delta_time_ps",3.88435419);
    auto gaussian=errorStudy(h,16,.5,"gaussian",17,ctx);
    near(gaussian["summary"].toObject(),"std_delta_energy_mev",.028137339);
    near(gaussian["summary"].toObject(),"mean_delta_time_ps",-1.236855159);
    auto large=errorStudy(h,16,100.,"uniform",-58,ctx);
    near(large["summary"].toObject(),"failed",16);
    check(large["summary"].toObject()["mean_delta_energy_mev"].isNull(),"Failed runs entered the statistics");
    for(QString name:{"programmed","hminus"}){
        const Obj p=load(dir,name);
        QString model=p["phase_model"]=="slope" ? "work" : "slope";
        const Obj replay=rephase(p,model,ctx);
        check(replay["phase_model"]==model,"Incorrect phase model");
        const Obj first=replay["sections"].toArray().first().toObject();
        check(first["mode"]=="fixed"&&!first.contains("program"),"Replay still synthesizes fields");
        near(run(replay,ctx),"energy_mev",run(p,ctx)["energy_mev"].toDouble());
    }
    Context cancelled;
    cancelled.progress=[&](int done,int){if(done==2)cancelled.stop=true;};
    try{errorStudy(h,16,.5,"uniform",17,cancelled);}
    catch(const Cancelled &){return;}
    fail("Study ignored cancellation");
}
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    try{
        check(argc==2,"Pass the directory containing example projects.");
        QDir dir(app.arguments().at(1));
        ll::Context ctx;
        examples(dir,ctx);
        transitSweeps(dir);
        studies(dir,ctx);
        std::cout<<"Passed 13 synthesis references, transit sweeps, two phase conversions, 48 RF trials and cancellation.\n";
        return 0;
    }catch(const std::exception &e){
        std::cerr<<"Synthesis regression failed. "<<e.what()<<"\n";
        return 1;
    }
}
