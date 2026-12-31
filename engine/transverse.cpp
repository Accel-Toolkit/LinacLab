// First-order transverse dynamics on an accelerating, frozen-drive trajectory.
// For matched optics and phase advance regression cases, see tests/optics.cpp.
#include "engine.h"
#include "synphysics.h"
#include <algorithm>
#include <array>
#include <limits>
#include <numeric>
#include <vector>

namespace ll {
namespace {

struct Matrix {
    double a=1, b=0, c=0, d=1;
    Matrix operator*(const Matrix &n) const {
        return {a*n.a+b*n.c, a*n.b+b*n.d, c*n.a+d*n.c, c*n.b+d*n.d};
    }
    double rootDet() const {
        const double det=a*d-b*c;
        if (!(det>0 && std::isfinite(det)))
            fail("Transverse transfer matrix is ill-conditioned");
        return std::sqrt(det);
    }
};

struct Twiss {
    double mu=0, alpha=0, beta=0;
    bool stable() const { return beta>0; }
};
Twiss twiss(const Matrix &t) {
    const double r=t.rootDet(), h=(t.a+t.d)/(2*r);
    if (std::abs(h)>=1) return {};
    double mu=std::acos(h);
    if (t.b<0) mu=2*Pi-mu;
    const double denom=r*std::sin(mu);
    return {mu*(180./Pi), (t.a-t.d)/(2*denom), t.b/denom};
}

Matrix lens(double k, double length) {
    if (k==0) return {1,length,0,1};
    const double v=std::sqrt(std::abs(k)), a=length*v;
    if (k<0 && a>30) fail("Excessive quadrupole strength for this rigidity and length");
    const double c=k<0 ? std::cosh(a) : std::cos(a);
    const double s=(k<0 ? std::sinh(a) : std::sin(a))/v;
    return {c,s,-k*s,c};
}

struct Point {
    double z,w;
    Matrix x,y;
    double angle=0;
};
struct Part {
    QString name;
    double length,aperture,brho,energy;
    int cavity=-1;
    std::vector<Point> points;
    bool magnet() const { return name=="Q1" || name=="Q2" || name=="SOL"; }
};
struct Fields {
    double q1=0,q2=0,b=0;
    double gradient() const {return std::max(std::abs(q1),std::abs(q2));}
};

Point magnet(const Part &e, Fields fields, double z) {
    if (e.name=="SOL") {
        const double k=fields.b/(2*e.brho);
        const auto m=lens(k*k,z);
        return {z,e.energy,m,m,k*z};
    }
    const double k=(e.name=="Q1" ? fields.q1 : fields.q2)/e.brho;
    return {z,e.energy,lens(k,z),lens(-k,z)};
}

std::vector<Point> cavitySlices(double w,double mass,double charge,double frequency,
                                double length,const QVector<std::array<double,3>> &mesh,const Obj &cavity,
                                const Context &ctx) {
    const double h=length/mesh.size(), k=2*Pi*frequency*1e6/C;
    const double kh=k*h,q=charge*cavity["scale"].toDouble(),qh=q*h;
    const auto momentum=[&](double energy) {
        if (!(energy>0 && std::isfinite(energy)))
            fail("Reference particle stopped inside the RF field");
        return std::sqrt(energy*(energy+2*mass));
    };
    const double p0=momentum(w);
    using State=std::array<double,6>;
    // The 2x2 block acts on the momentum-normalized displacement and its
    // derivative. No map differentiation is necessary inside the cavity.
    const auto stage=[&](const State &r,double e)->State {
        const double energy=w+r[1],p=momentum(energy);
        if (kh*(energy+mass)>=Pi*p)
            fail("RF phase step reached half a cycle. Increase the substeps");
        const double dw=e*std::cos(r[0]), ratio=mass/p, r2=ratio*ratio, g=dw/p;
        const double hk=.5*k*(e/p)*std::sin(r[0])*r2+.25*g*(g/h)*(1+3*r2);
        return {kh*(energy+mass)/p,dw,h*r[4],h*r[5],-hk*r[2],-hk*r[3]};
    };
    State r{std::remainder(cavity["entry_deg"].toDouble(),360.)*(Pi/180.),0,1,0,0,1};
    const auto shifted=[&](const State &deriv,double mult) {
        State t;
        for (size_t j=0;j<r.size();j++) t[j]=r[j]+mult*deriv[j];
        return t;
    };
    std::vector<Point> points;
    points.reserve(mesh.size());
    for (qsizetype i=0;i<mesh.size();++i) {
        if (!(i%256)) ctx.check();
        const auto &[left,mid,right]=mesh[i];
        const State k1=stage(r,left*qh);
        const State k2=stage(shifted(k1,.5),mid*qh);
        const State k3=stage(shifted(k2,.5),mid*qh);
        const State k4=stage(shifted(k3,1),right*qh);
        for (size_t j=0;j<r.size();j++) r[j]+=(k1[j]+2*(k2[j]+k3[j])+k4[j])/6;
        const auto &[theta,gain,a,b,c,d]=r;
        if (!(std::abs(a*d-b*c-1)<.001))
            fail("Transverse RF matrix failed its determinant check. Increase substeps.");
        const double energy=w+gain,p=momentum(energy),ratio=std::sqrt(p0/p);
        const bool exit=i+1==mesh.size();
        // At the exit the hard edge takes the mechanical slope to a field-free face.
        const double shear=exit ? 0 : .5*q*right*std::cos(theta)/p*((energy+mass)/p);
        const Matrix m{ratio*a,ratio*b,ratio*(c-shear*a),ratio*(d-shear*b)};
        if (!(std::isfinite(m.a)&&std::isfinite(m.b)&&std::isfinite(m.c)&&std::isfinite(m.d)))
            fail("Nonfinite RF matrix. Check field units and increase substeps.");
        points.push_back({exit ? length : (i+1)*h,energy,m,m});
    }
    return points;
}

// Factor out static drift and RF products for the repeated match evaluations.
struct PeriodMap {
    struct Insert { const Part *magnet; Matrix after; };
    std::vector<Insert> pieces;
    explicit PeriodMap(const std::vector<Part> &parts) {
        pieces.push_back({nullptr,{}});
        for (auto &e:parts) {
            if (e.magnet()) pieces.push_back({&e,{}});
            else {
                auto &m=pieces.back().after;
                m=(e.points.empty() ? lens(0,e.length) : e.points.back().x)*m;
            }
        }
    }
    std::array<Matrix,2> operator()(Fields fields) const {
        Matrix x=pieces[0].after,y=x;
        for (size_t i=1;i<pieces.size();++i) {
            const auto &[e,after]=pieces[i];
            const auto m=magnet(*e,fields,e->length);
            x=after*(m.x*x);
            y=after*(m.y*y);
        }
        return {x,y};
    }
    double brho(const QString &name) const {
        for (const auto &p:pieces) if (p.magnet && p.magnet->name==name) return p.magnet->brho;
        fail("No "+name+" in focusing period");
    }
};

Fields match(const PeriodMap &map,const Obj &f,double total) {
    const double degrees=f["target_deg"].toDouble(), target=std::cos(degrees*(Pi/180.));
    const double norm=2*map({})[0].rootDet();
    const double length=f["length_m"].toDouble();
    const QString kind=f["kind"].toString();
    using Residual=std::array<double,2>;
    const auto residual=[&](Fields fields)->Residual {
        const auto [x,y]=map(fields);
        return {(x.a+x.d)/norm-target,(y.a+y.d)/norm-target};
    };
    if (kind=="solenoid") {
        const double turn=std::abs(map.brho("SOL"))*2*Pi/length,limit=f["max_field_t"].toDouble();
        double lo=0,left=residual({})[0];
        for (int i=1;i<=100;i++) {
            double hi=std::min(limit,turn)*i/100,right=residual({0,0,hi})[0];
            if (left>=0 && right<=0) {
                for (int j=0;j<48;j++) {
                    const double mid=(lo+hi)*.5;
                    if (residual({0,0,mid})[0]>0) lo=mid; else hi=mid;
                }
                const Fields settings{0,0,(lo+hi)*.5};
                if (map(settings)[0].b>0) return settings;
            }
            lo=hi;
            left=right;
        }
        fail(QString("No solenoid match to %1° below %2 T").arg(degrees).arg(limit));
    }

    // Solve for positive magnitudes of kL², signing fields by polarity and
    // local rigidity. The second half of a FODO cell sees the accelerated beam.
    const double sign=f["reverse"].toBool() ? -1 : 1;
    const double f1=sign*map.brho("Q1")/(length*length);
    const double f2=-sign*map.brho("Q2")/(length*length);
    const auto setting=[&](double u,double v)->Fields {return {u*f1,v*f2,0};};
    const auto fun=[&](double u,double v) {return residual(setting(u,v));};
    const auto size=[](const Residual &r) {return std::max(std::abs(r[0]),std::abs(r[1]));};
    const double sep=kind=="fodo" ? total/2 : length+f["spacing_m"].toDouble();
    const double seed=length*std::sqrt(std::max(.01,2*fun(0,0)[0])/(sep*(total-sep)));
    const double limit=f["max_gradient_tm"].toDouble();
    for (double mult:{1.,.5,2.,.1,4.}) {
        double u=std::min(2.,mult*seed),v=u*(kind=="triplet" ? 2 : 1);
        for (int i=0;i<26;i++) {
            const auto r=fun(u,v);
            const auto [x,y]=r;
            const double err=size(r);
            if (err<1.e-10) {
                const Fields trial=setting(u,v);
                const auto m=map(trial);
                if (std::min(m[0].b,m[1].b)<=0) break;
                if (trial.gradient()>limit+1.e-9)
                    fail(QString("%1 needs %2 T/m, above %3 T/m").arg(kind).arg(trial.gradient(),0,'f',3).arg(limit));
                return trial;
            }
            const auto du=fun(u+1.e-6,v),dv=fun(u,v+1.e-6);
            const double a=(du[0]-x)*1.e6,b=(dv[0]-x)*1.e6,c=(du[1]-y)*1.e6,d=(dv[1]-y)*1.e6;
            const double det=a*d-b*c;
            if (std::abs(det)<1.e-14) break;
            const double stepU=(b*y-d*x)/det,stepV=(c*x-a*y)/det;
            bool improved=false;
            for (int j=0;j<16;j++) {
                const double nu=u+std::ldexp(stepU,-j),nv=v+std::ldexp(stepV,-j);
                if (std::min(nu,nv)>0 && std::max(nu,nv)<10 && size(fun(nu,nv))<err) {
                    u=nu;
                    v=nv;
                    improved=true;
                    break;
                }
            }
            if (!improved) break;
        }
    }
    fail(QString("No low-strength %1 solution for %2° in X and Y").arg(kind).arg(degrees));
}

// Four rows of a covariance square root, Sigma = R R^T. Keeping R rather
// than Sigma protects the emittance estimate near a tight waist.
using Row=std::array<double,4>;
using Beam=std::array<Row,4>;
Row combine(double a,const Row &x,double b,const Row &y) {
    Row z;
    for (int i=0;i<4;i++) z[i]=a*x[i]+b*y[i];
    return z;
}
double dot(const Row &x,const Row &y) {
    return std::inner_product(x.begin(),x.end(),y.begin(),0.);
}
Beam transport(const Beam &r,const Point &p) {
    const auto &x=p.x,&y=p.y;
    const Beam t{combine(x.a,r[0],x.b,r[1]),combine(x.c,r[0],x.d,r[1]),
                 combine(y.a,r[2],y.b,r[3]),combine(y.c,r[2],y.d,r[3])};
    if (!p.angle) return t;
    const double c=std::cos(p.angle),s=std::sin(p.angle);
    return {combine(c,t[0],s,t[2]),combine(c,t[1],s,t[3]),
            combine(-s,t[0],c,t[2]),combine(-s,t[1],c,t[3])};
}
Beam seed(const Obj &o,double w,double mass,const std::array<Twiss,2> &tw,Obj &initial) {
    Beam r{};
    for (int i=0;i<2;i++) {
        const QString axis=i ? "y" : "x";
        const QString a="alpha_"+axis,b="beta_"+axis+"_m";
        const bool matched=o["initial"].toString("matched")=="matched";
        if (matched && !tw[i].stable())
            fail("First period unstable. Change strengths or specify manual input Twiss.");
        const double alpha=matched ? tw[i].alpha : o[a].toDouble();
        const double beta=matched ? tw[i].beta : o[b].toDouble(1.);
        initial[a]=alpha;
        initial[b]=beta;
        const double eps=o["emit_"+axis].toDouble(.2)*1.e-6*mass/std::sqrt(w*(w+2*mass));
        const double scale=std::sqrt(eps/beta);
        r[i*2][i*2]=beta*scale;
        r[i*2+1][i*2]=-alpha*scale;
        r[i*2+1][i*2+1]=scale;
    }
    return r;
}

struct Plane {
    double xx,beta,alpha,eps;
    Plane(const Row &x,const Row &p) {
        xx=dot(x,x);
        double det=0;
        for (int i=0;i<4;i++) for (int j=0;j<i;j++) {
            const double area=x[i]*p[j]-x[j]*p[i];
            det+=area*area;
        }
        eps=std::sqrt(det);
        if (!(eps>0 && std::isfinite(eps) && xx>0 && xx<1.e8))
            fail("Beam diverged. Check the focusing strengths and input Twiss.");
        beta=xx/eps;
        alpha=-dot(x,p)/eps;
    }
};

struct Sample {
    double z,w;
    Plane x,y;
    double sx,sy,major;
    Sample(double pos,double energy,const Beam &r)
        : z(pos), w(energy), x(r[0],r[1]), y(r[2],r[3]),
          sx(1000*std::sqrt(x.xx)),sy(1000*std::sqrt(y.xx)),
          major(1000*std::sqrt((x.xx+y.xx)/2+std::hypot((x.xx-y.xx)/2,dot(r[0],r[2])))) {}
    Obj json(double mass,const Part &part,const Obj &period,double n) const {
        const double scale=1e6*std::sqrt(w*(w+2*mass))/mass;
        return {{"s_m",z},{"period",period["index"]},{"section",period["section"]},
                {"element",part.name},{"sigma_x_mm",sx},{"sigma_y_mm",sy},
                {"beta_x_m",x.beta},{"beta_y_m",y.beta},{"alpha_x",x.alpha},{"alpha_y",y.alpha},
                {"emit_x_norm",scale*x.eps},{"emit_y_norm",scale*y.eps},{"sigma_major_mm",major},
                {"aperture_mm",1000*part.aperture},{"clearance_mm",1000*part.aperture-n*major},
                {"energy_mev",w}};
    }
};
struct Peaks {
    double x=0,y=0,margin=std::numeric_limits<double>::infinity();
    void add(double sx,double sy,double clearance) {
        x=std::max(x,sx); y=std::max(y,sy); margin=std::min(margin,clearance);
    }
};

Peaks trace(std::vector<Part> &parts,Beam &state,Fields fields,const Obj &period,
            double w,double mass,double nsigma,Arr &envelope,Arr &cavities,const Context &ctx) {
    double z=period["start_m"].toDouble(), previousAperture=-1;
    Peaks peaks;
    for (auto &e:parts) {
        ctx.check();
        const auto retain=[&](const Sample &sample) {
            peaks.add(sample.sx,sample.sy,1000*e.aperture-nsigma*sample.major);
            envelope.append(sample.json(mass,e,period,nsigma));
        };
        if (previousAperture!=e.aperture) {
            retain(Sample(z,w,state));
            previousAperture=e.aperture;
        }
        if (e.magnet()) {
            const bool sol=e.name=="SOL";
            const double gradient=e.name=="Q1" ? fields.q1 : fields.q2;
            const double phase=sol ? std::abs(fields.b/(2*e.brho)*e.length)
                                    : e.length*std::sqrt(std::abs(gradient/e.brho));
            if (!(phase<=64*Pi)) fail("Magnet phase is too large to resolve. Check units and strength.");
            const int n=std::max(12,int(std::ceil(32*phase/Pi)));
            e.points.reserve(n);
            for (int i=1;i<=n;i++)
                e.points.push_back(magnet(e,fields,i==n ? e.length : i*e.length/n));
        } else if (e.points.empty() && e.length>0) {
            const auto m=lens(0,e.length);
            e.points.push_back({e.length,w,m,m});
        }
        if (e.points.empty()) continue;
        const Beam start=state;
        const size_t n=e.points.size(), stride=(n+31)/32;
        // Keep the last point, regular samples, and all three extrema.
        // Every integration point is evaluated regardless of the display stride.
        std::vector<std::pair<size_t,Sample>> kept;
        size_t mx=0,my=0,mm=0;
        const auto at=[&](size_t i) {
            const auto &p=e.points[i];
            state=transport(start,p);
            if (e.name=="SOL" && i+1<n) {
                const double k=fields.b/(2*e.brho);
                state[1]=combine(1,state[1],k,state[2]);
                state[3]=combine(1,state[3],-k,state[0]);
            }
            return Sample(z+p.z,p.w,state);
        };
        Sample xmax=at(0),ymax=xmax,mmax=xmax;
        for (size_t i=0;i<n;i++) {
            if (!(i%512)) ctx.check();
            const auto point=i ? at(i) : xmax;
            if (point.sx>xmax.sx) {mx=i; xmax=point;}
            if (point.sy>ymax.sy) {my=i; ymax=point;}
            if (point.major>mmax.major) {mm=i; mmax=point;}
            if ((i+1)%stride==0 || i+1==n) kept.emplace_back(i,point);
        }
        kept.emplace_back(mx,xmax);
        kept.emplace_back(my,ymax);
        kept.emplace_back(mm,mmax);
        std::sort(kept.begin(),kept.end(),[](const auto &a,const auto &b){return a.first<b.first;});
        size_t last=n;
        for (const auto &[i,s]:kept) {
            if (i!=last) retain(s);
            last=i;
        }
        w=e.energy;
        z+=e.length;
        if (e.cavity>=0) {
            Obj c=cavities.at(e.cavity).toObject();
            c["sigma_x_mm"]=kept.back().second.sx;
            c["sigma_y_mm"]=kept.back().second.sy;
            cavities[e.cavity]=c;
        }
    }
    return peaks;
}
} // namespace

void analyze(const Obj &project, Obj &result, Context &ctx) {
    const Obj beam=project["beam"].toObject(),o=project["optics"].toObject();
    const double mass=beam["mass_mev"].toDouble(),charge=beam["charge"].toDouble();
    const double nsigma=o["n_sigma"].toDouble(4.);
    double w=beam["energy_mev"].toDouble(),maxGradient=0,maxField=0;
    const Arr sections=project["sections"].toArray(),summaries=result["sections"].toArray();
    Arr periods=result["periods"].toArray(),cavities=result["cavities"].toArray();
    Arr warnings=result["warnings"].toArray(),envelope;
    int ip=0,ic=0;
    Beam state{};
    Obj initial;
    Peaks overall;
    for (int i=0;i<summaries.size();i++) {
        ctx.check();
        const Obj s=sections.at(i).toObject();
        const auto field=fieldFor(s);
        const rf::Mesh mesh(field,project["substeps"].toInt());
        QVector<QVector<Element>> layouts;
        const int cycle=std::max(1,int(s["cavity_pattern"].toArray().size()));
        for(int k=0;k<cycle;k++)
            layouts.append(components(periodSection(s,k),field.length));
        Obj f=focusing(s);
        const QString kind=f["kind"].toString();
        const auto magnets=s["magnet_settings"].toArray();
        const bool matching=f["mode"].toString()=="match" && !s.contains("magnet_settings");
        if (!i && kind=="solenoid" && o["initial"].toString("matched")=="matched" &&
            o["emit_x"].toDouble(.2)!=o["emit_y"].toDouble(.2))
            warnings.append("Unequal emittances. First solenoid matches Larmor Twiss only. "
                            "The lab-frame covariance can rotate.");
        const int count=summaries.at(i).toObject()["periods"].toInt();
        for (int j=0;j<count;j++,ip++) {
            const auto &layout=layouts.at(j%cycle);
            if (ip>=periods.size()) fail("Missing longitudinal period in optics calculation");
            Obj p=periods.at(ip).toObject();
            if (p.contains("program_transverse_deg")) f["target_deg"]=p["program_transverse_deg"];
            const QString label=QString("Section %1, period %2. ").arg(i+1).arg(ip+1);
            try {
                std::vector<Part> parts;
                parts.reserve(layout.size()+1);
                double local=w,total=0;
                for (const auto &element:layout) {
                    ctx.check();
                    Part part{element.name,element.length,element.aperture,
                              std::sqrt(local*(local+2*mass))/(299.792458*charge),local,-1,{}};
                    if (part.name=="RF") {
                        if (ic>=cavities.size()) fail("Missing cavity in optics calculation");
                        part.cavity=ic++;
                        const auto c=cavities.at(part.cavity).toObject();
                        part.points=cavitySlices(local,mass,charge,s["frequency_mhz"].toDouble(),
                                                 field.length,mesh.cells,c,ctx);
                        part.energy=local=c["energy_mev"].toDouble();
                        if (std::abs(local-part.points.back().w)>std::max(1.e-9,1.e-10*local))
                            fail("RF and transverse reference energies disagree");
                    }
                    total+=part.length;
                    parts.push_back(std::move(part));
                }
                const PeriodMap map(parts);
                Fields fields;
                if (matching) fields=match(map,f,total);
                else {
                    const Obj source=s.contains("magnet_settings") ? magnets.at(j).toObject() : f;
                    if (kind=="solenoid") fields.b=source["solenoid_t"].toDouble();
                    else fields={source["quad1_tm"].toDouble(),source["quad2_tm"].toDouble(),0};
                }
                const auto maps=map(fields);
                const std::array<Twiss,2> tw{twiss(maps[0]),twiss(maps[1])};
                if (!ip) state=seed(o,w,mass,tw,initial);
                if (j==count-1 && s["tail_m"].toDouble()>0)
                    parts.push_back({"tail",s["tail_m"].toDouble(),f["aperture_m"].toDouble(),
                                     0,p["energy_mev"].toDouble(),-1,{}});
                const Peaks pk=trace(parts,state,fields,p,w,mass,nsigma,envelope,cavities,ctx);
                overall.add(pk.x,pk.y,pk.margin);
                maxGradient=std::max(maxGradient,fields.gradient());
                maxField=std::max(maxField,std::abs(fields.b));
                w=p["energy_mev"].toDouble();
                p["kind"]=kind;
                p["mu_x_deg"]=tw[0].stable() ? QJsonValue(tw[0].mu) : QJsonValue::Null;
                p["mu_y_deg"]=tw[1].stable() ? QJsonValue(tw[1].mu) : QJsonValue::Null;
                // The section tail is outside the periodic map.
                const double length=p.value("length_m").toDouble();
                if(!(length>0)) fail("Missing period length in optics calculation");
                p["mu_x_deg_m"]=tw[0].stable() ? QJsonValue(tw[0].mu/length) : QJsonValue::Null;
                p["mu_y_deg_m"]=tw[1].stable() ? QJsonValue(tw[1].mu/length) : QJsonValue::Null;
                p["quad1_tm"]=fields.q1;
                p["quad2_tm"]=fields.q2;
                p["solenoid_t"]=fields.b;
                p["peak_x_mm"]=pk.x;
                p["peak_y_mm"]=pk.y;
                p["clearance_mm"]=pk.margin;
                p["match_error_deg"]=QJsonValue::Null;
                if (!tw[0].stable() || !tw[1].stable())
                    warnings.append(label+"Unstable transverse period matrix.");
                else if (matching) {
                    const double target=f["target_deg"].toDouble();
                    const double error=std::max(std::abs(tw[0].mu-target),std::abs(tw[1].mu-target));
                    p["match_error_deg"]=error;
                    if (error>.001) fail(QString("Transverse match residual %1° exceeds tolerance.").arg(error));
                }
                if (fields.gradient()>f["max_gradient_tm"].toDouble()+1.e-9 ||
                    std::abs(fields.b)>f["max_field_t"].toDouble()+1.e-9)
                    warnings.append(label+"Supplied magnet strength exceeds its limit.");
                if (pk.margin<0)
                    warnings.append(label+QString("%1σ aperture exceeded by %2 mm.").arg(nsigma).arg(-pk.margin,0,'f',3));
                periods[ip]=p;
            } catch (const Cancelled &) {
                throw;
            } catch (const std::runtime_error &e) {
                fail(label+QString::fromUtf8(e.what()));
            }
        }
    }
    if (ip!=periods.size() || ic!=cavities.size() || envelope.empty())
        fail("Transverse and longitudinal layout counts differ");
    result["periods"]=periods;
    result["cavities"]=cavities;
    result["warnings"]=warnings;
    result["envelope"]=envelope;
    result["optics"]=Obj{{"initial",initial},{"n_sigma",nsigma},{"peak_gradient_tm",maxGradient},
                         {"peak_field_t",maxField},{"min_clearance_mm",overall.margin},
                         {"peak_x_mm",overall.x},{"peak_y_mm",overall.y}};
}
} // namespace ll
