#include "field_detail.h"
#include <QCache>
#include <QDataStream>
#include <QIODevice>
#include <QRegularExpression>
#include <algorithm>
#include <array>
#include <complex>
#include <limits>

namespace ll {
namespace {
constexpr int maxIntervals=100000;
using Vec=QVector<double>;

double checked(const QJsonValue &value, const QString &what, double lo, double hi) {
    if(!value.isDouble() || !(lo<=value.toDouble() && value.toDouble()<=hi))
        fail(QString("%1 must be from %2 to %3").arg(what).arg(lo).arg(hi));
    return value.toDouble();
}

void checkField(const Field &f) {
    if(!std::isfinite(f.length) || f.length<=0) fail("Map length must be finite and positive in m");
    if(f.values.size()<2 || f.values.size()>maxIntervals+1) fail("The map needs 2 to 100001 samples");
    for(double x:f.values) if(!std::isfinite(x)) fail("Field samples must be finite numbers in MV/m");
}

Field normalized(Field f,double norm) {
    if(!std::isfinite(norm) || norm==0.) fail("EDZ map normalization must be finite and nonzero");
    for(double &x:f.values) x/=norm;
    checkField(f);
    return f;
}

double asNumber(const QString &str) {
    bool ok=false;
    const double x=str.toDouble(&ok);
    if(!ok || !std::isfinite(x)) fail("Invalid number in field map");
    return x;
}

// Inward attenuation of spatial frequency x in a cylindrical bore.
double inverseI0(double x) {
    if(x>60.) return 0.;
    double t=1.,sum=1.;
    for(int j=1;j<128;++j) {
        const double ratio=x/(2*j);
        t*=ratio*ratio;
        sum+=t;
        if(t<1e-16*sum) return 1./sum;
    }
    fail("Bessel expansion did not converge");
}

template<class Voltage>
double optimum(double hi, int steps, Voltage voltage) {
    double lo=1.;
    for(int j=0;j<steps;++j) {
        const double a=(2*lo+hi)/3,b=(lo+2*hi)/3;
        if(voltage(a)>voltage(b)) hi=b; else lo=a;
    }
    return (lo+hi)/2;
}

double upperRatio(double beta,int pitch,int cells) {
    double hi=std::min(2.,1./beta);
    if(pitch*cells>2) hi=std::min(hi,1./(1.-2./(pitch*cells)));
    return hi;
}

// Preserve the calibrated two-gap quadrature, including its last zero.
Field twoGap(double ell,double beta,double radius) {
    const double length=2*ell+.150,du=Pi/100;
    const int n=int(std::ceil(15*(length/ell)));
    Vec z(n+1),shape(n+1,0.);
    for(int i=0;i<=n;++i) z[i]=length*(double(i)/n-.5);
    for(int j=1;j<2000;++j) {
        const double u=du*j,att=inverseI0(radius*u/ell);
        if(att==0) break;
        const double coef=-2*du*(1-std::cos(u))*att/(Pi*u);
        for(int i=0;i<(n+1)/2;++i) shape[i]+=coef*std::sin(u*z[i]/ell);
    }
    for(int i=1;i<(n+1)/2;++i) shape[n-i]=-shape[i];
    auto voltage=[&](double r) {
        const double k=Pi/(r*ell);
        double a=0,b=0;
        for(int j=0;j<=n;++j) {
            a+=shape[j]*std::cos(k*z[j]);
            b+=shape[j]*std::sin(k*z[j]);
        }
        // Use the reference model's scaled phasor norm. A one-ulp change
        // here can choose another side of a nearly flat voltage maximum
        // and perturb the inferred optimum length and field normalization.
        const double hi=std::max(std::abs(a),std::abs(b));
        if(hi==0.) return 0.;
        const double ratio=std::min(std::abs(a),std::abs(b))/hi;
        return length/n*(hi*std::sqrt(1.+ratio*ratio));
    };
    const double r=optimum(std::min(2.,1./beta),56,voltage),v=voltage(r);
    if(v<=1e-14*length) fail("Two-gap voltage vanished. Check frequency and bore radius");
    const double k=2*ell*r/v;
    for(double &x:shape) x*=k;
    return {length,shape};
}

Field multiGap(double ell,double beta,double radius,int cells,int pitch,double tubeFraction) {
    const int span=(cells-1)*pitch+1;
    const double length=span*ell+.150,du=Pi/100,width=1-tubeFraction;
    const int n=int(std::ceil(30*(length/ell)));
    Vec grid(n+1),shape(n+1,0.),centers(cells);
    for(int i=0;i<=n;++i) grid[i]=(length/ell)*(double(i)/n-.5);
    auto sign=[pitch](int j){return (j*pitch)%2?-1.:1.;};
    const bool odd=sign(cells-1)<0.;
    auto harmonic=[odd](double t){return odd?std::sin(t):std::cos(t);};
    double dc=0;
    for(int j=0;j<cells;++j) {
        centers[j]=pitch*(j-(cells-1)/2.);
        dc+=sign(j);
    }
    dc*=width*du/(2*Pi);
    const int stop=odd?(n+1)/2:n/2+1;
    for(int i=1;i<stop;++i) shape[i]=dc;
    for(int j=1;j<=2000;++j) {
        const double u=du*j,att=inverseI0(radius*u/ell);
        if(att<1e-16) break;
        double form=0;
        for(int i=0;i<cells;++i) form+=sign(i)*harmonic(u*centers[i]);
        double c=2*du*std::sin(u*width/2)*att*form/(Pi*u);
        if(j==2000) c*=.5;
        for(int i=1;i<stop;++i) shape[i]+=c*harmonic(u*grid[i]);
    }
    for(int i=1;i<(n+1)/2;++i) shape[n-i]=odd?-shape[i]:shape[i];
    auto sample=[&](double z){return shape[int(std::nearbyint((z*ell/length+.5)*n))];};
    for(int i=0;i<cells;++i) {
        if(sample(centers[i])*sign(i)<=0.) fail("Bore smoothing erased a gap polarity. Check radius and cell pitch");
        if(i && pitch==2 && sample(centers[i]-1)>=std::min(sample(centers[i-1]),sample(centers[i])))
            fail("Bore smoothing merged adjacent gaps. Check radius and cell pitch");
    }
    auto voltage=[&](double r) {
        const double k=Pi/r;
        double v=0;
        for(int i=0;i<=n;++i) v+=shape[i]*harmonic(k*grid[i]);
        return length/n*std::abs(v);
    };
    const double r=cells==1?1.:optimum(upperRatio(beta,pitch,cells),48,voltage),v=voltage(r);
    if(v<=length*std::max(1e-10,std::abs(shape[1])/n)) fail("Synchronous voltage vanished. Check cell length and bore radius");
    const double k=span*ell*r/v;
    for(double &x:shape) x*=k;
    return {length,shape};
}

// Universal on-axis response of a cylindrical bore to a rising potential step.
// The table stores both values and derivatives in units of one grid step.
constexpr int edgeSteps=128,extent=12;
struct Edge {double value,derivative;};
auto edgeTable() {
    std::array<Edge,edgeSteps*extent+1> table{};
    constexpr double du=.2;
    std::array<double,200> weights{};
    for(int k=1;k<=200;++k) weights[k-1]=du/Pi*inverseI0(k*du);
    for(int j=0;j<=edgeSteps*extent;++j) {
        const double x=double(j)/edgeSteps;
        double a=.5+du*x/(2*Pi),b=du/(2*Pi);
        for(int k=1;k<=200;++k) {
            const double f=k*du;
            a+=weights[k-1]*std::sin(f*x)/f;
            b+=weights[k-1]*std::cos(f*x);
        }
        table[j]={a,b/edgeSteps};
    }
    return table;
}

double edge(double x) {
    if(std::abs(x)>=extent) return x>0?1.:0.;
    static const auto table=edgeTable();
    const double p=std::abs(x)*edgeSteps;
    const int i=static_cast<int>(p);
    const auto [a,da]=table[i];
    const auto [b,db]=table[i+1];
    const double t=p-i,d=b-a;
    const double v=a+t*d+t*(1-t)*((1-t)*(da-d)-t*(db-d));
    return x>=0?v:1-v;
}

Field tubeGap(double ell,double beta,const detail::Tubes &tube,int pitch) {
    const auto &radii=tube.radii, &frac=tube.fractions;
    const int cells=int(radii.size())-1;
    const double span=(1+(cells-1)*pitch)*ell,length=span+2*tube.fringe;
    const double taper=.5 * *std::max_element(radii.begin(),radii.end());
    double step=std::min(ell/64,*std::min_element(radii.begin(),radii.end())/8);
    Vec left(cells),right(cells);
    for(int j=0;j<cells;++j) {
        const double z=(j-(cells-1)/2.)*pitch*ell;
        left[j]=z-(1-frac[j])*ell/2;
        right[j]=z+(1-frac[j+1])*ell/2;
        step=std::min(step,(right[j]-left[j])/16);
    }
    if(!(step>0) || length>maxIntervals*step) fail("Tube geometry needs too many axial samples. Check radii and RF pitch");
    const int n=int(std::ceil(length/step));
    Vec samples(n+1),shape(n+1,0.);
    for(int j=0;j<cells;++j) {
        const double a=radii[j],b=radii[j+1],gap=right[j]-left[j],width=.5*gap*(1/a+1/b);
        double sum=0.;
        for(int i=0;i<=n;++i) {
            const double z=length*((2.*i-n)/(2*n)),u=(z-left[j])/gap;
            // Integrate the reciprocal radius of the smooth taper across the gap.
            const double x=z<=left[j]?(z-left[j])/a:z>=right[j]?width+(z-right[j])/b:
                    gap*(u/a+(1/b-1/a)*u*u*u*(1-.5*u));
            double v=edge(x)-edge(x-width);
            const double dist=length/2-std::abs(z);
            if(dist<taper) {
                const double t=dist/taper;
                v*=t*t*(3-2*t);
            }
            sum+=v;
            samples[i]=v;
        }
        if(!(sum>0)) fail("Tube geometry erased a gap");
        const double scale=((pitch*j)%2?-1.:1.)*gap/((length/n)*sum);
        for(int i=0;i<=n;++i) shape[i]+=samples[i]*scale;
    }
    auto sample=[&](double z){return shape[int(std::nearbyint((z/length+.5)*n))];};
    double prev=0.;
    for(int j=0;j<cells;++j) {
        const double v=sample(.5*(left[j]+right[j]));
        if(v*((pitch*j)%2?-1.:1.)<=0.) fail("Bore smoothing erased a gap polarity. Check tube geometry");
        if(j && pitch==2 && sample(.5*(right[j-1]+left[j]))>=std::min(prev,v))
            fail("Bore smoothing merged adjacent gaps. Check tube geometry");
        prev=v;
    }
    auto voltage=[&](double ratio) {
        using Z=std::complex<double>;
        const double angle=Pi*(length/n)/(ratio*ell);
        const Z turn(std::cos(angle),std::sin(angle));
        Z acc=0.,moment=0.;
        for(double v:shape) {
            moment=turn*(moment+acc);
            acc=turn*acc+v;
        }
        return std::pair{std::abs(acc)*(length/n),std::imag(std::conj(acc)*moment)};
    };
    double ratio=1.;
    if(cells>1) {
        double hi=upperRatio(beta,pitch,cells);
        const double dr=(hi-1)/24;
        double peak=1.,v=0.;
        for(int j=0;j<=24;++j) {
            const double r=1.+j*dr, candidate=voltage(r).first;
            if(candidate>v) {peak=r;v=candidate;}
        }
        double lo=std::max(1.,peak-dr);
        hi=std::min(hi,peak+dr);
        for(int k=0;k<40;++k) {
            const double mid=(lo+hi)/2;
            if(voltage(mid).second>0) lo=mid;
            else hi=mid;
        }
        ratio=(lo+hi)/2;
    }
    const double v=voltage(ratio).first;
    if(v<1.e-6*span) fail("Synchronous voltage too small. Check tube geometry and RF pitch");
    const double k=span*ratio/v;
    for(double &x:shape) x*=k;
    return {length,shape};
}
} // namespace

detail::Tubes detail::tubes(const Obj &s) {
    const int cells=s["cells"].toInt(2);
    if(cells<1 || cells>12 || !s["tube_profile"].isObject()) fail("Expected a tube profile for 1 to 12 gaps");
    const Obj t=s["tube_profile"].toObject();
    const QStringList labels={"input_","central_","output_"};
    QStringList allowed={"radii_m","fractions","fringe_m"};
    for(const auto &label:labels) allowed << label+"radius_m" << label+"fraction";
    for(const auto &k:t.keys()) if(!allowed.contains(k)) fail("Unknown tube profile entry "+k);
    auto expand=[&](QString name,QString array,double def,double lo,double hi) {
        Vec values;
        if(t.contains(array)) {
            for(const auto &p:labels) if(t.contains(p+name)) fail("Choose individual tube entries or an array");
            const auto arr=t[array].toArray();
            if(arr.size()!=cells+1) fail("A tube profile array must have one more entry than the number of gaps");
            for(const auto v:arr) values.append(checked(v,array,lo,hi));
        } else {
            for(const auto &p:labels) {
                const auto key=p+name;
                const double x=checked(t.contains(key)?t[key]:QJsonValue(def),key,lo,hi);
                const int n=p=="central_"?cells-1:1;
                for(int j=0;j<n;++j) values.append(x);
            }
        }
        return values;
    };
    const auto r=expand("radius_m","radii_m",s["radius_m"].toDouble(),1.e-5,1.);
    const double maxR=*std::max_element(r.begin(),r.end());
    const double fringe=t.contains("fringe_m")?checked(t["fringe_m"],"Fringe per end (m)",4*maxR,10.):std::max(.075,8*maxR);
    return {r,expand("fraction","fractions",s["tube_fraction"].toDouble(),0,.8),fringe};
}

Field fieldFor(const Obj &s) {
    if(s.contains("map")) {
        const auto m=s["map"].toObject();
        const auto a=m["values"].toArray();
        Field f{m["length"].toDouble(),{}};
        if(a.size()<2 || a.size()>maxIntervals+1) fail("Expected 2 to 100001 axial samples");
        f.values.reserve(a.size());
        for(const auto v:a) {
            if(!v.isDouble()) fail("Expected numeric field samples");
            f.values.append(v.toDouble());
        }
        checkField(f);
        return f;
    }
    const double beta=checked(s["beta_g"],"Geometric beta",.0001,.999999);
    const double freq=checked(s["frequency_mhz"],"Frequency (MHz)",.01,1.e5);
    const double radius=checked(s["radius_m"],"Bore radius (m)",1.e-5,1.);
    const double gradient=checked(s["gradient_mv_m"],"Gradient (MV/m)",1.e-5,1000.);
    const int cells=s.contains("cells")?s["cells"].toInt():2;
    const auto mode=s["mode_rf"].toString("pi");
    const int pitch=mode=="pi"?1:2;
    if(cells<1 || cells>12 || (mode!="pi" && mode!="zero")) fail("Choose 1–12 gaps in pi or zero mode");
    const double frac=s.contains("tube_fraction")?checked(s["tube_fraction"],"Tube fraction",0.,.8):0.;
    const double ell=beta*C/(2e6*freq);
    if(ell<.0006) fail("Analytic model requires a half-cell length of at least 0.6 mm");
    // Memoize unit-drive shapes only. Scan workers never share mutable state.
    thread_local QCache<QByteArray,Field> cache(32);
    const QByteArray key=QJsonDocument(Arr{beta,freq,radius,cells,mode,frac,s.contains("tube_profile"),s["tube_profile"]}).toJson(QJsonDocument::Compact);
    Field field;
    if(const auto *hit=cache.object(key)) field=*hit;
    else {
        if(s.contains("tube_profile")) field=tubeGap(ell,beta,detail::tubes(s),pitch);
        else if(cells==2 && pitch==1 && frac==0.) field=twoGap(ell,beta,radius);
        else field=multiGap(ell,beta,radius,cells,pitch,frac);
        cache.insert(key,new Field(field));
    }
    for(double &x:field.values) x*=gradient;
    checkField(field);
    return field;
}

Field readField(const QByteArray &raw) {
    if(raw.size()>8*1024*1024) fail("Field maps are limited to 8 MiB");
    if(raw.left(4).contains('\0')) {
        QDataStream in(raw);
        in.setByteOrder(QDataStream::LittleEndian);
        qint32 n;
        double length,norm;
        in>>n>>length>>norm;
        if(in.status()!=QDataStream::Ok || n<1 || n>maxIntervals || raw.size()!=20+4*(n+1))
            fail("Invalid binary EDZ header or file size");
        in.setFloatingPointPrecision(QDataStream::SinglePrecision);
        Field f{length,Vec(n+1)};
        for(double &v:f.values) in>>v;
        if(in.status()!=QDataStream::Ok) fail("Truncated binary EDZ samples");
        return normalized(f,norm);
    }
    if(!raw.isValidUtf8()) fail("Expected binary EDZ or UTF-8 field table");
    QVector<QStringList> rows;
    const auto lines=QString::fromUtf8(raw).split(QRegularExpression("[\\r\\n]+"));
    for(const auto &line:lines) {
        auto text=line.section('#',0,0).trimmed();
        if(text.isEmpty()) continue;
        auto parts=text.contains(',')?text.split(','):text.simplified().split(' ');
        for(auto &p:parts) p=p.trimmed();
        if(parts.size()>2 || parts.contains("")) fail("Expected one or two columns of field data");
        rows.append(parts);
        if(rows.size()>maxIntervals+3) fail("Too many field samples");
    }
    if(rows.size()<2 || rows[0].size()!=2) fail("Expected 1D EDZ or a z[m] Ez[MV/m] field table");
    if(rows[1].size()==1) {
        bool ok;
        const int n=rows[0][0].toInt(&ok);
        if(!ok || n<1 || n>maxIntervals || rows.size()!=n+3) fail("Invalid ASCII EDZ count");
        Field field{asNumber(rows[0][1]),{}};
        for(int i=2;i<rows.size();++i) {
            if(rows[i].size()!=1) fail("Expected one sample per line in ASCII EDZ");
            field.values.append(asNumber(rows[i][0]));
        }
        return normalized(field,asNumber(rows[1][0]));
    }
    const auto header=rows.first().join(',').toLower();
    if(header=="z_m,ez_mv_m" || header=="z[m],ez[mv/m]" || header=="z[m],e[mv/m]") rows.removeFirst();
    if(rows.size()<2 || rows.size()>maxIntervals+1) fail("Expected 2 to 100001 axial samples");
    const double z0=asNumber(rows.first().first()),length=asNumber(rows.last().first())-z0;
    const double step=length/(rows.size()-1);
    Field f{length,{}};
    double prev=z0;
    for(int j=0;j<rows.size();++j) {
        if(rows[j].size()!=2) fail("Expected two columns in z[m] Ez[MV/m]");
        const double z=asNumber(rows[j][0]);
        if((j && z<=prev) || std::abs((z-z0)-j*step)>1.e-6*step) fail("Axial positions must increase uniformly in metres");
        prev=z;
        f.values.append(asNumber(rows[j][1]));
    }
    checkField(f);
    return f;
}

QByteArray writeEdz(const Field &f) {
    checkField(f);
    QByteArray bytes;
    QDataStream out(&bytes,QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out<<qint32(f.values.size()-1)<<f.length<<1.;
    out.setFloatingPointPrecision(QDataStream::SinglePrecision);
    for(double x:f.values) {
        if(std::abs(x)>std::numeric_limits<float>::max()) fail("EDZ samples exceed float32 range");
        out<<x;
    }
    return bytes;
}

QByteArray writeAxisTable(const Field &field) {
    checkField(field);
    QByteArray bytes="z_m,ez_mv_m\n";
    const int n=int(field.values.size())-1;
    for(int i=0;i<=n;++i)
        bytes+=QByteArray::number(field.length*(double(i)/n),'g',17)+','+QByteArray::number(field.values[i],'g',17)+'\n';
    return bytes;
}
} // namespace ll
