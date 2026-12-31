#include "window.h"
#include <exception>
namespace {
template<class T>
T *visibleControl(QWidget *host,const QString &id){
    auto *control=host->findChild<T*>(id);
    if(!control || !control->isVisible())ll::fail("Missing desktop control: "+id);
    return control;
}

void chooseEmpty(QWidget *host,const QString &id,const QString &value){
    auto *box=visibleControl<QComboBox>(host,id);
    int row=box->findData(value);
    if(!box->isEnabled() || box->currentIndex()!=-1 || row<0)ll::fail("Expected unselected "+id+" with option "+value);
    box->setCurrentIndex(row);
}

// Exercise a modal form without letting a failed check unwind through Qt's event loop.
void newProjectDialog(const std::function<void()> &activate,bool cancel){
    bool opened=false;
    std::exception_ptr failure;
    QTimer input;
    input.setSingleShot(true);
    QObject::connect(&input,&QTimer::timeout,[&]{
        auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(!dialog)return;
        try{
            if(dialog->objectName()!="newProject")ll::fail("Unexpected new-project dialog");
            opened=true;
            auto next=[&]{visibleControl<QPushButton>(dialog,"next")->click();};
            auto enter=[&](std::initializer_list<QPair<QString,QString>> fields){
                for(const auto &[id,value]:fields){
                    if(auto *field=dialog->findChild<QLineEdit*>(id)){
                        if(!field->isVisible() || !field->isEnabled() || !field->text().isEmpty())
                            ll::fail("Expected a blank editable field: "+id);
                        field->insert(value);
                    }else chooseEmpty(dialog,id,value);
                }
            };
            next();
            if(!dialog->isVisible() || visibleControl<QLabel>(dialog,"notice")->text().isEmpty())
                ll::fail("The empty beam form needs an error message");
            enter({{"projectName","First proton linac"},{"mass","938.27208816"},{"charge","1"},
                   {"energy","10"},{"current","5"},{"optics","matched"},{"emitX","0.2"},{"emitY","0.2"},
                   {"sigma","4"},{"substeps","1"},{"phaseModel","work"}});
            next();
            if(cancel){
                visibleControl<QPushButton>(dialog,"cancel")->click();
                if(dialog->isVisible() || dialog->result()!=QDialog::Rejected)ll::fail("Cancel must dismiss the wizard");
                return;
            }
            enter({{"sectionName","Injector"},{"target","9"},{"frequency","162.5"},{"beta","0.12"},
                   {"gradient","5"},{"cells","2"},{"rfMode","pi"},{"radius","20"},{"fraction","0"}});
            next();
            if(visibleControl<QLabel>(dialog,"notice")->text().isEmpty())ll::fail("Accepted a target below injection");
            visibleControl<QLineEdit>(dialog,"target")->setText("30");
            next();
            enter({{"lattice","doublet"},{"modules","1"},{"cavities","2"},{"gap","80"},{"warm","150"},
                   {"endGap","75"},{"tail","100"},{"focus","50"},{"limit","80"},{"magnetLength","200"},
                   {"spacing","100"},{"bore","30"}});
            next();
            enter({{"phaseStart","-32"},{"phaseEnd","-22"},{"phaseStep","2"},{"finish","trim"},
                   {"fieldMode","auto"},{"scale","1"},{"power","15"},{"advance","85"}});
            next();
            if(dialog->isVisible())ll::fail("Could not create the first design");
        }catch(...){
            failure=std::current_exception();
            dialog->reject();
        }
    });
    input.start(0);
    activate();
    if(failure)std::rethrow_exception(failure);
    if(!opened)ll::fail("File → New project did not open the blank wizard");
}
}
// Exercise the real application widgets, worker, and solver in an isolated window.
void Window::inspectDesktop(QString folder){
    auto expect=[](bool ok,QString check){if(!ok)ll::fail("Desktop check failed: "+check);};
    if(!folder.isEmpty())expect(QDir().mkpath(folder),"create capture directory");
    auto settle=[](){
        for(int i=0;i<4;i++){
            QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
            QApplication::processEvents();
        }
    };
    auto shot=[&](QString id){
        settle();
        if(!folder.isEmpty()){
            auto sc=central->findChild<QScrollArea*>();
            qInfo().noquote()<<id<<size()<<"scroll extent"<<sc->horizontalScrollBar()->maximum()<<sc->verticalScrollBar()->maximum();
            expect(grab().save(folder+"/"+id+".png"),"write "+id);
        }
    };
    auto go=[&](int n){
        auto tabs=central->findChildren<QPushButton*>("nav");
        expect(tabs.size()==5,"navigation");tabs[n]->click();settle();expect(page==n,"tab switch");
    };
    auto calculate=[&](QString task,QString button={}){
        settle();
        const int previous=runNumber;
        if(!button.isEmpty())visibleControl<QPushButton>(central,button)->click();
        else if(task=="run")runButton->click();else start(task);
        expect(ctx && runTick.isActive() && runStrip->isVisible() && progress->isVisible() &&
            runNumber==previous+1 && runLabel->text().contains("running"),"show running state immediately for "+task);
        QElapsedTimer t;t.start();
        while(ctx&&t.elapsed()<60000){settle();QThread::msleep(3);}
        settle();expect(!ctx&&page==4&&computed==project&&!result.isEmpty(),task);
        expect(!runTick.isActive() && runStrip->isVisible() && !progress->isVisible() && runEnded.isValid() &&
            runLabel->text().endsWith(QString("#%1 complete").arg(previous+1)) &&
            runTiming->text().contains(runEnded.toString("HH:mm:ss")),"completed run with timestamp");
    };
    resize(1440,940);show();settle();
    expect(project.isEmpty() && grid.isEmpty() && central && !saveAct->isEnabled(),"empty launch");
    auto *license=findChild<QAction*>("showLicense");
    expect(license && license->isEnabled(),"license available before project creation");
    bool licenseVisible=false;
    QTimer::singleShot(0,this,[&]{
        auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(!dialog)return;
        auto *terms=dialog->findChild<QPlainTextEdit*>();
        licenseVisible=terms && terms->isReadOnly() &&
            terms->toPlainText().contains("Version 3, 29 June 2007") &&
            terms->toPlainText().contains("END OF TERMS AND CONDITIONS");
        dialog->reject();
    });
    license->trigger();settle();
    expect(licenseVisible,"read the bundled GPL in Help");
    newProjectDialog([&]{visibleControl<QPushButton>(central,"startBlank")->click();},true);settle();
    expect(project.isEmpty() && grid.isEmpty() && !dirty,"cancel returns to the empty launcher");
    loadExample("balanced-power");settle();
    expect(sectionTabs&&diagram&&sectionTabs->count()==2,"balanced-power example");
    shot("Sections");
    const auto original=project;
    sectionTabs->setCurrentIndex(1);settle();expect(index==1,"section navigation");
    shot("HighBeta");sectionTabs->setCurrentIndex(0);settle();
    auto *edit=central->findChild<QLineEdit*>("cavities");expect(edit!=nullptr,"cavity control");
    auto before=diagram->summary;
    edit->setText("4");edit->setModified(true);edit->editingFinished();settle();
    expect(section()["cavities"]==4&&before!=diagram->summary,"live geometry");
    history(false);settle();expect(project==original,"undo");
    history(true);settle();expect(section()["cavities"]==4,"redo");history(false);settle();
    sectionTabs->moveTab(0,1);settle();expect(index==1&&section()["beta_g"]==.44,"tab move");
    ll::validate(project);history(false);settle();
    addSection(true);settle();expect(sectionTabs->count()==3,"duplicate");ll::validate(project);
    removeSection();settle();expect(project==original,"remove");
    addSection(false);settle();ll::validate(project);history(false);settle();
    expect(project==original,"restore after add");index=0;
    for(QString kind:{"triplet","fodo","solenoid","doublet"}){
        auto *l=central->findChild<QComboBox*>("focusing.kind");expect(l,"lattice selector");
        l->setCurrentIndex(l->findData(kind));l->activated(l->currentIndex());settle();
        expect(section()["focusing"].toObject()["kind"]==kind&&diagram->summary.contains("m per period"),kind);
        if(kind=="fodo")shot("FODO");
    }
    loadExample("balanced-power");settle();
    diagram->navigate("warm");settle();expect(geometry==1,"drift selection");shot("Spacing");
    diagram->navigate("RF");settle();expect(page==2,"cavity selection");shot("RF");
    auto *shortcut=findChild<QAction*>("openTransit");
    expect(shortcut&&shortcut->shortcut()==QKeySequence("Ctrl+T"),"transit shortcut");
    shortcut->trigger();settle();
    auto preview=[&](int expected){
        settle();
        auto *table=central->findChild<QTableView*>("curveSamples");
        auto *exportButton=central->findChild<QPushButton*>("curveExport");
        expect(table&&exportButton&&page==2&&rfPage==transitPage,"preview controls");
        QElapsedTimer timer;timer.start();
        while(table->model()->rowCount()!=expected&&timer.elapsed()<8000){settle();QThread::msleep(4);}
        expect(table->model()->rowCount()==expected&&exportButton->isEnabled()==(expected>0),"preview samples");
        return table;
    };
    auto *curve=preview(131);
    expect(result.isEmpty()&&project==original,"preview independent of a run");
    shot("Transit");
    auto setGrid=[&](QString name,QString value){
        auto *w=central->findChild<QLineEdit*>(name);expect(w,"β input");w->setText(value);
    };
    setGrid("betaStart","0.1");setGrid("betaEnd","0.9");setGrid("betaStep","0.01");
    preview(81);
    auto *curveTabs=central->findChild<QTabBar*>("curveViews");
    expect(curveTabs,"preview tabs");curveTabs->setCurrentIndex(1);
    expect(curve->model()->index(80,1).data(Qt::UserRole).toDouble()==.9,"custom grid end");
    curve->selectRow(12);shot("TransitTable");
    curveTabs->setCurrentIndex(0);
    setGrid("betaStep","0");preview(0);
    setGrid("betaStep","0.001");sectionTabs->setCurrentIndex(1);
    preview(801);expect(!dirty&&result.isEmpty(),"preview settings do not change the beamline");
    auto *resetGrid=central->findChild<QPushButton*>("autoGrid");expect(resetGrid,"automatic range");
    resetGrid->click();curve=preview(131);
    expect(std::abs(curve->model()->index(0,1).data(Qt::UserRole).toDouble()-.18)<1e-12,"section beta range");
    auto *quantity=central->findChild<QComboBox*>("curveQuantity");expect(quantity,"trace selector");
    quantity->setCurrentIndex(quantity->findData("e0t_mv_m"));shot("TransitHigh");
    auto *input=central->findChild<QLineEdit*>("gradient_mv_m");
    expect(input,"gradient input");input->setText("12");input->setModified(true);input->editingFinished();
    preview(131);expect(dirty&&section()["gradient_mv_m"]==12,"live preview input");
    history(false);settle();preview(131);expect(project==original,"undo live field change");
    sectionTabs->setCurrentIndex(0);settle();resize(1280,800);appearance(22,true);preview(131);shot("TransitLarge");
    appearance(16,false);preview(131);shot("TransitLight");
    appearance(16,true);resize(1440,940);settle();
    for(int n=1;n<4;n++){rfPage=n;queue();shot("RF"+QString::number(n));}
    go(0);shot("Beam");go(3);shot("Optimization");
    auto savedGrid=grid;
    QAction *combined=nullptr;
    for(auto *item:central->findChildren<QAction*>())if(item->text().contains("180 trials"))combined=item;
    expect(combined,"joint scan preset");combined->trigger();settle();
    expect(grid["objective"]=="cavities"&&ll::validateGrid(project,grid)==180,"joint scan ready");
    shot("JointScan");
    // Exercise the joint preset on a short subset in the regular smoke test.
    grid["axes"]=Obj{{"1.beta_g",Arr{.44}},{"1.transition_beta",Arr{.53,.52}},
                     {"1.cavities",Arr{2}},{"2.cavities",Arr{3,2}}};
    calculate("scan");
    expect(result["cavities"].toArray().size()==42&&result["scan"].toObject()["selected"]==4,"fewest total cavities");
    shot("CountResults");
    history(false);settle();expect(project==original,"undo optimization");
    grid=savedGrid;loadExample("balanced-power");go(4);shot("Empty");
    calculate("run");
    expect(std::abs(result["energy_mev"].toDouble()-350)<1e-6&&result["cavities"].toArray().size()==51,"H-minus design");
    shot("Results");
    auto combo=[&](QString name)->QComboBox*{
        for(auto *w:central->findChildren<QComboBox*>())if(w->accessibleName()==name)return w;
        ll::fail("Missing chart control "+name);
    };
    auto *preset=combo("Chart preset"),*filter=combo("Section to display"),*overlay=combo("Second trace or none");
    preset->setCurrentIndex(preset->findData("profiles"));settle();
    expect(preset->currentText()=="Transit time factor"&&filter->currentIndex()==0&&!overlay->isEnabled(),"combined curves");
    shot("TransitComparison");
    filter->setCurrentIndex(1);settle();expect(overlay->isEnabled(),"single-section secondary axis");
    filter->setCurrentIndex(0);preset->setCurrentIndex(0);settle();
    auto *views=central->findChild<QTabBar*>();expect(views,"result views");views->setCurrentIndex(1);shot("Tables");views->setCurrentIndex(2);shot("Checks");
    go(1);setValue("cavities",3);go(4);expect(!exportAct->isEnabled(),"invalidate export");
    history(false);settle();expect(exportAct->isEnabled(),"restore export");
    resize(1280,800);go(1);geometry=0;queue();shot("Laptop");
    appearance(22,true);shot("Large");appearance(16,false);shot("Light");appearance(16,true);settle();
    loadExample("compare");calculate("compare");expect(result["comparisons"].toArray().size()==4,"compare");
    shot("Comparison");
    go(3);auto *modes=central->findChild<QTabBar*>("optimizationTabs");
    expect(modes,"optimization modes");modes->setCurrentIndex(1);shot("LatticeStudy");
    modes=central->findChild<QTabBar*>("optimizationTabs");modes->setCurrentIndex(2);shot("RFStudy");
    calculate("optimize");expect(!result["candidates"].toArray().isEmpty(),"optimize");
    loadExample("proton");go(0);
    auto *toggle=central->findChild<QCheckBox*>();expect(toggle&&toggle->isChecked(),"optics control");
    toggle->click();settle();expect(!project.contains("optics"),"optics off");
    ll::validate(project);calculate("run");expect(!result.contains("optics"),"RF only");
    history(false);settle();expect(project.contains("optics"),"restore optics");
    study["trials"]=4;calculate("study");expect(result["trials"].toArray().size()==4,"errors");
    calculate("slope");expect(section().contains("settings"),"rephase");
    loadExample("compare");grid=ll::jsonFile(":/examples/scan-spec.json");calculate("scan");
    expect(result["candidates"].toArray().size()==16,"mixed grid");
    start("run");ctx->stop=true;watcher.waitForFinished();settle();expect(!ctx&&message.contains("cancelled"),"cancel");
    resize(1440,940);
    loadExample("Orion");settle();
    const int patternTrials=ll::validateGrid(project,grid);
    expect(patternTrials==150,"Orion pattern grid");
    auto setView=[&](Diagram::Scope choice,int unit=0){
        expect(layoutScope && layoutScope->isTabVisible(choice),"schematic option");
        layoutScope->setCurrentIndex(choice);settle();
        if(unit){
            expect(layoutUnit && layoutUnit->isVisible() && layoutUnit->count()>unit,"unit selector");
            layoutUnit->setCurrentIndex(unit);settle();
        }
    };
    auto waitLayout=[&]{
        QElapsedTimer timer;timer.start();
        while(ctx && timer.elapsed()<60000){settle();QThread::msleep(3);}
        settle();expect(!ctx && page==1 && computed==project,"calculate schematic in place");
    };
    auto summaryHas=[&](QString part){return diagram&&diagram->summary.contains(part);};
    const auto orion=project;
    expect(diagramScope==Diagram::Cryomodule && summaryHas("4 cavities") && summaryHas("4 solenoids")
           && summaryHas("2.819 m"),"Capture full module default");
    shot("CaptureModule");
    setView(Diagram::Period,3);expect(summaryHas("0.705 m per period"),"Capture last period");
    shot("CapturePeriod");
    setView(Diagram::Cryomodule);
    expect(project==orion && !dirty && undoList.empty() && result.isEmpty(),"view only");
    sectionTabs->setCurrentIndex(1);settle();
    expect(summaryHas("6 cavities") && summaryHas("2.714 m"),"baseline Ramp module");
    sectionTabs->setCurrentIndex(2);settle();
    expect(section()["cavity_pattern"].toArray()==Arr{1,2,1},"Bridge cycle");
    expect(summaryHas("4 cavities") && summaryHas("2.839 m"),"Bridge module");
    shot("Bridge");
    setView(Diagram::Cycle);expect(summaryHas("3 periods"),"Bridge cycle view");
    setView(Diagram::Period,1);expect(summaryHas("1.242 m per period"),"two-cavity period length");
    setView(Diagram::Period,2);expect(summaryHas("0.799 m per period"),"singleton period length");
    auto enterCounts=[&](QString counts) {
        auto *field=central->findChild<QLineEdit*>("cavities");expect(field,"edit pattern");
        field->setText(counts);field->setModified(true);field->editingFinished();settle();
    };
    enterCounts("1--1");expect(project==orion,"reject malformed cycle");
    enterCounts("2");expect(!section().contains("cavity_pattern"),"restore uniform section");
    enterCounts("1-2-1");expect(project==orion,"restore cycle");
    auto phase=[&](int slot,QString title){
        auto *b=central->findChild<QPushButton*>("phaseAdvance");
        expect(b && b->menu() && b->menu()->actions().size()==2,"phase plots menu");
        b->menu()->actions().at(slot)->trigger();settle();
        expect(combo("Chart preset")->currentText()==title,"phase preset");
        for(QString id:{"phaseX","phaseY","phaseZ"}){
            auto *plane=central->findChild<QCheckBox*>(id);
            expect(plane && plane->isVisible() && plane->isChecked(),"phase plane "+id);
            plane->click();settle();plane->click();settle();
        }
    };
    calculate("run");
    expect(result["cavities"].toArray().size()==76 && result["modules"]==19 &&
           result["periods"].toArray().size()==40,"Orion baseline layout");
    go(1);setView(Diagram::Structure);
    expect(summaryHas("76 cavities") && summaryHas("54.206 m"),"baseline structure");
    go(4);phase(0,"Phase advance per period");shot("BaselinePeriod");
    phase(1,"Phase advance per metre");shot("BaselineMetre");
    go(3);shot("Patterns");
    QAction *expand=nullptr;
    for(auto *item:central->findChildren<QAction*>()){
        if(item->isVisible() && item->text()=="Edit full list of cavity patterns"){expand=item;break;}
    }
    expect(expand && expand->isVisible(),"pattern editor shortcut");
    const auto allPatterns=grid;
    bool dialogOK=false;
    QTimer::singleShot(0,this,[&]{
        auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(!dialog)return;
        auto *text=dialog->findChild<QPlainTextEdit*>();
        auto *buttons=dialog->findChild<QDialogButtonBox*>();
        dialogOK=text && buttons && text->toPlainText().contains('-');
        if(dialogOK)buttons->button(QDialogButtonBox::Ok)->click();
        if(dialog->isVisible())dialog->reject();
    });
    expand->trigger();settle();expect(dialogOK && grid==allPatterns,"pattern list round trip");
    calculate("scan","scanRun");
    expect(runTiming->text().contains("150 of 150") && result["candidates"].toArray().size()==patternTrials,
           "completed scan counts");
    expect(result["scan"].toObject()["selected"]==33 && result["cavities"].toArray().size()==70 &&
           result["modules"]==18 && std::abs(result["energy_mev"].toDouble()-174)<1.e-6,
           "minimum cavity design from pattern scan");
    const auto selected=project;
    loadExample("Orion optimized");settle();
    expect(project["sections"]==selected["sections"],"bundled optimized project");
    shot("CaptureOptimized");
    resize(1280,800);appearance(22,true);shot("CaptureLarge");appearance(16,false);shot("CaptureLight");
    appearance(16,true);resize(1440,940);settle();
    sectionTabs->setCurrentIndex(1);settle();
    expect(summaryHas("8 cavities") && summaryHas("3.264 m"),"first optimized Ramp module");
    setView(Diagram::Cryomodule,1);
    expect(summaryHas("9 cavities") && summaryHas("3.539 m"),"second optimized Ramp module");
    setView(Diagram::Period);expect(unitIndex==3,"corresponding Ramp period");
    setView(Diagram::Cryomodule);expect(unitIndex==1,"corresponding Ramp module");
    setView(Diagram::Section);waitLayout();
    expect(summaryHas("2 modules") && summaryHas("17 cavities")
                    && summaryHas("6.923 m"),"calculate section in place");
    shot("RampSection");
    const auto priorResult=result;
    sectionTabs->setCurrentIndex(3);settle();
    setView(Diagram::Cryomodule);expect(summaryHas("3 cavities") && summaryHas("1.509 m"),"external module");
    setView(Diagram::Cryomodule,5);expect(summaryHas("2 cavities") && summaryHas("1.024 m"),"short external module");
    setView(Diagram::Section);expect(summaryHas("17 cavities")&&summaryHas("6 modules"),"Booster section");
    shot("BoosterSection");
    sectionTabs->setCurrentIndex(4);settle();
    setView(Diagram::Cryomodule);expect(summaryHas("3 cavities") && summaryHas("2.176 m"),"Exit module");
    setView(Diagram::Section);expect(summaryHas("12 cavities")&&summaryHas("4 modules"),"Exit section");
    expect(!dirty && result==priorResult && undoList.empty(),"view preserves calculation");
    auto editTarget=[&]{setValue("target_mev",section()["target_mev"].toDouble()+.25);settle();};
    editTarget();
    expect(diagramScope!=Diagram::Section,"changes invalidate solved layout");history(false);settle();
    setView(Diagram::Structure);
    expect(diagramScope==Diagram::Structure && !sectionControls->isVisible() && !layoutUnit->isVisible() &&
        summaryHas("5 sections") && summaryHas("70 cavities") && summaryHas("37 periods") &&
        summaryHas("18 modules") && summaryHas("49.553 m"),"optimized structure totals");
    sectionTabs->setCurrentIndex(0);settle();
    expect(diagramScope==Diagram::Structure && summaryHas("70 cavities"),"keep structure across section tabs");
    shot("EntireStructure");
    expect(central->findChild<QScrollArea*>()->horizontalScrollBar()->maximum()==0,"overview width");
    resize(940,650);appearance(22,false);shot("StructureLarge");
    expect(central->findChild<QScrollArea*>()->horizontalScrollBar()->maximum()==0,"large type structure width");
    appearance(16,true);resize(1440,940);settle();
    auto diagramKey=[&](int key){
        QKeyEvent event(QEvent::KeyPress,key,Qt::NoModifier);
        QApplication::sendEvent(diagram,&event);settle();
    };
    diagramKey(Qt::Key_Down);diagramKey(Qt::Key_Return);
    expect(index==1 && diagramScope==Diagram::Section && summaryHas("17 cavities") && sectionControls->isVisible(),
        "open a section from overview");
    setView(Diagram::Period);setView(Diagram::Cryomodule);setView(Diagram::Structure);
    expect(result==priorResult && !dirty && redoList.size()==1 && undoList.empty(),"overview preserves results and history");
    go(4);
    auto *chart=combo("Chart preset");
    chart->setCurrentIndex(chart->findData("envelope"));settle();
    expect(chart->currentText()=="Beam envelope" && !result["envelope"].toArray().isEmpty(),"Orion beam envelope");
    shot("OrionEnvelope");
    phase(0,"Phase advance per period");shot("PhasePeriod");
    phase(1,"Phase advance per metre");shot("PhaseMetre");
    go(1);showPhaseAdvance();settle();
    expect(page==4 && combo("Chart preset")->currentText()=="Phase advance per period","phase shortcut");
    showPhaseAdvance(true);settle();
    expect(combo("Chart preset")->currentText()=="Phase advance per metre","phase per metre shortcut");
    // Run the uniform counts preset from the same baseline as the pattern search.
    loadExample("Orion");go(3);
    QAction *countsPreset=nullptr;
    for(auto *item:central->findChildren<QAction*>())
        if(item->text().contains("27 trials"))countsPreset=item;
    expect(countsPreset,"Orion cavity count preset");countsPreset->trigger();settle();
    expect(grid["objective"]=="length" && ll::validateGrid(project,grid)==27,"uniform count grid");
    calculate("scan","scanRun");
    expect(result["scan"].toObject()["selected"]==22 && result["candidates"].toArray().size()==27 &&
           result["cavities"].toArray().size()==72 && std::abs(result["length_m"].toDouble()-50.313)<.0005,
           "shortest layout from Orion count scan");
    const auto uniform=project;
    loadExample("Orion alternate");settle();
    expect(project["sections"]==uniform["sections"],"bundled count scan project");
    setView(Diagram::Structure);waitLayout();
    expect(runStrip->isVisible() && runLabel->text()=="Structure run #1 complete","completion in overview");
    expect(!dirty && undoList.empty() && summaryHas("72 cavities") && summaryHas("50.313 m"),"overview from unsolved project");
    editTarget();
    expect(diagramScope!=Diagram::Structure && sectionControls->isVisible(),"invalidate structure on edit");
    history(false);settle();go(4);
    expect(result["cavities"].toArray().size()==72 &&
        std::abs(result["optics"].toObject()["min_clearance_mm"].toDouble()-21.189)<.001,"alternate aperture margin");
    phase(1,"Phase advance per metre");shot("AlternateMetre");
    // Explicit counts should work without a run, including a tail and a
    // partially specified project where other sections have been removed.
    auto fixed=orion;
    auto first=fixed["sections"].toArray().first().toObject();
    first["period_count"]=4;first["tail_m"]=.25;first["mirror_period"]=true;
    fixed["sections"]=Arr{first};
    setProject(fixed);settle();setView(Diagram::Structure);
    expect(!ctx && result.isEmpty() && summaryHas("1 section") && summaryHas("1 module") &&
        summaryHas("4 cavities") && summaryHas("3.069 m"),"one fixed section with a tail");
    const QPointF pos(diagram->width()*.5,diagram->height()*.62);
    QMouseEvent press(QEvent::MouseButtonPress,pos,diagram->mapToGlobal(pos),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(diagram,&press);settle();
    expect(diagramScope==Diagram::Section && summaryHas("3.069 m"),"click overview row");
    loadExample("Orion optimized");settle();
    switchDiagram(Diagram::Structure);
    expect(bool(ctx),"start overview calculation");ctx->stop=true;
    watcher.waitForFinished();settle();
    expect(!ctx && result.isEmpty() && diagramScope==Diagram::Cryomodule && !dirty,"cancel structure run");
    loadExample("Orion optimized");settle();
    expect(!runStrip->isVisible() && runNumber==0 && windowTitle().contains("5 sections"),"reset run on open");
    calculate("run");
    const auto solved=result;
    calculate("run");
    expect(runLabel->text()=="Design run #2 complete" && result==solved,"repeat identical design from Results");
    shot("RunComplete");
    go(1);setView(Diagram::Structure);
    expect(runLabel->text()=="Design run #2 complete","keep run identity in structure view");
    editTarget();
    expect(runLabel->text().startsWith("Inputs changed") && !exportAct->isEnabled(),"mark stale run");
    history(false);settle();
    expect(runLabel->text()=="Design run #2 complete" && exportAct->isEnabled(),"restore after undo");
    go(3);start("scan");
    QElapsedTimer scanTime;scanTime.start();
    while(ctx && runDone<3 && scanTime.elapsed()<10000){settle();QThread::msleep(3);}
    expect(ctx && runTotal==patternTrials && runDone>=3 && progress->maximum()==patternTrials &&
        progress->value()==runDone && runTiming->text().contains(QString("of %1").arg(patternTrials)),"live scan counts");
    queue();settle();
    expect(progress->isVisible() && progress->value()==runDone && runButton->text()=="Cancel","retain progress on refresh");
    shot("ScanRunning");
    runButton->click();
    expect(!runButton->isEnabled() && runLabel->text().contains("cancelling"),"cancelling feedback");
    watcher.waitForFinished();settle();
    expect(!ctx && !runTick.isActive() && runLabel->text()=="Parameter scan #3 cancelled" &&
        result==solved && message.contains("retained"),"cancel retains previous result");
    auto bad=project;bad["substeps"]=0;change(bad);settle();
    bool failed=false;
    try{start();}catch(const std::runtime_error &){failed=true;}
    settle();
    expect(failed && !ctx && runLabel->text()=="Design run #4 failed" && result==solved &&
        !exportAct->isEnabled() && message.contains("substeps"),"failed validation keeps diagnostic and stale result");
    // Repeat the first-design lesson using just the visible controls, with no example or scan preset.
    history(false);settle();
    QAction *create=nullptr;
    for(auto *a:findChildren<QAction*>())if(a->shortcut()==QKeySequence::New)create=a;
    expect(create && create->isEnabled(),"File → New project");
    const auto priorProject=project,priorGrid=grid;
    auto newCommand=[create]{create->trigger();};
    newProjectDialog(newCommand,true);settle();
    expect(project==priorProject && result==solved && grid==priorGrid,"cancel retains the open design and its scan");
    newProjectDialog(newCommand,false);settle();
    expect(project["name"]=="First proton linac" && project["sections"].toArray().size()==1 &&
           section()["name"]=="Injector" && section()["cavities"]==2 && section()["target_mev"]==30 &&
           path.isEmpty() && dirty && undoList.isEmpty() && result.isEmpty() && grid.isEmpty(),"fresh project");
    const auto baseline=project;
    calculate("run");
    expect(result["cavities"].toArray().size()==16 && result["periods"].toArray().size()==8 &&
           std::abs(result["length_m"].toDouble()-13.082)<.0005 &&
           std::abs(result["energy_mev"].toDouble()-30)<1.e-6,"first design baseline");
    go(3);
    auto ready=[&](bool enabled){
        for(QString id:{"scanSave","scanRun"})
            expect(visibleControl<QPushButton>(central,id)->isEnabled()==enabled,"grid readiness for "+id);
    };
    ready(false);
    expect(!central->findChild<QComboBox*>("scanSection"),"no inherited grid rows");
    visibleControl<QPushButton>(central,"scanAdd")->click();settle();
    chooseEmpty(central,"scanSection","1");settle();
    chooseEmpty(central,"scanParameter","cavities");settle();
    auto *values=visibleControl<QLineEdit>(central,"scanValues");
    expect(values->text().isEmpty() && values->isEnabled(),"no inherited candidate values");
    values->insert("1, 2, 3, 4");values->editingFinished();settle();
    ready(false);
    chooseEmpty(central,"scanObjective","length");settle();
    ready(true);
    calculate("scan","scanRun");
    expect(grid["axes"].toObject()["1.cavities"].toArray()==Arr{1,2,3,4} && grid["objective"]=="length" &&
           result["candidates"].toArray().size()==4 && result["scan"].toObject()["selected"]==3 &&
           section()["cavities"]==3 && result["cavities"].toArray().size()==18 &&
           result["periods"].toArray().size()==6 && std::abs(result["length_m"].toDouble()-12.545)<.0005 &&
           std::abs(result["energy_mev"].toDouble()-30)<1.e-6,"shortest layout from a blank grid");
    history(false);settle();expect(project==baseline,"undo the first optimization");
    hide();qInfo()<<"LinacLab desktop checks passed";
}
