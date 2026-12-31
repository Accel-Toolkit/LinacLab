#include "window.h"
using namespace ui;
namespace {
void put(Obj &o,QStringList path,QJsonValue value) {
    const QString key=path.takeFirst();
    if(path.empty()) {
        if(value.isNull()||value.isUndefined())o.remove(key);
        else o[key]=value;
    } else {
        Obj next=o.value(key).toObject();put(next,path,value);o[key]=next;
    }
}
void sectionDefaults(Arr &all) {
    Obj first=all.at(0).toObject();
    for(auto k:{"phase_continuity","acceptance_continuity"})if(first.value(k).toBool())first.remove(k);
    if(!first.value("entry_advance_deg_m").toDouble()&&first.value("advance_continuity").toBool())first.remove("advance_continuity");
    all[0]=first;
}
}
void Window::setSection(const Obj &s,bool redraw) {
    auto p=project;Arr all=p["sections"].toArray();all[index]=s;p["sections"]=all;change(p,index,redraw);
}
QJsonValue Window::getValue(QString key)const {
    QJsonValue v=key.startsWith('@')?project:section();
    if(key.startsWith('@'))key.remove(0,1);
    for(auto part:key.split('.'))v=v.toObject().value(part);
    return v;
}
void Window::setValue(QString key,QJsonValue value,bool redraw) {
    bool global=key.startsWith('@');if(global)key.remove(0,1);
    Obj s=global?project:section();
    if(!global && key=="periods_per_module"){
        const int previous=s.value(key).toInt(1);
        if(s.value("period_multiple").toInt()==previous)s.remove("period_multiple");
        redraw=true;
    }
    put(s,key.split('.'),value);
    if(global)change(s,index,redraw);
    else {
        setSection(s,redraw);
        if(key=="name"&&sectionTabs)sectionTabs->setTabText(index,value.toString().replace("&","&&"));
    }
}
QVBoxLayout* Window::card(QHBoxLayout *host,QString label,QString sym) {
    auto *panel=box();host->addWidget(panel,1);
    auto *body=vertical(panel,16,9);
    auto *head=horizontal(nullptr);auto *g=text("");g->setPixmap(icon(sym,aqua()).pixmap(ui::size+5,ui::size+5));
    head->addWidget(g);head->addWidget(text(label,"cardTitle"));head->addStretch();
    body->addLayout(head);body->addSpacing(4);return body;
}
void Window::field(QVBoxLayout *host,QString label,QString key,QString unit,QJsonValue fallback,double factor) {
    QJsonValue v=getValue(key);
    if(v.isUndefined())v=fallback;
    auto *row=horizontal(nullptr,0,6);host->addLayout(row);
    auto *l=text(label);
    row->addWidget(l);row->addStretch();
    const bool word=key=="name";
    const QString shown=word?v.toString():v.isDouble()?QString::number(v.toDouble()*factor,'g',10):QString();
    auto *editor=new QLineEdit(shown);editor->setObjectName(key);editor->setAccessibleName(label+" "+unit);
    if(v.isDouble())editor->setToolTip(QString::number(v.toDouble()*factor,'g',16)+" "+unit);
    editor->setMaxLength(word?100:30);editor->setPlaceholderText("Auto");
    if(!word)editor->setAlignment(Qt::AlignRight);
    l->setBuddy(editor);
    editor->setMinimumWidth(ui::size*(word?9:6));editor->setMaximumWidth(ui::size*(word?14:9));
    editor->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
    row->addWidget(editor);
    if(!unit.isEmpty()) {
        auto *u=text(unit,"muted");u->setMinimumWidth(ui::size*3);row->addWidget(u);
    }
    connect(editor,&QLineEdit::editingFinished,this,[=]{
        if(!editor->isModified()||!central||!central->isAncestorOf(editor))return;
        editor->setModified(false);
        const auto s=editor->text().trimmed();
        if(word){if(!s.isEmpty())setValue(key,s);else editor->setText(shown);return;}
        if(s.isEmpty()){
            if(!fallback.isNull()||getValue(key).isUndefined()) {
                setValue(key,QJsonValue());if(fallback.isDouble())editor->setText(QString::number(fallback.toDouble()*factor,'g',12));
                return;
            }
            if(QStringList{"period_count","max_module_m","entry_advance_deg_m","advance_step_deg_m","gap2_m","phase_max_deg","aperture_m",
                           "module_to_magnet_m","tube_profile.fringe_m","rf.beta_ref","rf.forward_limit_kw","rf.reflected_limit_kw","rf.surface_limit_mv_m"}.contains(key)){
                setValue(key,QJsonValue());return;
            }
        }
        bool ok=false;double x=s.toDouble(&ok);
        if(!ok||!std::isfinite(x)){
            QSignalBlocker block(editor);editor->setText(shown);message="Please enter a number for "+label+". The last value was restored.";updateState();return;
        }
        if(fallback.isDouble() && x==fallback.toDouble()*factor && getValue(key).isUndefined())return;
        setValue(key,x/factor,key=="periods_per_module" || key=="@beam.mass_mev" || key=="@beam.charge" || key=="warm_gap_m" || key=="end_gap_m");
        editor->setToolTip(QString::number(x,'g',16)+" "+unit);
    });
}
void Window::select(QVBoxLayout *host,QString label,QString key,QString options,QString def,std::function<void(QString)> cb){
    auto *row=horizontal(nullptr);host->addLayout(row);auto *c=new QComboBox;c->setAccessibleName(label);c->setObjectName(key);
    auto *l=text(label);l->setBuddy(c);row->addWidget(l);row->addStretch();
    for(QString entry:options.split('|'))c->addItem(entry.section('=',1),entry.section('=',0,0));
    QString current=key.isEmpty()?def:getValue(key).toString(def);
    c->setCurrentIndex(qMax(0,c->findData(current)));row->addWidget(c);
    connect(c,&QComboBox::activated,this,[this,key,c,cb](int){auto s=c->currentData().toString();if(cb)cb(s);else setValue(key,s,true);});
}
void Window::flag(QVBoxLayout *host,QString label,QString key,bool def){
    auto *c=new QCheckBox(label);c->setObjectName(key);host->addWidget(c);
    c->setChecked(getValue(key).toBool(def));connect(c,&QCheckBox::clicked,this,[this,key](bool b){setValue(key,b,true);});
}
void Window::hint(QVBoxLayout *host,QString msg) {
    auto *t=text(msg,"muted");t->setWordWrap(true);host->addWidget(t);
}
void Window::moveSection(int a,int b) {
    if(auto *w=QApplication::focusWidget())w->clearFocus();
    Obj p=project;auto ss=p["sections"].toArray();
    if(a<0||b<0||a>=ss.size()||b>=ss.size()||a==b||ctx)return;
    const Arr before=ss;auto current=ss.takeAt(a);ss.insert(b,current);
    for(int i=0;i<ss.size();++i) {
        auto s=ss.at(i).toObject();s["target_mev"]=before.at(i)["target_mev"];ss[i]=s;
    }
    sectionDefaults(ss);p["sections"]=ss;change(p,b,true);
    message="Reordered sections. Target energies stayed in ascending order. Check boundary conditions.";
}
void Window::addSection(bool duplicate) {
    if(auto *w=QApplication::focusWidget())w->clearFocus();
    auto p=project;Arr ss=p["sections"].toArray();if(ctx)return;
    if(ss.size()>=16){warn("Projects support up to 16 sections.");return;}
    int pos=duplicate?index+1:int(ss.size());auto from=ss.at(pos-1).toObject();Obj s=from;
    if(!duplicate) {
        s=ll::jsonFile(":/examples/proton.json")["sections"].toArray().last().toObject();
        for(auto k:{"frequency_mhz","beta_g","radius_m","gradient_mv_m","power_limit_kw","advance_limit_deg","focusing","cells","mode_rf"})
            if(from.contains(k))s[k]=from.value(k);
        if(from.contains("map")||from.contains("tube_profile"))s=from;
    }
    for(auto k:{"settings","magnet_settings","period_count"})s.remove(k);
    if(from.contains("settings"))s["mode"]="auto";
    double prev=from["target_mev"].toDouble();
    double next=pos<ss.size()?ss.at(pos)["target_mev"].toDouble():prev+qMax(2.,prev*.5);
    s["target_mev"]=pos<ss.size()?(prev+next)*.5:next;
    s["name"]=duplicate?from["name"].toString().left(93)+" copy":"Section "+QString::number(ss.size()+1);
    ss.insert(pos,s);p["sections"]=ss;page=1;geometry=0;change(p,pos,true);
    message=duplicate?"Section duplicated. Review the new target energy.":"Section added with suggested settings. Review the target and RF limits.";
}
void Window::removeSection(){
    if(auto *w=QApplication::focusWidget())w->clearFocus();
    auto p=project;Arr ss=p["sections"].toArray();if(ss.size()<2||ctx)return;
    if(!testing&&QMessageBox::question(this,"Remove section","Remove "+section()["name"].toString()+" from the design?")!=QMessageBox::Yes)return;
    ss.removeAt(index);sectionDefaults(ss);p["sections"]=ss;change(p,qMin(index,int(ss.size()-1)),true);
}
void Window::sectionBar(QVBoxLayout *host){
    auto *row=horizontal(nullptr,0,8);host->addLayout(row);
    auto *tabs=new QTabBar;tabs->setAccessibleName("Accelerating sections");sectionTabs=tabs;
    const auto sections=project["sections"].toArray();
    tabs->setDrawBase(false);tabs->setExpanding(false);tabs->setUsesScrollButtons(true);tabs->setElideMode(Qt::ElideRight);
    for(const auto v:sections){
        auto s=v.toObject();auto id=tabs->addTab(s["name"].toString().replace("&","&&"));
        tabs->setTabToolTip(id,s["name"].toString()+"   ·   "+val(s["target_mev"])+" MeV\nDrag to reorder. Target energies stay in position.");
    }
    tabs->setMovable(true);tabs->setCurrentIndex(index);
    row->addWidget(tabs,1);
    connect(tabs,&QTabBar::tabMoved,this,[this,tabs](int a,int b){
        tabs->setProperty("dragging",true);
        moveSection(a,b);
    });
    connect(tabs,&QTabBar::currentChanged,this,[this,tabs](int i){
        if(i>=0&&i!=index&&tabs==sectionTabs&&!tabs->property("dragging").toBool()) {
            if(auto *w=QApplication::focusWidget())w->clearFocus();
            index=i;queue();
        }
    });
    auto make=[&](QString title,QString glyph,QString tip,std::function<void()> fn){
        auto *b=btn(title,glyph,"",tip);row->addWidget(b);
        connect(b,&QPushButton::clicked,this,[this,fn]{action(fn);});return b;
    };
    make("Add section","plus","Add a section at the end",[this]{addSection(false);})->setEnabled(sections.size()<16);
    make("","copy","Duplicate the selected section",[this]{addSection(true);})->setEnabled(sections.size()<16);
    make("","bin","Remove the selected section",[this]{removeSection();})->setEnabled(sections.size()>1);
    make("","more","Advanced section settings",[this]{editRaw("section");});
    if(section().contains("settings")||section().contains("magnet_settings")){
        auto *r=horizontal(nullptr);host->addLayout(r);r->addWidget(text("Replay uses explicit settings for each period.","notice"));r->addStretch();
        auto *release=btn("Release replay settings","layout");r->addWidget(release);connect(release,&QPushButton::clicked,this,[this]{action([this]{unlock();});});
    }
}
