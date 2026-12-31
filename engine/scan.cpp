// Finite geometry and RF searches. Each candidate uses an independent
// project copy. Rejected and advisory trials remain inspectable in the result.
#include "engine.h"
#include <QMap>
#include <QSet>
#include <algorithm>
#include <array>
#include <limits>
#include <tuple>
#include <vector>

namespace ll {
namespace {
constexpr int MaxTrials=512;
const QStringList lattices{"doublet","triplet","fodo","solenoid"};
const QSet<QString> focusFields{"kind","reverse","target_deg","length_m","spacing_m"};
const QSet<QString> tubeFields{"input_radius_m","input_fraction","central_radius_m",
                               "central_fraction","output_radius_m","output_fraction"};
const QSet<QString> generatorFields{"cells","beta_g","mode_rf","tube_fraction","gradient_mv_m","radius_m"};
const QSet<QString> sectionFields{
    "target_mev","transition_beta","modules","cavities","frequency_mhz","scale",
    "phase_start_deg","phase_end_deg","phase_step_deg","warm_gap_m","gap_m","end_gap_m",
    "gap2_m","module_in_m","module_out_m","module_gap_m","magnet_to_module_m",
    "module_to_magnet_m","advance_limit_deg","advance_step_deg_m","acceptance_pct",
    "mirror_period","periods_per_module","period_multiple","cavity_pattern","ql"};
const QSet<QString> componentNames{
    "cav_length","quad_length","sol_length","quad_quad","quad_cryo","sol_cryo","cryo_cav",
    "cav_cav","cav_cav2","cav_cryo","cryo_cryo","cryo_quad","cryo_sol","quad_cav",
    "cav_quad","sol_cav","cav_sol"};
const std::array<std::pair<QString,QString>,5> rates{{
    {"tunnel_m","length_m"},{"cavity","cavities"},{"module","modules"},
    {"quadrupole","quadrupoles"},{"solenoid","solenoids"}}};

void merge(Obj &to,const Obj &from) {
    for (auto i=from.constBegin();i!=from.constEnd();++i) to.insert(i.key(),i.value());
}
QString join(const Arr &array) {
    QStringList texts;
    for (const auto &s:array) texts<<s.toString();
    return texts.join(" | ");
}
// A grid value is a single text token, e.g. "2-2-1". Native projects
// store arrays of integers and retain the first count as the scalar fallback.
Arr parsePattern(const QString &text) {
    const auto steps=text.split('-');
    if(steps.size()>16) fail("Use at most 16 periods in a cavity pattern.");
    Arr pattern;
    for(const auto &entry:steps) {
        const int count=entry.toInt();
        if(count<1 || count>16 || entry!=QString::number(count))
            fail("Enter 1 to 16 cavities for each step, e.g. 2-2-1, 2-1-2.");
        pattern.append(count);
    }
    return pattern;
}
QString layoutText(const Obj &s) {
    QStringList counts;
    for(const auto &v:s["cavity_pattern"].toArray()) counts.append(QString::number(v.toInt()));
    return counts.empty()?QString::number(s["cavities"].toInt()):counts.join("-");
}
void checkProject(const Obj &project,Context &ctx) {
    ctx.check();
    validate(project);
    for (const auto &v:project["sections"].toArray()) {
        const auto section=v.toObject();
        if (section.contains("period_count") || section.contains("settings"))
            fail("Release fixed period counts and replay settings before changing the layout.");
    }
}
bool calibrated(const Obj &section) {
    const Obj rf=section["rf"].toObject();
    return rf.contains("rq_ohm") || rf.contains("stored_j");
}
double energyAtBeta(const QJsonValue &v,double mass) {
    const double b=v.toDouble();
    if (!(b>0 && b<1)) fail("Transition beta must be strictly between zero and one");
    const double r=std::sqrt((1-b)*(1+b));
    return mass*b*b/(r*(1+r));
}
void checkCosts(int n,const Obj &costs) {
    bool any=false;
    const auto rate=[&](const QJsonValue &v) {
        if (!v.isDouble() || !std::isfinite(v.toDouble()) || v.toDouble()<0)
            fail("Costs must be finite and nonnegative");
        any|=v.toDouble()>0;
    };
    for (auto i=costs.begin();i!=costs.end();++i) {
        if (i.key()!="components") {
            if (std::none_of(rates.begin(),rates.end(),[&](const auto &p){return i.key()==p.first;}))
                fail("Supply item prices, tunnel_m or per-section components");
            rate(i.value());
            continue;
        }
        if (!i.value().isObject()) fail("Component prices must be grouped by section number");
        const Obj bySection=i.value().toObject();
        for (auto s=bySection.begin();s!=bySection.end();++s) {
            const int index=s.key().toInt();
            if (index<1 || index>n || QString::number(index)!=s.key() || !s.value().isObject())
                fail("Unknown section or component in price sheet for section "+s.key());
            const Obj items=s.value().toObject();
            for (auto j=items.begin();j!=items.end();++j) {
                if (!componentNames.contains(j.key()))
                    fail("Unknown section or component in price sheet for section "+s.key());
                if (!j.value().isObject()) fail("Use unit and/or metre prices per component");
                const auto prices=j.value().toObject();
                for (auto p=prices.begin();p!=prices.end();++p) {
                    if (p.key()!="unit" && p.key()!="metre")
                        fail("Use unit and/or metre prices per component");
                    rate(p.value());
                }
            }
        }
    }
    if (!any) fail("Costs need at least one positive price");
}

struct Axis {
    int section;
    QString key;
    Arr values;
};
struct Group {
    QStringList names;
    int count;
};
struct Grid {
    QString objective;
    Obj costs;
    QMap<QString,Axis> fields;
    QVector<Group> groups;
    int size=1;
    explicit Grid(const Obj &project,const Obj &grid);
    Obj point(int ordinal) const;
    Obj apply(const Obj &project,const Obj &point) const;
};

Grid::Grid(const Obj &project,const Obj &grid) {
    const QSet<QString> keys{"objective","axes","costs","links","order"};
    for (const auto &key:grid.keys())
        if (!keys.contains(key)) fail("Unknown grid option "+key);
    const Arr sections=project["sections"].toArray();
    const auto mass=project["beam"].toObject()["mass_mev"].toDouble();
    objective=grid.contains("objective") ? grid["objective"].toString() : "length";
    const QSet<QString> objectives{"length","cavities","clearance","cost","gain_per_m",
                                   "peak_kw","peak_forward_kw","reflected_kw"};
    if (!objectives.contains(objective))
        fail("Choose length, cavities, clearance, gain_per_m, peak_kw, peak_forward_kw, reflected_kw or cost");
    if (objective=="peak_forward_kw" || objective=="reflected_kw")
        for (const auto &v:sections)
            if (!calibrated(v.toObject())) fail("Power optimization needs RF calibration in every section");
    if (objective=="clearance" && !project.contains("optics")) fail("Enable optics to optimize clearance");
    costs=grid["costs"].toObject();
    if (objective=="cost") checkCosts(int(sections.size()),costs);
    else if (grid.contains("costs")) fail("Unit costs require the cost objective");
    const Obj axes=grid["axes"].toObject();
    if (axes.isEmpty()) fail("Supply at least one grid axis");

    // Qt stores object keys sorted. Permit an explicit traversal order so
    // both the trial numbers and tie break agree with the input editor.
    QStringList order=axes.keys();
    if (grid.contains("order")) {
        const Arr names=grid["order"].toArray();
        order.clear();
        for (const auto &v:names) {
            const QString key=v.toString();
            if (!axes.contains(key) || order.contains(key))
                fail("Grid order must list each axis exactly once");
            order.append(key);
        }
        if (order.size()!=axes.size()) fail("Grid order must list each axis exactly once");
    }
    QSet<int> boundaries;
    for (const QString &name:order) {
        const auto split=name.indexOf('.');
        const QString section=name.left(split),key=name.mid(split+1);
        const int number=section.toInt();
        if (split<=0 || number<1 || number>sections.size() || section!=QString::number(number) ||
            !(focusFields.contains(key) || sectionFields.contains(key) ||
              generatorFields.contains(key) || tubeFields.contains(key)))
            fail("Unknown grid axis "+name+". Use a section number and field, e.g. 1.kind");
        const int index=number-1;
        const auto source=sections.at(index).toObject();
        if(key=="cavities" && (source.contains("cavity_pattern") || axes.contains(section+".cavity_pattern")))
            fail("Use Cavity pattern for section "+section+" to compare patterns or uniform counts.");
        if (key=="ql" && !calibrated(source)) fail(name+" needs RF calibration");
        if ((generatorFields.contains(key) || tubeFields.contains(key)) && source.contains("map"))
            fail(name+" cannot change a supplied field map");
        const Obj profile=source["tube_profile"].toObject();
        if (key=="cells" && (profile.contains("radii_m") || profile.contains("fractions")))
            fail(name+" cannot vary with fixed per-tube arrays");
        for (bool radius:{false,true}) {
            const QString suffix=radius ? "_radius_m" : "_fraction",
                          vector=radius ? "radii_m" : "fractions",global=radius ? "radius_m" : "tube_fraction";
            if (key==global) {
                const auto overrides=[&](const QString &part) {
                    return profile.contains(part+suffix) || axes.contains(section+"."+part+suffix);
                };
                if (profile.contains(vector) || (overrides("input") && overrides("output") &&
                      (source["cells"].toInt(2)==1 || overrides("central"))))
                    fail(name+" is superseded by individual tubes");
            }
            if (tubeFields.contains(key) && key.endsWith(suffix) && profile.contains(vector))
                fail(name+" conflicts with the supplied "+vector+" array");
        }
        const auto program=source["program"].toObject()["columns"].toArray();
        if (key=="target_deg" && (program.contains("transverse_deg") || program.contains("transverse_deg_m")))
            fail(name+" is superseded by the transverse program");
        if (focusFields.contains(key) && !project.contains("optics")) fail("Enable transverse optics for "+name);
        if ((key=="kind" || key=="reverse" || key=="target_deg") && focusing(source)["mode"]!="match")
            fail(name+" needs matched magnet strengths");
        const Arr values=axes[name].toArray();
        if (values.isEmpty()) fail(name+" requires a nonempty array");
        if (values.size()>MaxTrials) fail(name+" needs at most 512 distinct finite scalar values");
        Arr seen;
        for (const auto &v:values) {
            if(key=="cavity_pattern") parsePattern(v.toString());
            if (!(v.isBool() || v.isString() || (v.isDouble() && std::isfinite(v.toDouble()))) ||
                seen.contains(v)) fail(name+" needs distinct finite scalar values");
            seen.append(v);
        }
        if (key=="transition_beta" || key=="target_mev") {
            if (number==sections.size()) fail("Search intermediate transitions only. The final target stays fixed.");
            if (boundaries.contains(index))
                fail("Section "+section+" cannot vary both energy and transition beta");
            boundaries.insert(index);
            for (const auto &v:values) {
                if (key=="transition_beta") energyAtBeta(v,mass);
                else if (!(v.toDouble()>0 && v.toDouble()<=1.e8))
                    fail("Invalid transition energy on "+name);
            }
        }
        fields.insert(name,{index,key,values});
    }
    if (grid.contains("links") && !grid["links"].isArray())
        fail("Links must be an array of groups of grid axis names");
    QMap<QString,QStringList> links;
    for (const auto &v:grid["links"].toArray()) {
        const Arr names=v.toArray();
        if (names.size()<2) fail("Each link must name at least two existing axes");
        QStringList group;
        for (const auto &a:names) {
            const QString key=a.toString();
            if (!fields.contains(key)) fail("Each link must name at least two existing axes");
            if (links.contains(key) || group.contains(key)) fail("Repeated linked axis "+key);
            if (!group.empty() && fields[key].values.size()!=fields[group.first()].values.size())
                fail("Linked axes need equal lengths");
            group.append(key);
        }
        for (const auto &key:group) links.insert(key,group);
    }
    QSet<QString> used;
    for (const QString &name:order) {
        if (used.contains(name)) continue;
        const auto chunk=links.value(name,QStringList{name});
        const int count=int(fields[name].values.size());
        size*=count;
        if (size>MaxTrials) fail("Grid exceeds 512 combinations after linking");
        for (const auto &key:chunk) used.insert(key);
        groups.push_back({chunk,count});
    }
}

Obj Grid::point(int ordinal) const {
    Obj values;
    for (auto g=groups.crbegin();g!=groups.crend();++g) {
        const int i=ordinal%g->count;
        ordinal/=g->count;
        for (const auto &key:g->names) values[key]=fields[key].values.at(i);
    }
    return values;
}

Obj Grid::apply(const Obj &project,const Obj &point) const {
    Obj trial=project;
    Arr sections=trial["sections"].toArray();
    for (auto i=fields.begin();i!=fields.end();++i) {
        const auto &a=i.value();
        const QString &key=a.key;
        const QJsonValue value=point[i.key()];
        Obj s=sections.at(a.section).toObject();
        if (key=="transition_beta")
            s["target_mev"]=energyAtBeta(value,project["beam"].toObject()["mass_mev"].toDouble());
        else if(key=="cavity_pattern") {
            const auto pattern=parsePattern(value.toString());
            s["cavities"]=pattern.first();
            if(pattern.size()==1) s.remove("cavity_pattern");
            else s["cavity_pattern"]=pattern;
        }
        else if (key=="ql") {
            Obj rf=s["rf"].toObject();
            for (const auto &k:{"ql_min","ql_max","ql_steps"}) rf.remove(k);
            rf["ql_mode"]="fixed";
            rf["ql"]=value;
            s["rf"]=rf;
        } else if (tubeFields.contains(key) || focusFields.contains(key)) {
            const QString nested=tubeFields.contains(key) ? "tube_profile" : "focusing";
            Obj object=s[nested].toObject();
            object[key]=value;
            s[nested]=object;
        } else s[key]=value;
        sections[a.section]=s;
    }
    trial["sections"]=sections;
    return trial;
}

// Global rates and section-dependent prices are additive. Count the actual
// positive-length components after period mirroring and cryomodule splitting.
double cost(const Obj &design,Obj &result,const Obj &data,const Obj &prices) {
    Arr rows;
    long double total=0;
    auto add=[&](int section,const QString &tag,int count,double length,double unit,double metre) {
        const double amount=unit*count+metre*length;
        rows.append(Obj{{"section",section},{"category",tag},{"count",count},{"length_m",length},
                        {"unit_price",unit},{"metre_price",metre},{"cost",amount}});
        total+=amount;
    };
    for (const auto &[category,metric]:rates) {
        if (!prices.contains(category)) continue;
        const double price=prices[category].toDouble();
        if (category=="tunnel_m") add(0,category,0,data[metric].toDouble(),0.,price);
        else add(0,category,data[metric].toInt(),0.,price,0.);
    }
    const Obj bySection=prices["components"].toObject();
    const Arr sections=design["sections"].toArray(),summaries=result["sections"].toArray();
    for (auto i=bySection.begin();i!=bySection.end();++i) {
        const int n=i.key().toInt();
        const Obj detail=i.value().toObject(),section=sections.at(n-1).toObject();
        const int repeat=summaries.at(n-1).toObject()["periods"].toInt();
        const double fieldLength=fieldFor(section).length;
        const int cycle=qMax(1,int(section.value("cavity_pattern").toArray().size()));
        for (auto j=detail.begin();j!=detail.end();++j) {
            const Obj price=j.value().toObject();
            int count=0;
            long double length=0;
            for(int k=0;k<cycle && k<repeat;++k) {
                const int copies=1+(repeat-1-k)/cycle;
                for(const auto &item:components(periodSection(section,k),fieldLength))
                    if(item.category==j.key() && item.length>0) {
                        count+=copies;
                        length+=copies*item.length;
                    }
            }
            add(n,j.key(),count,double(length),price["unit"].toDouble(),price["metre"].toDouble());
        }
    }
    result["costs"]=rows;
    return double(total);
}

Obj measure(const Obj &design,Obj &result,const Grid &grid) {
    const Obj optics=result["optics"].toObject();
    const Arr sections=design["sections"].toArray(),summaries=result["sections"].toArray();
    const Arr cavities=result["cavities"].toArray(),periods=result["periods"].toArray();
    const double length=result["length_m"].toDouble(),energy=result["energy_mev"].toDouble();
    int quads=0,solenoids=0;
    Obj data{{"length_m",length},{"cavities",int(cavities.size())},{"modules",result["modules"]},
             {"periods",int(periods.size())},{"energy_mev",energy},{"peak_kw",result["peak_kw"]},
             {"gain_per_m",(energy-design["beam"].toObject()["energy_mev"].toDouble())/length}};
    for (const auto &key:{"min_clearance_mm","peak_gradient_tm","peak_field_t"})
        data[key]=optics.contains(key) ? optics[key] : QJsonValue(QJsonValue::Null);
    for (int i=0;i<summaries.size();++i) {
        const auto summary=summaries.at(i).toObject();
        const auto kind=focusing(sections.at(i).toObject())["kind"].toString();
        const int count=summary["periods"].toInt();
        if (kind=="solenoid") solenoids+=count;
        else quads+=count*(kind=="triplet" ? 3 : 2);
        const auto prefix=QString::number(i+1)+".";
        data[prefix+"installed_cavities"]=summary["cavities"];
        if (i+1<summaries.size()) {
            data[prefix+"requested_mev"]=summary["target_mev"];
            data[prefix+"actual_mev"]=summary["energy_mev"];
            const double mass=design["beam"].toObject()["mass_mev"].toDouble();
            // Whole focusing periods can carry the beam above the requested transition.
            if(!grid.fields.contains(prefix+"transition_beta"))
                data[prefix+"requested_beta"]=beta(summary["target_mev"].toDouble(),mass);
            data[prefix+"actual_beta"]=beta(summary["energy_mev"].toDouble(),mass);
        }
        if (summary.contains("balanced_periods"))
            for (const auto &key:{"balanced_periods","balance_shape","untrimmed_mev"})
                data[prefix+key]=summary[key];
    }
    data["quadrupoles"]=quads;
    data["solenoids"]=solenoids;
    for (const QString &metric:QStringList{"forward_kw","reflected_kw","surface_mv_m"}) {
        double peak=-std::numeric_limits<double>::infinity();
        long double sum=0;
        int count=0;
        for (const auto &v:cavities) {
            const auto row=v.toObject();
            if (!row.contains(metric)) continue;
            const auto value=row[metric].toDouble();
            peak=std::max(peak,value);
            sum+=value;
            ++count;
        }
        if (count) data["peak_"+metric]=peak;
        if (metric=="reflected_kw" && count==cavities.size()) data[metric]=double(sum);
    }
    QString key=grid.objective;
    if (key=="length") key="length_m";
    else if (key=="clearance") key="min_clearance_mm";
    const double score=key=="cost" ? cost(design,result,data,grid.costs) :
                           data[key].toDouble(std::numeric_limits<double>::quiet_NaN());
    if (!std::isfinite(score)) fail("Grid objective is outside the numerical range");
    data["score"]=score;
    return data;
}

void progress(Context &ctx,int i,int count) {
    if (ctx.progress) ctx.progress(i,count);
    ctx.check();
}
} // namespace

int validateGrid(const Obj &project,const Obj &spec) {
    return Grid(project,spec).size;
}

Selection search(const Obj &project,const Obj &spec,Context &ctx) {
    checkProject(project,ctx);
    const Grid grid(project,spec);
    const bool maximize=grid.objective=="clearance" || grid.objective=="gain_per_m";
    Arr rows;
    Selection best;
    std::tuple<double,double,int,int> bestRank;
    int winner=-1,feasible=0;
    for (int i=0;i<grid.size;++i) {
        progress(ctx,i,grid.size);
        const Obj values=grid.point(i),design=grid.apply(project,values);
        QStringList kinds,counts;
        for (const auto &v:design["sections"].toArray()) {
            const Obj s=v.toObject();
            kinds.append(focusing(s)["kind"].toString());
            counts.append(layoutText(s));
        }
        Obj row{{"index",i+1},{"kinds",kinds.join(",")},{"counts",counts.join(",")},
                {"score",QJsonValue::Null},{"error",QJsonValue::Null},{"selected",false}};
        merge(row,values);
        try {
            auto result=run(design,ctx);
            merge(row,measure(design,result,grid));
            const auto notes=result["notes"].toArray(),warnings=result["warnings"].toArray();
            if (!notes.isEmpty()) row["notes"]=join(notes);
            if (!warnings.isEmpty()) row["error"]=join(warnings);
            else {
                ++feasible;
                const double score=row["score"].toDouble();
                const auto rank=std::make_tuple(maximize ? -score : score,row["length_m"].toDouble(),
                                                row["cavities"].toInt(),i);
                if (winner<0 || rank<bestRank) {
                    bestRank=rank;
                    winner=i;
                    best={design,result};
                }
            }
        } catch (const Cancelled &) { throw; }
        catch (const std::runtime_error &e) { row["error"]=QString::fromUtf8(e.what()); }
        rows.append(row);
    }
    progress(ctx,grid.size,grid.size);
    if (winner<0)
        fail(QString("No feasible design among %1 trials. First rejection was %2")
              .arg(grid.size).arg(rows.at(0).toObject()["error"].toString()));
    Obj chosen=rows.at(winner).toObject();
    chosen["selected"]=true;
    rows[winner]=chosen;
    best.result["candidates"]=rows;
    best.result["scan"]=Obj{{"objective",grid.objective},{"score",chosen["score"]},
                            {"selected",winner+1},{"feasible",feasible},{"grid",spec}};
    return best;
}

Selection optimize(const Obj &project,Context &ctx) {
    checkProject(project,ctx);
    using Counts=std::vector<int>;
    const Arr source=project["sections"].toArray();
    Counts base;
    for (const auto &v:source) base.push_back(v.toObject()["cavities"].toInt());
    // Enumerate a complete neighborhood for one or two sections. For longer
    // machines retain the baseline and vary a single section at a time.
    std::vector<Counts> trials{base};
    for (size_t i=0;i<base.size();++i) {
        // The quick search changes uniform counts only. Explicit patterns
        // are varied through their own axis in the parameter grid.
        if(source.at(i).toObject().contains("cavity_pattern")) continue;
        if (base.size()>2) {
            for (const int delta:{-1,1}) {
                Counts trial=base;
                trial[i]+=delta;
                if (trial[i]>=1 && trial[i]<=16) trials.push_back(trial);
            }
        } else {
            std::vector<Counts> expanded;
            for (auto trial:trials)
                for (int n=base[i]-1;n<=base[i]+1;++n) if (n>=1 && n<=16) {
                    trial[i]=n;
                    expanded.push_back(trial);
                }
            trials.swap(expanded);
        }
    }
    Selection best;
    std::tuple<double,int,double,Counts> bestRank;
    Arr rows;
    for (const Counts &counts:trials) {
        progress(ctx,int(rows.size()),int(trials.size()));
        Arr sections=source,values;
        for (int i=0;i<sections.size();++i) {
            auto s=sections.at(i).toObject();
            s["cavities"]=counts[i];
            sections[i]=s;
            if(s.contains("cavity_pattern")) values.append(layoutText(s));
            else values.append(counts[i]);
        }
        Obj candidate=project;
        candidate["sections"]=sections;
        Obj row{{"counts",values},{"error",QJsonValue::Null}};
        try {
            const Obj result=run(candidate,ctx);
            const auto warnings=result["warnings"].toArray();
            if (!warnings.isEmpty()) fail(warnings.at(0).toString());
            const double length=result["length_m"].toDouble(),energy=result["energy_mev"].toDouble();
            const int cavities=int(result["cavities"].toArray().size());
            row["length_m"]=length;
            row["energy_mev"]=energy;
            row["cavities"]=cavities;
            const auto rank=std::make_tuple(std::nearbyint(length*1.e9),cavities,energy,counts);
            if (best.project.isEmpty() || rank<bestRank) {
                bestRank=rank;
                best={candidate,result};
            }
        } catch (const Cancelled &) { throw; }
        catch (const std::runtime_error &e) { row["error"]=QString::fromUtf8(e.what()); }
        rows.append(row);
    }
    progress(ctx,int(rows.size()),int(trials.size()));
    if (best.project.isEmpty())
        fail(QString("No feasible design among %1 candidates. First rejection was %2")
             .arg(rows.size()).arg(rows.at(0).toObject()["error"].toString()));
    best.result["candidates"]=rows;
    return best;
}

Obj compare(const Obj &project,Context &ctx) {
    checkProject(project,ctx);
    if (!project.contains("optics")) fail("Enable transverse optics before comparing lattices.");
    progress(ctx,0,int(lattices.size()+1));
    Obj result=run(project,ctx);
    Arr rows;
    for (const auto &kind:lattices) {
        progress(ctx,int(rows.size()+1),int(lattices.size()+1));
        Obj candidate=project;
        Arr sections=candidate["sections"].toArray();
        for (int i=0;i<sections.size();++i) {
            auto s=sections.at(i).toObject(),f=s["focusing"].toObject();
            f["kind"]=kind;
            f["mode"]="match";
            s["focusing"]=f;
            sections[i]=s;
        }
        candidate["sections"]=sections;
        Obj row{{"kind",kind},{"error",QJsonValue::Null}};
        try {
            const Obj line=run(candidate,ctx);
            for (const auto &key:{"length_m","energy_mev","peak_kw"}) row[key]=line[key];
            for (const auto &key:{"cavities","periods"}) row[key]=int(line[key].toArray().size());
            auto optics=line["optics"].toObject();
            optics.remove("initial");
            optics.remove("n_sigma");
            merge(row,optics);
            const Arr warnings=line["warnings"].toArray();
            if (!warnings.isEmpty()) row["error"]=warnings.at(0);
        } catch (const Cancelled &) { throw; }
        catch (const std::runtime_error &e) { row["error"]=QString::fromUtf8(e.what()); }
        rows.append(row);
    }
    progress(ctx,int(lattices.size()+1),int(lattices.size()+1));
    result["comparisons"]=rows;
    return result;
}
} // namespace ll
