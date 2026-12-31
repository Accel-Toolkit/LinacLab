#include "window.h"
#include "newproject.h"
#include <QtConcurrent>
using namespace ui;
namespace {
QStringList examples={"balanced-power","Orion","Orion optimized","Orion alternate","balance","transitions","programmed","families","mixed","compare","bucket","tubes","ion","hminus","proton","trim-design"};
Obj example(const QString &key){
    auto data=ll::jsonFile(":/examples/"+key+".json");
    if(!data.contains("optics"))data["optics"]=Obj{};
    return data;
}
}
Window::Window(bool test):testing(test){
    setWindowIcon(QIcon(mark(256)));
    if(!test){
        QSettings prefs;
        ui::size=qBound(14,prefs.value("size",16).toInt(),22);
        dark=prefs.value("dark",true).toBool();
    }
    theme();
    setMinimumSize(940,610);
    const QSize screenSize=screen()->availableGeometry().size();
    resize(qMin(1540,screenSize.width()-40),qMin(1020,screenSize.height()-60));
    if(!test)restoreGeometry(QSettings().value("geometry").toByteArray());
    setupMenus();
    connect(&watcher,&QFutureWatcher<Output>::finished,this,&Window::finish);
    connect(&runTick,&QTimer::timeout,this,&Window::updateRunTiming);
    study=Obj{{"trials",32},{"rms_pct",.5},{"distribution","gaussian"},{"seed",17}};
}

void Window::welcome(QAction *create,QAction *openFile,QMenu *samples){
    setWindowTitle("LinacLab "+qApp->applicationVersion());
    central=new QWidget;
    central->setObjectName("root");
    auto *root=vertical(central,32,18);
    root->addStretch();
    auto *panel=box();
    panel->setMinimumWidth(580);
    auto *content=vertical(panel,36,14);
    auto *head=new QHBoxLayout;
    auto *logo=text("");logo->setPixmap(mark(52));
    head->addWidget(logo);head->addSpacing(10);
    head->addWidget(text("LinacLab","brand"));head->addStretch();
    head->addWidget(text(qApp->applicationVersion(),"muted"));
    content->addLayout(head);
    content->addSpacing(16);
    content->addWidget(text("Design a linear accelerator","value"));
    content->addWidget(text("Define the beam, then add your first section.","muted"));
    content->addSpacing(5);
    auto *start=btn("New project","plus","primary");
    start->setObjectName("startBlank");
    connect(start,&QPushButton::clicked,create,&QAction::trigger);
    content->addWidget(start);
    auto *options=new QHBoxLayout;
    auto *browse=btn("Open project or deck…","open");
    connect(browse,&QPushButton::clicked,openFile,&QAction::trigger);
    auto *examplesButton=btn("Examples","book");examplesButton->setMenu(samples);
    options->addWidget(browse,1);options->addWidget(examplesButton,1);
    content->addLayout(options);
    root->addWidget(panel,0,Qt::AlignCenter);
    root->addWidget(text("RF acceleration    ·    Linear optics    ·    Design optimization","muted"),0,Qt::AlignCenter);
    root->addStretch();
    setCentralWidget(central);
    for(auto *a:projectActions)a->setEnabled(false);
}
Window::~Window(){
    // A worker can still post progress if we exit without a close event.
    if(ctx){ctx->stop=true;watcher.waitForFinished();}
}
void Window::warn(QString s){if(testing)ll::fail(s);QMessageBox::warning(this,"LinacLab",s);}
void Window::action(std::function<void()> fn){try{fn();}catch(const std::exception &e){warn(QString::fromUtf8(e.what()));}}
void Window::setupMenus(){
    auto *file=menuBar()->addMenu("&File"),*edit=menuBar()->addMenu("&Edit"),*view=menuBar()->addMenu("&View"),
        *design=menuBar()->addMenu("&Design"),*help=menuBar()->addMenu("&Help");
    auto item=[this](QMenu *m,QString title,QKeySequence key,std::function<void()> fn){
        auto *a=m->addAction(title);a->setShortcut(key);
        connect(a,&QAction::triggered,this,[this,fn]{action(fn);});return a;
    };
    auto *create=item(file,"New project",QKeySequence::New,[this]{
        if(ctx||watcher.isRunning())return;
        auto data=ui::newProject(this);
        if(!data || !abandon())return;
        grid=Obj{};setProperty("optimizationMode",0);
        diagramScope=Diagram::Period;unitIndex=plotIndex=0;
        setProject(*data);
        saved={};updateState();
    });
    auto *browse=item(file,"Open project or deck…",QKeySequence::Open,[this]{open();});
    recents=file->addMenu("Open recent");remember("");
    auto *demo=file->addMenu("Examples");
    for(const QString &k:examples)item(demo,example(k)["name"].toString(),{},[this,k]{if(abandon())loadExample(k);});
    file->addSeparator();
    saveAct=item(file,"Save project",QKeySequence::Save,[this]{saveProject(false);});
    item(file,"Save project as…",QKeySequence::SaveAs,[this]{saveProject(true);});
    exportAct=item(file,"Export design bundle…",QKeySequence("Ctrl+E"),[this]{exportZip();});
    file->addSeparator();
    item(file,"Import field for this section…",{},[this]{loadField();});
    item(file,"Import section program…",{},[this]{loadField(true);});
    item(file,"Inspect or edit a GenLinWin file…",{},[this]{nativeEditor();});
    for(auto *action:file->actions().mid(file->actions().indexOf(saveAct)))
        if(!action->isSeparator())projectActions.append(action);
    projectActions<<edit->menuAction()<<view->menuAction()<<design->menuAction();
    item(file,"Close",QKeySequence::Close,[this]{close();});
    undoAct=item(edit,"Undo project change",QKeySequence::Undo,[this]{history(false);});
    redoAct=item(edit,"Redo project change",QKeySequence::Redo,[this]{history(true);});
    edit->addSeparator();
    item(edit,"Add section",QKeySequence("Ctrl+Shift+N"),[this]{addSection(false);});
    item(edit,"Duplicate section",QKeySequence("Ctrl+D"),[this]{addSection(true);});
    item(edit,"Move section left",QKeySequence("Alt+Left"),[this]{moveSection(index,index-1);});
    item(edit,"Move section right",QKeySequence("Alt+Right"),[this]{moveSection(index,index+1);});
    item(edit,"Remove section…",{},[this]{removeSection();});
    item(edit,"Release replay settings…",{},[this]{unlock();});
    item(edit,"Advanced project JSON…",{},[this]{editRaw("project");});
    QStringList tabs={"Beam","Sections","RF && fields","Optimization","Results"};
    for(int i=0;i<tabs.size();++i)item(view,tabs[i],QKeySequence("Ctrl+"+QString::number(i+1)),[this,i]{choosePage(i);});
    view->addSeparator();
    item(view,"Transit time factor",QKeySequence("Ctrl+T"),[this]{showTransit();})->setObjectName("openTransit");
    item(view,"Phase advance per period",QKeySequence("Ctrl+Shift+P"),[this]{showPhaseAdvance();});
    item(view,"Phase advance per metre",QKeySequence("Ctrl+Shift+M"),[this]{showPhaseAdvance(true);});
    view->addSeparator();
    item(view,"Larger text",QKeySequence::ZoomIn,[this]{appearance(ui::size+1,dark);});
    item(view,"Smaller text",QKeySequence::ZoomOut,[this]{appearance(ui::size-1,dark);});
    item(view,"Reset text size",QKeySequence("Ctrl+0"),[this]{appearance(16,dark);});
    item(view,"Switch light / dark",QKeySequence("Ctrl+Shift+L"),[this]{appearance(ui::size,!dark);});
    item(design,"Run design",QKeySequence("Ctrl+Return"),[this]{start();});
    item(design,"Compare lattices",{},[this]{start("compare");});
    item(design,"Optimize cavity counts",{},[this]{start("optimize");});
    item(design,"Convert to work phase",{},[this]{start("work");});
    item(design,"Convert to energy slope",{},[this]{start("slope");});
    item(help,"Quick start",QKeySequence("F1"),[this]{
        QMessageBox::information(this,"LinacLab guide","1   Set beam properties and initial optics in Beam.\n\n2   Add accelerating sections in order of increasing target energy. Drag the section tabs to reorder them. Switch between Period, Cryomodule, Full section and Entire structure above the drawing. Select a row in Entire structure to inspect its section.\n\n3   Set field and phase limits under RF & fields. Run a design or choose an optimization.\n\n4   Inspect Results and export a ZIP with the solved lattice, field maps, project, numerical tables and diagnostics.\n\nUse View to adjust the type size. Save changes before leaving. The model omits space charge.");
    });
    item(help,"License",{},[this]{
        QDialog dialog(this);
        dialog.setWindowTitle("LinacLab license");
        auto *layout=vertical(&dialog,18);
        layout->addWidget(text("GNU General Public License, version 3 or later","title"));
        auto *notice=text("© LinacLab contributors. You may redistribute and modify LinacLab under the GPL version 3 or any later version. LinacLab comes without warranty.");
        notice->setWordWrap(true);
        layout->addWidget(notice);
        auto *terms=new QPlainTextEdit(QString::fromUtf8(ll::readFile(":/LICENSE",1024*1024)));
        terms->setReadOnly(true);
        terms->setAccessibleName("GNU General Public License");
        layout->addWidget(terms,1);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        layout->addWidget(buttons);
        dialog.resize(QSize(820,640).boundedTo(screen()->availableGeometry().size()-QSize(48,80)));
        dialog.exec();
    })->setObjectName("showLicense");
    item(help,"About LinacLab",{},[this]{
        QMessageBox::about(this,"LinacLab","LinacLab "+qApp->applicationVersion()+"\nNative Qt 6 • C++17\n\n"
            "Independent RF linac design and linear beam optics. Space charge is omitted. "
            "Check hardware assumptions and exported decks independently.\n\n"
            "© LinacLab contributors. GPL-3.0-or-later. No warranty. See Help → License for the full terms.");
    });
    item(help,"About Qt",{},[this]{QMessageBox::aboutQt(this);});
    welcome(create,browse,demo);
}
void Window::showPhaseAdvance(bool perMetre){
    if(auto *w=QApplication::focusWidget())w->clearFocus();
    requestedPhase=perMetre?1:0;
    if(ctx)return;
    if(computed!=project || result.isEmpty()){
        start();
        if(!ctx)requestedPhase=-1;
    }else choosePage(4);
}
void Window::appearance(int fs,bool night){
    if(auto *w=QApplication::focusWidget())w->clearFocus();
    ui::size=qBound(14,fs,22);dark=night;
    if(!testing){QSettings s;s.setValue("size",ui::size);s.setValue("dark",dark);}
    theme();queue();
}
void Window::choosePage(int n){
    if(auto *w=QApplication::focusWidget())w->clearFocus();
    page=n;queue();
}
void Window::queue(){
    if(rebuildQueued)return;rebuildQueued=true;
    QTimer::singleShot(0,this,[this]{rebuildQueued=false;if(sectionTabs&&QApplication::mouseButtons().testFlag(Qt::LeftButton)){QTimer::singleShot(30,this,[this]{queue();});return;}refresh();});
}
void Window::refresh(){
    refreshSweep={};
    auto *old=takeCentralWidget();if(old){old->hide();old->deleteLater();}
    central=new QWidget;central->setObjectName("root");
    auto *root=vertical(central,0,0);
    auto *top=box("toolbar");auto *bar=horizontal(top,0,ui::size>18?6:10);bar->setContentsMargins(18,13,18,13);
    auto *logo=text("");logo->setPixmap(mark(42));bar->addWidget(logo);bar->addWidget(text("LinacLab","brand"));
    auto *v=box("divider");v->setFixedSize(1,29);bar->addSpacing(8);bar->addWidget(v);
    name=new QLineEdit(project["name"].toString());name->setObjectName("project");name->setMaxLength(100);name->setAccessibleName("Project name");name->setMinimumWidth(85);name->setCursorPosition(0);
    connect(name,&QLineEdit::editingFinished,this,[this,w=name]{if(w&&w==name)setValue("@name",w->text().trimmed());});
    name->setEnabled(!ctx);bar->addWidget(name,1);
    auto tool=[&](QString title,QString sym,QString tip,std::function<void()> fn){
        auto *b=btn(title,sym,"plain",tip);bar->addWidget(b);connect(b,&QPushButton::clicked,this,[this,fn]{action(fn);});return b;};
    auto *demo=tool("Examples","book","Open example design",[]{});
    auto *list=new QMenu(demo);
    for(QString k:examples)list->addAction(example(k)["name"].toString(),this,[this,k]{if(abandon())loadExample(k);});
    demo->setMenu(list);demo->setEnabled(!ctx);
    tool("","open","Open project or import a deck",[this]{open();});
    tool("","save","Save project",[this]{saveProject(false);});
    auto *fs=new QComboBox;fs->setToolTip("Interface text size");fs->setAccessibleName("Interface text size");
    for(int n=14;n<=22;++n)fs->addItem("Aa  "+QString::number(n),n);
    fs->setCurrentIndex(ui::size-14);bar->addWidget(fs);
    connect(fs,&QComboBox::activated,this,[this,fs](int){appearance(fs->currentData().toInt(),dark);});
    tool("",dark?"sun":"moon","Switch theme",[this]{appearance(ui::size,!dark);});
    runButton=btn(ctx?"Cancel":"Run design",ctx?"stop":"run","primary",ctx?"Cancel calculation":"Run design");
    if(!ctx)runButton->setToolTip("Calculate the current design once. For a parameter scan, use Optimization → Run scan.");
    bar->addWidget(runButton);
    connect(runButton,&QPushButton::clicked,this,[this]{if(ctx){ctx->stop=true;updateRunStrip();}else start();});
    root->addWidget(top);
    auto *nav=box("toolbar");auto *tabs=horizontal(nav,0,5);tabs->setContentsMargins(18,0,18,0);
    QStringList labels={"Beam","Sections","RF && fields","Optimization","Results"},glyphs={"beam","sections","rf","opt","results"};
    for(int i=0;i<labels.size();++i){
        auto *b=btn(labels[i],glyphs[i],"nav");b->setCheckable(true);b->setChecked(i==page);
        if(page==i)b->setIcon(icon(glyphs[i],aqua()));
        tabs->addWidget(b);connect(b,&QPushButton::clicked,this,[this,i]{choosePage(i);});
    }
    tabs->addStretch();root->addWidget(nav);
    runStrip=box("runStrip");
    auto *activity=horizontal(runStrip,0,12);activity->setContentsMargins(22,7,22,7);
    runIcon=text("");runIcon->setFixedSize(ui::size+4,ui::size+4);activity->addWidget(runIcon);
    runLabel=text("","accent");activity->addWidget(runLabel);
    progress=new QProgressBar;progress->setTextVisible(false);progress->setFixedHeight(8);
    progress->setAccessibleName("Calculation progress");activity->addWidget(progress,1);
    runTiming=text("");activity->addWidget(runTiming,0,Qt::AlignRight);
    root->addWidget(runStrip);
    auto *sheet=new QWidget;auto *container=vertical(sheet,0,page==1?12:16);container->setContentsMargins(24,15,24,14);
    diagram.clear();geometryLabel.clear();sectionTabs.clear();
    if(page==1||page==2)sectionBar(container);
    switch(page){
        case 0:buildBeam(container);break;case 1:buildSections(container);break;case 2:buildRF(container);break;
        case 3:buildSearch(container);break;case 4:buildResults(container);break;
    }
    if(page!=1&&(page!=4||result.isEmpty())&&!(page==2&&rfPage==transitPage))container->addStretch();
    sheet->setEnabled(!ctx);
    root->addWidget(ui::scroll(sheet),1);
    auto *footer=box("footer");auto *bottom=horizontal(footer,0,14);bottom->setContentsMargins(22,7,22,7);
    status=text("","muted");status->setMinimumWidth(0);status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);bottom->addWidget(status,1);
    bottom->addWidget(text("Linear optics   ·   No space charge","muted"));
    root->addWidget(footer);setCentralWidget(central);
    central->setFocusPolicy(Qt::ClickFocus);central->setFocus(Qt::OtherFocusReason);updateState();
}
void Window::updateState(){
    dirty=project!=saved;bool fresh=project==computed&&!result.isEmpty();
    const auto count=project["sections"].toArray().size();
    setWindowTitle(project["name"].toString()+(dirty?"  •  ":"  —  ")+QString::number(count)+
        (count==1?" section":" sections")+"  —  LinacLab "+qApp->applicationVersion());
    undoAct->setEnabled(!undoList.isEmpty()&&!ctx);redoAct->setEnabled(!redoList.isEmpty()&&!ctx);
    exportAct->setEnabled(fresh&&!ctx);
    updateRunStrip();
    if(status){
        QString s=message;
        if(ctx)s="Use Cancel to stop the calculation.";
        else if(page==1 && diagramScope==Diagram::Structure && (s.isEmpty() || s=="Run complete"))
            s="Open a section with a click or ↑ ↓ and Return";
        else if(s.isEmpty()&&page==1&&result.isEmpty())s="Drag section tabs to reorder   ·   Select a component to edit its settings";
        else if(s.isEmpty())s=fresh?"Run complete":result.isEmpty()?"Ready to calculate":"Inputs changed. Run again to update results.";
        s+=(dirty?"    •    Unsaved changes":"");
        status->setText(s);status->setToolTip(s);
    }
}
void Window::change(Obj data,int newIndex,bool redraw){
    if(ctx||project==data)return;
    undoList<<Change{project,index};if(undoList.size()>60)undoList.removeFirst();redoList.clear();
    project=data;if(newIndex>=0)index=newIndex;
    message.clear();updateState();
    if(redraw||page==4)queue();
    else if(refreshSweep)refreshSweep();
    else if(diagram)syncDiagram();
}
void Window::history(bool forward){
    auto &from=forward?redoList:undoList;auto &to=forward?undoList:redoList;
    if(from.isEmpty()||ctx)return;
    to<<Change{project,index};auto state=from.takeLast();project=state.data;index=state.section;message.clear();queue();
}
void Window::setProject(Obj data,QString file){
    ll::validate(data);
    if(project.isEmpty())for(auto *a:projectActions)a->setEnabled(true);
    layoutSection=-1;
    requestedPhase=-1;
    if(data["name"].toString().startsWith("Orion · ") && data["sections"].toArray().size()==5){
        grid=ll::jsonFile(":/examples/Orion patterns.json");
        setProperty("optimizationMode",0);
    }
    else if(grid==ll::jsonFile(":/examples/Orion patterns.json") || grid==ll::jsonFile(":/examples/Orion counts.json")){
        grid=ll::jsonFile(":/examples/strict-grid.json");
        grid["order"]=Arr{"1.beta_g","1.transition_beta"};
    }
    project=saved=data;path=file;result=computed=Obj{};index=0;geometry=rfPage=0;page=1;
    runTick.stop();runNumber=runDone=runTotal=0;
    betaGrid.clear();
    undoList.clear();redoList.clear();message.clear();
    if(!path.isEmpty())remember(path);
    refresh();
}
void Window::loadExample(QString key){
    auto p=example(key);
    if(key=="balanced-power"){
        grid=ll::jsonFile(":/examples/strict-grid.json");
        grid["order"]=Arr{"1.beta_g","1.transition_beta"};
        p["name"]="350 MeV H⁻ linac";
        Arr sections=p["sections"].toArray();
        for(int i=0;i<sections.size();i++){
            auto s=sections.at(i).toObject();s["name"]=i?"High beta":"Low beta";sections[i]=s;
        }
        p["sections"]=sections;
    }
    setProject(p);
}
void Window::closeEvent(QCloseEvent *e){
    if(ctx){ctx->stop=true;watcher.waitForFinished();finish();}
    if(!abandon()){e->ignore();return;}
    if(!testing)QSettings().setValue("geometry",saveGeometry());e->accept();
}
