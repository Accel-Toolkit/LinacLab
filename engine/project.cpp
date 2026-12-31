#include "field_detail.h"
#include <QMap>
#include <QRegularExpression>
#include <algorithm>
#include <limits>

namespace ll {
namespace {
QStringList words(const QString &text){return text.split(' ',Qt::SkipEmptyParts);}

void keys(const QJsonValue &value, const QString &path,const QString &needed={},const QString &optional={}) {
    if(!value.isObject()) fail(path+" must be an object");
    const auto o=value.toObject();
    const auto required=words(needed),allowed=required+words(optional);
    for(const auto &k:required) if(!o.contains(k)) fail(path+" needs "+k);
    for(auto it=o.begin(); it!=o.end(); ++it)
        if(!allowed.contains(it.key())) fail(path+" has an unknown setting "+it.key());
}

struct Range {QString key;double lo,hi;bool integer=false;};

double numeric(const QJsonValue &value, const Range &r, const QString &path) {
    const double x=value.toDouble();
    if(!value.isDouble() || !(r.lo<=x && x<=r.hi) || (r.integer && std::floor(x)!=x))
        fail(QString("%1 / %2 must be %3 from %4 to %5").arg(path,r.key,r.integer?"an integer":"a number").arg(r.lo).arg(r.hi));
    return x;
}

void bounds(const Obj &o, const QString &path,std::initializer_list<Range> ranges,bool optional=false) {
    for(const auto &r:ranges) if(!optional || o.contains(r.key)) numeric(o[r.key],r,path);
}

void flags(const Obj &o, const QString &path,const QString &names) {
    for(const auto &key:words(names)) if(o.contains(key) && !o[key].isBool()) fail(path+" / "+key+" must be true or false");
}

void choice(const Obj &o,const QString &path,const QString &k,const QString &values) {
    if(o.contains(k) && !words(values).contains(o[k].toString()))
        fail(path+" / "+k+" must be one of "+words(values).join(", "));
}

void name(const Obj &o,const QString &path) {
    const auto text=o["name"].toString();
    if(text.size()>100 || text.trimmed().isEmpty() ||
       !std::all_of(text.begin(),text.end(),[](QChar c){return c.isPrint();}))
        fail(path+" needs a printable name of 1 to 100 characters");
}

void checkRf(const Obj &s,const QString &path) {
    auto r=s["rf"].toObject();
    const auto surface=QString("peak_ratio k1 k2 surface_limit_mv_m");
    const auto power=QString("rq_ohm stored_j beta_ref detune_hz ql_mode ql ql_min ql_max ql_steps forward_limit_kw reflected_limit_kw");
    keys(s["rf"],path,{},surface+" "+power);
    auto hasAny=[&](const QString &names) {
        for(const auto &k:words(names)) if(r.contains(k)) return true;
        return false;
    };
    for(const auto k:{"forward_limit_kw","reflected_limit_kw","surface_limit_mv_m"})
        if(r.contains(k)) bounds(r,path,{{k,std::numeric_limits<double>::min(),1e12}});
    if(hasAny(surface)) {
        if(r.contains("peak_ratio")) {
            if(hasAny("k1 k2")) fail(path+" uses both peak ratio and fitted coefficients");
            bounds(r,path,{{"peak_ratio",std::numeric_limits<double>::min(),1e6}});
        } else {
            bounds(r,path,{{"k1",0.,100.},{"k2",0.,100.}});
            const double beta=s["beta_g"].toDouble();
            if(r["k1"].toDouble()/beta+r["k2"].toDouble()*beta<=1.02)
                fail(path+" surface field ratio must be positive");
        }
    }
    if(!hasAny(power)) return;
    if(r.contains("rq_ohm")==r.contains("stored_j")) fail(path+" needs exactly one of rq_ohm and stored_j");
    const double df=s["frequency_mhz"].toDouble()*1.e4;
    bounds(r,path,{{"rq_ohm",1.e-12,1.e12},{"stored_j",1.e-12,1.e12},
                   {"beta_ref",std::numeric_limits<double>::min(),1.},{"detune_hz",-df,df}},true);
    choice(r,path,"ql_mode","fixed scan");
    if(r["ql_mode"]=="scan") {
        bounds(r,path,{{"ql_min",1,1.e14},{"ql_max",1,1.e14},{"ql_steps",2,256,true}});
        if(r.contains("ql") || r["ql_min"].toDouble()>=r["ql_max"].toDouble())
            fail(path+" needs ordered bounds and no fixed Q during a loaded-Q scan");
    } else {
        bounds(r,path,{{"ql",1,1.e14}});
        if(hasAny("ql_min ql_max ql_steps")) fail(path+" remove scan settings for fixed Q");
    }
}

void magnets(const Obj &m,const QString &path) {
    bounds(m,path,{{"quad1_tm",-10000,10000},{"quad2_tm",-10000,10000},{"solenoid_t",-100,100}});
}

void checkProfileSettings(const Obj &s,const QString &path) {
    // Imported maps still use these values for phase and active length.
    bounds(s,path,{{"frequency_mhz",.01,1e5},{"beta_g",.0001,.999999}});
    bounds(s,path,{{"cells",1,12,true}},true);
    choice(s,path,"mode_rf","pi zero");
}

Field checkedMap(const Obj &s,const QString &path) {
    if(s.contains("tube_profile")) fail(path+" a tube profile applies only to analytic fields");
    keys(s["map"],path+" map","length values");
    const auto field=fieldFor(s);
    double peak=0.;
    for(double v:field.values) peak=std::max(peak,std::abs(v));
    if(field.length<1.e-6 || field.length>100 || peak<=0 || peak>1.e6)
        fail(path+" map needs a nonzero field and a valid length in metres");
    return field;
}

void checkSection(const Obj &s,int index,bool optics,double previous) {
    const QString path=QString("Section %1").arg(index);
    keys(s,path,
         "name target_mev frequency_mhz beta_g gradient_mv_m radius_m phase_start_deg phase_end_deg phase_step_deg "
         "cavities modules gap_m tail_m scale advance_limit_deg power_limit_kw mode",
         "map period_count settings phase_law aperture_m macro_periods focusing magnet_settings warm_gap_m end_gap_m "
         "cells mode_rf tube_fraction tube_profile program finish balance_goal period_multiple max_module_m cavity_pattern "
         "advance_step_deg_m entry_advance_deg_m phase_continuity phase_reference advance_continuity "
         "acceptance_continuity continuity_policy phase_max_deg acceptance_pct rf mirror_period gap2_m "
         "magnet_to_module_m module_to_magnet_m module_in_m module_out_m module_gap_m in_module periods_per_module");
    name(s,path);
    checkProfileSettings(s,path);
    bounds(s,path,{{"target_mev",1e-5,1e8},
                   {"gradient_mv_m",1e-5,1000},{"radius_m",1e-5,1},{"phase_start_deg",-89.9999,0},
                   {"phase_end_deg",-89.9999,0},{"phase_step_deg",0,90},{"gap_m",0,100},{"tail_m",0,100},
                   {"scale",1e-6,1},{"advance_limit_deg",.1,179.99},{"power_limit_kw",1e-6,1e9},
                   {"cavities",1,16,true},{"modules",1,8,true}});
    if(s.contains("cavity_pattern")) {
        const auto pattern=s["cavity_pattern"].toArray();
        if(pattern.isEmpty() || pattern.size()>16) fail(path+" needs a cavity pattern of 1–16 periods");
        for(int j=0;j<pattern.size();j++)
            numeric(pattern.at(j),{QString("cavity pattern entry %1").arg(j+1),1,16,true},path);
    }
    if(s["target_mev"].toDouble()<=previous) fail(path+QString(" target must exceed %1 MeV").arg(previous));
    bounds(s,path,{{"period_multiple",1,16,true},{"periods_per_module",1,16,true},{"period_count",1,1024,true},
                   {"max_module_m",0,1000},{"advance_step_deg_m",0,10000},{"entry_advance_deg_m",0,10000},
                   {"acceptance_pct",1,200},{"phase_max_deg",-89.9999,0},
                   {"tube_fraction",0,.8},{"aperture_m",1e-5,1},{"macro_periods",0,1,true}},true);
    for(const auto k:{"warm_gap_m","end_gap_m","gap2_m","magnet_to_module_m","module_to_magnet_m",
                      "module_in_m","module_out_m","module_gap_m"})
        bounds(s,path,{{k,0,100}},true);
    flags(s,path,"phase_continuity advance_continuity acceptance_continuity mirror_period in_module");
    choice(s,path,"finish","whole trim balance");
    choice(s,path,"mode","auto fixed");
    choice(s,path,"balance_goal","fewest peak_kw");
    choice(s,path,"phase_law","ramp acceptance longitudinal");
    choice(s,path,"phase_reference","time degrees");
    choice(s,path,"continuity_policy","reject warn");
    const auto f=focusing(s);
    if(s.contains("focusing")) keys(s["focusing"],path+" focusing",{},focusing({}).keys().join(' '));
    choice(f,path,"kind","doublet triplet solenoid fodo");
    choice(f,path,"mode","match fixed");
    flags(f,path,"reverse");
    magnets(f,path);
    bounds(f,path+" focusing",{{"length_m",1e-4,10},{"spacing_m",0,100},{"aperture_m",1e-5,1},
                                {"target_deg",1,175},{"max_gradient_tm",1e-5,10000},{"max_field_t",1e-5,100}});
    const int count=s["period_count"].toInt(),group=s["periods_per_module"].toInt(1);
    const bool trimmed=s["finish"]=="balance" || s["finish"]=="trim";
    if(s.contains("balance_goal") && s["finish"]!="balance") fail(path+" select Balance before choosing a balance goal");
    if(s["finish"]=="balance" && count) fail(path+" release the fixed period count before balancing");
    if(!count && trimmed && s["mode"]!="auto")
        fail(path+" RF trimming requires automatic mode");
    if(s["in_module"].toBool()) {
        if(s["modules"].toInt()!=1 || (f["kind"]!="solenoid" && f["kind"]!="doublet"))
            fail(path+" internal focusing requires a single solenoid or doublet cell");
        if((count?count:s["period_multiple"].toInt(group))%group)
            fail(path+QString(" choose a period count or multiple divisible by %1").arg(group));
    } else if(group!=1) fail(path+" multiple periods per module require internal focusing");
    if(s.contains("magnet_settings")) {
        const auto rows=s["magnet_settings"].toArray();
        if(!optics || !count || rows.size()!=count) fail(path+" supply optics and one magnet setting per explicit period");
        for(const auto v:rows) {
            keys(v,path,"quad1_tm quad2_tm solenoid_t");
            magnets(v.toObject(),path);
        }
    }
    const bool area=s["phase_law"]=="longitudinal",phaseCarry=s["phase_continuity"].toBool();
    const bool areaCarry=s["acceptance_continuity"].toBool();
    if(areaCarry && (!area || phaseCarry || index==1))
        fail(path+" area carry needs a preceding section, the longitudinal law and phase carry off");
    if(phaseCarry && index==1) fail(path+" has no preceding phase");
    if(index==1 && s["advance_continuity"].toBool() && !s["entry_advance_deg_m"].toDouble())
        fail(path+" needs an entry advance to request advance continuity");
    const double phi=s["phase_start_deg"].toDouble(),end=s["phase_end_deg"].toDouble();
    if(s["phase_law"]=="acceptance" && end<phi)
        fail(path+" end phase must be at least the initial phase for phase acceptance");
    if(area && phi>=0) fail(path+" finite bucket area requires a negative phase");
    if(!s.contains("settings")) {
        const double limit=s["phase_max_deg"].toDouble(end);
        if((s.contains("phase_max_deg") && (phi>limit || (s["phase_law"].toString("ramp")=="ramp" && end>limit)))
           || (area && !phaseCarry && !areaCarry && phi>limit))
            fail(path+" synchronous phase exceeds its configured maximum");
    }
    if(s.contains("rf")) checkRf(s,path+" RF");
    if(s.contains("program")) {
        const auto p=s["program"].toObject();
        detail::validateProgram(p);
        if(s.contains("settings")) fail(path+" release explicit settings before using a program");
        const auto columns=p["columns"].toArray();
        if((columns.contains("transverse_deg") || columns.contains("transverse_deg_m")) &&
           (!optics || f["mode"]!="match" || s.contains("magnet_settings")))
            fail(path+" a transverse program needs matched focusing with optics enabled");
    }
    if(s.contains("map")) checkedMap(s,path);
    else if(s.contains("tube_profile")) detail::tubes(s);
    if(s.contains("settings")) {
        if(s["mode"]!="fixed" || !count) fail(path+" replay requires fixed mode and period count");
        const int total=cavityCount(s,count);
        const auto arr=s["settings"].toArray();
        if(total>1024 || total!=arr.size()) fail(path+QString(" needs one setting per cavity (%1)").arg(total));
        for(int j=0;j<arr.size();++j) {
            const auto where=path+QString(" cavity %1").arg(j+1);
            keys(arr[j],where,"scale phase_deg");
            bounds(arr[j].toObject(),where,{{"scale",1e-6,100},{"phase_deg",-89.9999,0}});
        }
    }
}
} // namespace

Field detail::profileField(const Obj &s,int sectionNumber) {
    if(sectionNumber<1) fail("Use a positive section number for the transit curve.");
    const QString path=QString("Section %1").arg(sectionNumber);
    checkProfileSettings(s,path);
    return s.contains("map") ? checkedMap(s,path) : fieldFor(s);
}

void validate(const Obj &project) {
    keys(project,"Project","name version beam substeps sections","optics phase_model");
    name(project,"Project");
    bounds(project,"Project",{{"version",1,1,true},{"substeps",1,16,true}});
    choice(project,"Project","phase_model","work slope");
    const bool optics=project.contains("optics");
    if(optics) {
        keys(project["optics"],"Optics",{},"initial n_sigma emit_x emit_y alpha_x alpha_y beta_x_m beta_y_m");
        const auto o=project["optics"].toObject();
        choice(o,"Optics","initial","matched manual");
        bounds(o,"Optics",{{"n_sigma",.1,100},{"emit_x",1.e-8,1e5},{"emit_y",1.e-8,1e5},
                          {"alpha_x",-1.e4,1.e4},{"alpha_y",-1.e4,1.e4},{"beta_x_m",1.e-6,1.e6},{"beta_y_m",1.e-6,1.e6}},true);
    }
    keys(project["beam"],"Beam","mass_mev charge current_ma energy_mev");
    const auto beam=project["beam"].toObject();
    bounds(beam,"Beam",{{"mass_mev",.001,1.e7},{"charge",-200,200,true},{"energy_mev",1.e-5,1.e8},{"current_ma",0,1.e5}});
    if(!beam["charge"].toInt()) fail("Beam charge must be nonzero");
    double previous=beam["energy_mev"].toDouble();
    const auto sections=project["sections"].toArray();
    if(sections.isEmpty() || sections.size()>16) fail("Provide 1 to 16 sections");
    for(int j=0;j<sections.size();++j) {
        const auto s=sections[j].toObject();
        checkSection(s,j+1,optics,previous);
        previous=s["target_mev"].toDouble();
    }
}

void detail::validateProgram(const Obj &p) {
    keys(p,"Program","columns rows","interpolation match_advance");
    choice(p,"Program","interpolation","hold linear");
    flags(p,"Program","match_advance");
    const auto cols=p["columns"].toArray(),rows=p["rows"].toArray();
    const QMap<QString,Range> ranges={{"period",{"period",1,1024,true}},{"s_m",{"s_m",0,1.e8}},
        {"energy_mev",{"energy_mev",1.e-5,1.e8}},{"beta",{"beta",0,1}},{"gradient_mv_m",{"gradient_mv_m",1.e-5,1.e3}},
        {"advance_deg_m",{"advance_deg_m",1.e-6,1.e4}},{"transverse_deg",{"transverse_deg",1,175}},
        {"transverse_deg_m",{"transverse_deg_m",1.e-6,1.e4}}};
    if(cols.size()<2 || cols.size()>4) fail("A section program needs 2 to 4 columns");
    QStringList used;
    for(int j=0;j<cols.size();++j) {
        const auto col=cols[j].toString();
        const bool axis=words("period s_m energy_mev beta").contains(col);
        if(!ranges.contains(col) || used.contains(col) || axis!=(j==0))
            fail("Start with period, s_m, energy_mev or beta. Add gradient_mv_m, advance_deg_m and one of transverse_deg or transverse_deg_m.");
        used<<col;
    }
    if(used.contains("transverse_deg") && used.contains("transverse_deg_m"))
        fail("Choose either transverse_deg or transverse_deg_m for transverse matching");
    if(p["match_advance"].toBool() && !used.contains("advance_deg_m")) fail("Matching needs a longitudinal advance column");
    if(rows.isEmpty() || rows.size()>1024) fail("Supply 1 to 1024 program rows");
    double previous=-1.;
    for(int i=0;i<rows.size();++i) {
        const auto line=rows[i].toArray();
        const QString path=QString("Program row %1").arg(i+1);
        if(line.size()!=cols.size()) fail(path+" has the wrong number of entries");
        for(int j=0;j<line.size();++j) {
            const double x=numeric(line[j],ranges[used[j]],path);
            if(used[j]=="beta" && !(0<x && x<1)) fail(path+" beta must lie strictly between zero and one");
        }
        if(line.first().toDouble()<=previous) fail(path+" first column must increase strictly");
        previous=line.first().toDouble();
    }
}

Obj readProgram(const QByteArray &bytes) {
    if(bytes.size()>512*1024 || !bytes.isValidUtf8()) fail("Choose a UTF-8 CSV program up to 512 KiB");
    const auto lines=QString::fromUtf8(bytes).split(QRegularExpression("[\\r\\n]+"));
    Arr columns,rows;
    for(const auto &line:lines) {
        if(line.trimmed().isEmpty()) continue;
        Arr row;
        for(QString token:line.split(',')) {
            token=token.trimmed();
            if(token.size()>=2 && token.front()=='"' && token.back()=='"') token=token.mid(1,token.size()-2).trimmed();
            if(columns.isEmpty()) row.append(token);
            else {
                bool ok;
                double value=token.toDouble(&ok);
                if(!ok || !std::isfinite(value)) fail("Program CSV needs a header followed by numeric rows");
                row.append(value);
            }
        }
        if(columns.isEmpty()) columns=row; else rows.append(row);
    }
    const Obj p{{"columns",columns},{"rows",rows}};
    detail::validateProgram(p);
    return p;
}

QByteArray writeProgram(const Obj &p) {
    detail::validateProgram(p);
    QByteArray bytes;
    auto line=[&](const Arr &arr){
        QStringList cells;
        for(const auto v:arr) cells<< (v.isString()?v.toString():QString::number(v.toDouble(),'g',17));
        bytes+=cells.join(',').toUtf8()+"\r\n";
    };
    line(p["columns"].toArray());
    for(const auto v:p["rows"].toArray()) line(v.toArray());
    return bytes;
}
} // namespace ll
