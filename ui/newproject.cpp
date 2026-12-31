#include "newproject.h"
#include "style.h"

namespace ui {
namespace {
class ProjectDialog final : public QDialog {
    struct Input {
        QWidget *editor;
        QLabel *label, *unit;
        double low,high;
        bool integer;
    };
    QStackedWidget *pages=new QStackedWidget;
    QLabel *summary=text("","muted"), *notice=text("","notice");
    QList<QLabel*> steps;
    QPushButton *back=btn("Back","left","back"), *next=btn("","","primary");
    QHash<QString,Input> fields;
    QList<QStringList> order;
    QHBoxLayout *columns=nullptr;
    QGridLayout *grid=nullptr;

    void page(){
        auto *sheet=new QWidget;
        columns=horizontal(sheet,0,14);
        pages->addWidget(ui::scroll(sheet));
        order.append(QStringList{});
    }
    void card(QString title,QString symbol,QString note){
        auto *panel=box();
        columns->addWidget(panel,1);
        auto *body=vertical(panel,18,12);
        auto *heading=horizontal(nullptr);
        auto *image=text("");
        image->setPixmap(icon(symbol,aqua()).pixmap(ui::size+6,ui::size+6));
        heading->addWidget(image);
        heading->addWidget(text(title,"cardTitle"),1);
        body->addLayout(heading);
        grid=new QGridLayout;
        grid->setHorizontalSpacing(10);
        grid->setVerticalSpacing(8);
        grid->setColumnStretch(1,1);
        body->addLayout(grid);
        body->addStretch();
        auto *hint=text(note,"muted");
        hint->setWordWrap(true);
        body->addWidget(hint);
    }
    void add(QString key,QString label,QWidget *widget,QString unit={},double low=0,double high=0,bool integer=false){
        widget->setObjectName(key);
        widget->setAccessibleName((label+" "+unit).trimmed());
        widget->setMinimumWidth(ui::size*7);
        auto *caption=text(label);
        caption->setBuddy(widget);
        const int row=grid->rowCount();
        grid->addWidget(caption,row,0);
        grid->addWidget(widget,row,1,1,unit.isEmpty()?2:1);
        auto *suffix=unit.isEmpty()?nullptr:text(unit,"muted");
        if(suffix)grid->addWidget(suffix,row,2);
        fields.insert(key,{widget,caption,suffix,low,high,integer});
        order.last().append(key);
    }
    void nameField(QString key,QString label){
        auto *e=new QLineEdit;
        e->setMaxLength(100);
        add(key,label,e);
    }
    void number(QString key,QString label,QString unit,double low,double high,bool integer=false){
        auto *e=new QLineEdit;
        e->setMaxLength(32);
        e->setAlignment(Qt::AlignRight);
        add(key,label,e,unit,low,high,integer);
    }
    QComboBox *choice(QString key,QString label,QString options){
        auto *c=new QComboBox;
        for(const auto &entry:options.split('|'))c->addItem(entry.section('=',1),entry.section('=',0,0));
        c->setPlaceholderText("Choose…");
        c->setCurrentIndex(-1);
        add(key,label,c);
        return c;
    }
    QString value(const QString &key)const{
        auto *widget=fields.value(key).editor;
        if(auto *c=qobject_cast<QComboBox*>(widget))return c->currentData().toString();
        return static_cast<QLineEdit*>(widget)->text().trimmed();
    }
    double num(const QString &key)const{return value(key).toDouble();}
    double metres(const QString &key)const{return num(key)/1000.;}

    void beamPage(){
        page();
        card("Project and particle","beam","Enter the rest energy and charge of one particle. Input energy is kinetic energy per particle.");
        nameField("projectName","Project name");
        number("mass","Rest energy","MeV",.001,1e7);
        number("charge","Charge","e",-200,200,true);
        number("energy","Input energy","MeV",1e-5,1e8);
        number("current","Current","mA",0,1e5);

        card("Optics and tracking","magnet","Matched optics requires a stable first period. Enter normalized rms emittances.");
        auto *optics=choice("optics","Transverse optics","matched=Matched|off=Off");
        number("emitX","Horizontal εₙ","mm·mrad",1e-8,1e5);
        number("emitY","Vertical εₙ","mm·mrad",1e-8,1e5);
        number("sigma","Envelope","σ",.1,100);
        number("substeps","Steps per interval","",1,16,true);
        choice("phaseModel","Phase model","work=Work phase|slope=Energy slope");
        connect(optics,&QComboBox::currentIndexChanged,this,[this]{
            for(auto key:{"emitX","emitY","sigma","focus","limit"})
                fields[key].editor->setEnabled(value("optics")!="off");
        });
    }
    void sectionPage(){
        page();
        card("First section","sections","Choose a target above the input energy. You can add more sections after creating this project.");
        nameField("sectionName","Section name");
        number("target","Target energy","MeV",1e-5,1e8);
        number("frequency","Frequency","MHz",.01,1e5);
        number("beta","Geometric β","",.0001,.999999);
        number("gradient","Gradient","MV/m",1e-5,1000);

        card("Analytic cavity","rf","The tube fraction ranges from 0 to 0.8. You can import a 1D field map later in RF & fields.");
        number("cells","Cells per cavity","",1,12,true);
        choice("rfMode","Mode","pi=π mode|zero=Zero mode");
        number("radius","Tube radius","mm",.01,1000);
        number("fraction","Tube fraction","",0,.8);
    }
    void latticePage(){
        page();
        card("Period geometry","ruler","The warm gap precedes each module. The end gap applies at both ends inside the module.");
        auto *kind=choice("lattice","Lattice","doublet=Doublet|triplet=Triplet|solenoid=Solenoid|fodo=FODO");
        number("modules","Modules / period","",1,8,true);
        number("cavities","Cavities / module","",1,16,true);
        number("gap","Cavity gap","mm",0,1e5);
        number("warm","Warm gap","mm",0,1e5);
        number("endGap","End gap","mm",0,1e5);
        number("tail","Section tail","mm",0,1e5);

        card("External magnets","magnet","With optics enabled, the solver matches the transverse phase advance per period. Change placement later in Sections.");
        number("focus","Phase advance","°",1,175);
        number("limit","Gradient limit","T/m",1e-5,1e4);
        number("magnetLength","Magnet length","mm",.1,1e4);
        number("spacing","Magnet spacing","mm",0,1e5);
        number("bore","Bore radius","mm",.01,1000);
        connect(kind,&QComboBox::currentIndexChanged,this,[this]{
            const bool sol=value("lattice")=="solenoid",fodo=value("lattice")=="fodo";
            auto &limit=fields["limit"];
            if(limit.unit->text()!=(sol?"T":"T/m"))static_cast<QLineEdit*>(limit.editor)->clear();
            limit.high=sol?100:1e4;
            limit.label->setText(sol?"Field limit":"Gradient limit");
            limit.unit->setText(sol?"T":"T/m");
            limit.editor->setAccessibleName(limit.label->text()+" "+limit.unit->text());
            fields["spacing"].editor->setEnabled(!sol&&!fodo);
            auto &modules=fields["modules"];
            modules.label->setText(fodo?"Modules / half period":"Modules / period");
            modules.editor->setAccessibleName(modules.label->text());
        });
    }
    void phasePage(){
        page();
        card("Linear phase ramp","rf","Trim last adjusts the RF in the final period to reach the target. Trimming and balancing require automatic RF.");
        number("phaseStart","Initial phase","°",-89.9999,0);
        number("phaseEnd","Final phase","°",-89.9999,0);
        number("phaseStep","Phase step","°",0,90);
        choice("finish","End condition","whole=Full periods|trim=Trim last|balance=Balance RF");

        card("Operating limits","bolt","Set the beam power limit per cavity and the longitudinal phase advance limit per period.");
        choice("fieldMode","RF field","auto=Automatic|fixed=Fixed");
        number("scale","Field scale","",1e-6,1);
        number("power","Beam power","kW",1e-6,1e9);
        number("advance","Phase advance","°",.1,179.99);
    }

    bool invalid(const QString &key,const QString &message){
        notice->setText(message);
        fields[key].editor->setFocus();
        return false;
    }
    bool validPage(){
        for(const auto &key:order.at(pages->currentIndex())){
            const auto &f=fields[key];
            if(!f.editor->isEnabled())continue;
            const auto entered=value(key), label=f.label->text();
            if(entered.isEmpty())return invalid(key,QString("Complete the “%1” field.").arg(label));
            if(f.low==f.high)continue; // names and choices
            bool ok=false;
            const auto x=entered.toDouble(&ok);
            if(!ok || !std::isfinite(x) || x<f.low || x>f.high || (f.integer && x!=std::floor(x)))
                return invalid(key,QString("%1 must be %2 from %3 to %4.").arg(label,f.integer?"an integer":"a number").arg(f.low).arg(f.high));
            if(key=="charge" && !x)return invalid(key,"Charge must be nonzero.");
            if(key=="target" && x<=num("energy"))
                return invalid(key,QString("Target energy must exceed %1 MeV.").arg(num("energy")));
        }
        if(pages->currentIndex()==3 && value("fieldMode")=="fixed" && value("finish")!="whole")
            return invalid("fieldMode","Choose automatic RF or finish with full periods.");
        return true;
    }
    Obj design()const{
        const bool optics=value("optics")=="matched";
        const auto kind=value("lattice");
        Obj magnet{{"kind",kind},{"mode","match"},{"length_m",metres("magnetLength")},{"aperture_m",metres("bore")}};
        if(kind=="doublet" || kind=="triplet")magnet["spacing_m"]=metres("spacing");
        if(optics){
            magnet["target_deg"]=num("focus");
            magnet[kind=="solenoid"?"max_field_t":"max_gradient_tm"]=num("limit");
        }
        const Obj section{
            {"name",value("sectionName")},{"target_mev",num("target")},{"frequency_mhz",num("frequency")},
            {"beta_g",num("beta")},{"gradient_mv_m",num("gradient")},{"cells",num("cells")},{"mode_rf",value("rfMode")},
            {"radius_m",metres("radius")},{"tube_fraction",num("fraction")},{"cavities",num("cavities")},
            {"modules",num("modules")},{"gap_m",metres("gap")},{"tail_m",metres("tail")},{"focusing",magnet},
            {"warm_gap_m",metres("warm")},{"end_gap_m",metres("endGap")},{"in_module",false},
            {"phase_law","ramp"},{"phase_start_deg",num("phaseStart")},{"phase_end_deg",num("phaseEnd")},
            {"phase_step_deg",num("phaseStep")},{"finish",value("finish")},{"mode",value("fieldMode")},
            {"scale",num("scale")},{"power_limit_kw",num("power")},{"advance_limit_deg",num("advance")}
        };
        const Obj beam{{"mass_mev",num("mass")},{"charge",num("charge")},{"energy_mev",num("energy")},{"current_ma",num("current")}};
        Obj project{{"name",value("projectName")},{"version",1},{"beam",beam},{"substeps",num("substeps")},
                    {"phase_model",value("phaseModel")},{"sections",Arr{section}}};
        if(optics)project["optics"]=Obj{{"initial","matched"},{"emit_x",num("emitX")},{"emit_y",num("emitY")},{"n_sigma",num("sigma")}};
        return project;
    }
    void showStep(int index){
        pages->setCurrentIndex(index);
        notice->clear();
        summary->setText(index==0?"0 sections":QString("Section 1   ·   %1 MeV input").arg(num("energy")));
        back->setEnabled(index>0);
        next->setText(index==0?"Add first section":index==3?"Create project":"Continue");
        next->setIcon(icon(index==0?"plus":index==3?"check":"right",QColor("#071d22")));
        for(int i=0;i<steps.size();++i)
            steps[i]->setStyleSheet(QString("color:%1; font-weight:600; padding:6px 0 10px; border-bottom:2px solid %2")
                .arg((i==index?aqua():dim()).name(),(i<=index?aqua():line()).name()));
        fields[order.at(index).first()].editor->setFocus();
    }

public:
    std::optional<Obj> created;
    explicit ProjectDialog(QWidget *parent):QDialog(parent){
        setObjectName("newProject");
        setWindowTitle("New project");
        auto *root=vertical(this,22,14);
        auto *heading=horizontal(nullptr);
        auto *logo=text("");
        logo->setPixmap(mark(36));
        heading->addWidget(logo);
        heading->addWidget(text("New project","title"),1);
        heading->addWidget(summary);
        root->addLayout(heading);
        auto *bar=horizontal(nullptr);
        for(auto title:{"01   Beam","02   Section","03   Lattice","04   Phase and limits"}){
            auto *label=text(title);
            steps.append(label);
            bar->addWidget(label,1);
        }
        root->addLayout(bar);
        beamPage();
        sectionPage();
        latticePage();
        phasePage();
        root->addWidget(pages,1);
        auto *footer=horizontal(nullptr);
        auto *cancel=btn("Cancel","","cancel");
        footer->addWidget(cancel);
        notice->setWordWrap(true);
        footer->addWidget(notice,1);
        footer->addWidget(back);
        next->setObjectName("next");
        next->setDefault(true);
        footer->addWidget(next);
        root->addLayout(footer);
        connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
        connect(back,&QPushButton::clicked,this,[this]{showStep(pages->currentIndex()-1);});
        connect(next,&QPushButton::clicked,this,[this]{
            if(!validPage())return;
            if(pages->currentIndex()<pages->count()-1){
                showStep(pages->currentIndex()+1);
                return;
            }
            try{
                auto p=design();
                ll::validate(p);
                created=p;
                accept();
            }catch(const std::exception &e){
                notice->setText(QString::fromUtf8(e.what()));
            }
        });
        showStep(0);
        const auto available=screen()->availableGeometry().size()-QSize(40,70);
        resize(QSize(1000,650).scaled(QSize(ui::size*63,ui::size*41),Qt::KeepAspectRatio).boundedTo(available));
    }
};
}
std::optional<ll::Obj> newProject(QWidget *parent){
    ProjectDialog dialog(parent);
    if(dialog.exec()!=QDialog::Accepted)return {};
    return dialog.created;
}
}
