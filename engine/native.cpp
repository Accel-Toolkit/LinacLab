#include "field_detail.h"
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

namespace ll {
namespace {
struct Block {
    int id;
    Obj data;
};
struct Native {
    Obj header;
    QVector<Block> sections;
    QStringList adjustments;
};

// These projects contain legacy path bytes. Decode only for display and
// interpretation. Keys referring to files never cause filesystem access.
Native readGen(const QByteArray &bytes) {
    if(bytes.size()>8*1024*1024 || bytes.contains('\0')) fail("Expected a text .gen project up to 8 MiB");
    Native result;
    Obj *record=&result.header;
    QSet<int> seen;
    bool ended=false;
    int n=0;
    const auto lines=QString::fromLatin1(bytes).split(QRegularExpression("\\r\\n|[\\r\\n]"));
    for(const auto &raw:lines) {
        ++n;
        const auto line=raw.trimmed();
        if(line.isEmpty()) continue;
        const QString label=QString(".gen line %1 ").arg(n);
        if(ended) fail(label+"follows END_FILE");
        if(line=="END_FILE") {ended=true; continue;}
        if(line.count('-')==line.size()) continue;
        int at=0;
        while(at<line.size() && !line.at(at).isSpace()) ++at;
        const auto key=line.left(at), value=line.mid(at).trimmed();
        if(key=="Section_or_Familly") {
            bool ok=false;
            const int index=value.toInt(&ok);
            if(!ok || index<1 || seen.contains(index)) fail(label+"has an invalid or repeated section number");
            seen.insert(index);
            result.sections.append(Block{index,{}});
            record=&result.sections.last().data;
        } else {
            if(record->contains(key)) fail(label+"repeats "+key);
            record->insert(key,value);
            if(record==&result.header && key.startsWith("Adjust_") && value=="1") result.adjustments.append(key);
        }
    }
    if(!ended || result.sections.isEmpty()) fail("Expected Section_or_Familly records followed by END_FILE");
    return result;
}

double number(const Obj &record, const QString &key) {
    bool ok=false;
    const double v=record[key].toString().toDouble(&ok);
    if(!ok || !std::isfinite(v)) fail("Missing or invalid native "+key);
    return v;
}
int count(const Obj &record, const QString &key) {
    const double v=number(record,key);
    if(v!=std::trunc(v) || std::abs(v)>1.e6) fail("Expected an integer for native "+key);
    return static_cast<int>(v);
}
bool flag(const Obj &record, const QString &key) {
    if(record[key]!="0" && record[key]!="1") fail("Native "+key+" must be 0 or 1");
    return record[key]=="1";
}

Obj particle(const Obj &record, const QString &key) {
    auto parts=record[key].toString().simplified().split(' ');
    if(parts.size()<3) fail("Missing or invalid native particle record "+key);
    const auto charge=parts.takeLast(), mass=parts.takeLast();
    return {{"species",parts.join(' ')},{"mass",mass},{"charge",charge}};
}

Obj subset(const Obj &src,const QStringList &keys,const QStringList &prefixes={}) {
    Obj result;
    for(auto it=src.begin();it!=src.end();++it) {
        if(keys.contains(it.key()) || std::any_of(prefixes.begin(),prefixes.end(),
            [&](const auto &p){return it.key().startsWith(p);})) result.insert(it.key(),it.value());
    }
    return result;
}

struct Conversion { const char *key, *name; double factor; };
void convert(Obj &dest,const Obj &src,std::initializer_list<Conversion> conversions) {
    for(const auto &c:conversions) if(src.contains(c.key)) dest[c.name]=number(src,c.key)*c.factor;
}

Obj convertSection(const Obj &b,const QString &tag,double target,bool first,
                   double entry,const QString &prior,Arr &warnings) {
    auto v=[&](const QString &key){return number(b,key);};
    auto warn=[&](const QString &message){warnings.append(tag+". "+message);};
    if(count(b,"Type")!=1) fail("Only the observed type 1 doublet is supported. Inspect other period codes manually");
    if(!flag(b,"Cav_Model_Analytic")) fail("External cavity fields need manual map import. Native paths are never opened");
    if(!flag(b,"EaccCav_Model_Analytic")) fail("Native import requires analytic accelerating gradients");
    const double maximum=v("EaccMax"), gradient=v("Ana_Eacc");
    if(maximum<=0 || gradient<=0) fail("Expected positive EaccMax and Ana_Eacc");
    if(maximum!=gradient) warn(QString("Ana_Eacc is %1 MV/m and EaccMax is %2 MV/m. The lower value bounds the operating gradient.")
        .arg(gradient/1.e6).arg(maximum/1.e6));
    if(v("Eacc_Error")!=0) warn("Only the nominal gradient is used. The saved field-error distribution is inactive.");
    if(v("Ana_Length")!=0) warn("Ana_Length has an unverified definition. Check the generated fringe span.");
    if(v("RsQmax")!=0 || v("Stored_Energy")!=0) warn("Set RF calibration manually before comparing stored energy or reflected power.");

    const int cells=count(b,"NCell");
    const double frequency=v("FreqRF"), beta=v("Cav_Beta_Geom"), pitch=beta*C/(2*frequency);
    if(cells<1 || cells>12 || frequency<1.e4 || frequency>1.e11 || beta<.0001 || beta>.999999)
        fail("Unsupported native cell count, frequency or geometric beta");
    auto close=[](double a,double b){return std::abs(a-b)<=std::max(1.e-6,1.e-9*std::max(std::abs(a),std::abs(b)));};
    if(!close(v("Geo_Length"),pitch)) fail("Geo_Length is inconsistent with the geometric beta and frequency");
    const double length=v("Cav_Length");
    QString rfMode;
    if(close(length,cells*pitch)) rfMode="pi";
    else if(close(length,(2*cells-1)*pitch)) rfMode="zero";
    else fail("Cav_Length does not identify a supported RF gap spacing");
    Obj profile;
    double bore=v("Ana_Central_Ouv");
    for(const auto &p:QStringList{"Input","Central","Output"}) {
        const double radius=v("Ana_"+p+"_Ouv");
        profile[p.toLower()+"_radius_m"]=radius;
        profile[p.toLower()+"_fraction"]=v("Ana_"+p+"_Length")/100;
        bore=std::min(bore,radius);
    }
    const double cold=v("Cold_Ouv"), warm=v("Hot_Ouv");
    if(cold<0 || warm<0) fail("Negative native aperture");
    if(cold==0 || warm==0 || cold>bore)
        warn(QString("Check clear radii. Cold_Ouv is %1 m and Hot_Ouv is %2 m. "
                     "The minimum analytic bore bounds the cold radius and supplies a missing warm radius.").arg(cold).arg(warm));
    const bool constant=flag(b,"Constant_Accept"), old=flag(b,"Old_Accept_def");
    if(constant && old) fail("Ambiguous active acceptance settings");
    const QString law=old?"longitudinal":constant?"acceptance":"ramp";
    const bool carry=flag(b,"Sync_Phase_Continuity"), advance=flag(b,"Adv_Continuity");
    if(first && carry) warn("There is no preceding phase in this project. The first section uses its input phase.");
    if(advance && first && entry<=0) fail("Initial advance continuity needs a positive Input_Phase_Adv");
    const Obj focus{{"kind","doublet"},{"length_m",v("Quad_Length")},{"spacing_m",v("Quad_Quad")},
                    {"aperture_m",warm>0?warm:bore},{"mode","match"}};
    Obj s{{"name",tag},{"cells",cells},{"frequency_mhz",frequency/1.e6},{"beta_g",beta},
          {"mode_rf",rfMode},{"radius_m",v("Ana_Central_Ouv")},{"tube_profile",profile},
          {"target_mev",target},{"gradient_mv_m",gradient/1.e6},{"mode","auto"},{"scale",std::min(1.,maximum/gradient)},
          {"power_limit_kw",v("Max_Power")/1000},{"advance_limit_deg",v("Max_Phase_Adv")},
          {"advance_step_deg_m",v("Max_Phase_Adv_Var")},{"advance_continuity",advance},{"continuity_policy","warn"},
          {"phase_start_deg",v("Sync_Phase_Beggin")},{"phase_end_deg",v("Sync_Phase_End")},
          {"phase_max_deg",v("Sync_Phase_Max")},{"phase_step_deg",v("Max_Sync_Phase_Var")},
          {"phase_law",law},{"phase_continuity",carry&&!first},{"phase_reference","degrees"},
          {"acceptance_continuity",old&&prior=="longitudinal"&&!carry},{"finish","whole"},
          {"period_multiple",count(b,"As_multiple_of_lat")},{"max_module_m",v("Cryo_L_Max")},
          {"mirror_period",flag(b,"Mirror_period")},{"modules",count(b,"NCryo")},{"cavities",count(b,"NCav")},
          {"focusing",focus},{"aperture_m",cold>0?std::min(cold,bore):bore},
          {"magnet_to_module_m",v("Quad_Cryo")},{"module_to_magnet_m",v("Cryo_Quad")},
          {"module_gap_m",v("Cryo_Cryo")},{"module_in_m",v("Cryo_Cav")},{"module_out_m",v("Cav_Cryo")},
          {"gap_m",v("Cav_Cav")},{"tail_m",v("Drift_Sec")}};
    if(first && advance) s["entry_advance_deg_m"]=entry;
    if(law!="ramp") s["acceptance_pct"]=v("Const_Acceptance_Pc");
    if(v("Cav_Cav2")!=0) s["gap2_m"]=v("Cav_Cav2");
    return s;
}

Obj geometry(Obj &s,bool nominalGaps,Arr &warnings) {
    const auto tubes=detail::tubes(s);
    const double ell=s["beta_g"].toDouble()*C/(2.e6*s["frequency_mhz"].toDouble());
    const int pitch=s["mode_rf"]=="pi"?1:2;
    const double nominal=(1+pitch*(s["cells"].toInt()-1))*ell;
    const auto label=s["name"].toString();
    double fringe=tubes.fringe;
    if(nominalGaps) {
        // Count each outer fringe once. Each internal gap accommodates two.
        QVector<std::pair<QString,int>> margins={{"module_in_m",1},{"module_out_m",1}};
        if(s["cavities"].toInt()>=2) margins.append({"gap_m",2});
        if(s["cavities"].toInt()>=3 && s.contains("gap2_m")) margins.append({"gap2_m",2});
        double available=s["module_in_m"].toDouble();
        for(const auto &[key,n]:margins) available=std::min(available,s[key].toDouble()/n);
        const double minimum=4. * *std::max_element(tubes.radii.begin(),tubes.radii.end());
        if(available<minimum-1.e-12) fail(label+". Nominal spacing leaves less than four bore radii per fringe. "
            "Review the drifts. Choose map spacing only for distances defined between full field maps.");
        const double margin=std::min(fringe,std::max(minimum,available));
        if(available<fringe-1.e-12) {
            fringe=margin;
            Obj profile=s["tube_profile"].toObject();
            profile["fringe_m"]=margin;
            s["tube_profile"]=profile;
            warnings.append(label+QString(". A %1 m fringe per side fits the nominal spacing. "
                "Check field truncation with an independent axial map.").arg(margin));
        }
        for(const auto &[key,n]:margins) s[key]=std::max(0.,s[key].toDouble()-n*margin);
    }
    const double length=nominal+2*fringe, module=moduleLength(s,length), limit=s["max_module_m"].toDouble();
    if(limit && module>limit+1.e-10)
        warnings.append(label+QString(". The generated %1 m module exceeds Cryo_L_Max. "
            "Review fringe overlap and drift definitions before running.").arg(module,0,'g',5));
    double period=0;
    for(const auto &e:components(s,length)) period+=e.length;
    return {{"name",label},{"nominal_m",nominal},{"map_m",length},{"module_m",module},{"period_m",period}};
}
} // namespace

Obj inspectGen(const QByteArray &bytes) {
    const auto native=readGen(bytes);
    const auto &g=native.header;
    const Arr limitations{"Units are inferred from the documented example. No conversion or design was run.",
        "Native geometry, search flags, acceptance laws, constraints and external files are not applied."};
    Obj report{{"mode","inspection only"},{"limitations",limitations},{"global_keys",g.size()},
               {"stored_sections",native.sections.size()},{"enabled_adjustments",Arr::fromStringList(native.adjustments)},
               {"stored_optimization",subset(g,{"Criteria","Ex_Adv_Continuity","Input_Phase_Adv","Tunnel_cost",
                                                "Use_adv_file","Use_Eacc_file","FreqB"},{"Adjust_"})}};
    convert(report,g,{{"Input_Eo","input_mev",1.e-6},{"Output_Eo","target_mev",1.e-6},{"Ib","current_ma",1000}});
    const auto key="Mass_"+g["Index_Mass"].toString();
    if(!g[key].toString().isEmpty()) {
        const auto p=particle(g,key);
        report["species"]=p["species"];
        report["mass_mev"]=number(p,"mass")*1.e-6;
        report["charge"]=number(p,"charge");
    }
    Arr enabled,unknown;
    for(const auto &[id,b]:native.sections) {
        if(b["Enabled_Sect"]!="0" && b["Enabled_Sect"]!="1") unknown.append(id);
        if(b["Enabled_Sect"]!="1") continue;
        Obj row{{"index",id},{"keys",b.size()}};
        convert(row,b,{{"FreqRF","frequency_mhz",1.e-6},{"Cav_Beta_Geom","beta_g",1},
                       {"EaccMax","gradient_limit_mv_m",1.e-6},{"Max_Power","power_limit_w",1},
                       {"NCell","cells",1},{"NCav","cavities_per_module",1},{"NCryo","modules_per_period",1}});
        const auto layout=subset(b,{"Type","Mirror_period","Cav_Length","Quad_Length","Sol_Length","Quad_Quad",
            "Quad_Cav","Cav_Quad","Sol_Cav","Cav_Sol","Quad_Cryo","Sol_Cryo","Cryo_Cav","Cav_Cav","Cav_Cav2",
            "Cav_Cryo","Cryo_Cryo","Cryo_Quad","Cryo_Sol","Cryo_L_Max","Drift_Sec","As_multiple_of_lat"});
        if(!layout.isEmpty()) row["stored_geometry"]=layout;
        const auto controls=subset(b,{"Trans_Beta","Max_Phase_Adv","Max_Phase_Adv_Var","Max_Sync_Phase_Var",
            "Adv_Continuity","Const_Acceptance_Pc","Constant_Accept","Old_Accept_def","EaccMax","Eacc_class",
            "Epeak","Eacc_k1","Eacc_k2","RsQmax","Stored_Energy","Max_Power","Bg_Link"},
            {"Sync_Phase_","Cav_Beta_Geom","NCell","NCav","NCryo","Trans_Beta_","Qopt_","Cost_Unit_","Cost_Meter_"});
        if(!controls.isEmpty()) row["stored_optimization"]=controls;
        enabled.append(row);
    }
    report["enabled_sections"]=enabled;
    report["unknown_enablement"]=unknown;
    return report;
}

Obj importGen(const QByteArray &bytes,const QString &gapReference) {
    if(gapReference!="nominal" && gapReference!="map") fail("Choose nominal or map for gap_reference");
    const auto native=readGen(bytes);
    const auto &g=native.header;
    QVector<Block> active;
    Obj raw;
    for(const auto &b:native.sections) if(flag(b.data,"Enabled_Sect")) {
        if(!active.isEmpty() && active.last().id>b.id) fail("Enabled section indices are out of order");
        active.append(b);
        raw[QString::number(b.id)]=b.data;
    }
    if(active.isEmpty() || active.size()>16 || active.size()!=count(g,"Nbr_Section"))
        fail("Check Nbr_Section and the enabled records. Import needs 1 to 16 enabled sections");
    for(const auto &key:QStringList{"Use_Eacc_file","Use_adv_file"})
        if(flag(g,key)) fail(key+" is active. Review external programs manually. No referenced file was opened");
    const int index=count(g,"Index_Mass");
    if(index<0) fail("Invalid native particle index");
    const auto p=particle(g,QString("Mass_%1").arg(index));
    const double mass=number(p,"mass")/1.e6;
    const Obj beam{{"mass_mev",mass},{"charge",count(p,"charge")},{"energy_mev",number(g,"Input_Eo")/1.e6},
                   {"current_ma",number(g,"Ib")*1000}};
    Arr warnings{"Nominal settings only. Rebuild any scans, links, costs and objectives in the structure grid.",
        "Max_Power caps beam loading. Epeak, Eacc_class, Q controls and surface or coupler limits require independent calibration and are inactive."};
    const Arr assumptions{
        "Input units are eV per particle, Hz, A, V/m, W, metres and degrees. Only enabled sections are imported.",
        "Type 1 uses an external doublet. Gap spacing determines RF mode. Apertures are radii. Input, central and output lengths are percentages of the geometric half cell.",
        (gapReference=="nominal" ? "Distances start at nominal cavity edges. Generated fringes reduce the remaining drifts. Zero alternate spacing uses the main cavity gap."
                                 : "Distances are extra drifts beyond complete field maps. Zero alternate spacing uses the main cavity gap."),
        "Advance continuity uses the section flag and advisory mismatches. Check notes. Ex_Adv_Continuity and the preceding frequency remain metadata.",
        "Whole periods and one RK4 substep per map interval are used. Transverse optics starts off. Set beam and magnet parameters before evaluating envelopes."};
    if(flag(g,"New_synch_phase")) warnings.append("New_synch_phase is enabled. LinacLab uses its integrated-work phase convention.");
    if(flag(g,"Use_tune_cavity") || !flag(g,"Use_set_sync_phase"))
        warnings.append("LinacLab exports SET_SYNC_PHASE. Check the requested native export convention.");
    Arr sections;
    QString prior;
    bool acceptance=false;
    for(int i=0;i<active.size();++i) {
        const auto &b=active.at(i).data;
        const auto tag=QString("Section %1").arg(active.at(i).id);
        try {
            double target;
            if(i+1==active.size()) target=number(g,"Output_Eo")/1.e6;
            else {
                const double beta=number(b,"Trans_Beta");
                if(beta<=0 || beta>=1) fail("Transition beta must be strictly between zero and one");
                const double r=std::sqrt((1-beta)*(1+beta));
                target=mass*beta*beta/(r*(1+r));
                if(beta<number(b,"Trans_Beta_Min") || beta>number(b,"Trans_Beta_Max"))
                    warnings.append(tag+QString(". Nominal transition β %1 lies outside the saved scan interval. "
                                                 "The nominal value sets the boundary.").arg(beta));
            }
            const Obj s=convertSection(b,tag,target,i==0,number(g,"Input_Phase_Adv"),prior,warnings);
            prior=s["phase_law"].toString();
            acceptance|=prior!="ramp";
            sections.append(s);
        } catch(const std::runtime_error &e) { fail(tag+". "+QString::fromUtf8(e.what())); }
    }
    Obj project{{"version",1},{"name","Imported "+p["species"].toString()+" (review)"},
                {"beam",beam},{"substeps",1},{"sections",sections}};
    validate(project);
    if(acceptance) warnings.append("Review acceptance settings. Old_Accept_def selects a smooth bucket-area estimate "
        "and Constant_Accept selects the phase law. Adjacent area sections carry bucket area unless phase carry is enabled. "
        "The per-cavity ramp step is inactive in both laws.");
    Arr dimensions;
    for(int i=0;i<sections.size();++i) {
        Obj s=sections.at(i).toObject();
        dimensions.append(geometry(s,gapReference=="nominal",warnings));
        sections[i]=s;
    }
    project["sections"]=sections;
    validate(project);
    const Obj source{{"header",g},{"sections",raw},{"stored_sections",native.sections.size()}};
    return {{"project",project},{"warnings",warnings},{"assumptions",assumptions},{"gap_reference",gapReference},
            {"geometry",dimensions},{"source",source}};
}

QByteArray editGen(const QByteArray &bytes,const Obj &changes,const QString &gapReference) {
    if(changes.isEmpty()) fail("Supply a JSON object of native keys and new numeric values");
    const auto native=readGen(bytes);
    QHash<QString,Obj> active;
    QString last;
    for(const auto &b:native.sections) if(b.data["Enabled_Sect"]=="1") {
        last=QString::number(b.id);
        active.insert(last,b.data);
    }
    const QSet<QString> header{"Input_Eo","Output_Eo","Input_Phase_Adv","Ib"};
    const QSet<QString> integers{"NCav","NCryo","As_multiple_of_lat","Adv_Continuity","Sync_Phase_Continuity",
                                 "Mirror_period","Constant_Accept","Old_Accept_def"};
    QSet<QString> controls{"Trans_Beta","Sync_Phase_Beggin","Sync_Phase_End","Sync_Phase_Max","Max_Phase_Adv",
        "Max_Phase_Adv_Var","Max_Sync_Phase_Var","Max_Power","EaccMax","Ana_Eacc","Const_Acceptance_Pc",
        "Cryo_L_Max","Drift_Sec","Cav_Cav","Cav_Cav2","Quad_Length","Quad_Quad","Quad_Cryo","Cryo_Quad",
        "Cryo_Cav","Cav_Cryo","Cryo_Cryo","Cold_Ouv","Hot_Ouv"};
    controls.unite(integers);
    for(const auto &p:QStringList{"Input","Central","Output"})
        for(const auto &k:QStringList{"Ouv","Length"}) controls.insert("Ana_"+p+"_"+k);
    QHash<QString,QByteArray> edits;
    for(auto i=changes.begin();i!=changes.end();++i) {
        const QString name=i.key();
        if(name.count('.')!=1) fail("Specify header.Ib or a stored section index and original key");
        const QString prefix=name.section('.',0,0), key=name.section('.',1,1);
        const bool global=prefix=="header";
        if(!global && !active.contains(prefix)) fail("Unknown or disabled block "+prefix);
        if(!(global?header:controls).contains(key) || !(global?native.header:active.value(prefix)).contains(key))
            fail("Unsupported or absent control "+name);
        const double v=i.value().toDouble();
        if(!i.value().isDouble() || std::abs(v)>=1.e25 || (integers.contains(key) && std::trunc(v)!=v)
           || (v<0 && !key.startsWith("Sync_Phase_"))) fail("Expected a valid numeric value in native units for "+name);
        if(key=="Trans_Beta" && (prefix==last || v<=0 || v>=1)) fail("Only an intermediate section can have its transition beta changed");
        auto text=QByteArray::number(v,'f',15);
        while(text.endsWith('0')) text.chop(1);
        if(text.endsWith('.')) text.chop(1);
        if(std::abs(text.toDouble()-v)>1.e-13*std::abs(v)) fail("Insufficient decimal precision for "+name);
        edits.insert(name,text);
    }
    // Replace just the numeric value bytes, retaining all unrelated bytes,
    // indentation, legacy paths and line endings without re-encoding.
    const QRegularExpression pair(R"(^[ \t]*([^ \t]+)[ \t]+([^ \t]+)[ \t]*$)");
    QByteArray output;
    QString prefix="header";
    qsizetype cursor=0,start=0;
    for(qsizetype end=0;end<=bytes.size();++end) {
        if(end<bytes.size() && bytes.at(end)!='\r' && bytes.at(end)!='\n') continue;
        const QString line=QString::fromLatin1(bytes.constData()+start,end-start);
        const auto m=pair.match(line);
        if(m.hasMatch()) {
            if(m.captured(1)=="Section_or_Familly") prefix=QString::number(m.captured(2).toInt());
            const QString name=prefix+"."+m.captured(1);
            if(edits.contains(name)) {
                output.append(bytes.constData()+cursor,start+m.capturedStart(2)-cursor);
                output.append(edits.take(name));
                cursor=start+m.capturedEnd(2);
            }
        }
        start=end+1;
    }
    if(!edits.isEmpty()) fail("Unsupported native row format for "+edits.keys().join(", "));
    output.append(bytes.constData()+cursor,bytes.size()-cursor);
    importGen(output,gapReference);
    return output;
}
} // namespace ll
