#include "window.h"
#include <algorithm>

namespace {
using namespace ui;
const auto genFilter=QString("GenLinWin text projects (*.gen)");
const auto projectFilter=QString("LinacLab projects (*.json)");
const auto csvFilter=QString("CSV tables (*.csv)");

QString baseName(QString name) {
    name=name.trimmed().replace(QRegularExpression(R"([/\\:*?"<>|])"),"-");
    while(name.endsWith('.') || name.endsWith(' ')) name.chop(1);
    return name.isEmpty()?"LinacLab":name.left(100);
}

QString savePath(QWidget *parent,const QString &title,const QString &suggestion,const QString &filter) {
    QFileDialog dialog(parent,title,suggestion,filter);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix(QFileInfo(suggestion).suffix());
    if(dialog.exec()!=QDialog::Accepted) return {};
    return dialog.selectedFiles().value(0);
}

void finishEditing(QWidget *parent) {
    if(auto *editor=QApplication::focusWidget(); editor && parent->isAncestorOf(editor)) editor->clearFocus();
}

QPlainTextEdit *codeBox(const QString &name,bool readOnly=false) {
    auto *editor=new QPlainTextEdit;
    auto fixed=QFontDatabase::systemFont(QFontDatabase::FixedFont);
    fixed.setPixelSize(ui::size);
    editor->setFont(fixed);
    editor->setAccessibleName(name);
    editor->setReadOnly(readOnly);
    editor->setTabChangesFocus(true);
    editor->setLineWrapMode(QPlainTextEdit::NoWrap);
    return editor;
}

QVBoxLayout *dialogLayout(QDialog &dialog,const QString &title,const QString &description) {
    dialog.setWindowTitle(title);
    dialog.setSizeGripEnabled(true);
    dialog.resize(QSize(830,675).boundedTo(dialog.screen()->availableGeometry().size()-QSize(70,90)));
    auto *root=vertical(&dialog,22,13);
    root->addWidget(text(title,"title"));
    auto *info=text(description,"muted");
    info->setWordWrap(true);
    root->addWidget(info);
    return root;
}

QString asJson(const Obj &object) {
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented));
}

Obj parseJson(QPlainTextEdit *editor) {
    const auto data=editor->toPlainText().toUtf8();
    QJsonParseError error;
    const auto doc=QJsonDocument::fromJson(data,&error);
    if(error.error!=QJsonParseError::NoError) {
        const auto prefix=QString::fromUtf8(data.left(error.offset));
        auto cursor=editor->textCursor();
        cursor.setPosition(std::min<int>(prefix.size(),editor->document()->characterCount()-1));
        editor->setTextCursor(cursor);
        editor->setFocus();
        ll::fail(QString("Line %1, column %2 — %3").arg(cursor.blockNumber()+1).arg(cursor.positionInBlock()+1).arg(error.errorString()));
    }
    if(!doc.isObject()) ll::fail("Enter one JSON object enclosed in braces.");
    return doc.object();
}

template<class Fn> void reportErrors(QLabel *label,Fn fn) {
    label->hide();
    try { fn(); }
    catch(const std::exception &e) {
        label->setText(QString::fromUtf8(e.what()));
        label->show();
    }
}

QString reviewSummary(const Obj &report) {
    const Obj p=report.value("project").toObject();
    const auto beam=p.value("beam").toObject();
    QStringList lines;
    lines<<p.value("name").toString()
         <<QString("Input %1 MeV     Current %2 mA     Charge %3").arg(val(beam["energy_mev"]),val(beam["current_ma"]),val(beam["charge"]))
         <<""<<"GEOMETRY";
    for(const auto row:report.value("geometry").toArray()) {
        const auto g=row.toObject();
        lines<<QString("%1    Map %2 m    Module %3 m    Period %4 m")
            .arg(g["name"].toString(),fmt(g["map_m"].toDouble(),5),fmt(g["module_m"].toDouble(),5),fmt(g["period_m"].toDouble(),5));
    }
    for(const auto key:{"warnings","assumptions"}) {
        lines<<""<<QString(key).toUpper();
        for(const auto v:report.value(key).toArray()) lines<<("•  "+v.toString())<<"";
    }
    return lines.join('\n');
}

// The dialog only returns a project after explicit acceptance. A supported
// numeric edit is written separately, never to the imported source.
Obj nativeReview(QWidget *parent,const QString &path,const QByteArray &bytes,bool inspectFirst) {
    QDialog dialog(parent);
    auto *root=dialogLayout(dialog,"GenLinWin review",QFileInfo(path).fileName()+
        "    •    Only enabled sections are imported. External paths are ignored.");
    auto *options=new QHBoxLayout;
    auto *tabs=new QTabBar;
    tabs->setExpanding(false);
    tabs->addTab("Review");
    tabs->addTab("Inspect");
    tabs->addTab("Edit a copy");
    auto *gaps=new QComboBox;
    gaps->addItem("Nominal cavity edges","nominal");
    gaps->addItem("Full field maps","map");
    gaps->setAccessibleName("Gap reference");
    options->addWidget(tabs);
    options->addStretch();
    options->addWidget(text("Gaps","muted"));
    options->addWidget(gaps);
    root->addLayout(options);
    auto *stack=new QStackedWidget;
    auto *review=codeBox("Import review",true);
    review->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    review->setFont(ui::font());
    auto *inspect=codeBox("Native project inspection",true);
    try { inspect->setPlainText(asJson(ll::inspectGen(bytes))); }
    catch(const std::exception &e) { inspect->setPlainText(QString::fromUtf8(e.what())); }
    stack->addWidget(review);
    stack->addWidget(inspect);
    auto *editPage=new QWidget;
    auto *editLayout=vertical(editPage);
    auto *guide=text("Enter only changed numeric controls in native units. Use header.Ib for current in A or the stored section index and control name, such as 3.Max_Power in W. The original file stays unchanged.","muted");
    guide->setWordWrap(true);
    editLayout->addWidget(guide);
    auto *changes=codeBox("Native numeric changes in JSON");
    changes->setPlaceholderText("{\n    \"header.Ib\": 0.002\n}");
    editLayout->addWidget(changes,1);
    auto *original=codeBox("Original GenLinWin records",true);
    original->setPlainText(QString::fromLatin1(bytes));
    editLayout->addWidget(text("Original records","accent"));
    editLayout->addWidget(original,2);
    stack->addWidget(editPage);
    root->addWidget(stack,1);
    auto *error=text("","notice");
    error->setWordWrap(true);
    error->hide();
    root->addWidget(error);
    auto *actions=new QHBoxLayout;
    auto *saveReview=btn("Save report…","save");
    auto *saveCopy=btn("Save edited copy…","save","primary");
    auto *cancel=btn("Close");
    auto *accept=btn("Import project","open","primary");
    actions->addWidget(saveReview);
    actions->addStretch();
    actions->addWidget(cancel);
    actions->addWidget(accept);
    actions->addWidget(saveCopy);
    root->addLayout(actions);
    Obj report,selected;
    auto showReport=[&]{
        error->hide();
        report={};
        try {
            report=ll::importGen(bytes,gaps->currentData().toString());
            review->setPlainText(reviewSummary(report));
        } catch(const std::exception &e) {
            review->setPlainText("Import unavailable\n\n"+QString::fromUtf8(e.what())+
                "\n\nInspect the original controls or edit a copy. Choose full field maps only if the source distances use that convention.");
        }
        accept->setEnabled(!report.isEmpty());
        saveReview->setEnabled(tabs->currentIndex()==1 || !report.isEmpty());
    };
    auto switchTab=[&](int i){
        error->hide();
        stack->setCurrentIndex(i);
        accept->setVisible(i!=2);
        saveCopy->setVisible(i==2);
        saveReview->setVisible(i!=2);
        saveReview->setEnabled(i==1 || !report.isEmpty());
        saveReview->setText(i==1?"Save inspection…":"Save report…");
    };
    QObject::connect(tabs,&QTabBar::currentChanged,&dialog,switchTab);
    QObject::connect(gaps,&QComboBox::currentIndexChanged,&dialog,showReport);
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    QObject::connect(accept,&QPushButton::clicked,&dialog,[&]{
        selected=report.value("project").toObject();
        dialog.accept();
    });
    const auto info=QFileInfo(path);
    QObject::connect(saveReview,&QPushButton::clicked,&dialog,[&]{
        reportErrors(error,[&]{
            const Obj output=tabs->currentIndex()==1?ll::inspectGen(bytes):report;
            const auto file=savePath(&dialog,"Save native report",info.completeBaseName()+"-review.json","JSON report (*.json)");
            if(file.isEmpty()) return;
            if(QFileInfo(file)==info) ll::fail("Choose a new file to preserve the original.");
            ll::saveFile(file,QJsonDocument(output).toJson());
        });
    });
    QObject::connect(saveCopy,&QPushButton::clicked,&dialog,[&]{
        reportErrors(error,[&]{
            const auto output=ll::editGen(bytes,parseJson(changes),gaps->currentData().toString());
            const auto file=savePath(&dialog,"Save edited GenLinWin copy",info.absoluteDir().filePath(info.completeBaseName()+"-edited.gen"),genFilter);
            if(file.isEmpty()) return;
            if(QFileInfo(file)==info) ll::fail("Choose a new filename to preserve the original .gen file.");
            ll::saveFile(file,output);
            QMessageBox::information(&dialog,"Saved edited copy","Open the new .gen file to review and import the changes.");
        });
    });
    showReport();
    tabs->setCurrentIndex(inspectFirst?1:0);
    switchTab(tabs->currentIndex());
    dialog.exec();
    return selected;
}

Obj withSection(const Obj &p,int index,const Obj &section) {
    auto sections=p.value("sections").toArray();
    sections[index]=section;
    auto next=p;
    next["sections"]=sections;
    return next;
}

// Keep hidden columns in memory while editing. A user can toggle a
// control off and back on without losing its draft values.
class ProgramSheet final : public QWidget {
    QComboBox *axis=new QComboBox;
    QComboBox *interpolation=new QComboBox;
    QCheckBox *match=new QCheckBox("Match advance");
    QTableWidget *table=new QTableWidget(0,5);
    const QStringList controls{"gradient_mv_m","advance_deg_m","transverse_deg","transverse_deg_m"};
    const QStringList labels{"Gradient (MV/m)","Longitudinal (°/m)","Transverse (°)","Transverse (°/m)"};
    QList<QCheckBox*> enabled;
    QStringList order;
    Obj base,section;
    QPushButton *add=nullptr,*remove=nullptr;
    QString numeric(double x) const {
        return QLocale::c().toString(x,'g',QLocale::FloatingPointShortest);
    }
    QString cell(int i,int j) const {
        const auto *item=table->item(i,j);
        return item?item->text().trimmed():QString();
    }
    void updateColumns() {
        for(int j=0;j<controls.size();++j) table->setColumnHidden(j+1,!enabled.at(j)->isChecked());
        match->setEnabled(enabled.at(1)->isChecked());
        table->horizontalHeaderItem(0)->setText(axis->currentText());
    }
    void updateButtons() {
        add->setEnabled(table->rowCount()<1024);
        remove->setEnabled(table->rowCount()>1);
    }
    void appendRow(const QStringList &values) {
        const int i=table->rowCount();
        table->insertRow(i);
        for(int j=0;j<table->columnCount();++j) {
            auto *item=new QTableWidgetItem(values.at(j));
            item->setTextAlignment(Qt::AlignRight|Qt::AlignVCenter);
            table->setItem(i,j,item);
        }
    }
public:
    explicit ProgramSheet(const Obj &s):section(s) {
        auto *body=vertical(this);
        auto *line=horizontal(nullptr);
        axis->setAccessibleName("Sampling coordinate");
        axis->addItem("Period","period");
        axis->addItem("Distance (m)","s_m");
        axis->addItem("Energy (MeV)","energy_mev");
        axis->addItem("Velocity β","beta");
        interpolation->setAccessibleName("Interpolation");
        interpolation->addItem("Linear","linear");
        interpolation->addItem("Hold","hold");
        line->addWidget(text("Sample by","muted"));
        line->addWidget(axis);
        line->addSpacing(10);
        line->addWidget(text("Interpolation","muted"));
        line->addWidget(interpolation);
        line->addStretch();
        line->addWidget(match);
        body->addLayout(line);
        auto *options=horizontal(nullptr);
        options->addWidget(text("Controls","muted"));
        for(const auto &label:labels) {
            auto *check=new QCheckBox(label);
            options->addWidget(check);
            enabled.append(check);
            connect(check,&QCheckBox::clicked,this,[this,check](bool on){
                if(on && check==enabled.at(2)) enabled.at(3)->setChecked(false);
                if(on && check==enabled.at(3)) enabled.at(2)->setChecked(false);
                updateColumns();
            });
        }
        options->addStretch();
        body->addLayout(options);
        table->setHorizontalHeaderLabels(QStringList{"Period"}+labels);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->verticalHeader()->setDefaultSectionSize(ui::size+25);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setAlternatingRowColors(true);
        table->setAccessibleName("Program sampling points");
        body->addWidget(table,1);
        auto *row=horizontal(nullptr);
        add=btn("Add row","plus");
        remove=btn("Remove row","bin");
        row->addWidget(add);
        row->addWidget(remove);
        row->addStretch();
        row->addWidget(text("Coordinates must increase.","muted"));
        body->addLayout(row);
        connect(axis,&QComboBox::currentIndexChanged,this,[this]{updateColumns();});
        connect(add,&QPushButton::clicked,this,[this]{
            const int i=table->rowCount();
            double x=cell(i-1,0).toDouble();
            const auto key=axis->currentData().toString();
            const double step=i>1?x-cell(i-2,0).toDouble():key=="beta"?.01:key=="s_m"?.1:1.;
            QStringList values{numeric(x+step)};
            for(int j=1;j<table->columnCount();++j)values.append(cell(i-1,j));
            appendRow(values);
            updateButtons();
            table->setCurrentCell(i,0);
            table->scrollToItem(table->item(i,0));
            table->setFocus();
        });
        connect(remove,&QPushButton::clicked,this,[this]{
            const int i=table->currentRow();
            table->removeRow(i<0?table->rowCount()-1:i);
            updateButtons();
        });
    }
    void load(const Obj &data) {
        ll::writeProgram(data); // Check all row widths and column names before indexing.
        base=data;
        const auto columns=data["columns"].toArray();
        order.clear();
        for(int j=1;j<columns.size();++j) order.append(columns.at(j).toString());
        for(int j=0;j<controls.size();++j) enabled[j]->setChecked(order.contains(controls[j]));
        axis->setCurrentIndex(axis->findData(columns.first().toString()));
        interpolation->setCurrentIndex(data["interpolation"]=="hold"?1:0);
        match->setChecked(data["match_advance"].toBool());
        double length=0;
        for(const auto &e:ll::components(ll::periodSection(section,0),ll::fieldFor(section).length))length+=e.length;
        const double angle=ll::focusing(section).value("target_deg").toDouble();
        const QList<double> defaults{section.value("gradient_mv_m").toDouble(),
                                    section.value("advance_limit_deg").toDouble()/length,angle,angle/length};
        table->setRowCount(0);
        for(const auto row:data["rows"].toArray()) {
            const auto values=row.toArray();
            QStringList cells{numeric(values.first().toDouble())};
            for(int j=0;j<controls.size();++j) {
                const auto k=order.indexOf(controls[j]);
                cells.append(numeric(k<0?defaults.at(j):values.at(k+1).toDouble()));
            }
            appendRow(cells);
        }
        updateColumns();
        updateButtons();
    }
    Obj data() {
        finishEditing(this);
        QStringList sorted=order;
        for(const auto &k:controls) if(!sorted.contains(k)) sorted.append(k);
        Arr columns{axis->currentData().toString()},rows;
        QList<int> indices{0};
        for(const auto &key:sorted) {
            const int j=controls.indexOf(key);
            if(enabled.at(j)->isChecked()) {columns.append(key);indices.append(j+1);}
        }
        if(indices.size()==1) ll::fail("Choose at least one programmed control.");
        for(int i=0;i<table->rowCount();++i) {
            Arr row;
            for(const auto j:indices) {
                bool ok=false;
                const double value=cell(i,j).toDouble(&ok);
                if(!ok || !std::isfinite(value)) {
                    table->setCurrentCell(i,j);
                    table->setFocus();
                    ll::fail(QString("Enter a number in row %1 for %2.").arg(i+1).arg(table->horizontalHeaderItem(j)->text()));
                }
                row.append(value);
            }
            rows.append(row);
        }
        Obj out{{"columns",columns},{"rows",rows}};
        if(base.contains("interpolation") || interpolation->currentData()=="hold")
            out["interpolation"]=interpolation->currentData().toString();
        if(base.contains("match_advance") || match->isChecked())
            out["match_advance"]=match->isEnabled() && match->isChecked();
        return out;
    }
};
} // namespace

void Window::remember(QString file) {
    if(testing) {recents->setEnabled(false); return;}
    QSettings prefs;
    auto recent=prefs.value("recentProjects").toStringList();
    if(!file.isEmpty()) {
        file=QFileInfo(file).absoluteFilePath();
        recent.removeAll(file);
        recent.prepend(file);
        recent=recent.mid(0,10);
        prefs.setValue("recentProjects",recent);
    }
    recents->clear();
    recents->setEnabled(!recent.isEmpty());
    for(const auto &entry:recent) {
        const QFileInfo info(entry);
        const auto title=info.fileName()+"    —    "+info.absoluteDir().dirName();
        auto *a=recents->addAction(QString(title).replace("&","&&"));
        a->setToolTip(entry);
        a->setEnabled(info.isFile());
        connect(a,&QAction::triggered,this,[this,entry]{action([&]{loadPath(entry);});});
    }
    if(!recent.isEmpty()) {
        recents->addSeparator();
        recents->addAction("Clear recent list",this,[this]{
            QSettings().remove("recentProjects");
            remember("");
        });
    }
}

bool Window::abandon() {
    if(ctx || watcher.isRunning()) return false;
    finishEditing(this);
    if(project==saved || testing) return true;
    const auto answer=QMessageBox::question(this,"Unsaved changes",
        "Save your changes before leaving this project?",QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save);
    if(answer==QMessageBox::Discard) return true;
    if(answer!=QMessageBox::Save) return false;
    action([this]{saveProject(false);});
    return project==saved;
}

void Window::open() {
    if(ctx) return;
    const auto file=QFileDialog::getOpenFileName(this,"Open project or import lattice",{},
        "Projects and decks (*.json *.gen *.dat);;"+projectFilter+";;"+genFilter+";;TraceWin lattices (*.dat)");
    if(!file.isEmpty()) loadPath(file);
}

void Window::loadPath(QString file) {
    if(ctx) ll::fail("Wait for the calculation to finish before opening another project.");
    const QFileInfo info(file);
    if(!info.isFile()) ll::fail("Choose an existing project or lattice file.");
    const auto ext=info.suffix().toLower();
    Obj data;
    if(ext=="gen") {
        const auto bytes=ll::readFile(file,8*1024*1024);
        data=testing?ll::importGen(bytes).value("project").toObject():nativeReview(this,file,bytes,false);
        if(data.isEmpty()) return;
    } else if(ext=="dat") {
        data=ll::replayDat(file);
    } else data=ll::jsonFile(file);
    ll::validate(data);
    if(!abandon()) return;
    const bool imported=ext=="gen" || ext=="dat";
    // The save prompt may have just written this exact project. Opening a
    // recent entry must not replace those edits with the pre-prompt copy.
    if(!imported && !path.isEmpty() && QFileInfo(path)==QFileInfo(file)) data=ll::jsonFile(file);
    setProject(data,imported?QString():info.absoluteFilePath());
    if(imported) {
        remember(info.absoluteFilePath());
        saved={};
        message=ext=="gen"?"Imported nominal settings. Review section limits before running."
                          :"Fixed replay loaded. Use Edit to release the saved settings.";
        updateState();
    }
}

void Window::nativeEditor() {
    if(ctx) return;
    const auto file=QFileDialog::getOpenFileName(this,"Inspect or edit a GenLinWin project",{},genFilter);
    if(file.isEmpty()) return;
    const auto data=nativeReview(this,file,ll::readFile(file,8*1024*1024),true);
    if(data.isEmpty() || !abandon()) return;
    setProject(data);
    saved={};
    remember(file);
    message="Imported nominal settings. Review section limits before running.";
    updateState();
}

void Window::saveProject(bool as) {
    finishEditing(this);
    ll::validate(project);
    QString target=path;
    if(as || target.isEmpty())
        target=savePath(this,"Save LinacLab project",path.isEmpty()?baseName(project.value("name").toString())+".json":path,projectFilter);
    if(target.isEmpty()) return;
    ll::saveFile(target,QJsonDocument(project).toJson());
    path=target;
    saved=project;
    remember(path);
    message="Saved "+QFileInfo(path).fileName();
    updateState();
}

void Window::exportZip() {
    finishEditing(this);
    if(project!=computed || result.isEmpty() || ctx) ll::fail("Run the current project before exporting a bundle.");
    const auto file=savePath(this,"Export design bundle",baseName(project.value("name").toString())+".zip","Design archive (*.zip)");
    if(file.isEmpty()) return;
    ll::saveFile(file,ll::bundle(project,result));
    message="Exported "+QFileInfo(file).fileName();
    updateState();
}

void Window::exportField(bool binary) {
    finishEditing(this);
    const auto s=section();
    const auto field=ll::fieldFor(s);
    const auto file=savePath(this,binary?"Export binary field map":"Export axial field table",
        baseName(s.value("name").toString())+(binary?".edz":"-axis.csv"),binary?QString("1D field maps (*.edz)"):csvFilter);
    if(file.isEmpty()) return;
    ll::saveFile(file,binary?ll::writeEdz(field):ll::writeAxisTable(field));
    message="Exported "+QFileInfo(file).fileName();
    updateState();
}

void Window::loadField(bool program) {
    if(ctx) return;
    finishEditing(this);
    auto s=section();
    if(s.contains("settings")) ll::fail("Release fixed replay settings in Edit before replacing section inputs.");
    const auto file=QFileDialog::getOpenFileName(this,program?"Import section program":"Import axial field map",{},
        program?csvFilter:QString("Axial field maps (*.edz *.csv *.txt *.dat);;All files (*)"));
    if(file.isEmpty()) return;
    if(program) {
        s["program"]=ll::readProgram(ll::readFile(file,512*1024));
    } else {
        const auto field=ll::readField(ll::readFile(file,8*1024*1024));
        Arr values;
        for(const auto x:field.values) values.append(x);
        // Carry over the actual clear radius when replacing a tube profile.
        if(!s.contains("aperture_m") && s.contains("tube_profile")) s["aperture_m"]=ll::coldAperture(s);
        s.remove("tube_profile");
        s["map"]=Obj{{"length",field.length},{"values",values}};
    }
    ll::validate(withSection(project,index,s));
    setSection(s,true);
    message=QString(program?"Imported program from ":"Imported field from ")+QFileInfo(file).fileName();
    updateState();
}

void Window::unlock() {
    if(ctx) return;
    finishEditing(this);
    auto sections=project.value("sections").toArray();
    auto fixed=[](const Obj &s) {
        return s.contains("settings") || s.contains("magnet_settings") || s.contains("period_count");
    };
    int locked=0;
    for(const auto v:sections) if(fixed(v.toObject())) ++locked;
    if(!locked) {
        message="The project has no fixed period counts or replay settings.";
        updateState();
        return;
    }
    bool all=!fixed(section());
    if(!testing) {
        QMessageBox prompt(QMessageBox::Question,"Release replay settings",
            "Remove saved cavity settings, period counts and per-period magnet strengths? "
            "The solver will choose RF settings automatically. Field maps and section focusing controls stay in place.",
            QMessageBox::Cancel,this);
        auto *current=all?nullptr:prompt.addButton("This section",QMessageBox::AcceptRole);
        auto *every=(all || locked>1)?prompt.addButton("All fixed sections",QMessageBox::AcceptRole):nullptr;
        prompt.exec();
        if(!prompt.clickedButton() || (prompt.clickedButton()!=current && prompt.clickedButton()!=every)) return;
        all=prompt.clickedButton()==every;
    }
    for(int i=0;i<sections.size();++i) {
        auto s=sections.at(i).toObject();
        if((i!=index && !all) || !fixed(s)) continue;
        s.remove("magnet_settings");
        s.remove("settings");
        s.remove("period_count");
        s["mode"]="auto";
        sections[i]=s;
    }
    Obj next=project;
    next["sections"]=sections;
    change(next,index,true);
    message="Replay settings released. Review the focusing mode before running.";
    updateState();
}

void Window::editRaw(QString scope) {
    if(ctx) return;
    finishEditing(this);
    const bool isGrid=scope=="grid", isStudy=scope=="study", isProgram=scope=="program";
    const auto part=section();
    Obj initial;
    QString title,description,filename;
    if(scope=="project") {
        initial=project;
        title="Project JSON";
        description="Edit all beam and section settings. Applying a valid project creates one undo step.";
        filename=baseName(project.value("name").toString());
    } else if(scope=="section") {
        initial=part;
        title="Section JSON";
        description=part.value("name").toString()+"    •    Changes are checked against the full project.";
        filename=baseName(part.value("name").toString());
    } else if(isGrid) {
        initial=grid;
        title="Optimization grid";
        description="Define axis values, linked groups and the objective. If order is present, list every axis once. Save this grid separately for reuse.";
        filename="optimization-grid";
    } else if(isStudy) {
        initial=study;
        title="RF error study";
        description="Specify the trial count, RMS error in percent, distribution and integer seed. Save these settings separately for reuse.";
        filename="rf-error-study";
    } else if(isProgram) {
        if(part.contains("settings")) ll::fail("Release fixed replay settings in Edit before attaching a section program.");
        initial=part.value("program").toObject();
        if(initial.isEmpty()) initial=Obj{{"columns",Arr{"period","gradient_mv_m"}},
            {"rows",Arr{QJsonValue(Arr{1,part.value("gradient_mv_m")})}},{"interpolation","linear"}};
        title="Section program";
        description=part.value("name").toString()+"    •    Double-click a cell to edit. CSV stores the table only. JSON also stores interpolation and matching.";
        filename=baseName(part.value("name").toString())+"-program";
    } else ll::fail("Unknown editor "+scope);
    QDialog dialog(this);
    auto *root=dialogLayout(dialog,title,description);
    auto *editor=codeBox(title);
    editor->setPlainText(asJson(initial));
    ProgramSheet *sheet=nullptr;
    QTabBar *tabs=nullptr;
    QStackedWidget *stack=nullptr;
    if(isProgram) {
        tabs=new QTabBar;
        tabs->setExpanding(false);
        tabs->addTab("Table");
        tabs->addTab("JSON");
        root->addWidget(tabs);
        stack=new QStackedWidget;
        sheet=new ProgramSheet(part);
        stack->addWidget(sheet);
        stack->addWidget(editor);
        root->addWidget(stack,1);
        sheet->load(initial);
    } else root->addWidget(editor,1);
    auto *error=ui::text("","notice");
    error->setWordWrap(true);
    error->hide();
    root->addWidget(error);
    auto *actions=new QHBoxLayout;
    auto *load=ui::btn("Load…","open");
    auto *save=ui::btn("Save copy…","save");
    auto *csv=ui::btn("Save CSV…");
    auto *reset=ui::btn("Reset");
    auto *cancel=ui::btn("Cancel");
    auto *apply=ui::btn("Apply","","primary");
    actions->addWidget(load);
    actions->addWidget(save);
    actions->addWidget(csv);
    csv->setVisible(isProgram);
    actions->addWidget(reset);
    actions->addStretch();
    actions->addWidget(cancel);
    actions->addWidget(apply);
    root->addLayout(actions);

    auto loadDraft=[&](const Obj &value) {
        if(sheet) sheet->load(value);
        editor->setPlainText(asJson(value));
    };
    auto draft=[&]{return sheet && stack->currentWidget()==sheet?sheet->data():parseJson(editor);};
    if(tabs) connect(tabs,&QTabBar::currentChanged,&dialog,[&](int next){
        reportErrors(error,[&]{
            const auto value=draft();
            if(next==0) sheet->load(value);
            else editor->setPlainText(asJson(value));
            stack->setCurrentIndex(next);
        });
        QSignalBlocker block(tabs);
        tabs->setCurrentIndex(stack->currentIndex());
    });
    auto buildProject=[&](const Obj &value) {
        if(scope=="project") return value;
        Obj s=part;
        if(isProgram) s["program"]=value;
        else s=value;
        return withSection(project,index,s);
    };
    auto checked=[&]() {
        Obj value=draft();
        if(isGrid) ll::validateGrid(project,value);
        else if(isStudy) {
            const QStringList keys{"trials","rms_pct","distribution","seed"};
            for(const auto &k:value.keys()) if(!keys.contains(k)) ll::fail("Unknown error study option "+k);
            const int trials=value.value("trials").toInt();
            const double rms=value.value("rms_pct").toDouble(-1.);
            const double seed=value.value("seed").toDouble();
            if(trials<1 || trials>100000) ll::fail("Use 1 to 100000 whole trials.");
            if(rms<0 || rms>100) ll::fail("Use an RMS error from 0 to 100 percent.");
            if(value.value("distribution")!="gaussian" && value.value("distribution")!="uniform")
                ll::fail("Choose gaussian or uniform for distribution.");
            if(!value.value("seed").isDouble() || value.value("seed").toInt()!=seed) ll::fail("Use a signed 32-bit integer seed.");
        } else ll::validate(buildProject(value));
        return value;
    };
    connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    connect(reset,&QPushButton::clicked,&dialog,[&]{
        loadDraft(initial);
        error->hide();
    });
    connect(load,&QPushButton::clicked,&dialog,[&]{
        reportErrors(error,[&]{
            const QString filter=isProgram?"Tables and settings (*.csv *.json)":"JSON settings (*.json)";
            const auto file=QFileDialog::getOpenFileName(&dialog,"Load into editor",{},filter);
            if(file.isEmpty()) return;
            const auto value=isProgram && QFileInfo(file).suffix().toLower()=="csv"?
                ll::readProgram(ll::readFile(file,512*1024)):ll::jsonFile(file);
            loadDraft(value);
        });
    });
    connect(save,&QPushButton::clicked,&dialog,[&]{
        reportErrors(error,[&]{
            const auto value=checked();
            const auto file=savePath(&dialog,"Save a JSON copy",filename+".json","JSON settings (*.json)");
            if(file.isEmpty()) return;
            if(!path.isEmpty() && QFileInfo(file)==QFileInfo(path)) ll::fail("Choose a new filename or apply changes and use Save project.");
            ll::saveFile(file,QJsonDocument(value).toJson());
        });
    });
    connect(csv,&QPushButton::clicked,&dialog,[&]{
        reportErrors(error,[&]{
            const auto bytes=ll::writeProgram(draft());
            const auto file=savePath(&dialog,"Save section program table",filename+".csv",csvFilter);
            if(!file.isEmpty()) ll::saveFile(file,bytes);
        });
    });
    connect(apply,&QPushButton::clicked,&dialog,[&]{
        reportErrors(error,[&]{
            const auto value=checked();
            if(isGrid || isStudy) {
                if(isGrid) grid=value; else study=value;
                message=isGrid?"Optimization grid updated.":"Error study settings updated.";
                queue();
            } else {
                const auto next=buildProject(value);
                const int n=next.value("sections").toArray().size();
                change(next,std::min(index,n-1),true);
            }
            dialog.accept();
        });
    });
    dialog.exec();
}
