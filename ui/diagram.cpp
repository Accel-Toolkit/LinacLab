#include "diagram.h"
using namespace ui;
namespace {
QLinearGradient metal(double y,double h,QColor c){
    QLinearGradient g(0,y-h,0,y+h);
    g.setColorAt(0,c.darker(150));g.setColorAt(.08,c);g.setColorAt(.18,c.lighter(135));
    g.setColorAt(.32,c);g.setColorAt(.64,c.darker(135));g.setColorAt(.89,c.darker(195));
    g.setColorAt(.98,c.darker(122));return g;
}
void cylinder(QPainter &p,double x,double y,double w,double h,QColor c,double r=3){
    p.setBrush(metal(y,h,c));p.setPen(QPen(c.lighter(118),.9));
    p.drawRoundedRect(QRectF(x,y-h,w,2*h),r,r);
    if(w>10){
        p.setBrush(c.darker(162));p.drawEllipse(QRectF(x+w-r,y-h,2*r,h*2));
    }
}
void cavity(QPainter &p,QRectF r,int cells){
    const double x=r.x(),y=r.center().y(),w=r.width(),h=r.height()*.43;
    QColor copper("#f0ac60"),silver("#a2b9ce");
    cylinder(p,x,y,w,9,copper,1);
    if(w<10)return;
    double margin=w*.115;
    double pitch=(w-margin*2)/cells;
    if(pitch<3){cylinder(p,x+margin,y,w-margin*2,h,copper);return;}
    for(int i=0;i<cells;++i){
        double a=x+margin+pitch*i;
        QPainterPath cell;cell.moveTo(a,y-8);
        cell.cubicTo(a+pitch*.07,y-8,a+pitch*.04,y-h,a+pitch*.50,y-h);
        cell.cubicTo(a+pitch*.96,y-h,a+pitch*.93,y-8,a+pitch,y-8);
        cell.lineTo(a+pitch,y+8);
        cell.cubicTo(a+pitch*.93,y+8,a+pitch*.96,y+h,a+pitch*.5,y+h);
        cell.cubicTo(a+pitch*.04,y+h,a+pitch*.07,y+8,a,y+8);cell.closeSubpath();
        p.setBrush(metal(y,h,copper));p.setPen(QPen(QColor("#ffe3ab"),1));p.drawPath(cell);
        p.save();p.setClipPath(cell);
        QLinearGradient sides(a,0,a+pitch,0);
        sides.setColorAt(0,QColor("#90401c03"));sides.setColorAt(.26,QColor("#24ffffff"));
        sides.setColorAt(.51,QColor("#00ffffff"));sides.setColorAt(.96,QColor("#8845280f"));
        p.fillPath(cell,sides);
        if(pitch>8){
            p.setPen(QPen(QColor("#8258280c"),2));p.drawLine(QPointF(a+pitch*.5,y-h),QPointF(a+pitch*.5,y+h));
            p.setPen(QPen(QColor("#aaffecb8"),1));p.drawLine(QPointF(a+pitch*.5+1.5,y-h),QPointF(a+pitch*.5+1.5,y+h));
        }
        p.restore();
    }
    for(double edge:{x+1,x+w-5})cylinder(p,edge,y,4,15,silver,1);
}
QColor focusingColor(const ll::Element &e,const Obj &f){
    if(e.name=="SOL")return QColor("#b39cf6");
    bool positive=(e.name=="Q1")!=f["reverse"].toBool();
    if(f["mode"]=="fixed")positive=f[e.name=="Q1"?"quad1_tm":"quad2_tm"].toDouble()>0;
    return positive?QColor("#59a9f5"):QColor("#e6728c");
}
void magnet(QPainter &p,QRectF r,QColor c,bool sol){
    double x=r.x(),w=r.width(),y=r.center().y(),h=r.height()*.48;
    if(w<7){p.fillRect(r,c);return;}
    cylinder(p,x,y,w,h,c,std::min(w/8,5.));
    if(w<19)return;
    if(sol){
        for(double i=x+5;i<x+w-4;i+=4){
            p.setPen(QPen(c.darker(175),2));p.drawLine(QPointF(i,y-h+2),QPointF(i,y+h-2));
        }
    }else{
        for(int j:{-1,1}){
            QRectF cap(x+w*.12,y+j*h*.62-h*.23,w*.76,h*.46);
            p.setPen(QPen(c.lighter(125),1));p.setBrush(c.darker(155));p.drawRoundedRect(cap,2,2);
            cap.adjust(3,2,-3,-2);p.setBrush(metal(cap.center().y(),cap.height()*.5,c));p.drawRoundedRect(cap,2,2);
            for(int k=1;k<6;++k){
                double a=cap.left()+cap.width()*k/6;
                p.setPen(QPen(c.darker(155),1));p.drawLine(QPointF(a,cap.top()),QPointF(a,cap.bottom()));
            }
        }
    }
    cylinder(p,x+1,y,3,h,QColor("#97b1cb"),1);
    cylinder(p,x+w-4,y,3,h,QColor("#97b1cb"),1);
    p.setPen(QPen(c.lighter(113),1));p.setBrush(QColor("#162636"));p.drawEllipse(QRectF(x+w-3,y-8,6,16));
}
}
Diagram::Diagram(Obj s){
    setMouseTracking(true);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    setAccessibleName("Lattice schematic, in beam order");setSection(s);
}
void Diagram::setSection(Obj s){
    setView(s,Cycle,0,0);
}
Diagram::Layout Diagram::build(const Obj &s,Scope view,int unit,int periods){
    Layout out;
    const int cycle=qMax(1,int(s["cavity_pattern"].toArray().size()));
    const bool inside=s["in_module"].toBool();
    const int group=inside?s["periods_per_module"].toInt(1):1;
    if(group<1||group>16||cycle>16||s["modules"].toInt()<1||s["modules"].toInt()>8||
       s["cells"].toInt(2)<1||s["cells"].toInt(2)>12)ll::fail("Check module and cavity counts");
    out.fieldLength=ll::fieldFor(s).length;
    const int perPeriod=ll::modulesPerPeriod(s);
    int count=1;
    if(view==Period)out.firstPeriod=unit;
    if(view==Cycle)count=cycle;
    if(view==Section)count=periods;
    if(view==Cryomodule){
        out.firstPeriod=inside?unit*group:unit/perPeriod;
        count=group;
    }
    if(count<1||count>1024||out.firstPeriod<0||out.firstPeriod+count>1024)ll::fail("Check period count");
    if(view==Section && (count%group || ll::cavityCount(s,count)>1024))ll::fail("Check the section length and grouping");
    out.firstCavity=ll::cavityCount(s,out.firstPeriod);
    if(view==Cryomodule && !inside)
        out.firstCavity+=(unit%perPeriod)*ll::periodSection(s,out.firstPeriod)["cavities"].toInt();
    for(int i=out.firstPeriod;i<out.firstPeriod+count;++i){
        auto elements=ll::components(ll::periodSection(s,i),out.fieldLength);
        for(auto &e:elements){
            e.module=inside?i/group:i*perPeriod+e.module;
            // An external focusing period can include several cold modules,
            // magnets and warm gaps. Only one cold span belongs to this view.
            if(view==Cryomodule && !inside && (e.module!=unit || (e.name!="RF" && e.name!="cold")))continue;
            if(e.length<0)ll::fail("Lengths must be positive");
            out.length+=e.length;
            if(e.name=="RF")++out.cavities;
            if(e.name=="SOL")++out.solenoids;
            out.items.append(e);
            out.itemPeriods.append(i+1);
        }
        out.periodEnds.append(out.length);
    }
    if(view==Section && s["tail_m"].toDouble()>0){
        const double tail=s["tail_m"].toDouble();
        out.items.append({"warm",tail,ll::focusing(s)["aperture_m"].toDouble(),-1,"tail"});
        out.itemPeriods.append(0);
        out.length+=tail;
    }
    if(!(out.length>0)||!out.cavities)ll::fail("Check field length and cavity count");
    out.modules=view==Section?(count/group)*perPeriod:0;
    return out;
}
void Diagram::setView(const Obj s,Scope view,int unit,int periods){
    section=s;spans.clear();hits.clear();issue.clear();hovered=-1;unsetCursor();
    scope=view;setFocusPolicy(Qt::NoFocus);
    try{
        line=build(s,view,unit,periods);
        const int count=int(line.periodEnds.size()),cavities=line.cavities,solenoids=line.solenoids;
        const double length=line.length;
        if(view==Period)
            summary=QString::number(cavities)+(cavities==1?" cavity":" cavities")+"   ·   "+fmt(length)+" m per period";
        else if(view==Cycle && count==1)
            summary=fmt(length)+" m per period     ·     "+fmt(ll::moduleLength(s,line.fieldLength))+" m per cryomodule";
        else{
            QStringList parts;
            if(view==Section){
                const int modules=line.modules;
                parts<<QString::number(modules)+(modules==1?" module":" modules");
            }
            if(count>1)parts<<QString::number(count)+" periods";
            parts<<QString::number(cavities)+(cavities==1?" cavity":" cavities");
            if(solenoids && view==Cryomodule)parts<<QString::number(solenoids)+(solenoids==1?" solenoid":" solenoids");
            parts<<fmt(length)+" m";
            summary=parts.join("   ·   ");
        }
    }catch(const std::exception &e){issue=QString::fromUtf8(e.what());summary="Check geometry";line={};}
    setMinimumHeight(ui::size*6+70+(line.periodEnds.size()>1?ui::size+20:0));
    setAccessibleDescription(summary);update();
}
int Diagram::hitAt(QPointF position)const{
    for(int i=0;i<hits.size();++i)if(hits.at(i).contains(position))return i;
    return -1;
}
void Diagram::keyPressEvent(QKeyEvent *e){
    if(scope==Structure && !spans.isEmpty()){
        if(e->key()==Qt::Key_Down || e->key()==Qt::Key_Up){
            selectedSection=qBound(0,selectedSection+(e->key()==Qt::Key_Up?-1:1),int(spans.size())-1);
            for(auto *w=parentWidget();w;w=w->parentWidget()){
                if(auto *area=qobject_cast<QScrollArea*>(w);area && selectedSection<hits.size()){
                    const auto pos=mapTo(area->widget(),hits.at(selectedSection).center().toPoint());
                    area->ensureVisible(pos.x(),pos.y(),10,int(hits.at(selectedSection).height()/2)+6);break;
                }
            }
            update();return;
        }
        if((e->key()==Qt::Key_Return || e->key()==Qt::Key_Space) && openSection){
            openSection(selectedSection);return;
        }
    }
    QWidget::keyPressEvent(e);
}
QString Diagram::description(int n)const{
    if(scope==Structure){
        const auto &s=spans.at(n);
        const QString count=QString::number(s.line.periodEnds.size())+(s.line.periodEnds.size()==1?" period":" periods");
        return QString("%1    ·    %2 – %3 m    ·    %4\nOpen full section")
            .arg(s.name,fmt(s.start),fmt(s.start+s.line.length),count);
    }
    auto e=line.items.at(n);QString name=e.name;
    if(name=="RF")name="RF cavity";else if(name=="SOL")name="Solenoid";else if(name.startsWith('Q'))name="Quadrupole "+name;else name+=" drift";
    if(e.module<0)name="Section tail";
    else{
        if(e.name=="RF"){
            int number=line.firstCavity+1;
            for(int j=0;j<n;++j)if(line.items.at(j).name=="RF")++number;
            name+=" "+QString::number(number);
        }
        const bool cold=e.name=="RF"||e.name=="cold"||section["in_module"].toBool();
        if(cold)name=QString("CM %1    ·    ").arg(e.module+1)+name;
        name=QString("Period %1    ·    ").arg(line.itemPeriods.at(n))+name;
    }
    return name+"    "+fmt(e.length*1000,2)+" mm    ·    Bore radius "+fmt(e.aperture*1000,2)+" mm";
}
void Diagram::mouseMoveEvent(QMouseEvent *e){
    int selected=hitAt(e->position());
    if(selected!=hovered){
        hovered=selected;update();
        if(hovered<0){unsetCursor();QToolTip::hideText();}
        else{setCursor(Qt::PointingHandCursor);QToolTip::showText(e->globalPosition().toPoint(),description(hovered),this);}
    }
}
void Diagram::mousePressEvent(QMouseEvent *event){
    if(event->button()!=Qt::LeftButton)return;
    const int n=hitAt(event->position());
    if(n<0)return;
    if(scope==Structure){if(openSection)openSection(n);}
    else if(navigate)navigate(line.items.at(n).name);
}
void Diagram::leaveEvent(QEvent*){hovered=-1;unsetCursor();QToolTip::hideText();update();}
void Diagram::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    const auto &items=line.items;
    const auto &periodEnds=line.periodEnds;
    const auto length=line.length;
    const int firstCavity=line.firstCavity,firstPeriod=line.firstPeriod;
    const double top=periodEnds.size()>1?ui::size+20:0;
    const double W=width(), H=height(), L=58, R=W-L, y=top+(H-top)*.48, h=qMin(61.,(H-top)*.245);
    QPainterPath bg;bg.addRoundedRect(rect(),9,9);p.setClipPath(bg);
    QLinearGradient g(0,0,0,H);g.setColorAt(0,col("#0c1624","#eff5fc"));g.setColorAt(.5,col("#122439","#e3edf9"));g.setColorAt(1,col("#0e1929","#f5f9ff"));
    p.fillPath(bg,g);p.setPen(QPen(col("#182839","#dae6f1"),.75));
    for(int i=0;i<W;i+=24)p.drawLine(i,0,i,H);
    for(int i=0;i<H;i+=24)p.drawLine(0,i,W,i);
    p.setFont(ui::font(-1,QFont::Medium));p.setPen(dim());
    if(!issue.isEmpty()){p.drawText(rect().adjusted(15,10,-15,-10),Qt::AlignCenter|Qt::TextWordWrap,issue);return;}
    if(scope==Structure){paintStructure(p);return;}
    if(periodEnds.size()>1){
        double start=0;
        for(int i=0;i<periodEnds.size();++i){
            const double end=periodEnds.at(i),a=L+(R-L)*start/length,b=L+(R-L)*end/length;
            if(i){
                p.setPen(QPen(col("#568495","#6592a5"),1,Qt::DashLine));
                p.drawLine(QPointF(a,8),QPointF(a,H-42));
            }
            const QString shortName=QString("P%1").arg(firstPeriod+i+1);
            QString title=shortName+"   ·   "+fmt(end-start)+" m";
            if(p.fontMetrics().horizontalAdvance(title)>b-a-10)title=shortName;
            if(p.fontMetrics().horizontalAdvance(title)<=b-a-6){
                p.setPen(aqua());p.drawText(QRectF(a,4,b-a,top-4),Qt::AlignCenter,title);
            }
            start=end;
        }
    }
    hits.clear();double pos=L;
    QMap<int,QPair<double,double>> cryo;
    for(int i=0;i<items.size();++i){
        auto e=items[i];double dx=(R-L)*e.length/length;
        hits<<QRectF(pos,y-h,dx,2*h);
        if(e.module>=0 && (e.name=="RF"||e.name=="cold"||section["in_module"].toBool())){
            if(!cryo.contains(e.module))cryo[e.module]={pos,pos+dx};
            cryo[e.module].second=pos+dx;
        }
        pos+=dx;
    }
    for(auto it=cryo.cbegin();it!=cryo.cend();++it){
        auto [a,b]=it.value();QRectF r(a,y-h-4,b-a,2*h+8);
        if(b-a<9){p.fillRect(r,col("#4d8e9c","#5998a7"));continue;}
        p.setPen(QPen(col("#4d8e9c","#5998a7"),1.2));p.setBrush(col("#242daba1","#19498ba1"));p.drawRoundedRect(r,10,10);
        if(b-a>22){p.setPen(QPen(col("#5597d9de","#35498ba1"),2));p.drawLine(QPointF(a+10,r.top()+4),QPointF(b-10,r.top()+4));}
        for(double x:{a,b})cylinder(p,x-2,y,4,h,QColor("#6c97ac"),1);
        if(cryo.size()>1){
            const auto tag=QString("CM %1").arg(it.key()+1);
            if(p.fontMetrics().horizontalAdvance(tag)<b-a-8 && r.bottom()+ui::size+4<H-40){
                p.setPen(aqua());p.drawText(QRectF(a,r.bottom()+2,b-a,ui::size+2),Qt::AlignCenter,tag);
            }
        }
    }
    cylinder(p,L-22,y,R-L+35,6,QColor("#718da6"),1);
    int rf=firstCavity,q=0;
    auto f=ll::focusing(section);
    // Keep the cavity sequence readable in a section overview. Shorten
    // labels consistently across the row before hiding individual labels.
    double minPitch=W,rfPitch=W,prev=-W,prevRF=-W;
    for(int i=0;i<items.size();++i){
        const auto &e=items.at(i);
        if(e.name=="cold" || e.name=="warm")continue;
        const double x=hits.at(i).center().x();
        minPitch=qMin(minPitch,x-prev);prev=x;
        if(e.name=="RF"){rfPitch=qMin(rfPitch,x-prevRF);prevRF=x;}
    }
    const auto fm=p.fontMetrics();
    const int labelWidth=fm.horizontalAdvance("CAV 00");
    const bool compactRF=rfPitch<labelWidth+10;
    const bool compactSol=minPitch<(labelWidth+fm.horizontalAdvance("SOL"))*.5+12;
    const bool showMagnets=minPitch>=(compactRF?fm.horizontalAdvance("00"):labelWidth)*.5+fm.horizontalAdvance("S")*.5+5;
    double rightText=0;
    for(int i=0;i<hits.size();++i){
        auto r=hits[i];auto e=items[i];QString label;QColor c;
        if(e.name=="RF"){
            label=QString(compactRF?"%1":"CAV %1").arg(++rf,2,10,QChar('0'));c=orange();
            cavity(p,r,section["cells"].toInt(2));
        }else if(e.name=="SOL"||e.name.startsWith('Q')){
            bool sol=e.name=="SOL";

            label=sol?(compactSol?"S":"SOL"):QString("Q%1").arg(++q);
            c=focusingColor(e,f);
            magnet(p,r,c,sol);if(!dark)c=c.darker(175);
            if(!showMagnets)continue;
        }else continue;
        double center=r.center().x(),tw=p.fontMetrics().horizontalAdvance(label)+(compactRF||compactSol?4:12);
        if(center-tw/2>rightText&&center+tw/2<W-6){
            p.setPen(c);p.drawText(QRectF(center-tw/2,top+4,tw,y-h-16-top),Qt::AlignCenter,label);
            rightText=center+tw/2;
            p.drawLine(QPointF(center,y-h-12),QPointF(center,y-h-6));
        }
    }
    p.setPen(QPen(QColor("#570dfed7"),6));p.drawLine(QPointF(17,y),QPointF(W-21,y));
    p.setPen(QPen(QColor("#95ffec"),1.7));p.drawLine(QPointF(17,y),QPointF(W-21,y));
    p.setPen(Qt::NoPen);p.setBrush(aqua());p.drawPolygon(QPolygonF{{W-12,y},{W-27,y-7},{W-27,y+7}});
    if(hovered>=0&&hovered<hits.size()){
        p.setPen(QPen(aqua(),2));p.setBrush(QColor("#1361e3cc"));p.drawRoundedRect(hits.at(hovered).adjusted(-2,-7,2,7),5,5);
    }
    int intervals=qBound(2,int((R-L)/125.),10);
    p.setPen(QPen(col("#4c6784","#8ca7c2"),1));p.drawLine(QPointF(L,H-32),QPointF(R,H-32));
    p.setFont(ui::font(-1));
    for(int i=0;i<=intervals*5;++i){
        double x=L+(R-L)*i/(intervals*5);
        p.setPen(dim());p.drawLine(QPointF(x,H-32),QPointF(x,H-(i%5?36:40)));
        if(!(i%5))p.drawText(QRectF(x-55,H-30,110,28),Qt::AlignCenter,fmt(length*i/(intervals*5),length>9?1:2)+" m");
    }
}

namespace {
QString countLabel(int n,const char *singular,const char *plural){
    return QString::number(n)+" "+(n==1?singular:plural);
}
int mapHeight(){return 4*ui::size+72;}
}

void Diagram::setStructure(const Arr &sections,const QVector<int> &periods,int selected){
    scope=Structure;spans.clear();hits.clear();issue.clear();line={};hovered=-1;
    unsetCursor();setFocusPolicy(Qt::StrongFocus);selectedSection=selected;totalLength=0;
    int modules=0,cavities=0,totalPeriods=0;
    QStringList details;
    try{
        if(sections.isEmpty() || periods.size()!=sections.size())ll::fail("Check the section counts");
        for(int i=0;i<sections.size();++i){
            const auto s=sections.at(i).toObject();
            auto layout=build(s,Section,0,periods.at(i));
            totalPeriods+=periods.at(i);
            modules+=layout.modules;
            cavities+=layout.cavities;
            if(cavities>1024)ll::fail("The structure exceeds 1024 cavities");
            const QString name=s["name"].toString();
            details<<name+", "+countLabel(layout.modules,"module","modules")+", "+countLabel(layout.cavities,"cavity","cavities");
            spans.append({name,ll::focusing(s),s["cells"].toInt(2),s["in_module"].toBool(),totalLength,std::move(layout)});
            totalLength+=spans.last().line.length;
        }
        summary=QStringList{countLabel(int(sections.size()),"section","sections"),countLabel(modules,"module","modules"),
            countLabel(totalPeriods,"period","periods"),countLabel(cavities,"cavity","cavities"),fmt(totalLength)+" m"}.join("   ·   ");
    }catch(const std::exception &e){
        issue=QString("Section %1 — %2").arg(spans.size()+1).arg(QString::fromUtf8(e.what()));
        summary="Check geometry";spans.clear();details.clear();
    }
    setAccessibleDescription(summary+". "+details.join(". ")+". Use Up or Down to select a section and Return to open it.");
    setMinimumHeight(mapHeight()+int(spans.size())*(ui::size*2+34)+10);
    update();
}

void Diagram::paintStructure(QPainter &p){
    const double W=width(),H=height(),top=mapHeight();
    const double left=3*ui::size+12,right=W-left,scale=(right-left)/totalLength;
    const double mid=ui::size+32;
    const auto small=ui::font(-1,QFont::Medium),label=ui::font(0,QFont::DemiBold);
    const QFontMetrics fm(small);
    const auto teal=col("#71cecb","#176e7d");
    const auto steel=col("#85aed8","#285e97");
    hits.clear();

    // The upper line has one longitudinal scale, including inter-module gaps
    // and tails. The rows below independently expand each section to fit.
    p.setPen(QPen(col("#7394b2","#62849e"),4));p.drawLine(QPointF(left-16,mid),QPointF(right+16,mid));
    double lastText=0;
    for(int i=0;i<spans.size();++i){
        const auto &span=spans.at(i);
        const double a=left+span.start*scale,b=a+span.line.length*scale;
        const auto tint=i==selectedSection?aqua():(i%2?steel:teal);
        p.setPen(QPen(tint,1));p.setBrush(col("#162e44","#ddebf3"));
        p.drawRect(QRectF(a,mid-16,b-a,32));
        p.setFont(label);
        const double tw=p.fontMetrics().horizontalAdvance(span.name)+8;
        // Keep labels for short neighbouring sections legible at large type.
        const double x=qMax((a+b-tw)*.5,lastText+4);
        if(x<b && x+tw<W-3){
            p.drawText(QRectF(x,4,tw,mid-23),Qt::AlignCenter,span.name);lastText=x+tw;
        }
        double pos=a;
        for(const auto &e:span.line.items){
            const double w=e.length*scale;
            if(e.name=="RF")p.fillRect(QRectF(pos,mid-9,w,18),orange());
            else if(e.name=="SOL" || e.name.startsWith('Q'))
                p.fillRect(QRectF(pos,mid-13,w,26),focusingColor(e,span.focus));
            pos+=w;
        }
    }
    p.setPen(QPen(aqua(),1.2));p.drawLine(QPointF(left-22,mid),QPointF(right+22,mid));
    p.setBrush(aqua());p.drawPolygon(QPolygonF{{right+26,mid},{right+16,mid-5},{right+16,mid+5}});
    p.setFont(small);p.setPen(dim());
    const int intervals=qBound(2,int((right-left)/qMax(112,fm.horizontalAdvance(fmt(totalLength,2)+" m")+20)),12);
    for(int j=0;j<=5*intervals;++j){
        const double x=left+(right-left)*j/(5*intervals);
        p.drawLine(QPointF(x,mid+19),QPointF(x,mid+(j%5?23:27)));
        if(j%5==0){
            const QString t=fmt(totalLength*j/(5*intervals),totalLength<10?2:1)+" m";
            const double tw=fm.horizontalAdvance(t)+4;
            p.drawText(QRectF(qBound(2.,x-tw*.5,W-tw-2),mid+28,tw,ui::size+6),Qt::AlignCenter,t);
        }
    }
    const double rowHeight=(H-top-8)/spans.size();
    const double L=qMin(W*.28,ui::size*10.0+40),R=W-qMin(W*.24,ui::size*7.5+64);
    p.setFont(small);p.setPen(dim());
    p.drawText(QRectF(22,top-ui::size-10,L-22,ui::size+6),Qt::AlignVCenter,"Section");
    p.drawText(QRectF(L,top-ui::size-10,R-L,ui::size+6),Qt::AlignVCenter,"Each section expanded to fit");
    p.drawText(QRectF(R+8,top-ui::size-10,W-R-58,ui::size+6),Qt::AlignRight|Qt::AlignVCenter,"Inventory");
    for(int i=0;i<spans.size();++i){
        const auto &span=spans.at(i);
        const auto &layout=span.line;
        const double y=top+(i+.5)*rowHeight,h=qMin(40.,.34*rowHeight);
        const QRectF row(7,y-rowHeight*.5+3,W-14,rowHeight-6);
        hits.append(row);
        const bool active=selectedSection==i;
        p.setPen(QPen(active?(hasFocus()?blue():aqua()):i==hovered?blue():ui::line(),active&&hasFocus()?2:1));
        p.setBrush(i==hovered?col("#203c55","#e5effe"):active?col("#163345","#d9f3f4"):col("#101e2e","#f7fbff"));
        p.drawRoundedRect(row,8,8);
        const double th=ui::size+6;
        p.setPen(active?aqua():ink());p.setFont(ui::font(2,QFont::DemiBold));
        p.drawText(QRectF(22,y-th,L-44,th),Qt::AlignVCenter,p.fontMetrics().elidedText(span.name,Qt::ElideRight,int(L-45)));
        p.setFont(small);p.setPen(dim());
        auto distance=fmt(span.start,2)+" – "+fmt(span.start+layout.length,2)+" m";
        if(fm.horizontalAdvance(distance)>L-44)distance=fmt(layout.length,2)+" m";
        p.drawText(QRectF(22,y,L-44,th),Qt::AlignVCenter|Qt::TextSingleLine,distance);
        p.setFont(label);p.setPen(ink());
        p.drawText(QRectF(R+8,y-th,W-R-58,th),Qt::AlignRight|Qt::AlignVCenter,countLabel(layout.cavities,"cavity","cavities"));
        p.setFont(small);p.setPen(dim());
        p.drawText(QRectF(R+8,y,W-R-58,th),Qt::AlignRight|Qt::AlignVCenter,countLabel(layout.modules,"module","modules"));
        p.setPen(QPen(active?aqua():dim(),2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{W-31,y-5},{W-26,y},{W-31,y+5}});

        const double sx=(R-L)/layout.length;
        double pos=L;
        QVector<QPair<double,double>> modules(layout.modules,{R,L});
        for(const auto &e:layout.items){
            const double w=sx*e.length;
            if(e.module>=0 && (span.internal||e.name=="RF"||e.name=="cold")){
                auto &cm=modules[e.module];
                cm.first=qMin(cm.first,pos);cm.second=pos+w;
            }
            pos+=w;
        }
        p.setPen(QPen(col("#559bad","#367884"),1));p.setBrush(col("#1b3949","#dcedf1"));
        for(auto [a,b]:modules){
            if(b-a>4)p.drawRoundedRect(QRectF(a+.8,y-h,b-a-1.6,h*2),qMin(h*.24,6.),qMin(h*.24,6.));
            else if(b>a)p.fillRect(QRectF(a,y-h,b-a,h*2),teal);
        }
        cylinder(p,L-10,y,R-L+16,3,QColor("#708ea2"),1);
        pos=L;
        for(const auto &e:layout.items){
            const double w=sx*e.length;
            const QRectF r(pos,y-h*.86,w,h*1.72);
            if(e.name=="RF"){
                if(w>=24 && h>=22)cavity(p,r,span.cells);
                else{
                    const double pad=qMin(1.5,w*.1);
                    p.setPen(Qt::NoPen);p.setBrush(metal(y,.72*h,QColor("#f0ac60")));
                    p.drawRoundedRect(QRectF(pos+pad,y-.72*h,w-2*pad,1.44*h),qMin(4.,w*.33),h*.36);
                }
            }else if(e.name=="SOL"||e.name.startsWith('Q')){
                magnet(p,r,focusingColor(e,span.focus),e.name=="SOL");
            }
            pos+=w;
        }
        p.setPen(QPen(aqua(),1.3));p.drawLine(QPointF(L-13,y),QPointF(R+11,y));
        p.setBrush(aqua());p.drawPolygon(QPolygonF{{R+15,y},{R+7,y-4},{R+7,y+4}});
    }
}
