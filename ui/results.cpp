#include "window.h"
#include <QPdfWriter>
#include <QtPrintSupport/QPrintDialog>
#include <QtPrintSupport/QPrinter>
#include <QSvgGenerator>
#include <algorithm>
#include <array>
#include <limits>

using namespace ui;

namespace {
QString quantityName(const QString &key) {
    const auto prefix=key.section('.',0,0);
    if(key.contains('.')&&prefix.toInt()>0){
        const QString parameter=key.section('.',1);
        static const QHash<QString,QString> scanNames{
            {"beta_g","Geometric β"},{"transition_beta","Requested β"},
            {"requested_beta","Requested β"},{"actual_beta","Actual β"},
            {"installed_cavities","Total cavities"},
            {"target_mev","Transition energy"},{"cavities","Cavities / module"}};
        return "S"+prefix+"   "+scanNames.value(parameter,pretty(parameter));
    }
    static const QHash<QString,QString> normal{
        {"#","Row"},{"midpoint_m","Midpoint"},{"index","Index"},{"counts","Cavities / module"},{"s_m","Position"},{"start_m","Start"},{"end_m","End position"},
        {"z_m","Axial position"},{"ez_mv_m","Axial field"},{"e0t_mv_m","E₀T"},
        {"sigma_x_mm","RMS size X"},{"sigma_y_mm","RMS size Y"},{"sigma_major_mm","Major RMS size"},
        {"mu_x_deg","X advance"},{"mu_y_deg","Y advance"},{"advance_deg","Longitudinal advance"},
        {"advance_zp_deg","Advance in z, p"},{"advance_deg_m","Longitudinal advance"},
        {"mu_x_deg_m","X advance"},{"mu_y_deg_m","Y advance"},
        {"beta","Velocity β"},{"beta_x_m","Twiss βₓ"},{"beta_y_m","Twiss βᵧ"},
        {"alpha_x","Twiss αₓ"},{"alpha_y","Twiss αᵧ"},{"ttf","Transit time factor"},
        {"phase_deg","Synchronous phase"},{"scale","Field scale"},{"power_kw","Beam power"},
        {"energy_mev","Energy"},{"peak_kw","Peak beam load"},{"voltage_mv","Voltage"},
        {"entry_deg","Entry phase"},{"offset_deg","RF offset"},{"kind","Lattice"},{"ql","Loaded Q"},
        {"rq_ohm","R/Q"},{"gain_per_m","Energy gain"},{"emit_x_norm","Emittance X, norm."},
        {"emit_y_norm","Emittance Y, norm."},{"acceptance_mev_ns","Bucket area"},
        {"surface_mv_m","Surface field"},{"gradient_mv_m","Gradient"},
        {"delta_time_ps","Arrival shift"},{"delta_energy_mev","Energy shift"},
        {"max_abs_error_pct","Largest error"},{"max_entry_slip_deg","Largest phase slip"},
        {"error","Diagnostic"},{"min_clearance_mm","Minimum margin"},{"n_sigma","Envelope multiple"},
        {"quad1_tm","Quadrupole 1"},{"quad2_tm","Quadrupole 2"},{"solenoid_t","Solenoid"},
        {"m11","M₁₁"},{"m12_rad_mev","M₁₂"},{"m21_mev_rad","M₂₁"},{"m22","M₂₂"}};
    return normal.value(key,pretty(key));
}
QString units(const QString &key) {
    if(key=="mu_x_deg" || key=="mu_y_deg" || key=="advance_deg")return "°/period";
    if(key=="gain_per_m")return "MeV/m";
    if(key=="emit_x_norm"||key=="emit_y_norm")return "mm·mrad";
    if(key=="m12_rad_mev")return "rad/MeV";
    if(key=="m21_mev_rad")return "MeV/rad";
    return quantity(key);
}
QString axisLabel(const QString &key) {
    auto u=units(key);
    return quantityName(key)+(u.isEmpty()?QString():" ("+u+")");
}
QStringList columns(const Arr &rows,bool numeric=false){
    QSet<QString> fields;
    for(const auto &entry:rows){
        const Obj row=entry.toObject();
        for(auto it=row.begin();it!=row.end();++it)
            if(!numeric || it.value().isDouble()) fields.insert(it.key());
    }
    QStringList keys;
    if(fields.contains("selected")&&fields.contains("counts")){
        for(auto key:{"index","selected","cavities","length_m","counts"})
            if(fields.remove(key))keys<<key;
        for(int i=1;i<=16;i++){
            for(auto key:{"beta_g","transition_beta","requested_beta","actual_beta","installed_cavities"}){
                const QString column=QString::number(i)+"."+key;
                if(fields.remove(column))keys<<column;
            }
        }
    }
    for(auto key:{"index","section","module","period","trial","name","kind","counts","status","selected","cavities","periods",
                  "score","energy_mev","start_m","end_m","s_m","z_m","ez_mv_m","length_m","gain_mev",
                  "beta","phase_deg","scale","advance_deg","mu_x_deg","mu_y_deg","advance_deg_m","mu_x_deg_m","mu_y_deg_m","sigma_x_mm","sigma_y_mm",
                  "clearance_mm","acceptance_mev_ns","peak_kw","power_kw","ttf","voltage_mv","limit",
                  "delta_energy_mev","delta_time_ps","max_entry_slip_deg","error"})
        if(fields.remove(key))keys<<key;
    auto rest=fields.values();
    rest.sort();
    return keys+rest;
}
QComboBox *picker(QString name,int minimum=100) {
    auto *c=new QComboBox;
    c->setToolTip(name);
    c->setAccessibleName(name);
    c->setMinimumWidth(minimum);
    c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    c->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    c->setMaxVisibleItems(16);
    return c;
}
void add(QComboBox *combo,QString label,QString key){
    combo->addItem(label,key);
    combo->setItemData(combo->count()-1,label,Qt::ToolTipRole);
}
void selectItem(QComboBox *combo,const QString &key,int fallback=0){
    int index=combo->findData(key);
    combo->setCurrentIndex(index<0 ? fallback : index);
}

// Axis ranges are computed from finite samples only. Co-scaled quantities
// share ticks, different units have explicitly labelled left and right axes.
struct Range {
    double low=std::numeric_limits<double>::infinity(),high=-low;
    double width() const{return high-low;}
    void include(double x){if(std::isfinite(x)){low=qMin(low,x);high=qMax(high,x);}}
    bool valid() const{return low<=high;}
    void expand(bool vertical){
        if(!valid()){low=0;high=1;return;}
        if(width()<=1.e-12*qMax(1.,std::abs(low))){
            double pad=low==0?1.:std::abs(low)*.05;
            low-=pad;high+=pad;
        }else if(vertical){
            double pad=.09*width();
            low=low>=0?qMax(0.,low-pad):low-pad;
            high=high<=0?qMin(0.,high+pad):high+pad;
        }
    }
    double fraction(double x)const{return (x-low)/width();}
    double at(double f)const{return low+f*width();}
};
struct Tick {double value;QString label;};
QVector<Tick> ticks(const Range &r,int desired){
    double ideal=r.width()/qMax(1,desired);
    if(!(ideal>0 && std::isfinite(ideal))) return {};
    double decade=std::pow(10.,std::floor(std::log10(ideal))),step=10*decade;
    for(double m:{1.,2.,2.5,5.,10.})if(m*decade>=ideal){step=m*decade;break;}
    int precision=qBound(4,int(std::ceil(std::log10(qMax(std::abs(r.low),std::abs(r.high))/step)))+2,15);
    double first=std::ceil(r.low/step-1e-10);
    QVector<Tick> out;
    for(int i=0;i<desired+3;i++){
        double x=(first+i)*step;
        if(x>r.high+step*1.e-10)break;
        out.append({x,QString::number(x,'g',precision)});
    }
    return out;
}
struct Sample { double x;std::array<double,3> y;int section;int row; };
struct Preset {
    QString title,dataset,x,y,second,third{};
    bool phaseAdvance()const{return !third.isEmpty();}
};
class Chart final : public QWidget {
    QVector<Sample> samples;
    Arr rows,sections;
    QString title,xKey;
    std::array<QString,3> keys;
    Range full,visible;
    std::array<Range,2> yRange,automatic;
    int pin=-1,sectionFilter=0;
    QString source;
    bool shared=false,scatter=false,compareProfiles=false,phaseAdvance=false;
    int traces=1,hover=-1;
    qreal anchor=-1.,cursor=-1.;
    QRectF frame;
    std::array<QColor,3> colors{{aqua(),orange(),blue()}};
    // Keep colours, markers and dash patterns tied to the plane even when
    // the user hides a trace. All visible phase advances share one scale.
    int plane(int k)const{
        if(!phaseAdvance)return k;
        return keys[k].startsWith("mu_x_")?0:keys[k].startsWith("mu_y_")?1:2;
    }
    Qt::PenStyle traceStyle(int k)const{
        return plane(k)==0?Qt::SolidLine:plane(k)==1?Qt::DashLine:Qt::DashDotLine;
    }
    const Range &verticalRange(int k)const{return yRange[shared?0:k];}

    // Each section has its own independent beta grid. Keep its visual identity
    // consistent in the legend, plot, exported figure and sample readout.
    QColor sectionColor(int section)const{
        if(section==1)return aqua();
        if(section==2)return orange();
        if(section==3)return blue();
        return QColor::fromHsv((274+137*(section-4))%360,dark?122:192,dark?248:145);
    }
    QString sectionName(int section)const{
        return sections.at(section-1).toObject().value("name").toString();
    }
    Qt::PenStyle sectionStyle(int section)const{
        constexpr Qt::PenStyle styles[]={Qt::SolidLine,Qt::DashLine,Qt::DashDotLine,Qt::DotLine};
        return styles[(section-1)%4];
    }

    double px(double x)const{return frame.left()+visible.fraction(x)*frame.width();}
    double py(double y,int k)const{return frame.bottom()-verticalRange(k).fraction(y)*frame.height();}
    double valueAt(double x)const{return visible.at((x-frame.left())/frame.width());}
    bool hasSamples(Range range)const{
        return std::any_of(samples.cbegin(),samples.cend(),[=](const auto &s){return s.x>=range.low && s.x<=range.high;});
    }
    void setHorizontal(Range range){
        if(!hasSamples(range))return;
        visible=range;
        if(pin>=0 && (samples.at(pin).x<range.low || samples.at(pin).x>range.high))pin=-1;
        hover=pin;update();
    }
    void zoom(double scale,double x){
        if(!full.valid())return;
        auto span=qBound(full.width()*1.e-6,visible.width()*scale,full.width());
        double from=x-visible.fraction(x)*span;
        auto low=std::clamp(from,full.low,qMax(full.low,full.high-span));
        setHorizontal({low,low+span});
    }
    void read(QPointF point){
        hover=-1;
        if(frame.contains(point)){
            double dist=std::numeric_limits<double>::infinity();
            for(int i=0;i<samples.size();i++){
                const auto &sample=samples.at(i);
                if(sample.x<visible.low || sample.x>visible.high)continue;
                double dx=std::abs(px(sample.x)-point.x());
                if(dx>dist)continue;
                for(int k=0;k<traces;k++){
                    double dy=std::abs(py(sample.y[k],k)-point.y());
                    double d=compareProfiles?std::hypot(dx,dy):dx+dy*(scatter?.35:.002);
                    if(d<dist){hover=i;dist=d;}
                }
            }
        }
        update();
    }
    void tooltip(QPainter &p)const{
        const auto &sample=samples.at(hover);
        const Obj row=rows.at(sample.row).toObject();
        double x=px(sample.x);
        p.setPen(QPen(dim(),1.,Qt::DashLine));
        p.drawLine(QPointF(x,frame.top()),QPointF(x,frame.bottom()));
        auto label=[](QString k,double val){
            QString unit=units(k);
            return quantityName(k)+"   "+(std::isfinite(val)?QString::number(val,'g',7)+" "+unit:"—");
        };
        QString caption;
        if(sample.section>0)caption=QString("Section %1").arg(sample.section);
        if(compareProfiles||(phaseAdvance&&sample.section>0))caption+="   ·   "+sectionName(sample.section);
        auto traceColor=[&](int k){return compareProfiles?sectionColor(sample.section):colors[plane(k)];};
        for(auto k:{"period","index","trial","element","kind"}){
            if(!row.contains(k))continue;
            if(!caption.isEmpty())caption+="   ·   ";
            caption+=(phaseAdvance&&k==QString("index")?QString("Period"):quantityName(k))+" "+ll::display(row[k]);
            if(k!=QString("period"))break;
        }
        QStringList info;
        if(!caption.isEmpty())info<<caption;
        info<<label(xKey,sample.x);
        if(phaseAdvance&&xKey!="length_m"&&row["length_m"].isDouble())
            info<<"Period length   "+QString::number(row["length_m"].toDouble(),'g',7)+" m";
        for(int k=0;k<traces;k++){
            bool high=sample.y[k]>verticalRange(k).high,low=sample.y[k]<verticalRange(k).low;
            info<<label(keys[k],sample.y[k])+(high?" ↑":low?" ↓":"");
            if(high||low||!std::isfinite(sample.y[k]))continue;
            QPointF at(x,py(sample.y[k],k));
            p.setBrush(traceColor(k));p.setPen(QPen(panel(),2));p.drawEllipse(at,5.5,5.5);
        }
        p.setFont(ui::font(-1,QFont::Medium));
        QFontMetricsF metrics(p.font());
        double w=0,h=metrics.height()+5;
        for(const auto &str:info)w=qMax(w,metrics.horizontalAdvance(str));
        w=qMin(w+30,frame.width()*.9);
        QRectF rect(x+w+20<frame.right()?x+15:qMax(frame.left(),x-w-15),frame.top()+8,w,h*info.size()+18);
        p.setPen(QPen(line(),1.3));p.setBrush(base());p.drawRoundedRect(rect,7,7);
        for(int i=0;i<info.size();i++){
            int k=i-int(info.size())+traces;
            p.setPen(k<0?ink():traceColor(k));
            p.drawText(rect.adjusted(14,9+i*h,-12,0),Qt::AlignTop|Qt::AlignLeft,
                       metrics.elidedText(info.at(i),Qt::ElideRight,w-26));
        }
    }
    void renderPlot(QPainter &p,bool exporting){
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(),panel());
        const int fs=ui::size;
        if(!full.valid()){
            frame=QRectF();
            p.setPen(dim());p.setFont(ui::font());
            p.drawText(rect(),Qt::AlignCenter,"No samples for these axes and section.");
            return;
        }
        p.setFont(ui::font(-1));
        QFontMetricsF fm(p.font());
        double heading=fm.height()+18;
        int lineCount=qBound(3,int((height()-heading-55)/(fm.height()*2.1)),10);
        std::array<QVector<Tick>,2> ticksY{ticks(yRange[0],lineCount),ticks(yRange[1],lineCount)};
        bool twoAxes=traces==2&&!shared;
        auto gutter=[&](int k){
            double w=0;
            for(auto &t:ticksY[k])w=qMax(w,fm.horizontalAdvance(t.label));
            return w+22;
        };
        double left=qMax(39.,gutter(0)),right=twoAxes?qMax(39.,gutter(1)):39.;
        if(phaseAdvance)right=qMax(right,3.*fs+14.);
        double top=heading+4+(exporting?fm.height()+11:0),bottom=2*fm.height()+24;
        const double legendY=top-heading*.65;
        if(compareProfiles){
            // Wrap at the allotted width, keeping the section numbers visible
            // even when long names are elided or all 16 sections are present.
            p.setFont(ui::font(0,QFont::Medium));
            QFontMetricsF metric(p.font());
            const double available=width()-left-right,step=metric.height()+5;
            const QString label=axisLabel(keys[0]);
            double reserved=metric.horizontalAdvance(label)+28;
            const int count=int(sections.size());
            const double minimum=metric.horizontalAdvance("16")+54;
            bool separate=available-reserved<qMin(4,count)*minimum;
            if(separate){reserved=0;top+=step;}
            int columns=qBound(1,int((available-reserved)/minimum),count);
            const double cell=qMin(14.*fs,(available-reserved)/columns);
            top+=((count-1)/columns)*step;
            p.setPen(ink());
            p.drawText(QPointF(left,legendY+.5*(metric.ascent()-metric.descent())),
                       metric.elidedText(label,Qt::ElideRight,available));
            for(int i=0;i<count;i++){
                const double x=width()-right-cell*(columns-i%columns);
                const double y=legendY+step*(int(separate)+i/columns);
                QString name=QString::number(i+1);
                if(cell-47>metric.horizontalAdvance("16   abc…"))name+="   "+sectionName(i+1);
                p.setPen(QPen(sectionColor(i+1),2.8,sectionStyle(i+1),Qt::RoundCap));
                p.drawLine(QPointF(x,y),QPointF(x+29,y));
                p.setPen(ink());
                p.drawText(QPointF(x+38,y+.5*(metric.ascent()-metric.descent())),
                           metric.elidedText(name,Qt::ElideRight,cell-47));
            }
        }
        const bool alongLinac=xKey=="end_m"||xKey=="s_m"||xKey=="start_m"||xKey=="midpoint_m";
        const bool labelSections=phaseAdvance&&alongLinac&&!sectionFilter&&sections.size()>1;
        const double band=fm.height()+6;
        if(labelSections)top+=band;
        frame=QRectF(left,top,qMax(1.,width()-left-right),qMax(1.,height()-top-bottom));
        if(exporting){
            p.setFont(ui::font(2,QFont::DemiBold));p.setPen(ink());
            p.drawText(QRectF(0,0,width(),fm.height()+6),Qt::AlignCenter,title);
            p.setFont(ui::font(-2));
            if(width()>800){
                p.setPen(dim());
                p.drawText(QRectF(8,0,width()-22,fm.height()+6),Qt::AlignRight|Qt::AlignVCenter,"LinacLab  ·  No space charge");
            }
        }
        // A swatch plus an explicit axis label stays clear in monochrome output.
        p.setFont(ui::font(0,QFont::Medium));
        for(int k=0;!compareProfiles&&k<traces;k++){
            QString name=axisLabel(keys[k]);
            if(twoAxes)name+=(k?"  ·  right":"  ·  left");
            QFontMetricsF metric(p.font());
            name=metric.elidedText(name,Qt::ElideRight,frame.width()/traces-52);
            double x=k?frame.right()-metric.horizontalAdvance(name)-41:frame.left();
            if(traces==3&&k==1)x=frame.center().x()-(metric.horizontalAdvance(name)+41)*.5;
            p.setPen(QPen(colors[plane(k)],2.8,traceStyle(k),Qt::RoundCap));
            p.drawLine(QPointF(x,legendY),QPointF(x+29,legendY));
            p.setPen(ink());
            p.drawText(QPointF(x+41,legendY+.5*(metric.ascent()-metric.descent())),name);
        }
        p.setFont(ui::font(-1));
        p.fillRect(frame,col("#101c2c","#f9fbfd"));
        if(alongLinac&&sections.size()>1){
            int i=0;
            for(const auto &entry:sections){
                ++i;
                const auto s=entry.toObject();
                double start=qMax(frame.left(),px(s["start_m"].toDouble()));
                double end=qMin(frame.right(),px(s["end_m"].toDouble()));
                if(end<=start)continue;
                QColor tint=blue();tint.setAlpha(14);
                if(i%2==0)p.fillRect(QRectF(start,frame.top(),end-start,frame.height()),tint);
                if(labelSections&&end-start>fm.horizontalAdvance("…")+4){
                    const QRectF strip(start,frame.top()-band,end-start,band);
                    p.fillRect(strip,i%2==0?line():base());
                    p.setPen(dim());
                    p.drawText(strip,Qt::AlignCenter,fm.elidedText(s["name"].toString(),Qt::ElideRight,end-start-4));
                }
                if(start>frame.left()){
                    p.setPen(QPen(blue(),1,Qt::DashLine));
                    p.drawLine(QPointF(start,frame.top()),QPointF(start,frame.bottom()));
                }
            }
        }
        const auto ticksX=ticks(visible,qBound(3,int(frame.width()/(6*fs)),16));
        double previous=-1.e6;
        for(const auto &t:ticksX){
            double x=px(t.value);
            p.setPen(QPen(line(),.8));
            p.drawLine(QPointF(x,frame.top()),QPointF(x,frame.bottom()));
            double w=fm.horizontalAdvance(t.label)+4;
            double start=qBound(0.,x-w/2,qMax(0.,width()-w));
            if(start<previous+10)continue;
            p.setPen(dim());
            p.drawText(QRectF(start,frame.bottom()+9,w,fm.height()+2),Qt::AlignCenter,t.label);
            previous=start+w;
        }
        for(int k=0;k<(twoAxes?2:1);k++)for(const auto &t:ticksY[k]){
            double y=py(t.value,k);
            if(!k){
                p.setPen(QPen(t.value==0?dim():line(),t.value==0?1.2:.8));
                p.drawLine(QPointF(frame.left(),y),QPointF(frame.right(),y));
            }else{
                p.setPen(QPen(colors[k],1.2));
                p.drawLine(QPointF(frame.right()-5,y),QPointF(frame.right(),y));
            }
            p.setPen(twoAxes?colors[k]:dim());
            auto area=QRectF(k?frame.right()+10:1,y-fm.height()/2-1,k?right-11:left-11,fm.height()+2);
            p.drawText(area,(k?Qt::AlignLeft:Qt::AlignRight)|Qt::AlignVCenter,t.label);
        }
        p.setBrush(Qt::NoBrush);p.setPen(QPen(line(),1.));p.drawRect(frame);
        p.setPen(ink());p.setFont(ui::font(0,QFont::Medium));
        p.drawText(QRectF(frame.left(),height()-fm.height()-8,frame.width(),fm.height()+6),Qt::AlignCenter,
                   phaseAdvance&&xKey=="midpoint_m"?"Period midpoint (m)":axisLabel(xKey));
        p.save();
        p.setClipRect(frame.adjusted(-2.,-2.,2.,2.));
        const int curves=compareProfiles?int(sections.size()):traces;
        std::array<QPointF,3> endpoints{};
        for(int curve=0;curve<curves;curve++){
            const int k=compareProfiles?0:curve;
            const auto color=compareProfiles?sectionColor(curve+1):colors[plane(k)];
            const auto style=compareProfiles?sectionStyle(curve+1):traceStyle(k);
            QPainterPath path;
            QVector<QPointF> markers;
            bool connected=false;
            QPointF previousPoint;
            int last=-2;
            for(const auto &v:samples){
                if(compareProfiles && v.section!=curve+1)continue;
                if(!std::isfinite(v.y[k])){connected=false;continue;}
                QPointF point(px(v.x),py(v.y[k],k));
                if(connected && last+1==v.row && !scatter){
                    // Clip segments numerically for vector devices without a clip path.
                    QPointF delta=point-previousPoint;
                    double begin=0.,end=1.;
                    auto clip=[&](double start,double d,double lo,double hi){
                        if(d==0.)return start>=lo && start<=hi;
                        double a=(lo-start)/d,b=(hi-start)/d;
                        begin=qMax(begin,qMin(a,b));end=qMin(end,qMax(a,b));
                        return begin<=end;
                    };
                    if(clip(previousPoint.x(),delta.x(),frame.left(),frame.right()) &&
                       clip(previousPoint.y(),delta.y(),frame.top(),frame.bottom())){
                        QPointF start=previousPoint+delta*begin;
                        if(path.isEmpty()||path.currentPosition()!=start)path.moveTo(start);
                        path.lineTo(end==1.?point:previousPoint+delta*end);
                    }
                }
                if(frame.contains(point))markers.append(point);
                if(phaseAdvance&&frame.contains(point)&&point.x()>endpoints[k].x())endpoints[k]=point;
                previousPoint=point;
                connected=true;last=v.row;
            }
            double weight=std::clamp(fs*.15,2.2,3.);
            // Matched X and Y often coincide. Leave the solid X line and
            // marker visible under the dashed Y trace in that case.
            if(phaseAdvance && plane(k)==0)weight+=1.3;
            p.setPen(QPen(color,weight,style,Qt::RoundCap,Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            if(!scatter)p.drawPath(path);
            if(markers.size()<=70||scatter){
                p.setBrush(color);
                p.setPen(QPen(panel(),1.3));
                double r=markers.size()<=70?4.2:2.8;
                if(phaseAdvance)r=plane(k)==0?5.3:plane(k)==1?2.7:4.6;
                for(auto &point:markers){
                    if(plane(k)==2)p.drawPolygon(QPolygonF{point+QPointF(0,r),point+QPointF(r,0),
                                                          point-QPointF(0,r),point-QPointF(r,0)});
                    else if(plane(k)==1)p.drawRect(QRectF(point.x()-r,point.y()-r,2*r,2*r));
                    else p.drawEllipse(point,r,r);
                }
            }
            if(source=="profiles"&&xKey=="beta"&&k==0&&
               (keys[0]=="ttf"||keys[0]=="voltage_mv"||keys[0]=="e0t_mv_m")){
                const Sample *peak=nullptr;
                for(const auto &s:samples)
                    if((!compareProfiles||s.section==curve+1)&&std::isfinite(s.y[0])&&(!peak||s.y[0]>peak->y[0]))
                        peak=&s;
                if(peak){
                    QPointF point(px(peak->x),py(peak->y[0],0));
                    if(frame.contains(point)){
                        auto tint=color;tint.setAlpha(130);
                        p.setPen(QPen(tint,1.2,Qt::DotLine));
                        p.drawLine(point,QPointF(point.x(),frame.bottom()));
                        p.setPen(QPen(panel(),2.));p.setBrush(color);
                        p.drawEllipse(point,5.5,5.5);
                    }
                }
            }
        }
        if(!exporting && anchor>=0. && std::abs(anchor-cursor)>3.){
            QColor tint=blue();tint.setAlpha(44);
            p.fillRect(QRectF(qMin(anchor,cursor),frame.top(),std::abs(cursor-anchor),frame.height()),tint);
        }
        p.restore();
        if(phaseAdvance){
            // Two matched planes can end at precisely the same ordinate.
            // Stagger their labels horizontally without moving either value.
            p.setFont(ui::font(0,QFont::DemiBold));
            std::array<int,3> slotsUsed{};
            for(int k=0;k<traces;k++){
                if(endpoints[k].x()<frame.right()-.15*frame.width())continue;
                for(int j=0;j<k;j++)
                    if(std::abs(endpoints[j].y()-endpoints[k].y())<fm.height()+1)
                        slotsUsed[k]=qMax(slotsUsed[k],slotsUsed[j]+1);
                p.setPen(colors[plane(k)]);
                const QRectF area(frame.right()+6+slotsUsed[k]*fs,endpoints[k].y()-fs,fs,2*fs);
                p.drawText(area,Qt::AlignCenter,QString("XYZ").mid(plane(k),1));
            }
        }
        if(!exporting && hover>=0 && anchor<0)tooltip(p);
        if(!exporting && hasFocus()){
            p.setBrush(Qt::NoBrush);p.setPen(QPen(blue(),1.));
            p.drawRoundedRect(rect().adjusted(0,0,-1,-1),6,6);
        }
    }
protected:
    void paintEvent(QPaintEvent *)override{QPainter p(this);renderPlot(p,false);}
    void leaveEvent(QEvent *)override{hover=pin;update();}
    void mouseMoveEvent(QMouseEvent *event) override{
        if(anchor>=0){cursor=qBound(frame.left(),event->position().x(),frame.right());update();}
        else read(event->position());
    }
    void mousePressEvent(QMouseEvent *event)override{
        if(event->button()==Qt::LeftButton && frame.contains(event->position())){
            anchor=cursor=event->position().x();
            update();
        }
    }
    void mouseReleaseEvent(QMouseEvent *event)override{
        if(event->button()!=Qt::LeftButton||anchor<0)return;
        cursor=qBound(frame.left(),event->position().x(),frame.right());
        if(std::abs(anchor-cursor)>7){
            double a=valueAt(qMin(cursor,anchor)),b=valueAt(qMax(cursor,anchor));
            if(b-a>full.width()*1.e-6)setHorizontal({a,b});
        }else{
            read(event->position());pin=hover;
        }
        anchor=-1.;update();
    }
    void mouseDoubleClickEvent(QMouseEvent *)override{reset();}
    void wheelEvent(QWheelEvent *event)override{
        if(!event->modifiers().testFlag(Qt::ControlModifier) || !frame.contains(event->position())){
            event->ignore();return;
        }
        zoom(std::pow(.8,event->angleDelta().y()/120.),valueAt(event->position().x()));
        event->accept();
    }
    void keyPressEvent(QKeyEvent *event)override{
        int key=event->key();
        if(key==Qt::Key_Escape||key==Qt::Key_0)reset();
        else if(key==Qt::Key_Plus||key==Qt::Key_Equal||key==Qt::Key_Minus)
            zoomBy(key==Qt::Key_Minus?2.:.5);
        else if(key==Qt::Key_Left||key==Qt::Key_Right||key==Qt::Key_Home||key==Qt::Key_End){
            int step=(key==Qt::Key_Left||key==Qt::Key_End)?-1:1;
            int from=(hover<0||key==Qt::Key_Home||key==Qt::Key_End)?(step>0?0:int(samples.size())-1):hover+step;
            for(int i=from;i>=0&&i<samples.size();i+=step)
                if(samples.at(i).x>=visible.low && samples.at(i).x<=visible.high){pin=hover=i;break;}
            update();
        }else QWidget::keyPressEvent(event);
    }
public:
    Chart(){
        setMouseTracking(true);setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        setMinimumSize(450,ui::size*16);
        setCursor(Qt::CrossCursor);
        setAccessibleDescription("Use arrow keys to inspect samples. Plus and minus zoom. Home and End select endpoints. Zero resets both axes.");
    }
    void reset(){visible=full;yRange=automatic;pin=hover=-1;anchor=-1;update();}
    void zoomBy(double scale){
        zoom(scale,hover<0?visible.at(.5):samples.at(hover).x);
    }
    QString dataset()const{return source;}
    int selectedRow()const{return pin<0?-1:samples.at(pin).row;}
    void selectRow(int row){
        for(int i=0;i<samples.size();i++)if(samples.at(i).row==row){
            if(samples.at(i).x<visible.low||samples.at(i).x>visible.high)visible=full;
            pin=hover=i;update();return;
        }
    }
    void editScale(){
        if(!full.valid())return;
        QDialog editor(this);
        editor.setWindowTitle("Plot scale");
        auto *form=vertical(&editor,20,16);
        auto *grid=new QGridLayout;
        form->addLayout(grid);grid->setSpacing(10);
        grid->addWidget(text("Axis","muted"),0,0);
        grid->addWidget(text("Minimum","muted"),0,1);
        grid->addWidget(text("Maximum","muted"),0,2);
        std::array<Range,3> defaults{full,automatic[0],automatic[1]},chosen{visible,yRange[0],yRange[1]};
        int count=(shared||traces==1)?2:3;
        QLineEdit *fields[3][2]{};
        for(int i=0;i<count;i++){
            auto label=i&&phaseAdvance?"Phase advance ("+units(keys[0])+")":axisLabel(i?keys[i-1]:xKey);
            grid->addWidget(text(label),i+1,0);
            for(int j=0;j<2;j++){
                auto *field=new QLineEdit;
                field->setAccessibleName(label+(j?" maximum":" minimum"));
                field->setMinimumWidth(ui::size*8);
                double value=j?chosen[i].high:chosen[i].low,def=j?defaults[i].high:defaults[i].low;
                if(value!=def)field->setText(QString::number(value,'g',16));
                field->setPlaceholderText(QString::number(def,'g',7));
                fields[i][j]=field;
                grid->addWidget(field,i+1,j+1);
            }
        }
        auto *notice=text("Leave a limit blank for automatic scaling.","muted");
        form->addWidget(notice);
        auto *actions=horizontal(nullptr);
        form->addLayout(actions);
        auto *clear=btn("Automatic"),*cancel=btn("Cancel"),*apply=btn("Apply","","primary");
        actions->addWidget(clear);actions->addStretch();actions->addWidget(cancel);actions->addWidget(apply);
        apply->setDefault(true);
        connect(cancel,&QPushButton::clicked,&editor,&QDialog::reject);
        connect(clear,&QPushButton::clicked,&editor,[&]{
            for(int i=0;i<count;i++)for(auto *f:fields[i])f->clear();
        });
        connect(apply,&QPushButton::clicked,&editor,[&]{
            auto invalid=[&](QString why,int i){
                notice->setStyleSheet("color:"+orange().name());
                notice->setText(why);fields[i][0]->setFocus();
            };
            chosen=defaults;
            for(int i=0;i<count;i++){
                for(int j=0;j<2;j++){
                    auto raw=fields[i][j]->text().trimmed();
                    if(raw.isEmpty())continue;
                    bool ok=false;double v=raw.toDouble(&ok);
                    if(!ok||!std::isfinite(v))return invalid("Enter a finite number in each filled field.",i);
                    (j?chosen[i].high:chosen[i].low)=v;
                }
                const auto &r=chosen[i];
                if(!(r.high>r.low&&std::isfinite(r.width())))
                    return invalid("The maximum must exceed the minimum.",i);
                if(r.high<defaults[i].low||r.low>defaults[i].high)
                    return invalid("The scale must overlap the data range.",i);
                if(r.width()<defaults[i].width()*1.e-12)
                    return invalid("Choose a wider range for this axis.",i);
            }
            if(!hasSamples(chosen[0]))return invalid("Include a sample on the horizontal axis.",0);
            yRange={chosen[1],shared?chosen[1]:chosen[2]};
            setHorizontal(chosen[0]);
            editor.accept();
        });
        editor.exec();
    }
    void configure(const Preset &preset,Arr data,Arr sectionData,int selected,QString x,QString y,QString second,QString third={}){
        rows=std::move(data);sections=std::move(sectionData);
        if(x=="midpoint_m"){
            for(int i=0;i<rows.size();i++){
                auto row=rows.at(i).toObject();
                row.insert(x,.5*(row.value("start_m").toDouble()+row.value("end_m").toDouble()));
                rows.replace(i,row);
            }
        }
        title=preset.title;source=preset.dataset;sectionFilter=selected;
        if(selected>0)title+=QString("   ·   Section %1").arg(selected);
        setAccessibleName(title);
        compareProfiles=source=="profiles" && selected==0 && sections.size()>1;
        if(compareProfiles)second.clear();
        phaseAdvance=preset.phaseAdvance();
        xKey=x;keys={y,second,third};
        traces=second.isEmpty()?1:third.isEmpty()?2:3;
        scatter=(preset.dataset=="trials" || preset.dataset=="candidates" || preset.dataset=="comparisons");
        shared=phaseAdvance||(traces==2 && units(y)==units(second));
        samples.clear();samples.reserve(rows.size());
        full=Range{};yRange={};
        constexpr double missing=std::numeric_limits<double>::quiet_NaN();
        for(int i=0;i<rows.size();i++){
            const Obj row=rows.at(i).toObject();
            int section=row["section"].toInt();
            if(selected && section && section!=selected)continue;
            double u=x=="#"?i+1:row[x].toDouble(missing);
            if(!std::isfinite(u))continue;
            Sample sample{u,{missing,missing,missing},section,i};
            bool valid=false;
            for(int k=0;k<traces;k++){
                const double value=row[keys[k]].toDouble(missing);
                if(!std::isfinite(value))continue;
                sample.y[k]=value;
                yRange[shared?0:k].include(value);
                valid=true;
            }
            if(valid){full.include(u);samples.append(sample);}
        }
        if(!samples.isEmpty()){
            full.expand(false);
            if((x=="end_m" || x=="s_m" || x=="midpoint_m")&&!sections.isEmpty()){
                if(selected && selected<=sections.size()){
                    auto s=sections.at(selected-1).toObject();
                    full.include(s["start_m"].toDouble());full.include(s["end_m"].toDouble());
                }else{
                    full.include(0);full.include(sections.last().toObject()["end_m"].toDouble());
                }
            }
            for(auto &axis:yRange)axis.expand(true);
            if(shared)yRange[1]=yRange[0];
        }
        automatic=yRange;
        reset();
    }
    QByteArray visibleData() const {
        Arr visibleRows;
        QStringList fields{"row"};
        for(auto key:{"section","index","period","trial","kind"})
            if(std::any_of(rows.cbegin(),rows.cend(),[&](auto row){return row.toObject().contains(key);}))
                fields<<key;
        if(xKey!="#")fields<<xKey;
        if(phaseAdvance)fields<<"start_m"<<"end_m"<<"length_m";
        for(int k=0;k<traces;k++)fields<<keys[k];
        fields.removeDuplicates();
        for(int i=0;i<rows.size();i++){
            auto row=rows.at(i).toObject();
            int section=row.value("section").toInt();
            if(sectionFilter&&section&&section!=sectionFilter)continue;
            double x=xKey=="#"?i+1:row.value(xKey).toDouble(std::numeric_limits<double>::quiet_NaN());
            if(!(x>=visible.low&&x<=visible.high))continue;
            row.insert("row",i+1);
            visibleRows.append(row);
        }
        return ll::csv(visibleRows,fields,'\t');
    }
    void printTo(QPrinter &printer){
        QPainter painter;
        if(!painter.begin(&printer))ll::fail("Could not initialize the printer.");
        QRect area=painter.viewport();
        QSize fit=size().scaled(area.size(),Qt::KeepAspectRatio);
        QRect output(QPoint(),fit);output.moveCenter(area.center());
        painter.setViewport(output);painter.setWindow(rect());
        renderPlot(painter,true);
        if(!painter.end())ll::fail("Could not finish the print job.");
    }
    void printPlot(){
        QPrinter printer(QPrinter::HighResolution);
        printer.setDocName("LinacLab   "+title);
        printer.setPageOrientation(QPageLayout::Landscape);
        QPrintDialog dialog(&printer,this);
        if(dialog.exec()==QDialog::Accepted)printTo(printer);
    }
    QByteArray exportData(const QString &format){
        if(format=="tsv")return visibleData();
        QByteArray bytes;
        QBuffer buffer(&bytes);
        if(!buffer.open(QIODevice::WriteOnly))ll::fail("Could not open the plot export buffer.");
        auto draw=[&](QPaintDevice &device){
            QPainter p;
            if(!p.begin(&device))ll::fail("Could not initialize the plot renderer.");
            p.setWindow(rect());renderPlot(p,true);
            if(!p.end())ll::fail("Could not finish rendering the plot.");
        };
        if(format=="svg"){
            QSvgGenerator svg;
            svg.setSize(size());svg.setViewBox(rect());svg.setTitle(title);svg.setOutputDevice(&buffer);
            draw(svg);
        }else if(format=="pdf"){
            QPdfWriter pdf(&buffer);
            pdf.setResolution(144);pdf.setTitle(title);
            pdf.setPageSize(QPageSize(QSizeF(size())*.75,QPageSize::Point,"Plot",QPageSize::ExactMatch));
            pdf.setPageMargins(QMarginsF(0,0,0,0));
            draw(pdf);
        }else{
            QImage surface(size()*2,QImage::Format_ARGB32_Premultiplied);
            surface.fill(panel());
            draw(surface);
            if(!surface.save(&buffer,"PNG"))ll::fail("Could not encode the plot.");
        }
        buffer.close();
        return bytes;
    }
};

class DataModel final : public QAbstractTableModel {
    const QStringList elements{"m11","m12_rad_mev","m21_mev_rad","m22"};
public:
    Arr rows;
    QStringList fields;
    explicit DataModel(QObject *host):QAbstractTableModel(host){}
    void load(const Arr &source){
        beginResetModel();
        rows=source;
        fields=columns(rows);
        if(fields.removeAll("matrix")) fields+=elements;
        endResetModel();
    }
    int rowCount(const QModelIndex &parent={})const override{return parent.isValid()?0:int(rows.size());}
    int columnCount(const QModelIndex &parent={})const override{return parent.isValid()?0:int(fields.size());}
    QVariant headerData(int section,Qt::Orientation orientation,int role)const override{
        if(orientation==Qt::Vertical || section<0 || section>=fields.size())
            return QAbstractTableModel::headerData(section,orientation,role);
        if(role==Qt::DisplayRole) return axisLabel(fields.at(section));
        if(role==Qt::ToolTipRole) return fields.at(section);
        return {};
    }
    QVariant data(const QModelIndex &cell,int role) const override{
        if(!cell.isValid() || cell.row()>=rows.size() || cell.column()>=fields.size())return {};
        auto key=fields.at(cell.column());
        const Obj row=rows.at(cell.row()).toObject();
        int element=int(elements.indexOf(key));
        QJsonValue value=element<0?row[key]:row["matrix"].toArray().at(element);
        if(role==Qt::TextAlignmentRole && value.isDouble())return int(Qt::AlignRight|Qt::AlignVCenter);
        if(role==Qt::ForegroundRole){
            if((key=="error"&&!value.toString().isEmpty())||value.toString()=="failed"||
               row["level"]=="Warning" || (key=="clearance_mm"&&value.toDouble()<0))return orange();
            if(row["selected"].toBool() || value.toString()=="ok")return aqua();
            if(value.isUndefined()||value.isNull())return dim();
        }
        if(role==Qt::UserRole)return value.toVariant();
        if(role==Qt::ToolTipRole)return ll::display(value,17);
        if(role==Qt::DisplayRole){
            if(value.isNull()||value.isUndefined())return QString("—");
            return ll::display(value,9);
        }
        return {};
    }
};

struct DataLink {
    Chart *plot=nullptr;
    QComboBox *preset=nullptr;
    QVector<int> phasePresets;
    QComboBox *dataset=nullptr;
    QTableView *table=nullptr;
    QSortFilterProxyModel *proxy=nullptr;
    QLineEdit *filter=nullptr;
    void synchronize(int tab) const {
        if(!plot)return;
        if(tab==1 && plot->selectedRow()>=0){
            selectItem(dataset,plot->dataset());
            const auto row=proxy->sourceModel()->index(plot->selectedRow(),0);
            if(!proxy->mapFromSource(row).isValid())filter->clear();
            auto current=proxy->mapFromSource(row);
            if(!current.isValid())return;
            table->selectRow(current.row());
            table->scrollTo(current,QAbstractItemView::PositionAtCenter);
        }else if(tab==0 && plot->dataset()==dataset->currentData().toString()){
            auto cell=table->currentIndex();
            if(cell.isValid()&&table->selectionModel()->hasSelection())plot->selectRow(proxy->mapToSource(cell).row());
        }
    }
};

QWidget *tables(const Obj &data,QString initial,bool current,DataLink &link,std::function<void(QString,Arr,QStringList)> write) {
    auto *panel=box();
    auto *body=vertical(panel,15,12);
    auto *bar=horizontal(nullptr,0,10);body->addLayout(bar);
    auto *source=picker("Result table",180);
    bar->addWidget(source,4);
    auto *filter=new QLineEdit;
    filter->setPlaceholderText("Find in table");filter->setAccessibleName("Find in table");
    filter->setClearButtonEnabled(true);
    bar->addWidget(filter,3);
    auto *count=text("","muted");bar->addWidget(count);
    auto *copy=btn("","copy","","Copy selected cells");bar->addWidget(copy);
    auto *exportButton=btn("Save CSV","export","","Save the displayed rows as CSV");
    bar->addWidget(exportButton);
    auto *view=new QTableView;
    view->setAccessibleName("Calculated values");view->setAlternatingRowColors(true);
    view->setShowGrid(false);view->setWordWrap(false);
    view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setSelectionMode(QAbstractItemView::ContiguousSelection);
    view->verticalHeader()->setVisible(false);
    view->verticalHeader()->setDefaultSectionSize(ui::size+20);
    view->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    view->horizontalHeader()->setSectionsMovable(true);
    view->horizontalHeader()->setSortIndicatorClearable(true);
    view->setMinimumHeight(ui::size*14);
    auto *model=new DataModel(view);
    auto *proxy=new QSortFilterProxyModel(view);
    link.dataset=source;link.table=view;link.proxy=proxy;link.filter=filter;
    proxy->setSourceModel(model);
    proxy->setSortRole(Qt::UserRole);proxy->setFilterKeyColumn(-1);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    view->setModel(proxy);
    view->setSortingEnabled(true);view->sortByColumn(-1,Qt::AscendingOrder);
    body->addWidget(view,1);
    QMap<QString,Arr> datasets;
    for(auto pair:std::initializer_list<std::pair<QString,QString>>{
            {"sections","Sections"},{"totals","Machine summary"},{"periods","Periods"},{"cavities","Cavities"},
            {"envelope","Beam envelope"},{"optics","Optics summary"},{"initial","Initial optics"},
            {"axis","Axial fields"},{"profiles","Transit curves"},{"comparisons","Lattice comparison"},
            {"candidates","Design candidates"},{"scan","Optimization summary"},
            {"trials","RF error trials"},{"study_parameters","RF error inputs"},{"summary","RF error statistics"},{"nominal","Unperturbed trial"},
            {"checks","Warnings and notes"}}){
        auto [key,label]=pair;
        QJsonValue rows=key=="initial"?data["optics"].toObject().value("initial"):data[key];
        if(rows.isObject()&&!rows.toObject().isEmpty())datasets.insert(key,Arr{rows});
        else if(rows.isArray()&&!rows.toArray().isEmpty())datasets.insert(key,rows.toArray());
        if(datasets.contains(key))add(source,label,key);
    }
    auto updateCount=[=]{
        count->setText(QString("%1 %2").arg(QLocale().toString(proxy->rowCount())).arg(proxy->rowCount()==1?"row":"rows"));
        exportButton->setEnabled(current && proxy->rowCount()>0);
    };
    auto populate=[=]{
        QString k=source->currentData().toString();
        filter->clear();
        view->sortByColumn(-1,Qt::AscendingOrder);
        model->load(datasets.value(k));
        auto metrics=QFontMetrics(ui::font(0,QFont::Medium));
        for(int i=0;i<model->columnCount();i++){
            QString field=model->fields.at(i);
            int w=metrics.horizontalAdvance(axisLabel(field))+55;
            for(int j=0;j<qMin(model->rowCount(),24);j++)
                w=qMax(w,metrics.horizontalAdvance(model->data(model->index(j,i),Qt::DisplayRole).toString())+38);
            if(field=="error" || field=="message") w=qMax(w,ui::size*23);
            view->setColumnWidth(i,qBound(85,w,ui::size*40));
        }
        view->scrollToTop();
        view->horizontalScrollBar()->setValue(0);
        if(k=="candidates"&&data.contains("scan")){
            int chosen=data["scan"].toObject()["selected"].toInt()-1;
            QPersistentModelIndex cell(proxy->mapFromSource(model->index(chosen,0)));
            QTimer::singleShot(0,view,[view,cell]{
                if(cell.isValid())view->scrollTo(cell,QAbstractItemView::PositionAtCenter);
            });
        }
        updateCount();
    };
    selectItem(source,initial);
    QObject::connect(source,&QComboBox::currentIndexChanged,panel,populate);
    QObject::connect(filter,&QLineEdit::textChanged,panel,[=](const QString &s){
        proxy->setFilterFixedString(s);updateCount();
    });
    QObject::connect(exportButton,&QPushButton::clicked,panel,[=]{
        Arr rows;
        for(int i=0;i<proxy->rowCount();i++)
            rows.append(model->rows.at(proxy->mapToSource(proxy->index(i,0)).row()));
        QStringList order;
        for(int i=0;i<model->columnCount();i++)order<<model->fields.at(view->horizontalHeader()->logicalIndex(i));
        write(source->currentData().toString(),rows,order);
    });
    auto copySelected=[=]{
        auto blocks=view->selectionModel()->selection();
        if(blocks.isEmpty())return;
        QStringList lines;
        for(const auto &block:blocks){
            for(int i=block.top();i<=block.bottom();i++){
                QStringList values;
                for(int j=block.left();j<=block.right();j++){
                    auto v=proxy->index(i,j).data(Qt::ToolTipRole).toString();
                    values<<v.replace('\t',' ').replace('\n',' ');
                }
                lines<<values.join('\t');
            }
        }
        qApp->clipboard()->setText(lines.join('\n'));
    };
    auto *shortcut=new QShortcut(QKeySequence::Copy,view);
    shortcut->setContext(Qt::WidgetWithChildrenShortcut);
    QObject::connect(shortcut,&QShortcut::activated,panel,copySelected);
    QObject::connect(copy,&QPushButton::clicked,panel,copySelected);
    QObject::connect(view->selectionModel(),&QItemSelectionModel::selectionChanged,panel,
                     [=]{copy->setEnabled(view->selectionModel()->hasSelection());});
    copy->setEnabled(false);
    populate();
    return panel;
}

QWidget *plots(const Obj &data,int &selection,bool current,DataLink &link,std::function<void(Chart*,QString)> savePlot){
    auto *panel=box();
    auto *body=vertical(panel,15,10);
    auto *bar=horizontal(nullptr,0,9);
    body->addLayout(bar);
    auto *kind=picker("Chart preset",QFontMetrics(ui::font()).horizontalAdvance("Phase advance per period")+52);
    link.preset=kind;
    auto *section=picker("Section to display",135);
    bar->addWidget(kind,4);
    bar->addWidget(section,4);
    bar->addStretch(2);
    auto *larger=btn("","plus","","Zoom in around the selected sample (+)");
    auto *smaller=btn("","minus","","Zoom out (−)");
    auto *limits=btn("Scale","ruler","","Set manual horizontal and vertical limits");
    auto *reset=btn("Reset","","","Reset all axes (0)");
    auto *output=btn("Export plot","export","","Save, copy or print the visible plot");
    bar->addWidget(larger);bar->addWidget(smaller);bar->addWidget(limits);
    auto *menu=new QMenu(output);
    output->setMenu(menu);output->setEnabled(current);
    bar->addWidget(reset);bar->addWidget(output);
    auto *chart=new Chart;
    link.plot=chart;
    QObject::connect(larger,&QPushButton::clicked,chart,[chart]{chart->zoomBy(.5);});
    QObject::connect(smaller,&QPushButton::clicked,chart,[chart]{chart->zoomBy(2.);});
    QObject::connect(limits,&QPushButton::clicked,chart,&Chart::editScale);
    body->addWidget(chart,1);
    auto *axes=horizontal(nullptr,0,10);
    body->addLayout(axes);
    auto addAxis=[&](QHBoxLayout *row,QString label,QString description,int stretch){
        auto *name=text(label,"muted");
        auto *combo=picker(description,90);
        name->setBuddy(combo);row->addWidget(name);row->addWidget(combo,stretch);
        return combo;
    };
    auto *x=addAxis(axes,"X","Horizontal axis",3);
    auto *ordinary=new QWidget;
    auto *values=horizontal(ordinary,0,10);
    auto *y=addAxis(values,"Y","Primary trace",4);
    auto *second=addAxis(values,"Overlay","Second trace or none",4);
    axes->addWidget(ordinary,8);
    auto *planes=new QWidget;
    auto *toggles=horizontal(planes,0,16);
    toggles->addStretch();
    const std::array<QCheckBox*,3> show{new QCheckBox("Horizontal X"),new QCheckBox("Vertical Y"),new QCheckBox("Longitudinal Z")};
    for(int i=0;i<3;i++){
        show[i]->setObjectName("phase"+QString("XYZ").mid(i,1));
        show[i]->setChecked(true);
        toggles->addWidget(show[i]);
    }
    axes->addWidget(planes,8);
    for(auto [ext,label]:std::initializer_list<std::pair<QString,QString>>{
            {"png","PNG image  ·  2×"},{"svg","SVG vector"},{"pdf","PDF document"}})
        menu->addAction(label,chart,[chart,savePlot,extension=ext]{savePlot(chart,extension);});
    menu->addSeparator();
    menu->addAction("Copy visible data",chart,[=]{savePlot(chart,"copy");});
    menu->addAction("Save visible data as TSV…",chart,[=]{savePlot(chart,"tsv");});
    menu->addSeparator();
    menu->addAction("Print…",chart,[=]{savePlot(chart,"print");});
    const auto sections=data["sections"].toArray();
    add(section,"All sections","0");
    for(auto entry:sections){
        const auto record=entry.toObject();
        auto n=QString::number(record["index"].toInt());
        add(section,n+"   "+record["name"].toString(),n);
    }
    QVector<Preset> options;
    QMap<QString,QStringList> fields;
    for(const Preset &p:std::initializer_list<Preset>{
        {"Beam envelope","envelope","s_m","sigma_x_mm","sigma_y_mm"},
        {"Beam energy","cavities","end_m","energy_mev",""},
        {"Phase advance per period","periods","midpoint_m","mu_x_deg","mu_y_deg","advance_deg"},
        {"Phase advance per metre","periods","midpoint_m","mu_x_deg_m","mu_y_deg_m","advance_deg_m"},
        {"Longitudinal motion","periods","end_m","advance_deg",""},
        {"Transverse motion","periods","end_m","mu_x_deg","mu_y_deg"},
        {"Synchronous phase","cavities","end_m","phase_deg",""},
        {"Accelerating gradient","cavities","end_m","gradient_mv_m",""},
        {"Bucket acceptance","periods","end_m","acceptance_mev_ns",""},
        {"Aperture margin","envelope","s_m","clearance_mm","aperture_mm"},
        {"Twiss beta","envelope","s_m","beta_x_m","beta_y_m"},
        {"Quadrupole strengths","periods","end_m","quad1_tm","quad2_tm"},
        {"Solenoid field","periods","end_m","solenoid_t",""},
        {"Beam loading","cavities","end_m","power_kw",""},
        {"Forward and reflected RF","cavities","end_m","forward_kw","reflected_kw"},
        {"Cavity voltage","cavities","end_m","voltage_mv",""},
        {"Transit time factor","profiles","beta","ttf",""},
        {"Field map","axis","z_m","ez_mv_m",""},
        {"RF error trials","trials","trial","delta_energy_mev","delta_time_ps"},
        {"Lattice comparison","comparisons","#","length_m",""},
        {"Design candidates","candidates","#","length_m",""}}){
        if(!fields.contains(p.dataset))fields.insert(p.dataset,columns(data[p.dataset].toArray(),true));
        const auto available=fields.value(p.dataset);
        if(p.phaseAdvance()){
            if(!available.contains(p.y)&&!available.contains(p.second)&&!available.contains(p.third))continue;
            link.phasePresets.append(int(options.size()));
        }else if(!available.contains(p.y))continue;
        options.append(p);add(kind,p.title,p.dataset);
    }
    if(options.isEmpty())return panel;
    auto redraw=[=]{
        if(kind->currentIndex()<0)return;
        auto p=options.at(kind->currentIndex());
        auto rows=data[p.dataset].toArray();
        auto index=section->isEnabled()?section->currentData().toInt():0;
        const bool compare=p.dataset=="profiles" && index==0 && sections.size()>1;
        second->setEnabled(!compare);
        if(compare){
            QSignalBlocker block(second);
            selectItem(second,"");
        }
        if(p.phaseAdvance()){
            const std::array<QString,3> keys{p.y,p.second,p.third};
            QStringList enabled;
            for(int i=0;i<3;i++)if(show[i]->isChecked())enabled<<keys[i];
            for(auto *box:show)box->setEnabled(!box->isChecked()||enabled.size()>1);
            chart->configure(p,rows,sections,index,x->currentData().toString(),
                             enabled.value(0),enabled.value(1),enabled.value(2));
        }else chart->configure(p,rows,sections,index,x->currentData().toString(),y->currentData().toString(),
                               second->currentData().toString());
        for(auto *axis:{x,y,second})axis->setToolTip(axis->accessibleName()+"   ·   "+axis->currentText());
        if(compare)second->setToolTip("Select one section to overlay a second quantity.");
    };
    auto load=[=,&selection]{
        selection=kind->currentIndex();
        if(selection<0)return;
        const Preset &p=options.at(selection);
        QSignalBlocker a(x),b(y),c(second),d(section);
        x->clear();y->clear();second->clear();
        add(second,"None","");add(x,"Row","#");
        auto columns=fields.value(p.dataset);
        ordinary->setVisible(!p.phaseAdvance());
        if(p.phaseAdvance()){
            const std::array<QString,3> keys{p.y,p.second,p.third};
            bool chosen=false;
            for(int i=0;i<3;i++){
                QSignalBlocker freeze(show[i]);
                bool available=columns.contains(keys[i]);
                show[i]->setVisible(available);
                show[i]->setChecked(available&&(planes->isHidden()||show[i]->isChecked()));
                chosen|=show[i]->isChecked();
            }
            if(!chosen)for(int i=0;i<3;i++){
                QSignalBlocker freeze(show[i]);
                show[i]->setChecked(columns.contains(keys[i]));
            }
        }
        planes->setVisible(p.phaseAdvance());
        if(columns.contains("start_m")&&columns.contains("end_m"))
            add(x,axisLabel("midpoint_m"),"midpoint_m");
        for(auto &key:columns)
            for(auto *selector:{x,y,second})add(selector,axisLabel(key),key);
        selectItem(x,p.x);selectItem(y,p.y);selectItem(second,p.second);
        bool local=p.dataset=="axis";
        auto *sectionModel=qobject_cast<QStandardItemModel*>(section->model());
        if(sectionModel) sectionModel->item(0)->setEnabled(!local);
        section->setEnabled(columns.contains("section"));
        if(local && section->currentIndex()==0)section->setCurrentIndex(1);
        if(!section->isEnabled())section->setCurrentIndex(0);
        redraw();
    };
    kind->setCurrentIndex(qBound(0,selection,int(options.size())-1));
    QObject::connect(kind,&QComboBox::currentIndexChanged,panel,load);
    for(auto *axis:{x,y,second,section})
        QObject::connect(axis,&QComboBox::currentIndexChanged,panel,redraw);
    for(auto *box:show)QObject::connect(box,&QCheckBox::toggled,panel,redraw);
    QObject::connect(reset,&QPushButton::clicked,chart,&Chart::reset);
    load();
    return panel;
}

QWidget *checks(const Arr &messages){
    auto *box_=box();
    auto *host=vertical(box_,20,14);
    host->addWidget(text("Calculation checks","cardTitle"));
    auto *content=new QWidget;
    auto *items=vertical(content,0,13);
    if(messages.isEmpty()){
        items->addWidget(text("No warnings or notes from this calculation.","accent"));
    }
    for(auto message:messages){
        auto *row=horizontal(nullptr,0,14);
        auto item=message.toObject();
        auto level=item["level"].toString();
        auto *name=text(level,level=="Warning"?"notice":"accent");
        name->setMinimumWidth(92);
        row->addWidget(name,0,Qt::AlignTop);
        auto *value=text(item["message"].toString());
        value->setWordWrap(true);value->setTextInteractionFlags(Qt::TextSelectableByMouse|Qt::TextSelectableByKeyboard);
        row->addWidget(value,1);items->addLayout(row);
    }
    items->addStretch();
    host->addWidget(scroll(content),1);
    auto *note=text("The model uses linear optics and omits space charge. Verify the design independently before use.","muted");
    note->setWordWrap(true);host->addWidget(note);
    return box_;
}
QString number(double value){
    if(value==0)return "0";
    if(std::abs(value)<.001 || std::abs(value)>=1.e5)return QString::number(value,'g',5);
    QString s=QString::number(value,'f',3);
    while(s.endsWith('0'))s.chop(1);
    if(s.endsWith('.'))s.chop(1);
    return s;
}
QString savePath(QWidget *owner,QString label,QString name,QString extension){
    auto path=QFileDialog::getSaveFileName(owner,label,name+"."+extension,
                                           extension.toUpper()+" (*."+extension+")");
    if(!path.isEmpty()&&!path.endsWith("."+extension,Qt::CaseInsensitive))path+="."+extension;
    return path;
}
} // namespace

void Window::buildResults(QVBoxLayout *page){
    if(result.isEmpty()){
        auto *card=box();auto *host=vertical(card,32,16);
        host->addSpacing(26);
        auto *glyph=text("");glyph->setPixmap(icon("results",aqua()).pixmap(52,52));
        host->addWidget(glyph,0,Qt::AlignCenter);
        host->addWidget(text("Run a design to see results","title"),0,Qt::AlignCenter);
        auto *message=text("Inspect the beam trajectory, RF settings and design limits for each section.","muted");
        message->setWordWrap(true);message->setAlignment(Qt::AlignCenter);host->addWidget(message);
        auto *run=btn("Run design","run","primary");
        host->addWidget(run,0,Qt::AlignCenter);
        connect(run,&QPushButton::clicked,this,[this]{start();});
        host->addSpacing(26);page->addWidget(card);return;
    }
    const bool current=computed==project;
    Obj data=result;
    const Arr warnings=data.value("warnings").toArray(),notes=data.value("notes").toArray();
    Arr messages;
    for(const auto &v:warnings)messages.append(Obj{{"level","Warning"},{"message",v}});
    for(const auto &v:notes)messages.append(Obj{{"level","Note"},{"message",v}});
    data.insert("checks",messages);
    Obj totals;
    for(auto it=result.constBegin();it!=result.constEnd();++it)
        if(it.value().isDouble()||it.value().isString())totals.insert(it.key(),it.value());
    for(auto key:{"periods","cavities","sections"})totals.insert(key,int(result.value(key).toArray().size()));
    data.insert("totals",totals);
    if(!current){
        auto *bar=horizontal(nullptr,0,12);
        bar->addWidget(text("Inputs have changed. These results are from the previous run.","notice"),1);
        auto *run=btn("Update results","run");
        bar->addWidget(run);connect(run,&QPushButton::clicked,this,[this]{start();});
        page->addLayout(bar);
    }
    auto *metrics=horizontal(nullptr,0,12);
    page->addLayout(metrics);
    auto metric=[&](QString title,QString glyph,QString value,QString unit,QString detail, QColor color){
        auto *frame=box();
        frame->setToolTip(detail);
        auto *host=vertical(frame,14,6);
        auto *caption=horizontal(nullptr,0,8);
        auto *image=text("");image->setPixmap(icon(glyph,color).pixmap(ui::size+3,ui::size+3));
        caption->addWidget(image);
        caption->addWidget(text(title,"muted"));
        caption->addStretch();host->addLayout(caption);
        auto *line=horizontal(nullptr,0,7);
        line->addWidget(text(value,"value"),0,Qt::AlignBaseline);
        if(!unit.isEmpty())line->addWidget(text(unit,"muted"),0,Qt::AlignBaseline);
        line->addStretch();host->addLayout(line);
        metrics->addWidget(frame,1);
    };
    auto value=[&](const QString &key){return number(data.value(key).toDouble());};
    metric("Exit energy","bolt",value("energy_mev"),"MeV","Kinetic energy per particle at the linac exit",aqua());
    metric("Total length","ruler",value("length_m"),"m","Length including inter-section and final drifts",blue());
    metric("RF cavities","rf",QString::number(data.value("cavities").toArray().size()),"",
           QString("%1 periods in %2 modules").arg(data.value("periods").toArray().size()).arg(data.value("modules").toInt()),aqua());
    metric("Peak beam load","beam",value("peak_kw"),"kW","Largest beam power transferred by any cavity",orange());
    if(data.contains("optics")){
        auto optics=data.value("optics").toObject();
        double margin=optics.value("min_clearance_mm").toDouble();
        metric("Min. clearance","magnet",number(margin),"mm",
               QString("Minimum aperture clearance at %1σ").arg(optics.value("n_sigma").toDouble()),margin<0?orange():blue());
    }else metric("Transit time","clock",value("time_ns"),"ns","Time of flight from entrance to exit",blue());
    auto *bar=horizontal(nullptr,0,12);
    page->addLayout(bar);
    auto *tabs=new QTabBar;
    tabs->setDrawBase(false);tabs->setExpanding(false);tabs->setAccessibleName("Result views");
    tabs->addTab("Plots");tabs->addTab("Data tables");
    tabs->addTab(messages.isEmpty()?"Checks":QString("Checks  ·  %1").arg(messages.size()));
    if(!warnings.isEmpty())tabs->setTabTextColor(2,orange());
    bar->addWidget(tabs);
    auto *sub=text("","muted");
    sub->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    bar->addWidget(sub,1);
    auto *exportButton=btn("Export design","export","","Save the design, field maps and results as a ZIP archive");
    exportButton->setEnabled(current);
    connect(exportButton,&QPushButton::clicked,this,[this]{action([this]{exportZip();});});
    bar->addWidget(exportButton);
    auto *stack=new QStackedWidget;
    page->addWidget(stack,1);
    QString initial;
    QString summary;
    if(data.contains("trials")){
        initial="trials";
        auto stats=data.value("summary").toObject();
        summary=QString("%1 complete   ·   %2 failed   ·   σE = %3 MeV")
            .arg(stats.value("completed").toInt()).arg(stats.value("failed").toInt())
            .arg(stats.value("std_delta_energy_mev").isDouble()?number(stats.value("std_delta_energy_mev").toDouble()):"—");
    }else if(!data.value("comparisons").toArray().isEmpty()){
        initial="comparisons";summary="Lattice comparison";
    }else if(!data.value("candidates").toArray().isEmpty()){
        initial="candidates";
        auto scan=data.value("scan").toObject();
        if(!scan.isEmpty())summary=QString("Selected trial %1   ·   %2 feasible").arg(scan.value("selected").toInt()).arg(scan.value("feasible").toInt());
        else summary="Cavity count optimization";
    }
    DataLink link;
    auto *chart=plots(data,plotIndex,current,link,[this](Chart *chart,QString ext){
        action([&]{
            if(computed!=project)return;
            if(ext=="print"){chart->printPlot();return;}
            if(ext=="copy"){qApp->clipboard()->setText(QString::fromUtf8(chart->visibleData()));return;}
            QPointer<Chart> active(chart);
            auto file=savePath(this,"Save plot","linac-plot",ext);
            if(active && !file.isEmpty() && computed==project)save(file,active->exportData(ext));
        });
    });
    if(!link.phasePresets.isEmpty()){
        auto *advance=btn("Phase advance","","phaseAdvance","Plot phase advance by period or per metre");
        auto *menu=new QMenu(advance);
        for(int index:link.phasePresets){
            auto *option=menu->addAction(link.preset->itemText(index));
            connect(option,&QAction::triggered,advance,[tabs,selector=link.preset,index]{
                selector->setCurrentIndex(index);
                tabs->setCurrentIndex(0);
            });
        }
        advance->setMenu(menu);
        bar->insertWidget(1,advance);
    }
    auto *table=tables(data,initial,current,link,[this](QString name,Arr rows,QStringList fields){
        action([&]{
            auto file=savePath(this,"Save data table",name,"csv");
            if(!file.isEmpty() && computed==project)save(file,ll::csv(rows,fields));
        });
    });
    stack->addWidget(chart);stack->addWidget(table);stack->addWidget(checks(messages));
    auto setTab=[=](int n){
        stack->setCurrentIndex(n);
        link.synchronize(n);
        QString hint=n==0?"Hover for values   ·   Drag to zoom":n==1?(summary.isEmpty()?"Select a column to sort":summary):
            QString("%1 warnings   ·   %2 notes").arg(warnings.size()).arg(notes.size());
        sub->setText(hint);sub->setToolTip(hint);
    };
    tabs->setCurrentIndex(initial.isEmpty()?0:1);
    setTab(tabs->currentIndex());
    connect(tabs,&QTabBar::currentChanged,stack,setTab);
    if(requestedPhase>=0){
        if(requestedPhase<link.phasePresets.size()){
            link.preset->setCurrentIndex(link.phasePresets.at(requestedPhase));
            tabs->setCurrentIndex(0);
        }else message="No phase advance data are available for these periods.";
        requestedPhase=-1;
    }
}

// Share chart interaction, axis labels, export formats and the numerical table
// with Results. Preview data never enters a saved design or the solver cache.
std::function<void(Arr,QString)> Window::transitDisplay(QVBoxLayout *host){
    const int sectionNumber=index+1;
    auto *metrics=horizontal(nullptr,0,12);
    host->addLayout(metrics);
    auto metric=[&](QString label,QString name){
        auto *card=box();
        auto *items=vertical(card,14,5);
        items->addWidget(text(label,"muted"));
        auto *value=text("—","value");
        value->setProperty("quantity",name);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        items->addWidget(value);
        metrics->addWidget(card,1);
        return value;
    };
    auto *maximum=metric("Peak TTF","ttf");
    auto *betaPeak=metric("β at peak","beta");
    auto *voltage=metric("Voltage at peak (MV)","voltage_mv");
    auto *gradient=metric("E₀T at peak (MV/m)","e0t_mv_m");
    auto *frame=box();
    host->addWidget(frame,1);
    auto *body=vertical(frame,15,10);
    auto *bar=horizontal(nullptr,0,8);
    body->addLayout(bar);
    auto *views=new QTabBar;
    views->setObjectName("curveViews");views->setAccessibleName("Transit time factor view");
    views->setDrawBase(false);views->setExpanding(false);
    views->addTab("Plot");views->addTab("Table");
    auto *count=text("","muted");
    count->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    auto *trace=picker("Cavity quantity",150);
    trace->setObjectName("curveQuantity");
    add(trace,"TTF","ttf");
    for(auto key:{"voltage_mv","e0t_mv_m"})add(trace,axisLabel(key),key);
    auto *reset=btn("Reset","","","Reset plot zoom");
    auto *output=btn("Export","export","curveExport","Save transit curve or data");
    auto *menu=new QMenu(output);
    output->setMenu(menu);
    bar->addWidget(views);bar->addWidget(count,2);
    bar->addWidget(trace,3);bar->addWidget(reset);bar->addWidget(output);
    auto *stack=new QStackedWidget;
    body->addWidget(stack,1);
    auto *chart=new Chart;
    chart->setObjectName("curveChart");
    auto *table=new QTableView;
    table->setObjectName("curveSamples");table->setAccessibleName("Transit curve samples");
    table->setAlternatingRowColors(true);table->setShowGrid(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(ui::size+20);
    table->horizontalHeader()->setMinimumSectionSize(ui::size*10);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    auto *model=new DataModel(table);
    table->setModel(model);
    auto *notice=text("","notice");
    notice->setAlignment(Qt::AlignCenter);notice->setWordWrap(true);
    stack->addWidget(chart);stack->addWidget(table);stack->addWidget(notice);
    auto *tip=text("","muted");
    tip->setWordWrap(true);body->addWidget(tip);
    auto configure=[=]{
        if(model->rows.isEmpty())return;
        const QString y=trace->currentData().toString();
        chart->configure({quantityName(y),"profiles","beta",y,""},model->rows,{},sectionNumber,"beta",y,"");
    };
    auto view=[=](int n){
        if(model->rows.isEmpty())return;
        stack->setCurrentIndex(n);
        trace->setVisible(!n);reset->setVisible(!n);
        tip->setText(n?"Select a row to locate it on the plot.":"Dot marks the highest sample   ·   Hover for values   ·   Drag to zoom");
        if(n&&chart->selectedRow()>=0){
            table->selectRow(chart->selectedRow());
            table->scrollTo(table->currentIndex(),QAbstractItemView::PositionAtCenter);
        }else if(!n&&table->currentIndex().isValid())chart->selectRow(table->currentIndex().row());
    };
    connect(views,&QTabBar::currentChanged,frame,view);
    connect(trace,&QComboBox::currentIndexChanged,frame,configure);
    connect(reset,&QPushButton::clicked,chart,&Chart::reset);
    for(auto ext:QStringList{"csv","png","svg","pdf"}){
        auto *saveItem=menu->addAction(ext=="csv"?"All samples as CSV…":"Plot as "+ext.toUpper()+"…");
        connect(saveItem,&QAction::triggered,frame,[=]{
            action([=]{
                if(model->rows.isEmpty())return;
                auto data=ext=="csv"?ll::csv(model->rows,{"section","beta","ttf","voltage_mv","e0t_mv_m"}):chart->exportData(ext);
                save(savePath(this,"Save transit curve",QString("section-%1-transit").arg(sectionNumber),ext),data);
            });
        });
    }
    return [=](Arr rows,QString error){
        const bool ready=!rows.isEmpty();
        output->setEnabled(ready);views->setEnabled(ready);
        reset->setEnabled(ready);trace->setEnabled(ready);
        model->load(rows);
        Obj peak;
        for(auto entry:rows){
            const auto sample=entry.toObject();
            if(peak.isEmpty()||sample["ttf"].toDouble()>peak["ttf"].toDouble())peak=sample;
        }
        for(auto *label:{maximum,betaPeak,voltage,gradient}){
            auto v=peak.value(label->property("quantity").toString());
            label->setText(ready?ll::display(v,6):"—");
            label->setToolTip(ready?ll::display(v,16):"");
        }
        if(!ready){
            count->clear();tip->clear();
            notice->setText(error.isEmpty()?"Calculating transit curve…":error);
            stack->setCurrentWidget(notice);
            return;
        }
        count->setText(QString("%1 samples").arg(rows.size()));
        configure();view(views->currentIndex());
    };
}
