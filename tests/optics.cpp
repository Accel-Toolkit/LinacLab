// Desktop regression values come from the archived LinacLab studies and
// the earlier reference implementation. These tests require only Qt Core.
#include "engine.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <iostream>

namespace {
using namespace ll;

void require(bool ok,const QString &why) {
    if (!ok) fail(why);
}
void checkNumber(const Obj &row,const QString &key,double expected,double tolerance=1.e-6) {
    const auto actual=row[key];
    if (!actual.isDouble() || !(std::abs(actual.toDouble()-expected)<=tolerance))
        fail(QString("Expected %1 = %2, got %3").arg(key).arg(expected,0,'g',15)
             .arg(actual.isDouble() ? QString::number(actual.toDouble(),'g',15) : "missing"));
}
Obj example(const QDir &examples,const QString &name) {
    QFile file(examples.filePath(name+".json"));
    require(file.open(QIODevice::ReadOnly),"Cannot read "+file.fileName());
    const Obj model=QJsonDocument::fromJson(file.readAll()).object();
    require(!model.isEmpty(),"Invalid JSON in "+file.fileName());
    return model;
}

void checkLattices(const Obj &model,Context &ctx) {
    const Obj baseline=compare(model,ctx);
    const Arr rows=baseline["comparisons"].toArray();
    const QStringList kinds{"doublet","triplet","fodo","solenoid"};
    const double clearance[]={8.373245646,12.030316689,7.832097836,13.603748932};
    const int cavities[]={32,35,56,30};
    require(rows.size()==4,"Expected four lattice comparisons");
    for (int i=0;i<4;++i) {
        const Obj row=rows.at(i).toObject();
        require(row["kind"]==kinds[i] && row["error"].isNull(),"Lattice comparison failed for "+kinds[i]);
        checkNumber(row,"min_clearance_mm",clearance[i]);
        checkNumber(row,"cavities",cavities[i]);
        checkNumber(row,"energy_mev",55);
    }
    checkNumber(rows.at(3).toObject(),"peak_field_t",3.440380701);
    checkNumber(baseline["optics"].toObject(),"peak_gradient_tm",8.334616146);
    for (const auto &p:baseline["periods"].toArray()) {
        checkNumber(p.toObject(),"mu_x_deg",50,.001);
        checkNumber(p.toObject(),"mu_y_deg",50,.001);
    }
    const auto best=optimize(model,ctx);
    require(best.result["candidates"].toArray().size()==9,"Wrong size for two-section neighborhood");
    checkNumber(best.result,"length_m",22.5175948924);
    for (const auto &v:best.project["sections"].toArray()) checkNumber(v.toObject(),"cavities",3);

    Obj test=model;
    Arr sections=model["sections"].toArray();
    auto s=sections.at(1).toObject();
    s["focusing"]=Obj{{"kind","solenoid"},{"mode","fixed"},{"solenoid_t",2.}};
    sections[1]=s;
    test["sections"]=sections;
    test["optics"]=Obj{{"initial","manual"},{"emit_x",.25},{"emit_y",.18},{"alpha_x",.4},{"beta_y_m",.75}};
    const auto fixed=run(test,ctx);
    require(!fixed["warnings"].toArray().isEmpty(),"Missing aperture warnings after a mismatched solenoid");
    checkNumber(fixed["optics"].toObject(),"min_clearance_mm",-70.01358796,1.e-4);
}

void checkGrid(const Obj &model,Context &ctx) {
    const Obj axes{{"1.kind",Arr{"doublet","triplet"}},{"2.kind",Arr{"triplet","doublet"}}};
    const Arr links{QJsonValue(Arr{"1.kind","2.kind"})};
    const Obj components{{"1",Obj{{"quad_length",Obj{{"unit",4},{"metre",5}}}}},
                         {"2",Obj{{"cav_length",Obj{{"unit",6}}}}}};
    const Obj costs{{"tunnel_m",2},{"components",components}};
    const Obj spec{{"axes",axes},{"links",links},{"objective","cost"},{"costs",costs}};
    const auto selected=search(model,spec,ctx);
    const Obj result=selected.result;
    const Arr trials=result["candidates"].toArray();
    require(trials.size()==2,"Linked axes should produce two trials");
    for (const auto &v:trials) {
        const auto trial=v.toObject();
        require(trial["1.kind"]!=trial["2.kind"],"Linked values lost their original ordering");
    }
    const auto first=result["sections"].toArray().at(0).toObject();
    const auto second=result["sections"].toArray().at(1).toObject();
    const int quads=result["periods"].toArray().at(0).toObject()["kind"]=="triplet" ? 3 : 2;
    const auto price=2*result["length_m"].toDouble()+5*quads*first["periods"].toInt()+6*second["cavities"].toInt();
    checkNumber(result["scan"].toObject(),"score",price);
    double total=0;
    for (const auto &row:result["costs"].toArray()) total+=row.toObject()["cost"].toDouble();
    checkNumber(result["scan"].toObject(),"score",total);

    const Obj mixed{{"axes",Obj{{"1.target_mev",Arr{56,26}}}}};
    const Obj partial=search(model,mixed,ctx).result;
    checkNumber(partial["scan"].toObject(),"feasible",1);
    require(partial["candidates"].toArray().at(0).toObject()["error"].isString(),
            "The failed trial must retain its rejection reason");
    bool rejected=false;
    try { search(model,Obj{{"axes",Obj{{"2.target_mev",Arr{60}}}}},ctx); }
    catch (const std::runtime_error &e) { rejected=QString::fromUtf8(e.what()).contains("final target"); }
    require(rejected,"Final target should be fixed in a boundary study");
    Context cancel;
    cancel.progress=[&](int trial,int){ if (trial==1) cancel.stop.store(true); };
    try { search(model,mixed,cancel); }
    catch (const Cancelled &) { return; }
    fail("Search ignored cancellation");
}

void checkScan(const Obj &result,int total,int feasible,int selected) {
    const Obj scan=result["scan"].toObject();
    const Arr rows=result["candidates"].toArray();
    require(rows.size()==total,"Wrong number of scan candidates");
    checkNumber(scan,"selected",selected);
    checkNumber(scan,"feasible",feasible);
    int valid=0;
    for (int i=0;i<rows.size();++i) {
        const Obj row=rows.at(i).toObject();
        valid+=row["error"].isNull();
        require(row["selected"].toBool()==(i+1==selected),"Incorrect winner marker");
    }
    require(valid==feasible,"Mismatch in feasible count");
}

void checkStudies(const QDir &dir,Context &ctx) {
    const Obj grid=example(dir,"eight-axes");
    const auto structure=search(example(dir,"families"),grid,ctx);
    checkScan(structure.result,256,230,31);
    checkNumber(structure.result,"length_m",9.630749530831);
    checkNumber(structure.result["optics"].toObject(),"min_clearance_mm",9.162093761);
    const auto power=search(structure.project,example(dir,"loaded-q-grid"),ctx);
    checkScan(power.result,64,64,22);
    checkNumber(power.result["scan"].toObject(),"score",4.314223744);
    for (const auto &v:power.project["sections"].toArray()) {
        const auto rf=v.toObject()["rf"].toObject();
        require(rf["ql_mode"]=="fixed","Expected one shared loaded Q per section");
        checkNumber(rf,"ql",2.e6);
    }
    const auto balanced=search(example(dir,"balance"),example(dir,"strict-grid"),ctx);
    checkScan(balanced.result,20,12,12);
    checkNumber(balanced.result,"length_m",97.233548794);
    checkNumber(balanced.result,"energy_mev",350);
    checkNumber(balanced.result["optics"].toObject(),"min_clearance_mm",15.004742006);
    const auto chosen=balanced.result["candidates"].toArray().at(11).toObject();
    checkNumber(chosen,"1.requested_mev",180.13228886);
    checkNumber(chosen,"1.transition_beta",.544);
    checkNumber(chosen,"1.actual_beta",beta(chosen["1.actual_mev"].toDouble(),balanced.project["beam"].toObject()["mass_mev"].toDouble()));
    require(chosen["1.installed_cavities"].toInt()+chosen["2.installed_cavities"].toInt()==chosen["cavities"].toInt(),"Incorrect section counts");
    require(validateGrid(example(dir,"balanced-power"),example(dir,"counts-beta-grid"))==180,"Incorrect joint grid size");
}
} // namespace

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    try {
        require(argc==2,"Supply the examples directory as the sole argument");
        QDir dir(app.arguments().at(1));
        ll::Context ctx;
        const auto model=example(dir,"compare");
        checkLattices(model,ctx);
        checkGrid(model,ctx);
        checkStudies(dir,ctx);
        std::cout<<"Passed four lattice matches, fixed optics, cost and rejection checks, "
                    "cancellation, local counts and 340 archived grid trials.\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr<<"Optics regression failed. "<<e.what()<<"\n";
        return 1;
    }
}
