#include "bundle.h"
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>

namespace ll {
namespace {
using Card=QStringList;
using Cards=QVector<Card>;
using Rx=QRegularExpression;

double number(const QString &text) {
    bool ok=false;
    const double x=text.toDouble(&ok);
    if(!ok || !std::isfinite(x)) fail("Expected a finite number, received "+text.left(48));
    return x;
}

double extract(const QString &text,const QString &label) {
    const Rx rx(label+R"(\s*([-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[Ee][+-]?\d+)?))",Rx::CaseInsensitiveOption);
    const auto match=rx.match(text);
    if(!match.hasMatch()) fail("Missing metadata for "+label);
    return number(match.captured(1));
}

Cards cards(const QString &text) {
    Cards result;
    for(const auto &line:text.split('\n')) {
        const auto content=line.section(';',0,0).simplified();
        if(!content.isEmpty()) result.append(content.split(' '));
    }
    return result;
}

Obj parseObject(const QString &text) {
    QJsonParseError error;
    const auto doc=QJsonDocument::fromJson(text.toUtf8(),&error);
    if(!doc.isObject()) fail("Invalid LinacLab metadata. "+error.errorString());
    return doc.object();
}

Obj metadata(const QString &header,const QString &block,int index,bool last,double mass) {
    const auto meta=Rx(R"(^; LinacLab (\{.*\})\s*$)",Rx::MultilineOption).match(block);
    if(meta.hasMatch()) return parseObject(meta.captured(1));

    // In the observed GenLinWin deck Eo is the achieved exit. Recover
    // intermediate requested energies from the transition velocities.
    const auto summary=Rx(QString(R"(^;\s*Sect:\s*%1\s+.*$)").arg(index),Rx::MultilineOption).match(header);
    if(!summary.hasMatch()) fail(QString("Missing metadata for section %1").arg(index));
    const auto d=summary.captured();
    double target;
    if(last) target=extract(header,R"(Output energy\s*\(MeV\):)");
    else {
        const double beta=extract(d,"βtrans:");
        if(beta<=0 || beta>=1) fail("Transition beta must lie between zero and one");
        const double r=std::sqrt((1-beta)*(1+beta));
        target=mass*(beta*beta)/(r*(1+r));
    }
    return {{"name",QString("Section %1").arg(index)},{"target_mev",target},
            {"cavities",extract(d,"Cav/Cryo:")},{"modules",extract(d,"Cryo/ *Per:")},
            {"frequency_mhz",extract(block,R"(Freq\(MHz\):)")},{"beta_g",extract(block,"βg:")},
            {"radius_m",extract(block,R"(Radius\()")},{"gradient_mv_m",extract(block,R"(Eacc\(MV/m\):)")},
            {"phase_start_deg",extract(block,"Input:")},{"phase_end_deg",extract(block,"Output:")},
            {"phase_step_deg",extract(block,"StepMax:")},{"advance_limit_deg",extract(block,R"(Phase adv\.\s*Max\(deg\.\):)")},
            {"power_limit_kw",extract(block,R"(Max Power\(W\):)")/1000},{"scale",1},{"mode","fixed"},{"gap_m",0}};
}

Field adjacentField(const QDir &dir,const QString &name) {
    if(!Rx(R"(\A[A-Za-z0-9_][A-Za-z0-9_-]{0,127}\z)").match(name).hasMatch())
        fail("Use a simple map basename without a path or extension");
    const QFileInfo file(dir,name+".edz");
    // Ignore FIELD_MAP_PATH and all paths in metadata. Only plain files in
    // the selected deck's own directory are eligible for automatic loading.
    if(file.isSymLink() || !file.isFile() || file.canonicalPath()!=dir.canonicalPath())
        fail("Missing or invalid field map "+file.fileName()+" in "+dir.path());
    return readField(readFile(file.filePath(),8*1024*1024));
}

bool matches(const Card &card,const QString &command,std::initializer_list<double> values) {
    if(card.size()!=qsizetype(values.size())+1 || card.first()!=command) return false;
    int at=1;
    for(const auto value:values) {
        const auto observed=number(card.at(at++));
        if(std::abs(observed-value)>std::max(1.e-10,1.e-11*std::max(std::abs(observed),std::abs(value)))) return false;
    }
    return true;
}

Obj fixedSection(Obj s,const QString &block,const QDir &dir,bool optics) {
    const int grouping=s.contains("periods_per_module")?s.value("periods_per_module").toInt():1;
    if(grouping<1 || grouping>16) fail("Invalid periods_per_module in section metadata");
    if(s.contains("map") || s.contains("settings") || s.contains("magnet_settings"))
        fail("RF and magnet settings must come from physical cards");
    if(s.contains("focusing") && !s.value("focusing").isObject()) fail("Invalid focusing metadata");
    const auto focus=focusing(s);
    const auto records=cards(block);
    const bool match=!optics && focus["mode"]=="match";
    const int freq=match?2:1, size=records.size();
    if(size<6 || records.first().first()!="LATTICE" || records.at(size-2)!=Card{"LATTICE_END"}
       || (match && !matches(records.at(1),"SET_ADV",{focus["target_deg"].toDouble()}))
       || !matches(records.at(freq),"FREQ",{s.value("frequency_mhz").toDouble()}))
        fail("Expected a closed LATTICE and FREQ. Only RF-only matching uses SET_ADV");
    const auto &last=records.last();
    const double warm=focus["aperture_m"].toDouble()*1000;
    if(last.size()!=6 || !matches(last,"DRIFT",{number(last.at(1)),warm,0,0,0}))
        fail("Expected a trailing drift outside the lattice");
    s["tail_m"]=number(last.at(1))/1000;
    auto rf0=std::find_if(records.cbegin()+freq+1,records.cend()-2,
                          [](const auto &row){return row.first()=="FIELD_MAP";});
    if(rf0==records.cend()-2 || rf0->size()!=11) fail("Missing RF field or incomplete FIELD_MAP");
    const double cold=number(rf0->at(4));
    if(cold<=0) fail("Aperture must be positive");
    s["aperture_m"]=cold/1000;
    const auto fieldLength=number(rf0->at(2))/1000;
    double width=components(periodSection(s,0),fieldLength).size()+1;
    if(!matches(records.first(),"LATTICE",{width,0}) && !matches(records.first(),"LATTICE",{width,1}))
        fail("Inconsistent LATTICE dimensions");
    s["macro_periods"]=int(number(records.first().at(2)));
    Arr settings,magnets;
    QString basename;
    Field field;
    int cursor=freq+1,periods=0;
    while(cursor<size-2) {
        const int p=periods++;
        auto elements=components(periodSection(s,p),fieldLength);
        elements.append(Element{"warm",0,warm/1000,0,"marker"});
        if(width!=elements.size()) {
            width=elements.size();
            if(cursor+2>size-2 || records.at(cursor)!=Card{"LATTICE_END"} ||
               !matches(records.at(cursor+1),"LATTICE",{width,s["macro_periods"].toDouble()}))
                fail("Inconsistent LATTICE dimensions at pattern change");
            cursor+=2;
        }
        const int rfCount=std::count_if(elements.begin(),elements.end(),[](const auto &e){return e.name=="RF";});
        if(!rfCount || cursor+elements.size()+rfCount>size-2) fail("Missing cards in an incomplete period");
        if(settings.size()+rfCount>1024) fail("A section replay supports at most 1024 cavities");
        Obj strengths;
        for(const auto &e:elements) {
            const auto &row=records.at(cursor++);
            if(e.name=="RF") {
                if(row!=Card{"SET_SYNC_PHASE"}) fail("Only RF with explicit SET_SYNC_PHASE is supported");
                const auto &rf=records.at(cursor++);
                if(rf.size()!=11 || rf.at(0)!="FIELD_MAP" || rf.at(1)!="100" || rf.at(5)!="0" ||
                   rf.at(7)!="0" || rf.at(8)!="0" || rf.at(10)!="0" || number(rf.at(4))!=cold)
                    fail("Expected a 1D geometry-100 FIELD_MAP with zero flags");
                if(basename.isEmpty()) {
                    basename=rf.at(9);
                    field=adjacentField(dir,basename);
                }
                if(rf.at(9)!=basename || std::abs(number(rf.at(2))-1000*field.length)>5.001e-4)
                    fail("Inconsistent map name or length within a section");
                settings.append(Obj{{"phase_deg",number(rf.at(3))},{"scale",number(rf.at(6))}});
                continue;
            }
            const double length=e.length*1000,aperture=e.aperture*1000;
            bool ok;
            if(e.name=="warm" || e.name=="cold") ok=matches(row,"DRIFT",{length,aperture,0,0,0});
            else {
                const QString key=e.name=="SOL"?"solenoid_t":e.name=="Q1"?"quad1_tm":"quad2_tm";
                // A symmetric triplet shares the first and third strengths.
                if(optics && !strengths.contains(key)) {
                    if(row.size()<3) fail(QString("Missing magnet strength in period %1").arg(p+1));
                    strengths[key]=number(row.at(2));
                }
                const double strength=(optics?strengths:focus).value(key).toDouble();
                ok=e.name=="SOL"?matches(row,"SOLENOID",{length,strength,aperture}):
                                  matches(row,"QUAD",{length,strength,aperture,0,0,0,0,0,0});
            }
            if(!ok) fail(QString("Inconsistent magnet or drift in period %1").arg(p+1));
        }
        if(optics) {
            for(const auto key:{"quad1_tm","quad2_tm","solenoid_t"}) if(!strengths.contains(key)) strengths[key]=0.;
            magnets.append(strengths);
        }
    }
    if(!periods || periods%grouping) fail("Missing or incomplete period group");
    if(optics) {
        s["magnet_settings"]=magnets;
        Obj f=s.value("focusing").toObject();
        f["mode"]="fixed";
        s["focusing"]=f;
    }
    Arr values;
    for(const auto x:field.values) values.append(x);
    s["map"]=Obj{{"length",field.length},{"values",values}};
    s["mode"]="fixed";
    s["period_count"]=periods;
    s["settings"]=settings;
    return s;
}
} // namespace

Obj replayDat(const QString &path,int substeps) {
    const QFileInfo deck(path);
    if(!deck.isFile()) fail("Expected a .dat file up to 8 MiB");
    const auto bytes=readFile(path,8*1024*1024);
    if(!bytes.isValidUtf8()) fail("Expected a UTF-8 lattice");
    auto text=QString::fromUtf8(bytes);
    text.replace("\r\n","\n").replace('\r','\n');
    auto blocks=text.split(Rx(R"(^;\s*Section\s*#\d+\s*$)",Rx::MultilineOption));
    const auto header=blocks.takeFirst();
    if(blocks.isEmpty() || blocks.size()>16) fail("Expected 1 to 16 annotated sections");
    for(const auto &row:cards(header)) if(row.first()!="FIELD_MAP_PATH") fail("Unsupported commands before the first section");
    const auto end=Rx(R"(^\s*END\s*$)",Rx::MultilineOption).match(blocks.last());
    if(!end.hasMatch() || !cards(blocks.last().mid(end.capturedEnd())).isEmpty()) fail("Expected a terminal END card");
    blocks.last().truncate(end.capturedStart());
    const double charge=extract(header,"Charge:"), mass=extract(header,R"(Mass\(MeV\):)");
    if(charge!=std::trunc(charge)) fail("Expected integer charge state");
    const Obj beam{{"charge",charge},{"mass_mev",mass},{"energy_mev",extract(header,R"(Input energy\s*\(MeV\):)")},
                   {"current_ma",extract(header,R"(Beam current\s*\(mA\):)")}};
    Obj project{{"version",1},{"name","Fixed lattice replay"},{"beam",beam},{"substeps",substeps?substeps:4}};
    bool hadSteps=false;
    for(const auto &line:header.split('\n')) {
        const QString phasePrefix="; LinacLab phase model ", opticsPrefix="; LinacLab optics ";
        const QString stepPrefix="; LinacLab substeps ";
        if(!substeps&&line.startsWith(stepPrefix)){
            bool ok=false;const int value=line.mid(stepPrefix.size()).trimmed().toInt(&ok);
            if(hadSteps||!ok||value<1||value>16)fail("Expected one substep count between 1 and 16");
            hadSteps=true;project["substeps"]=value;
        }
        if(line.startsWith(phasePrefix)) {
            if(project.contains("phase_model")) fail("Expected one supported RF phase convention");
            project["phase_model"]=line.mid(phasePrefix.size());
        }
        if(line.startsWith(opticsPrefix)) {
            if(project.contains("optics")) fail("Expected one LinacLab optics header");
            project["optics"]=parseObject(line.mid(opticsPrefix.size()));
        }
    }
    Arr sections;
    for(int i=0;i<blocks.size();++i) {
        try {
            auto s=metadata(header,blocks.at(i),i+1,i+1==blocks.size(),mass);
            sections.append(fixedSection(s,blocks.at(i),deck.absoluteDir(),project.contains("optics")));
        } catch(const std::runtime_error &e) {
            fail(QString("Section %1 import failed. ").arg(i+1)+QString::fromUtf8(e.what()));
        }
    }
    project["sections"]=sections;
    validate(project);
    return project;
}
} // namespace ll
