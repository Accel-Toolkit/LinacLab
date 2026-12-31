#pragma once
#include "diagram.h"
#include <QFutureWatcher>
#include <optional>
class Window final : public QMainWindow{
public:
    explicit Window(bool testing=false);
    ~Window() override;
    void loadExample(QString file);
    void loadPath(QString path);
    void inspectDesktop(QString folder);
    void refresh();
    void start(QString task="run");
    void showTransit();
    void showPhaseAdvance(bool perMetre=false);
    void closeEvent(QCloseEvent *event)override;
private:
    struct Output { Obj project,result;QString error;std::optional<Diagram::Scope> layout; };
    struct Change {Obj data;int section;};
    QList<Change> undoList,redoList;
    Obj project,saved,computed,result,grid,study;
    QString path,message;
    int index=0,page=1,geometry=0,rfPage=0,plotIndex=0;
    int requestedPhase=-1;
    static constexpr int transitPage=4;
    // A custom grid stays comparable between sections without changing the project.
    QStringList betaGrid;
    std::function<void()> refreshSweep;
    bool rebuildQueued=false,testing=false,dirty=false;
    QPointer<Diagram> diagram;
    QPointer<QTabBar> layoutScope;
    QPointer<QComboBox> layoutUnit;
    QPointer<QWidget> sectionControls;
    int layoutSection=-1,unitIndex=0;
    Diagram::Scope diagramScope=Diagram::Period;
    QVector<int> installedPeriods()const;
    void switchDiagram(Diagram::Scope next);
    void syncDiagram();
    QPointer<QLabel> geometryLabel,status;
    QPointer<QLineEdit> name;
    QPointer<QWidget> central;
    QPointer<QTabBar> sectionTabs;
    QPointer<QPushButton> runButton;
    QPointer<QFrame> runStrip;
    QPointer<QLabel> runIcon,runLabel,runTiming;
    QPointer<QProgressBar> progress;
    // Keep job state independent of widgets recreated by refresh().
    enum class Outcome { Complete,Cancelled,Failed };
    Outcome outcome=Outcome::Complete;
    int runNumber=0,runDone=0,runTotal=0;
    QString runName;
    QTimer runTick;
    QElapsedTimer runClock;
    QTime runEnded;
    qint64 runMs=0;
    void updateRunStrip();
    void updateRunTiming();
    void endRun(Outcome state,QString error={});
    QFutureWatcher<Output> watcher;
    std::shared_ptr<ll::Context> ctx;
    QAction *undoAct=nullptr,*redoAct=nullptr,*exportAct=nullptr,*saveAct=nullptr;
    QMenu *recents=nullptr;
    Obj section()const{return project.value("sections").toArray().at(index).toObject();}
    void choosePage(int n);
    void updateState();
    void queue();
    void setupMenus();
    void welcome(QAction *create,QAction *openFile,QMenu *examples);
    QList<QAction*> projectActions;
    void remember(QString file);
    void setProject(Obj data,QString file="");
    bool abandon();
    void saveProject(bool as);
    void open();
    void exportZip();
    void exportField(bool binary);
    void loadField(bool program=false);
    void editRaw(QString scope);
    void nativeEditor();
    void history(bool forward);
    void change(Obj data,int newIndex=-1,bool redraw=false);
    void setSection(const Obj &s,bool redraw=false);
    void setValue(QString path,QJsonValue value,bool redraw=false);
    QJsonValue getValue(QString path)const;
    void moveSection(int a,int b);
    void addSection(bool duplicate);
    void removeSection();
    void unlock();
    void appearance(int fs,bool night);
    void action(std::function<void()> fn);
    void warn(QString msg);
    void finish();
    void buildBeam(QVBoxLayout *page);
    void buildSections(QVBoxLayout *page);
    void buildRF(QVBoxLayout *page);
    void buildTransit(QVBoxLayout *page);
    std::function<void(Arr,QString)> transitDisplay(QVBoxLayout *host);
    void buildSearch(QVBoxLayout *page);
    void buildResults(QVBoxLayout *page);
    void sectionBar(QVBoxLayout *page);
    void gridEditor(QVBoxLayout *page);
    void runGrid();
    QVBoxLayout *card(QHBoxLayout *host,QString label,QString icon);
    void field(QVBoxLayout *host,QString label,QString path,QString unit="",QJsonValue fallback={},double factor=1);
    void select(QVBoxLayout *host,QString label,QString path,QString options,QString def="",std::function<void(QString)> callback={});
    void flag(QVBoxLayout *host,QString label,QString path,bool def=false);
    void hint(QVBoxLayout *host,QString msg);
};
