// Portable exchange regression. Every input is generated here or read
// from the shipped examples. No user projects or external tools needed.
#include "bundle.h"
#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>
#include <QtEndian>
#include <iostream>

namespace {
using namespace ll;

void require(bool ok,const QString &reason) {
    if(!ok) fail(reason);
}
template<class Fn> void rejects(Fn fn,const QString &reason) {
    try { fn(); } catch(const std::runtime_error &) { return; }
    fail("Unexpectedly accepted "+reason);
}

void checkFields(const QDir &examples) {
    for(const auto &key:QStringList{"proton","tubes","families","programmed"}) {
        const auto p=jsonFile(examples.filePath(key+".json"));
        validate(p);
        for(const auto v:p["sections"].toArray()) {
            const auto s=v.toObject();
            const auto field=fieldFor(s);
            const auto binary=readField(writeEdz(field));
            const auto table=readField(writeAxisTable(field));
            require(field.length==binary.length && field.length==table.length,"Map length changed on export");
            require(table.values==field.values && field.values.size()==binary.values.size(),"Map samples changed on export");
            for(int i=0;i<binary.values.size();++i)
                require(binary.values[i]==double(float(field.values[i])),"Unexpected EDZ rounding");
            if(s.contains("program")) {
                const auto program=s["program"].toObject();
                const auto copy=readProgram(writeProgram(program));
                require(copy["columns"]==program["columns"] && copy["rows"]==program["rows"],"Program CSV lost data");
            }
        }
    }
    const auto f=readField("2 0.4\n2\n-1\n0\n3\n");
    require(f.length==.4 && f.values==QVector<double>{-.5,0,1.5},"Incorrect ASCII EDZ normalization");
    rejects([]{readField("2 0.4\n0\n-1\n0\n3\n");},"zero EDZ normalization");
    rejects([]{readField("z_m,ez_mv_m\n0,1\n0.2,2\n0.9,1\n");},"nonuniform axial positions");
    rejects([]{readProgram("period,gradient_mv_m\n2,4\n1,8\n");},"decreasing program coordinates");
    rejects([]{readProgram("period,gradient_mv_m\n2,4\n3.5,8\n");},"partial program period");
}

void checkGen() {
    QByteArray input=R"(Index_Mass 4
Mass_4 Example isotope 938272088.16 1
Input_Eo 50000000
Output_Eo 51000000
Ib    0.001
Input_Phase_Adv 12
Use_Eacc_file 0
Use_adv_file 0
New_synch_phase 0
Use_set_sync_phase 1
Use_tune_cavity 0
Nbr_Section 1
Adv_file never open #1.txt
Adjust_Betag 1
Section_or_Familly 1
Enabled_Sect 0
NCell NaN
Section_or_Familly 3
Enabled_Sect 1
Type 1
Mirror_period 0
EaccCav_Model_Analytic 1
Cav_Model_Analytic 1
Ana_Eacc 5000000
EaccMax 4000000
Eacc_Error 0
Ana_Length 0
RsQmax 0
Stored_Energy 0
FreqRF 325000000
NCell 2
Cav_Beta_Geom 0.3
Geo_Length 0.13836575
Cav_Length 0.2767315
Cold_Ouv 0.012
Hot_Ouv 0.025
Ana_Input_Length 10
Ana_Central_Length 20
Ana_Output_Length 30
Ana_Input_Ouv 0.015
Ana_Central_Ouv 0.016
Ana_Output_Ouv 0.017
Constant_Accept 0
Old_Accept_def 0
Sync_Phase_Continuity 0
Sync_Phase_Beggin -25
Sync_Phase_End -20
Sync_Phase_Max -15
Max_Sync_Phase_Var 1
Adv_Continuity 0
Max_Phase_Adv 80
Max_Phase_Adv_Var 0
Max_Power 50000
As_multiple_of_lat 1
Cryo_L_Max 4
NCav 3
NCryo 1
Quad_Length 0.25
Quad_Quad 0.11
Quad_Cryo 0.15
Cryo_Quad 0.12
Cryo_Cryo 0.20
Cryo_Cav 0.3
Cav_Cryo 0.32
Cav_Cav 0.4
Cav_Cav2 0.18
Drift_Sec 0.1
Unknown_control keep this record
END_FILE)";
    input.replace("\n","\r\n");
    const auto inspect=inspectGen(input);
    require(inspect["stored_sections"]==2 && inspect["enabled_sections"].toArray().size()==1,"Wrong native enablement");
    const auto report=importGen(input);
    const auto p=report["project"].toObject();
    const auto s=p["sections"].toArray().first().toObject();
    require(p["beam"].toObject()["current_ma"]==1 && s["scale"]==.8,"Native unit conversion failed");
    require(s["gap2_m"]==0 && s["tube_profile"].toObject()["fringe_m"]==.09,"Native fringe margins counted incorrectly");
    require(importGen(input,"map")["project"].toObject()["sections"].toArray().first().toObject()["gap2_m"]==.18,
            "Full-map gap convention reduced a drift");
    auto expected=input;
    expected.replace("Ib    0.001","Ib    0.002").replace("Max_Power 50000","Max_Power 48000");
    require(editGen(input,{{"header.Ib",.002},{"3.Max_Power",48000}})==expected,"Native edit altered unrelated bytes");
    rejects([&]{editGen(input,{{"1.NCell",5}});},"edit in a disabled block");
    rejects([&]{editGen(input,{{"header.Adv_file",2}});},"edit of a native path");
    rejects([&]{editGen(input,{{"3.Cav_Cav",.01}});},"overlapping nominal fringes");
    require(!editGen(input,{{"3.Cav_Cav",.01}},"map").isEmpty(),"Valid map-edge edit failed");
    rejects([&]{importGen(input+"\nUnexpected 1");},"trailing native record");
}

// Read only the stored local entries of the archive produced by bundle().
// No general ZIP extraction is needed to test the physical cards and maps.
QMap<QString,QByteArray> entries(const QByteArray &zip) {
    QMap<QString,QByteArray> files;
    qsizetype pos=0;
    while(pos+30<=zip.size()) {
        const char *p=zip.constData()+pos;
        if(qFromLittleEndian<quint32>(p)!=0x04034b50u) break;
        require(qFromLittleEndian<quint16>(p+8)==0,"Expected stored ZIP entries");
        const qsizetype n=qFromLittleEndian<quint32>(p+18);
        const int name=qFromLittleEndian<quint16>(p+26), extra=qFromLittleEndian<quint16>(p+28);
        pos+=30+name+extra;
        require(pos+n<=zip.size(),"Truncated archive");
        files.insert(QString::fromLatin1(p+30,name),zip.mid(pos,n));
        pos+=n;
    }
    return files;
}

void checkDeck(const QDir &examples,const QString &key) {
    const auto p=jsonFile(examples.filePath(key+".json"));
    Context ctx;
    const auto solved=run(p,ctx);
    if(key=="Orion"){
        const auto periods=solved["periods"].toArray();
        require(periods.size()==40 && solved["modules"]==19 && solved["cavities"].toArray().size()==76 &&
                solved["warnings"].toArray().isEmpty(),"Orion baseline counts");
        require(std::abs(solved["length_m"].toDouble()-54.2061102)<1.e-7 &&
                std::abs(solved["energy_mev"].toDouble()-174)<1.e-6,"Orion baseline length and energy");
        int bridgePeriods=0;
        for(const auto value:periods){
            const auto row=value.toObject();
            const double length=row["end_m"].toDouble()-row["start_m"].toDouble();
            for(QString component:{"advance","mu_x","mu_y"}){
                const auto advance=row[component+"_deg"],rate=row[component+"_deg_m"];
                require(advance.isDouble() && rate.isDouble() &&
                    std::abs(rate.toDouble()*length-advance.toDouble())<1.e-8,"phase advance per metre");
            }
            if(row["section"]==3){
                // The middle step of each Bridge module adds one cavity and one cold gap.
                const bool pair=bridgePeriods%3==1;
                require(row["cavities"]==(pair?2:1) && std::abs(length-(pair?1.242017464:.798508732))<1.e-9,
                        "incorrect Bridge period geometry");
                const double expected=48.-.75*bridgePeriods;
                require(std::abs(row["program_transverse_deg_m"].toDouble()-expected)<1.e-9 &&
                        std::abs(row["mu_x_deg_m"].toDouble()-expected)<1.e-3 &&
                        std::abs(row["mu_y_deg_m"].toDouble()-expected)<1.e-3,"per-metre focusing program");
                ++bridgePeriods;
            }
        }
        require(bridgePeriods==9,"expected three complete Bridge modules");
        rejects([&]{validateGrid(p,Obj{{"axes",Obj{{"3.cavities",Arr{1,2}}}}});},"hidden scalar scan");
        rejects([&]{validateGrid(p,Obj{{"axes",Obj{{"3.cavity_pattern",Arr{"1-0-1"}}}}});},"invalid pattern scan");
        rejects([&]{validateGrid(p,Obj{{"axes",Obj{{"1.beta_g",Arr{.16,.17}}}}});},"change geometry of a supplied map");
        auto sections=p["sections"].toArray();
        auto s=sections.at(2).toObject();
        auto program=s["program"].toObject();
        require(readProgram(writeProgram(program))["rows"]==program["rows"],"per-metre CSV");
        for(const auto &bad:QList<Arr>{{},{1,0},{1,2.5},{17},{1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}}){
            s["cavity_pattern"]=bad;sections[2]=s;
            Obj invalid=p;invalid["sections"]=sections;
            rejects([&]{validate(invalid);},"malformed cavity sequence");
        }
    }
    const auto files=entries(bundle(p,solved));
    require(files.contains("lattice.dat") && files.contains("section_01.edz"),"Missing physical records");
    QTemporaryDir temp;
    require(temp.isValid(),"No temporary directory for lattice replay");
    const auto path=temp.filePath("lattice.dat");
    auto data=files["lattice.dat"];
    saveFile(path,data);
    rejects([&]{replayDat(path);},"deck missing adjacent maps");
    for(int i=1;i<=p["sections"].toArray().size();++i) {
        const QString name=QString("section_%1.edz").arg(i,2,10,QChar('0'));
        saveFile(temp.filePath(name),files[name]);
    }
    const auto restored=replayDat(path);
    if(key=="Orion"){
        require(restored["sections"].toArray().at(2)["cavity_pattern"].toArray()==Arr{1,2,1},"lost pattern");
        require(files["periods.csv"].contains("mu_y_deg_m") && files["period_layout.csv"].contains("pattern_step"),
                "missing per-step export");
    }
    require(restored["substeps"]==p["substeps"],"Replay lost the integration resolution");
    require(replayDat(path,7).value("substeps")==7,"Replay ignored explicit integration resolution");
    const auto replay=run(restored,ctx);
    require(replay["cavities"].toArray().size()==solved["cavities"].toArray().size(),"Replay changed cavity count");
    require(std::abs(replay["energy_mev"].toDouble()-solved["energy_mev"].toDouble())<2.e-5,"Replay energy mismatch");
    require(restored.contains("optics")==p.contains("optics"),"Replay changed optics enablement");
    const auto original=solved["periods"].toArray(),copy=replay["periods"].toArray();
    require(copy.size()==original.size() && replay["modules"]==solved["modules"] &&
            std::abs(replay["length_m"].toDouble()-solved["length_m"].toDouble())<1.e-8,"Replay changed geometry");
    for(int i=0;i<original.size();++i){
        const auto before=original.at(i).toObject(),after=copy.at(i).toObject();
        require(before["section"]==after["section"] && before["cavities"]==after["cavities"],
                "Replay changed the order of cavity counts");
        for(QString field:{"advance_deg_m","mu_x_deg_m","mu_y_deg_m"}){
            if(!before[field].isDouble())continue;
            // EDZ samples are single precision. Allow numerical noise after re-integration.
            require(after[field].isDouble() && std::abs(before[field].toDouble()-after[field].toDouble())<2.e-5,
                    "Replay changed phase advance: "+field);
        }
    }
    auto corrupt=data;
    saveFile(path,corrupt.replace("section_01","../section_01"));
    rejects([&]{replayDat(path);},"map path traversal");
    saveFile(path,data+"DRIFT 0 30 0 0 0\n");
    rejects([&]{replayDat(path);},"card after END");
    saveFile(path,data.replace("SET_SYNC_PHASE","UNSUPPORTED"));
    rejects([&]{replayDat(path);},"unsupported RF convention");
}
} // namespace

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    try {
        require(argc==2,"Pass the directory of example projects.");
        const QDir examples(app.arguments().at(1));
        checkFields(examples);
        checkGen();
        checkDeck(examples,"proton");
        checkDeck(examples,"programmed");
        const QDir orion(examples.absoluteFilePath("../../examples/Orion"));
        for(QString key:{"Orion","Orion optimized","Orion alternate"})checkDeck(orion,key);
        std::cout<<"Field, program, native project and deck exchange checks passed.\n";
        return 0;
    } catch(const std::exception &e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
