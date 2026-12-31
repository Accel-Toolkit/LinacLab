#include "field_detail.h"
#include <algorithm>

namespace ll {

Obj focusing(const Obj &s) {
    Obj f{{"kind","doublet"},{"mode","match"},{"length_m",.2},{"spacing_m",.1},
          {"aperture_m",.03},{"target_deg",50.},{"quad1_tm",10.},{"quad2_tm",-10.},
          {"max_gradient_tm",80.},{"solenoid_t",2.},{"max_field_t",12.},{"reverse",false}};
    const Obj overrides = s["focusing"].toObject();
    for(auto i = overrides.begin(); i != overrides.end(); ++i) f.insert(i.key(), i.value());
    return f;
}

int modulesPerPeriod(const Obj &s) {
    int count = s["modules"].toInt();
    if (count < 1 || count > 8) fail("Choose 1 to 8 modules per group");
    return count*(focusing(s)["kind"] == "fodo" ? 2 : 1);
}

namespace {
int perModule(const Obj &s,int period) {
    if(period<0) fail("Period indices start at zero");
    int count=s["cavities"].toInt();
    if(s.contains("cavity_pattern")) {
        const auto pattern=s["cavity_pattern"].toArray();
        if(pattern.isEmpty() || pattern.size()>16)
            fail("A cavity pattern needs 1–16 entries");
        count=pattern.at(period%pattern.size()).toInt();
    }
    if(count<1 || count>16) fail("Choose 1–16 whole cavities per module in each period");
    return count;
}
}

Obj periodSection(const Obj &s,int period) {
    const int count=perModule(s,period);
    if(!s.contains("cavity_pattern")) return s;
    Obj resolved=s;
    resolved.remove("cavity_pattern");
    resolved["cavities"]=count;
    return resolved;
}

int cavityCount(const Obj &s,int periods) {
    if(periods<0 || periods>1024) fail("Use 0–1024 periods for the cavity count");
    const int size=std::max(1,int(s["cavity_pattern"].toArray().size()));
    int total=0;
    for(int i=0;i<size;i++)
        total+=perModule(s,i)*(periods/size+(i<periods%size));
    return total*modulesPerPeriod(s);
}

double coldAperture(const Obj &s) {
    if (s.contains("aperture_m")) return s["aperture_m"].toDouble();
    if (!s.contains("tube_profile")) return s["radius_m"].toDouble();
    const auto radii = detail::tubes(s).radii;
    return *std::min_element(radii.begin(), radii.end());
}

QVector<Element> components(const Obj &s, double fieldLength) {
    const Obj f = focusing(s);
    const QString kind = f["kind"].toString();
    const bool inside = s["in_module"].toBool();
    const int n = s["modules"].toInt(), count = perModule(s,0);
    if(n<1 || n>8 || count<1 || count>16) fail("Choose 1–8 modules and 1–16 cavities per module");
    if(inside && ((kind!="solenoid" && kind!="doublet") || n!=1))
        fail("An internal magnet needs a solenoid or doublet and one module");
    const double cold=coldAperture(s), warm=f["aperture_m"].toDouble();
    const double base=s["warm_gap_m"].toDouble(.15), end=s["end_gap_m"].toDouble(.075);
    const double entry=s["magnet_to_module_m"].toDouble(base);
    QVector<Element> out;
    auto cavities = [&](int module) {
        for (int j=0; j<count; ++j) {
            if (j) {
                const bool alt = !(j%2) && s.contains("gap2_m");
                out.append({"cold",s[alt?"gap2_m":"gap_m"].toDouble(),cold,module,alt?"cav_cav2":"cav_cav"});
            }
            out.append({"RF",fieldLength,cold,module,"cav_length"});
        }
    };
    const QString mag = kind=="solenoid" ? "sol" : "quad";
    for(int part=0; part<(kind=="fodo"?2:1); ++part) {
        const int index=part*n;
        QStringList names;
        if(kind=="doublet") names={"Q1","Q2"};
        else if(kind=="triplet") names={"Q1","Q2","Q1"};
        else if(kind=="solenoid") names={"SOL"};
        else if(kind=="fodo") names={part?"Q2":"Q1"};
        else fail("Unsupported lattice " + kind);
        for(int j=0; j<names.size(); ++j) {
            if(j) out.append({inside?"cold":"warm", f["spacing_m"].toDouble(), inside?cold:warm, index,"quad_quad"});
            out.append({names[j],f["length_m"].toDouble(),warm,index,mag+"_length"});
        }
        if(inside) {
            out.append({"cold",entry,cold,index,mag+"_cav"});
            cavities(index);
            if(s.contains("module_to_magnet_m"))
                out.append({"cold",s["module_to_magnet_m"].toDouble(),cold,index,"cav_"+mag});
            continue;
        }
        out.append({"warm",entry,warm,index,mag+"_cryo"});
        for(int j=index; j<index+n; ++j) {
            if (j!=index) out.append({"warm",s["module_gap_m"].toDouble(base),warm,j,"cryo_cryo"});
            out.append({"cold",s["module_in_m"].toDouble(end),cold,j,"cryo_cav"});
            cavities(j);
            out.append({"cold",s["module_out_m"].toDouble(end),cold,j,"cav_cryo"});
        }
        if(s.contains("module_to_magnet_m"))
            out.append({"warm",s["module_to_magnet_m"].toDouble(),warm,index+n-1,"cryo_"+mag});
    }
    if(s["mirror_period"].toBool()) {
        const int last=modulesPerPeriod(s)-1;
        std::reverse(out.begin(),out.end());
        for(auto &e : out) {
            e.module=last-e.module;
            // Reverse directed gaps. Alternating cavity spacings stay attached
            // to their physical gaps, even when the whole period is flipped.
            if(e.category.endsWith("_length") || e.category=="cav_cav2") continue;
            const auto parts=e.category.split('_');
            if(parts.size()==2) e.category=parts[1]+"_"+parts[0];
        }
    }
    return out;
}

double moduleLength(const Obj &s, double fieldLength) {
    const bool inside=s["in_module"].toBool();
    const int group=inside?s["periods_per_module"].toInt(1):1;
    const int size=std::max(1,int(s["cavity_pattern"].toArray().size()));
    if(group<1 || group>16) fail("Choose 1–16 periods per module");
    QVector<double> lengths;
    for(int i=0;i<size;i++) {
        double sum=0;
        for(const auto &e:components(periodSection(s,i),fieldLength))
            if(inside || (!e.module && (e.name=="cold" || e.name=="RF"))) sum+=e.length;
        lengths.append(sum);
    }
    if(size==1) return lengths.first()*group;
    // The pattern and cryomodule need not share a boundary. Check all
    // distinct complete modules, including those that wrap the pattern.
    double longest=0;
    int i=0;
    do {
        double length=0;
        for(int j=0;j<group;j++) length+=lengths[(i+j)%size];
        longest=std::max(longest,length);
        i=(i+group)%size;
    } while(i);
    return longest;
}

} // namespace ll
