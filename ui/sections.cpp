#include "window.h"
#include <numeric>
using namespace ui;

namespace {
QString cavityCounts(const Obj &s){
    QStringList counts;
    for(const auto &n:s["cavity_pattern"].toArray())counts.append(QString::number(n.toInt()));
    return counts.isEmpty()?val(s["cavities"]):counts.join("-");
}

Arr parseCounts(const QString &input){
    static const QRegularExpression separator(R"(\s*[,;–—−-]\s*|\s+)");
    const auto fields=input.trimmed().split(separator,Qt::KeepEmptyParts);
    if(fields.size()>16)return {};
    Arr counts;
    for(const auto &field:fields){
        const int n=field.toInt();
        if(n<1||n>16||field.startsWith('+'))return {};
        counts.append(n);
    }
    return counts;
}
}

QVector<int> Window::installedPeriods()const{
    const auto sections=project.value("sections").toArray(),solved=result.value("sections").toArray();
    const bool fresh=computed==project && solved.size()==sections.size();
    QVector<int> periods;
    for(int i=0;i<sections.size();++i){
        const int n=fresh?solved.at(i)["periods"].toInt():sections.at(i)["period_count"].toInt();
        periods.append(n>0 && n<=1024?n:0);
    }
    return periods;
}

void Window::switchDiagram(Diagram::Scope next){
    if(ctx)return;
    const auto counts=installedPeriods();
    if((next==Diagram::Structure && counts.contains(0)) || (next==Diagram::Section && !counts.at(index))){
        syncDiagram();
        start(next==Diagram::Structure?"structure":"layout");
        return;
    }
    // Stay on the same physical unit when moving between the two detail views.
    const auto s=section();
    const int group=s["in_module"].toBool()?qBound(1,s["periods_per_module"].toInt(1),16):1;
    const int perPeriod=qBound(1,s["modules"].toInt(1),8)*(ll::focusing(s)["kind"]=="fodo"?2:1);
    if(diagramScope==Diagram::Period && next==Diagram::Cryomodule)unitIndex=unitIndex/group*perPeriod;
    else if(diagramScope==Diagram::Cryomodule && next==Diagram::Period)unitIndex=unitIndex/perPeriod*group;
    else if(next!=diagramScope)unitIndex=0;
    diagramScope=next;
    syncDiagram();updateState();
}

void Window::syncDiagram(){
    if(!diagram || !layoutScope || !layoutUnit || !geometryLabel)return;
    const auto s=section();
    const int cycle=qMax(1,int(s["cavity_pattern"].toArray().size()));
    const bool inside=s["in_module"].toBool();
    const int group=inside?qBound(1,s["periods_per_module"].toInt(1),16):1;
    const auto counts=installedPeriods();
    const int periods=counts.at(index);
    // Before synthesis, expose each distinct template, including patterns
    // that wrap in the middle of a cryomodule. Never infer installed counts.
    const int span=periods?periods:std::lcm(cycle,group);
    const int perPeriod=qBound(1,s["modules"].toInt(1),8)*(ll::focusing(s)["kind"]=="fodo"?2:1);
    const int modules=inside?span/group:span*perPeriod;
    if(layoutSection<0 || (layoutSection!=index && diagramScope!=Diagram::Structure) ||
       (diagramScope==Diagram::Structure && counts.contains(0)) ||
       (diagramScope==Diagram::Section && !periods) || (diagramScope==Diagram::Cycle && cycle==1)){
        unitIndex=0;
        diagramScope=inside && group>1?Diagram::Cryomodule:cycle>1?Diagram::Cycle:Diagram::Period;
    }
    layoutSection=index;
    const QSignalBlocker blockScope(layoutScope),blockUnit(layoutUnit);
    layoutScope->setTabVisible(Diagram::Cycle,cycle>1);
    layoutScope->setTabToolTip(Diagram::Section,periods?"Show every module in the selected section":
        "Calculate the installed periods and show this section");
    layoutScope->setTabToolTip(Diagram::Structure,counts.contains(0)?"Calculate the design and show all sections together":
        "Show the entire linac from entrance to exit");
    layoutScope->setCurrentIndex(diagramScope);
    const bool cryo=diagramScope==Diagram::Cryomodule;
    const int options=cryo?qBound(1,modules,1024):diagramScope==Diagram::Period?span:1;
    unitIndex=qBound(0,unitIndex,options-1);
    layoutUnit->clear();
    layoutUnit->setAccessibleName(cryo?"Cryomodule number":"Period number");
    layoutUnit->setToolTip(periods?"Numbered from the section entrance":"Positions in the repeating layout before the design is run");
    if(options>1)for(int i=0;i<options;i++)
        layoutUnit->addItem(QString(cryo?"CM %1":"P%1").arg(i+1));
    layoutUnit->setVisible(options>1);
    layoutUnit->setCurrentIndex(unitIndex);
    const bool entire=diagramScope==Diagram::Structure;
    sectionControls->setVisible(!entire);
    if(entire)diagram->setStructure(project["sections"].toArray(),counts,index);
    else diagram->setView(s,diagramScope,unitIndex,periods);
    geometryLabel->setText(diagram->summary);geometryLabel->setToolTip(diagram->summary);
}

void Window::buildSections(QVBoxLayout *host) {
    const auto s=section(),f=ll::focusing(s);
    const bool inside=s["in_module"].toBool(),sol=f["kind"]=="solenoid",fodo=f["kind"]=="fodo";
    const int cycle=int(s["cavity_pattern"].toArray().size());
    auto periodMultiple=[this,s,cycle](QVBoxLayout *body){
        const int group=s["periods_per_module"].toInt(1);
        if(cycle<=1||group<1||group>16){
            field(body,"Period multiple","period_multiple","",group);
            return;
        }
        auto *row=horizontal(nullptr);body->addLayout(row);
        auto *l=text("Period multiple");row->addWidget(l);row->addStretch();
        auto *repeat=new QComboBox;
        repeat->setObjectName("period_multiple");repeat->setAccessibleName(l->text());l->setBuddy(repeat);
        repeat->setToolTip("The section can end after a multiple of this many periods. Choose a full cycle to keep the pattern intact.");
        const int current=s["period_multiple"].toInt(group);
        for(int n=group;n<=16;n+=group){
            QString description=QString::number(n);
            if(n==1)description+="   ·   Any period";
            if(n==cycle)description+="   ·   Full cycle";
            else if(n%cycle==0)description+=QString("   ·   %1 cycles").arg(n/cycle);
            repeat->addItem(description,n);
        }
        if(repeat->findData(current)<0)repeat->insertItem(0,QString::number(current)+"   ·   Check grouping",current);
        repeat->setCurrentIndex(repeat->findData(current));row->addWidget(repeat);
        connect(repeat,&QComboBox::activated,this,[this,repeat](int){setValue("period_multiple",repeat->currentData().toInt(),true);});
    };
    auto *panel=box();auto *v=vertical(panel,14,10);host->addWidget(panel,1);
    auto *head=horizontal(nullptr);v->addLayout(head);
    diagram=new Diagram(s);
    auto *caption=text("View","muted");head->addWidget(caption);
    layoutScope=new QTabBar;layoutScope->setObjectName("layoutScope");
    layoutScope->setAccessibleName("Schematic view");caption->setBuddy(layoutScope);
    layoutScope->setExpanding(false);layoutScope->setDrawBase(false);layoutScope->setUsesScrollButtons(true);
    layoutScope->setFocusPolicy(Qt::StrongFocus);
    // Tab positions follow Diagram::Scope. Hidden cycle tabs keep the same index.
    for(auto label:{"Period","Cryomodule","Full cycle","Full section","Entire structure"})layoutScope->addTab(label);
    layoutScope->setTabToolTip(Diagram::Period,"Show one focusing period");
    layoutScope->setTabToolTip(Diagram::Cryomodule,"Show one complete cold assembly");
    layoutScope->setTabToolTip(Diagram::Cycle,"Show the repeating cavity pattern");
    layoutUnit=new QComboBox;layoutUnit->setObjectName("layoutUnit");
    layoutUnit->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    head->addWidget(layoutScope);head->addWidget(layoutUnit);
    geometryLabel=text("","muted");geometryLabel->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    geometryLabel->setWordWrap(true);
    head->addWidget(geometryLabel,1);
    v->addWidget(diagram,1);
    sectionControls=new QWidget;
    auto *controls=vertical(sectionControls,0,10);
    host->addWidget(sectionControls);
    auto *editing=horizontal(nullptr);controls->addLayout(editing);
    syncDiagram();
    connect(layoutScope,&QTabBar::currentChanged,this,[this](int n){
        if(!layoutScope || sender()!=layoutScope || n<0 || ctx)return;
        switchDiagram(static_cast<Diagram::Scope>(n));
    });
    connect(layoutUnit,&QComboBox::currentIndexChanged,this,[this](int n){
        if(!layoutUnit || sender()!=layoutUnit || n<0)return;
        unitIndex=n;syncDiagram();
    });
    for(int i=0;i<2;i++) {
        auto *b=btn(i?"Spacing && placement":"Structure",i?"ruler":"layout");b->setCheckable(true);b->setChecked(i==geometry);
        editing->addWidget(b);connect(b,&QPushButton::clicked,this,[this,i]{geometry=i;queue();});
    }
    editing->addStretch();
    diagram->openSection=[this](int i){
        if(ctx||i<0||i>=project["sections"].toArray().size())return;
        index=layoutSection=i;unitIndex=0;diagramScope=Diagram::Section;queue();
    };
    diagram->navigate=[this](QString item){
        if(item=="RF"){rfPage=0;choosePage(2);return;}
        auto drift=item=="warm"||item=="cold";
        geometry=drift?1:0;queue();
        QString key=drift?(item=="warm"?"magnet_to_module_m":"gap_m"):"focusing.length_m";
        QTimer::singleShot(0,this,[this,key]{if(auto *w=central->findChild<QLineEdit*>(key)){w->setFocus();w->selectAll();}});
    };
    auto *line=horizontal(nullptr,0,16);controls->addLayout(line);
    if(!geometry){
        auto *a=card(line,"Accelerating section","bolt");
        field(a,"Name","name");
        field(a,"Target energy","target_mev","MeV");
        field(a,"Frequency","frequency_mhz","MHz");
        field(a,"Geometric β","beta_g");
        field(a,"Gradient","gradient_mv_m","MV/m");
        auto *b=card(line,"Lattice structure","layout");
        select(b,"Lattice","focusing.kind","doublet=Doublet|triplet=Triplet|fodo=FODO|solenoid=Solenoid","doublet",[this](QString k){
            auto next=section(),focus=next["focusing"].toObject();focus["kind"]=k;next["focusing"]=focus;
            if(k=="triplet"||k=="fodo"){next.remove("in_module");next.remove("periods_per_module");}
            setSection(next,true);
        });
        if(inside)field(b,"Periods / module","periods_per_module","",1);
        else field(b,fodo?"Modules / half period":"Modules / period","modules");
        auto *counts=horizontal(nullptr,0,6);b->addLayout(counts);
        auto *label=text(inside?"Cavities / period":"Cavities / module");
        auto *editor=new QLineEdit(cavityCounts(s));
        editor->setObjectName("cavities");editor->setAccessibleName(label->text()+" pattern");label->setBuddy(editor);
        editor->setMinimumWidth(ui::size*6);editor->setMaximumWidth(ui::size*(cycle>6?16:11));editor->setAlignment(Qt::AlignRight);
        if(cycle>6)editor->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        editor->setToolTip("Enter 1–16 cavities at each position. A single value restores uniform periods. A list repeats in beam order for up to 16 periods per cycle.");
        if(s.contains("settings")||s.contains("magnet_settings")){
            editor->setEnabled(false);editor->setToolTip("Release replay settings to change cavity counts.");
        }
        counts->addWidget(label);counts->addStretch();counts->addWidget(editor);
        hint(b,cycle>1?"Enter a single count to repeat it every period.":"Use one count or a repeating pattern like 2-2-1.");
        connect(editor,&QLineEdit::editingFinished,this,[this,editor]{
            if(!editor->isModified()||!central||!central->isAncestorOf(editor))return;
            editor->setModified(false);
            const auto pattern=parseCounts(editor->text());
            auto next=section();
            if(pattern.isEmpty()){
                editor->setText(cavityCounts(next));
                message="Use up to 16 counts from 1 to 16, such as 2-2-1. The prior layout was restored.";
                updateState();return;
            }
            const bool redraw=next.contains("cavity_pattern")||pattern.size()>1;
            next["cavities"]=pattern.first();
            if(pattern.size()>1)next["cavity_pattern"]=pattern;
            else next.remove("cavity_pattern");
            editor->setText(cavityCounts(next));setSection(next,redraw);
        });
        select(b,"End condition","finish","whole=Full periods|trim=Trim last|balance=Balance RF","whole",[this](QString k){
            auto next=section();next["finish"]=k;
            if(k!="balance")next.remove("balance_goal");
            if(k!="whole"&&!next.contains("settings")){
                next["mode"]="auto";next.remove("period_count");
            }
            setSection(next,true);
        });
        if(s["finish"]=="balance")select(b,"Balance goal","balance_goal","fewest=Fewest cavities|peak_kw=Peak load","fewest");
        periodMultiple(b);
        auto *c=card(line,sol?"Solenoid focusing":"Quadrupole focusing","magnet");
        select(c,"Strength","focusing.mode","match=Matched|fixed=Fixed","match");
        if(f["mode"]=="match"){
            const auto cols=s["program"].toObject()["columns"].toArray();
            if(cols.contains("transverse_deg") || cols.contains("transverse_deg_m")){
                auto *edit=btn(cols.contains("transverse_deg_m")?"Phase advance program (°/m)":"Phase advance program (°/period)","clock");
                edit->setToolTip("This section uses programmed transverse focusing. Edit the sampling points.");
                c->addWidget(edit);
                connect(edit,&QPushButton::clicked,this,[this]{action([this]{editRaw("program");});});
            }else field(c,"Phase advance","focusing.target_deg","°",50);
            if(sol)field(c,"Field limit","focusing.max_field_t","T",12);
            else field(c,"Gradient limit","focusing.max_gradient_tm","T/m",80);
        }else if(sol)field(c,"Field","focusing.solenoid_t","T",2);
        else{
            field(c,"Q1 gradient","focusing.quad1_tm","T/m",10);
            field(c,"Q2 gradient","focusing.quad2_tm","T/m",-10);
        }
        field(c,"Magnet length","focusing.length_m","mm",.2,1000);
        if(!sol&&!fodo)field(c,"Magnet spacing","focusing.spacing_m","mm",.1,1000);
        else field(c,"Bore radius","focusing.aperture_m","mm",.03,1000);
        a->addStretch();b->addStretch();c->addStretch();
    }else{
        auto *a=card(line,"Period geometry","ruler");
        field(a,"Cavity gap","gap_m","mm",{},1000);
        field(a,"Alternate gap","gap2_m","mm",{},1000);
        field(a,"Magnet to module","magnet_to_module_m","mm",s["warm_gap_m"].toDouble(.15),1000);
        field(a,"Module to magnet","module_to_magnet_m","mm",{},1000);
        field(a,"Section tail","tail_m","mm",{},1000);
        flag(a,"Mirror the period","mirror_period");
        auto *b=card(line,"Cryomodule","stack");
        if(!inside){
            field(b,"Entrance drift","module_in_m","mm",s["end_gap_m"].toDouble(.075),1000);
            field(b,"Exit drift","module_out_m","mm",s["end_gap_m"].toDouble(.075),1000);
            field(b,"Module gap","module_gap_m","mm",s["warm_gap_m"].toDouble(.15),1000);
        }
        field(b,"Length limit","max_module_m","m");
        field(b,"Cold bore radius","aperture_m","mm",{},1000);
        if((sol||f["kind"]=="doublet")&&s["modules"]==1){
            auto *toggle=new QCheckBox("Internal focusing");toggle->setChecked(inside);b->addWidget(toggle);
            connect(toggle,&QCheckBox::clicked,this,[this](bool on){auto s=section();s["in_module"]=on;s.remove("periods_per_module");setSection(s,true);});
            if(inside)field(b,"Periods / module","periods_per_module","",1);
        }
        auto *c=card(line,"Focusing and repeats","magnet");
        field(c,"Magnet bore radius","focusing.aperture_m","mm",.03,1000);
        if(f["mode"]=="match"&&!sol)flag(c,"Reverse polarity","focusing.reverse");
        if(s["finish"]!="balance")field(c,"Fixed periods","period_count");
        periodMultiple(c);
        field(c,"Macro periods","macro_periods","",1);
        field(c,"Default warm gap","warm_gap_m","mm",.15,1000);
        field(c,"Default end gap","end_gap_m","mm",.075,1000);
        a->addStretch();b->addStretch();c->addStretch();
    }
}
void Window::buildBeam(QVBoxLayout *host){
    const auto p=project;const auto beam=p["beam"].toObject(),o=p["optics"].toObject();
    auto *head=horizontal(nullptr);head->addWidget(text("Beam and initial conditions","title"));head->addStretch();
    auto *enabled=new QCheckBox("Track transverse optics");enabled->setChecked(p.contains("optics"));head->addWidget(enabled);
    connect(enabled,&QCheckBox::clicked,this,[this](bool yes){setValue("@optics",yes?QJsonValue(Obj{}):QJsonValue(),true);});
    host->addLayout(head);
    auto *line=horizontal(nullptr,0,16);host->addLayout(line);
    auto *a=card(line,"Reference particle","beam");
    double m=beam["mass_mev"].toDouble();int q=beam["charge"].toInt();
    QString species=(q==-1&&std::abs(m-939.2943081)<.000001)?"h":(q==1&&std::abs(m-938.27208816)<.000001)?"p":"other";
    select(a,"Preset","","p=Proton|h=H⁻|other=Custom ion",species,[this](QString k){
        if(k=="other")return;
        auto beam=project["beam"].toObject();beam["mass_mev"]=k=="h"?939.2943081:938.27208816;beam["charge"]=k=="h"?-1:1;setValue("@beam",beam,true);
    });
    field(a,"Rest energy","@beam.mass_mev","MeV");field(a,"Charge","@beam.charge","e");
    field(a,"Input energy","@beam.energy_mev","MeV");field(a,"Current","@beam.current_ma","mA");
    hint(a,"Enter kinetic energy per particle and normalized rms emittances.");
    a->addStretch();
    if(p.contains("optics")){
        auto *b=card(line,"Transverse optics","magnet");
        select(b,"Input Twiss","@optics.initial","matched=Matched|manual=Manual","matched");
        field(b,"Horizontal εₙ","@optics.emit_x","mm·mrad",.2);field(b,"Vertical εₙ","@optics.emit_y","mm·mrad",.2);
        field(b,"Envelope","@optics.n_sigma","σ",4);
        if(o["initial"]=="manual"){
            field(b,"Horizontal α","@optics.alpha_x","",0);field(b,"Horizontal β","@optics.beta_x_m","m",1);
            field(b,"Vertical α","@optics.alpha_y","",0);field(b,"Vertical β","@optics.beta_y_m","m",1);
        }else hint(b,"Use the matched Twiss parameters of the first stable period.");
        b->addStretch();
    }
    auto *c=card(line,"Tracking","opt");
    field(c,"Steps per interval","@substeps");
    select(c,"Phase model","@phase_model","work=Work phase|slope=Energy slope","work");
    hint(c,"Changing the model reinterprets the entered phases. Convert a solved design to preserve its cavity settings.");
    auto *convert=btn(p["phase_model"]=="slope"?"Convert to work phase":"Convert to energy slope","rf");
    c->addWidget(convert);connect(convert,&QPushButton::clicked,this,[this]{start(project.value("phase_model")=="slope"?"work":"slope");});c->addStretch();
    auto *overview=box();auto *body=vertical(overview,18);host->addWidget(overview);
    body->addWidget(text("Section sequence","cardTitle"));
    auto *grid=new QGridLayout;grid->setHorizontalSpacing(20);grid->setVerticalSpacing(8);body->addLayout(grid);
    QStringList headers={"Section","Lattice","Frequency","Geometric β","Gradient","Target energy"};
    for(int i=0;i<headers.size();++i)grid->addWidget(text(headers[i],"muted"),0,i);
    auto ss=p["sections"].toArray();
    for(int i=0;i<ss.size();i++){
        auto s=ss.at(i).toObject();auto *go=btn(s["name"].toString().replace("&","&&"),"right");grid->addWidget(go,i+1,0);
        connect(go,&QPushButton::clicked,this,[this,i]{index=i;choosePage(1);});
        auto kind=ll::focusing(s)["kind"].toString();kind=kind=="fodo"?"FODO":pretty(kind);
        QStringList row={kind,val(s["frequency_mhz"])+" MHz",val(s["beta_g"]),val(s["gradient_mv_m"])+" MV/m",val(s["target_mev"])+" MeV"};
        for(int j=0;j<row.size();++j)grid->addWidget(text(row[j],j==4?"accent":""),i+1,j+1);
    }
}
