#include "window.h"
#include <limits>

using ll::Arr;
using ll::Obj;
using namespace ui;

namespace {
using Options=QList<QPair<QString,QString>>;
const Options objectives{
    {"length","Shortest length"},{"cavities","Fewest cavities"},{"clearance","Largest aperture margin"},
    {"gain_per_m","Highest gain per metre"},{"peak_kw","Lowest peak beam power"},
    {"peak_forward_kw","Lowest peak forward power"},{"reflected_kw","Lowest total reflected power"},
    {"cost","Lowest installed cost"}};
const Options rates{
    {"tunnel_m","Tunnel per metre"},{"cavity","Per cavity"},{"module","Per module"},
    {"quadrupole","Per quadrupole"},{"solenoid","Per solenoid"}};
const Options parameters{
    {"beta_g","Geometric β"},{"transition_beta","Transition β"},{"target_mev","Transition energy (MeV)"},
    {"cavities","Cavities per module"},{"cavity_pattern","Cavity pattern"},{"period_multiple","Period multiple"},
    {"modules","Modules per group"},{"kind","Lattice type"},
    {"target_deg","Transverse advance (°)"},{"reverse","Reverse polarity"},{"mirror_period","Mirror period"},
    {"length_m","Magnet length (m)"},{"spacing_m","Magnet spacing (m)"},{"cells","Cells per cavity"},
    {"frequency_mhz","RF frequency (MHz)"},{"gradient_mv_m","Gradient (MV/m)"},{"scale","RF field scale"},
    {"mode_rf","RF mode"},{"ql","Loaded Q"},{"phase_start_deg","Initial phase (°)"},
    {"phase_end_deg","Final phase (°)"},{"phase_step_deg","Phase step (°)"},
    {"advance_limit_deg","Advance limit (°)"},{"advance_step_deg_m","Advance step (°/m)"},
    {"acceptance_pct","Acceptance (%)"},{"periods_per_module","Periods per module"},
    {"warm_gap_m","Warm gap (m)"},{"gap_m","Cavity gap (m)"},{"gap2_m","Second cavity gap (m)"},
    {"end_gap_m","End gap (m)"},{"module_in_m","Module entrance (m)"},{"module_out_m","Module exit (m)"},
    {"module_gap_m","Module gap (m)"},{"magnet_to_module_m","Magnet to module (m)"},
    {"module_to_magnet_m","Module to magnet (m)"},{"radius_m","Tube radius (m)"},
    {"tube_fraction","Tube fraction"},{"input_radius_m","Input radius (m)"},
    {"input_fraction","Input fraction"},{"central_radius_m","Central radius (m)"},
    {"central_fraction","Central fraction"},{"output_radius_m","Output radius (m)"},
    {"output_fraction","Output fraction"}};
const Options parts{
    {"quad_length","Quadrupole"},{"sol_length","Solenoid"},{"cav_length","Cavity"},
    {"quad_quad","Quad to quad"},{"quad_cryo","Quad to module"},{"sol_cryo","Solenoid to module"},
    {"cryo_cav","Module to cavity"},{"cav_cav","Cavity to cavity"},{"cav_cav2","Second cavity gap"},
    {"cav_cryo","Cavity to module"},{"cryo_cryo","Module to module"},{"cryo_quad","Module to quad"},
    {"cryo_sol","Module to solenoid"},{"quad_cav","Quad to cavity"},{"cav_quad","Cavity to quad"},
    {"sol_cav","Solenoid to cavity"},{"cav_sol","Cavity to solenoid"}};

QComboBox *choice(const Options &values,const QString &current,const QString &label) {
    auto *c=new QComboBox;
    c->setAccessibleName(label);
    c->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    c->setMinimumWidth(90);
    for (const auto &pair:values) c->addItem(pair.second,pair.first);
    if (!current.isEmpty() && c->findData(current)<0) c->addItem(current,current);
    c->setPlaceholderText("Choose "+label.toLower()+"…");
    c->setCurrentIndex(current.isEmpty() ? -1 : c->findData(current));
    c->setToolTip(c->currentText());
    QObject::connect(c,&QComboBox::currentTextChanged,c,&QWidget::setToolTip);
    return c;
}
Options sectionOptions(const Arr &sections) {
    Options options;
    for (int i=0;i<sections.size();++i) {
        auto n=QString::number(i+1);
        options.append({n,n+"   "+sections.at(i).toObject()["name"].toString()});
    }
    return options;
}
QLabel *symbol(const QString &key) {
    auto *label=text("");
    label->setPixmap(icon(key,aqua()).pixmap(ui::size+6,ui::size+6));
    return label;
}
QString number(double value) {
    // Use a round-trip representation so opening a grid does not perturb a boundary.
    return QLocale::c().toString(value,'g',QLocale::FloatingPointShortest);
}
QString listText(const Arr &values) {
    QStringList parts;
    for (const auto &v:values)
        parts.append(v.isDouble() ? number(v.toDouble()) : v.isBool() ? (v.toBool()?"true":"false") : v.toString());
    return parts.join(", ");
}
Arr parseValues(const QString &key,const QString &input) {
    Arr values;
    for (const auto &item:input.split(',')) {
        const auto s=item.trimmed().toLower();
        if (key=="cavity_pattern") {
            values.append(QString(s).replace(QRegularExpression(R"(\s*[-–—−]\s*)"),"-"));
        } else if (key=="kind" || key=="mode_rf") {
            const QStringList options=key=="kind" ? QStringList{"doublet","triplet","fodo","solenoid"}
                                                   : QStringList{"pi","zero"};
            if (!options.contains(s)) ll::fail("Choose from "+options.join(", ")+".");
            values.append(s);
        } else if (key=="mirror_period" || key=="reverse") {
            if (s!="true" && s!="false") ll::fail("Use true or false.");
            values.append(s=="true");
        } else {
            bool ok=false;
            const double value=s.toDouble(&ok);
            if (!ok || !std::isfinite(value)) ll::fail("Enter numbers separated by commas.");
            values.append(value);
        }
    }
    return values;
}
Arr defaults(const Obj &s,const QString &key) {
    if (key=="kind") return {"doublet","triplet","fodo","solenoid"};
    if (key=="mode_rf") return {"pi","zero"};
    if (key=="mirror_period" || key=="reverse") return {false,true};
    if (key=="ql") return {1.e6,2.e6,3.e6,4.e6};
    if (key=="transition_beta") return {.52,.525,.53,.544};
    if (key=="target_deg") return {40,50,60};
    if(key=="cavity_pattern") {
        QStringList steps;
        for(const auto &v:s["cavity_pattern"].toArray()) steps.append(QString::number(v.toInt()));
        if(steps.empty()) steps.append(QString::number(s["cavities"].toInt()));
        Arr choices{steps.join("-")};
        if(steps.size()>1) steps.append(steps.takeFirst());
        if(choices.first()!=steps.join("-")) choices.append(steps.join("-"));
        else choices.append(steps.first()=="1"?"1-2":"2-1");
        return choices;
    }
    if (key=="cells" || key=="cavities" || key=="modules" || key=="periods_per_module" || key=="period_multiple") {
        const int n=s[key].toInt(key=="cells" ? 2 : 1);
        const int max=key=="cells" ? 12 : key=="modules" ? 8 : 16;
        return n<=1 ? Arr{1,2} : n>=max ? Arr{n-1,n} : Arr{n-1,n,n+1};
    }
    const Obj focus=ll::focusing(s),tubes=s["tube_profile"].toObject();
    const auto v=focus.contains(key) ? focus[key] : tubes.contains(key) ? tubes[key] : s[key];
    double value=v.toDouble(key.endsWith("radius_m") ? .02 : key.endsWith("_m") ? .1 : .2);
    if (value==0) return {0,.01};
    const double step=std::abs(value)*.05;
    const auto rounded=[](double x) {return QString::number(x,'g',6).toDouble();};
    return {rounded(value-step),value,rounded(value+step)};
}

QLineEdit *priceField(const QJsonValue &v,const QString &label) {
    auto *field=new QLineEdit;
    field->setAccessibleName(label);
    if (v.isDouble()) field->setText(number(v.toDouble()));
    field->setPlaceholderText("0");
    field->setAlignment(Qt::AlignRight);
    field->setMinimumWidth(ui::size*5);
    return field;
}
double rate(QLineEdit *field) {
    const QString s=field->text().trimmed();
    if (s.isEmpty()) return 0;
    bool ok=false;
    const double value=s.toDouble(&ok);
    if (!ok || value<0 || !std::isfinite(value)) {
        field->setFocus();
        ll::fail("Use a nonnegative price for "+field->accessibleName()+".");
    }
    return value;
}

// Additional component prices are independent of the global equipment rates.
void pricesDialog(QWidget *host,Obj &prices,const Arr &sections) {
    QDialog dialog(host);
    dialog.setWindowTitle("Installed cost");
    dialog.resize(ui::size*42,ui::size*36);
    auto *body=vertical(&dialog,18,12);
    body->addWidget(text("Equipment and tunnel rates","cardTitle"));
    auto *hint=text("Use a single currency. Component rates below are added to these prices.","muted");
    hint->setWordWrap(true);
    body->addWidget(hint);
    auto *base=new QGridLayout;
    base->setHorizontalSpacing(12);
    body->addLayout(base);
    QMap<QString,QLineEdit*> global;
    for (int i=0;i<rates.size();++i) {
        auto key=rates.at(i).first,label=rates.at(i).second;
        base->addWidget(text(label),i/2,2*(i%2));
        global[key]=priceField(prices.value(key),label);
        base->addWidget(global[key],i/2,2*(i%2)+1);
    }
    body->addSpacing(4);
    auto *top=horizontal(nullptr);
    top->addWidget(text("Additional component rates","cardTitle"));
    auto *selector=choice(sectionOptions(sections),"1","Cost section");
    top->addWidget(selector,1);
    body->addLayout(top);
    auto *sheet=new QWidget;
    auto *table=new QGridLayout(sheet);
    table->setSpacing(8);
    table->addWidget(text("Component","muted"),0,0);
    table->addWidget(text("Per item","muted"),0,1);
    table->addWidget(text("Per metre","muted"),0,2);
    struct Charge { QString component; QLineEdit *unit,*metre; };
    QVector<Charge> fields;
    Obj bySection=prices.value("components").toObject();
    for (int i=0;i<parts.size();++i) {
        const auto &item=parts.at(i);
        table->addWidget(text(item.second),i+1,0);
        auto *a=priceField({},item.second+" per item"),*b=priceField({},item.second+" per metre");
        table->addWidget(a,i+1,1);table->addWidget(b,i+1,2);
        fields.append({item.first,a,b});
    }
    body->addWidget(scroll(sheet),1);
    auto *error=text("","notice");error->setWordWrap(true);
    body->addWidget(error);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    body->addWidget(buttons);
    QString section;
    const auto update=[&](bool closing) {
        try {
            if (!section.isEmpty()) {
                Obj detail;
                for (const auto &row:fields) {
                    const double unit=rate(row.unit),metre=rate(row.metre);
                    if (unit>0 || metre>0) detail[row.component]=Obj{{"unit",unit},{"metre",metre}};
                }
                if (detail.isEmpty()) bySection.remove(section);
                else bySection[section]=detail;
            }
            if (closing) {
                Obj edited;
                for (auto it=global.cbegin();it!=global.cend();++it) {
                    const double value=rate(it.value());
                    if (value>0.) edited[it.key()]=value;
                }
                if (!bySection.isEmpty()) edited["components"]=bySection;
                if (edited.isEmpty()) ll::fail("Enter at least one positive price.");
                prices=edited;
                dialog.accept();
                return;
            }
            section=selector->currentData().toString();
            const auto detail=bySection.value(section).toObject();
            for (const auto &row:fields) {
                const Obj pair=detail[row.component].toObject();
                for (const auto &key:{"unit","metre"}) {
                    auto *field=QString(key)=="unit" ? row.unit : row.metre;
                    field->setText(pair[key].toDouble()>0 ? number(pair[key].toDouble()) : QString());
                }
            }
            error->clear();
        } catch (const std::runtime_error &ex) {
            selector->setCurrentIndex(selector->findData(section));
            error->setText(QString::fromUtf8(ex.what()));
        }
    };
    update(false);
    QObject::connect(selector,&QComboBox::activated,&dialog,[&]{update(false);});
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{update(true);});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    dialog.exec();
}

class AxisEditor final:public QWidget {
    struct Entry {
        QComboBox *section,*key;
        QLineEdit *values,*link;
        QPushButton *remove;
        QString name() const {return section->currentData().toString()+"."+key->currentData().toString();}
    };
    QVector<Entry> rows;
    const Obj project;
    const Arr sections;
    Obj &spec;
    Obj prices;
    QComboBox *objective;
    QLabel *count,*status;
    QPushButton *run,*saveGrid,*editPrices;
    QGridLayout *table;
    bool loading=false;

    void add(QString n,QString name,Arr values,QString link={}) {
        auto *section=choice(sectionOptions(sections),n,"Section");
        auto *key=choice(parameters,name,"Parameter");
        auto *input=new QLineEdit(listText(values));
        section->setObjectName("scanSection");
        key->setObjectName("scanParameter");
        input->setObjectName("scanValues");
        input->setMaxLength(32767);
        input->setMinimumWidth(130);
        input->setPlaceholderText("Comma-separated values");
        input->setCursorPosition(0);
        auto *expand=input->addAction(icon("more",aqua()),QLineEdit::TrailingPosition);
        expand->setText("Edit full list of cavity patterns");
        expand->setToolTip(expand->text());
        expand->setVisible(name=="cavity_pattern");
        connect(key,&QComboBox::currentIndexChanged,input,[key,expand]{
            expand->setVisible(key->currentData()=="cavity_pattern");
        });
        connect(expand,&QAction::triggered,input,[this,section,input]{
            QDialog dialog(this);
            dialog.setWindowTitle("Cavity patterns");
            auto *form=vertical(&dialog,18,12);
            form->addWidget(text(section->currentText()+"   ·   Cavity patterns","cardTitle"));
            auto *help=text("Enter one layout per line. Use 2-2-1 for three successive periods or 2 for a uniform count.","muted");
            help->setWordWrap(true);form->addWidget(help);
            auto *list=new QPlainTextEdit;
            list->setAccessibleName("Candidate patterns, one per line");
            list->setPlainText(input->text().replace(QRegularExpression(",\\s*"),"\n"));
            form->addWidget(list,1);
            auto *feedback=text("","notice");feedback->setWordWrap(true);form->addWidget(feedback);
            auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
            form->addWidget(buttons);
            connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
            connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
                try{
                    const auto values=parseValues("cavity_pattern",list->toPlainText().trimmed().replace('\n',','));
                    const auto axis=section->currentData().toString()+".cavity_pattern";
                    ll::validateGrid(project,Obj{{"axes",Obj{{axis,values}}}});
                    input->setText(listText(values));input->setCursorPosition(0);dialog.accept();
                }catch(const std::exception &e){feedback->setText(QString::fromUtf8(e.what()));}
            });
            dialog.resize(ui::size*35,ui::size*29);dialog.exec();
        });
        auto *group=new QLineEdit(link);
        group->setMaxLength(12);
        group->setPlaceholderText("—");
        group->setAlignment(Qt::AlignCenter);
        group->setFixedWidth(ui::size*5);
        group->setToolTip("Give two or more rows the same name to pair their values in order.");
        auto *del=btn("","bin","plain","Remove this axis");
        del->setObjectName("scanRemove");
        const auto pos=table->rowCount();
        table->addWidget(section,pos,0);
        table->addWidget(key,pos,1);
        table->addWidget(input,pos,2);
        table->addWidget(group,pos,3);
        table->addWidget(del,pos,4);
        rows.append({section,key,input,group,del});
        connect(input,&QLineEdit::textChanged,this,[this]{check();});
        connect(group,&QLineEdit::textChanged,this,[this]{check();});
        connect(section,&QComboBox::currentIndexChanged,this,[this]{check();});
        connect(key,&QComboBox::currentIndexChanged,this,[=]{
            // Preserve suggested ranges when editing a preset, but leave new axes blank.
            if (!name.isEmpty() && section->currentIndex()>=0 && key->currentIndex()>=0) {
                const auto source=sections.at(section->currentData().toInt()-1).toObject();
                input->setText(listText(defaults(source,key->currentData().toString())));
                input->setCursorPosition(0);
            } else input->clear();
            check();
        });
        connect(del,&QPushButton::clicked,this,[=]{
            for (int i=0;i<rows.size();++i)
                if (rows.at(i).remove==del) {
                    rows.removeAt(i);
                    break;
                }
            for (QWidget *w:QList<QWidget*>{section,key,input,group,del}) {
                table->removeWidget(w);w->hide();w->deleteLater();
            }
            if (rows.empty()) {
                spec=Obj{};
                objective->setCurrentIndex(-1);
                prices=Obj{};
            }
            check();
        });
    }
    void another() {
        add({}, {}, {});
        rows.last().section->setFocus();
        check();
    }
    bool check() {
        if (loading) return false;
        const auto objectiveKey=objective->currentData().toString();
        editPrices->setVisible(objectiveKey=="cost");
        bool ready=false,waiting=true;
        try {
            if (rows.empty()) ll::fail("Add a variable to choose a section, a parameter and the values to test.");
            Obj axes;
            Arr order,links;
            QMap<QString,Arr> groups;
            for (int i=0;i<rows.size();++i) {
                const auto &row=rows.at(i);
                const QString key=row.name(),group=row.link->text().trimmed();
                const QString label=QString("Row %1, %2").arg(i+1).arg(row.key->currentText());
                row.values->setToolTip(row.key->currentData()=="cavity_pattern" ?
                    "Use hyphens between successive periods and commas between alternatives, e.g. 2-2-1, 2-1-2, 2. Grouping is set separately." :
                    "Comma-separated candidate values");
                row.values->setAccessibleName(label+" candidate values");
                row.link->setAccessibleName(label+" link group");
                row.remove->setAccessibleName("Remove "+label);
                const auto prompt=QString("Row %1").arg(i+1);
                if (row.section->currentIndex()<0) ll::fail(prompt+" needs a section.");
                if (row.key->currentIndex()<0) ll::fail(prompt+" needs a parameter.");
                if (row.values->text().trimmed().isEmpty()) ll::fail(prompt+" needs candidate values separated by commas.");
                waiting=false;
                if (axes.contains(key)) ll::fail(label+" already appears in this section.");
                try {
                    axes[key]=parseValues(row.key->currentData().toString(),row.values->text());
                } catch (const std::runtime_error &e) {ll::fail(label+". "+QString::fromUtf8(e.what()));}
                order.append(key);
                if (!group.isEmpty()) groups[group].append(key);
                waiting=true;
            }
            if (objectiveKey.isEmpty()) ll::fail("Choose how to rank the feasible designs.");
            waiting=false;
            for (auto it=groups.cbegin();it!=groups.cend();++it) {
                if (it->size()<2) ll::fail("Give a second row the link name “"+it.key()+"” or clear the name.");
                links.append(it.value());
            }
            Obj next{{"objective",objectiveKey},{"axes",axes},{"order",order}};
            if (!links.empty()) next["links"]=links;
            if (objectiveKey=="cost") next["costs"]=prices;
            const int n=ll::validateGrid(project,next);
            spec=next;
            for (const auto &s:sections)
                if (s.toObject().contains("period_count") || s.toObject().contains("settings"))
                    ll::fail("Release replay settings in the Edit menu before scanning.");
            count->setText(QString("%1 %2").arg(n).arg(n==1?"trial":"trials"));
            status->setText(objectiveKey=="cavities"?
                "Minimize total installed cavities. Ties use length, then trial order.":
                "Only feasible designs can win. Ties use length, cavity count, then trial order.");
            ready=true;
        } catch (const std::runtime_error &e) {
            count->setText(waiting ? (rows.empty() ? "No variables" : "Set up scan") : "Check grid");
            status->setText(QString::fromUtf8(e.what()));
        }
        status->setObjectName(ready || waiting ? "muted" : "notice");
        status->style()->unpolish(status);status->style()->polish(status);
        status->setAccessibleName(status->text());
        run->setEnabled(ready);
        saveGrid->setEnabled(ready);
        return ready;
    }

public:
    std::function<void()> launch,edit;
    std::function<void(Obj)> change;
    std::function<void(QString)> warn;
    AxisEditor(const Obj &model,Obj &input):project(model),sections(model["sections"].toArray()),spec(input) {
        auto *body=vertical(this,0,16);
        auto *top=box();
        body->addWidget(top);
        auto *axes=vertical(top,18,13);
        auto *header=horizontal(nullptr);
        axes->addLayout(header);
        header->addWidget(symbol("opt"));
        header->addWidget(text("Search variables","cardTitle"));
        header->addStretch();
        auto *preset=btn("Presets","book"),*open=btn("Import","open"),*raw=btn("JSON","more","","Edit grid JSON");
        saveGrid=btn("Export","export");
        saveGrid->setObjectName("scanSave");
        for (auto *button:{preset,open,saveGrid,raw}) header->addWidget(button);
        auto *menu=new QMenu(preset);
        preset->setMenu(menu);
        auto load=[this](const QString &file) {
            try {
                Obj configuration=ll::jsonFile(file);
                if (!configuration.contains("order")) {
                    const auto reference=ll::jsonFile(":/examples/eight-axes.json");
                    if (configuration.value("axes")==reference.value("axes"))
                        configuration["order"]=reference.value("order");
                }
                ll::validateGrid(project,configuration);
                change(configuration);
            } catch (const std::runtime_error &e) {warn(QString::fromUtf8(e.what()));}
        };
        const Options demos{{"Orion patterns","Orion • Cavity patterns • 150 trials"},
                            {"Orion counts","Orion • Cavity counts • 27 trials"},
                            {"strict-grid","Geometric and transition β • 20 trials"},
                            {"counts-beta-grid","Cavity counts and β • 180 trials"},
                            {"scan-spec","Two-section lattice types • 16 trials"},
                            {"eight-axes","Three-family structure • 256 trials"},
                            {"loaded-q-grid","Three-section loaded Q • 64 trials"}};
        for (const auto &demo:demos)
            menu->addAction(demo.second,this,[load,key=demo.first]{load(":/examples/"+key+".json");});
        menu->addSeparator();
        menu->addAction("Cavity count in the first section",this,[this]{
            const auto first=sections.first().toObject();
            const QString key=first.contains("cavity_pattern")?"cavity_pattern":"cavities";
            change(Obj{{"axes",Obj{{"1."+key,defaults(first,key)}}},{"objective","cavities"}});
        });
        connect(open,&QPushButton::clicked,this,[this,load]{
            QString file=QFileDialog::getOpenFileName(this,"Import parameter grid",{},"Grid files (*.json)");
            if (!file.isEmpty()) load(file);
        });
        connect(saveGrid,&QPushButton::clicked,this,[this]{
            if (!check()) return;
            const auto file=QFileDialog::getSaveFileName(this,"Save parameter grid","grid.json","Grid files (*.json)");
            try {save(file,QJsonDocument(spec).toJson());}
            catch (const std::runtime_error &e) {warn(QString::fromUtf8(e.what()));}
        });
        connect(raw,&QPushButton::clicked,this,[this]{edit();});
        table=new QGridLayout;
        table->setHorizontalSpacing(12);
        table->setVerticalSpacing(10);
        axes->addLayout(table);
        table->setColumnStretch(0,21);table->setColumnStretch(1,30);table->setColumnStretch(2,43);
        const QStringList headings{"Section","Parameter","Candidate values","Link"};
        for (int i=0;i<headings.size();++i) table->addWidget(text(headings.at(i),"muted"),0,i);

        auto *controls=horizontal(nullptr);
        axes->addLayout(controls);
        auto *plus=btn("Add variable","plus");
        plus->setObjectName("scanAdd");
        controls->addWidget(plus);
        connect(plus,&QPushButton::clicked,this,[this]{another();});
        auto *help=text("Separate values with commas. Give rows the same link name to pair values by position.","muted");
        help->setWordWrap(true);
        controls->addWidget(help,1);

        auto *bottom=horizontal(nullptr,0,16);
        body->addLayout(bottom);
        auto *ranking=box(),*preview=box();
        bottom->addWidget(ranking,4);
        bottom->addWidget(preview,5);
        auto *left=vertical(ranking,18,12),*right=vertical(preview,18,12);
        auto *rankLine=horizontal(nullptr);
        left->addLayout(rankLine);
        rankLine->addWidget(symbol("stack"));
        rankLine->addWidget(text("Ranking","cardTitle"));
        rankLine->addStretch();
        editPrices=btn("Set prices","opt");
        rankLine->addWidget(editPrices);
        objective=choice(objectives,spec.isEmpty() ? QString{} : spec.value("objective").toString("length"),"Ranking objective");
        objective->setObjectName("scanObjective");
        left->addWidget(objective);
        auto *limit=text("The project’s RF, aperture and magnet limits apply to every trial.","muted");
        limit->setWordWrap(true);left->addWidget(limit);
        left->addStretch();
        auto *summary=horizontal(nullptr);
        right->addLayout(summary);
        count=text("","value");
        summary->addWidget(count);
        summary->addStretch();
        summary->addWidget(text("Limit 512","muted"));
        status=text("","muted");status->setWordWrap(true);
        right->addWidget(status);
        right->addStretch();
        run=btn("Run scan","run","primary");
        run->setObjectName("scanRun");
        right->addWidget(run);
        connect(run,&QPushButton::clicked,this,[this]{if (check()) launch();});
        connect(editPrices,&QPushButton::clicked,this,[this]{pricesDialog(this,prices,sections);check();});
        connect(objective,&QComboBox::currentIndexChanged,this,[this]{check();});

        loading=true;
        prices=spec.value("costs").toObject();
        const auto data=spec.value("axes").toObject();
        const auto order=spec.contains("order") ? spec.value("order").toArray() : Arr::fromStringList(data.keys());
        QMap<QString,QString> links;
        int serial=1;
        for (const auto &group:spec.value("links").toArray()) {
            for (const auto &item:group.toArray()) links[item.toString()]=QString::number(serial);
            ++serial;
        }
        for (const auto &item:order) {
            const QString key=item.toString();
            add(key.section('.',0,0),key.section('.',1),data[key].toArray(),links.value(key));
        }
        loading=false;
        check();
    }
};
} // namespace

void Window::gridEditor(QVBoxLayout *host) {
    auto *panel=new AxisEditor(project,grid);
    host->addWidget(panel);
    panel->launch=[this]{runGrid();};
    panel->edit=[this]{editRaw("grid");};
    panel->change=[this](Obj next){grid=next;queue();};
    panel->warn=[this](QString s){warn(s);};
}
void Window::runGrid() {
    action([this]{
        ll::validateGrid(project,grid);
        start("scan");
    });
}

namespace {
// The analytic distribution preview is independent of the random sample.
class ErrorProfile final:public QWidget {
    const Obj &study;
public:
    explicit ErrorProfile(const Obj &input):study(input) {
        setMinimumHeight(ui::size*11);
        setAccessibleName("Relative RF amplitude error density");
    }
    void paintEvent(QPaintEvent *) override {
        const bool uniform=study["distribution"]=="uniform";
        const double rms=study["rms_pct"].toDouble(.5),span=3.;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);p.setBrush(ui::base());
        p.drawRoundedRect(rect(),9,9);
        p.setFont(ui::font(-1));
        const int padding=ui::size*3;
        const QRectF plot=QRectF(rect()).adjusted(padding,22,-padding,-ui::size*3.5);
        if (plot.width()<=0) return;
        auto x=[&](double s){return plot.center().x()+s*plot.width()/(2*span);};
        p.setPen(QPen(line(),1));
        for (int i=0;i<=4;++i) {
            const double y=plot.top()+plot.height()*i/4;
            p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));
        }
        for (int i=-2;i<=2;++i) {
            p.setPen(QPen(line(),1));
            p.drawLine(QPointF(x(i),plot.top()),QPointF(x(i),plot.bottom()));
            if (rms==0 && i!=0) continue;
            if (plot.width()<ui::size*28 && std::abs(i)==1) continue;
            p.setPen(dim());
            const QString label=QString::number(i*rms,'g',4);
            p.drawText(QRectF(x(i)-65,plot.bottom()+5,130,ui::size+6),Qt::AlignCenter,label);
        }
        p.setPen(ink());
        p.drawText(QRectF(0,height()-ui::size-14,width(),ui::size+6),Qt::AlignCenter,"Amplitude error (%)");
        QPainterPath shape;
        shape.moveTo(plot.bottomLeft());
        if (rms==0) {
            shape.moveTo(plot.center().x(),plot.bottom());
            shape.lineTo(plot.center().x(),plot.top());
        } else if (uniform) {
            const double a=std::sqrt(3.);
            shape.lineTo(x(-a),plot.bottom());shape.lineTo(x(-a),plot.top());
            shape.lineTo(x(a),plot.top());shape.lineTo(x(a),plot.bottom());
        } else {
            for (int i=0;i<=200;++i) {
                const double t=(i/100.-1)*span;
                shape.lineTo(x(t),plot.bottom()-plot.height()*std::exp(-.5*t*t));
            }
        }
        QColor tint=aqua();tint.setAlpha(90);
        QLinearGradient fill(plot.topLeft(),plot.bottomLeft());
        fill.setColorAt(0,tint);tint.setAlpha(8);fill.setColorAt(1,tint);
        p.setPen(QPen(aqua(),2.5));p.setBrush(fill);
        p.drawPath(shape);
    }
};
} // namespace

void Window::buildSearch(QVBoxLayout *host) {
    auto *tabs=new QTabBar;
    tabs->setObjectName("optimizationTabs");tabs->setDrawBase(false);
    tabs->setAccessibleName("Optimization mode");
    tabs->setExpanding(false);
    tabs->addTab("Parameter grid");
    tabs->addTab("Lattice && counts");
    tabs->addTab("RF studies");
    const int mode=property("optimizationMode").toInt();
    tabs->setCurrentIndex(mode);
    connect(tabs,&QTabBar::currentChanged,this,[this](int i){setProperty("optimizationMode",i);queue();});
    host->addWidget(tabs);
    if (mode==0) {
        gridEditor(host);
        return;
    }
    if (mode==1) {
        const Arr sections=project["sections"].toArray();
        auto *panel=box();
        host->addWidget(panel);
        auto *body=vertical(panel,16,12);
        auto *top=horizontal(nullptr);
        body->addLayout(top);
        top->addWidget(symbol("magnet"));
        top->addWidget(text("Lattice preview","cardTitle"));
        auto *sectionChoice=choice(sectionOptions(sections),QString::number(index+1),"Preview section");
        auto *kind=choice({{"doublet","Doublet"},{"triplet","Triplet"},{"fodo","FODO"},{"solenoid","Solenoid"}},
                          ll::focusing(section())["kind"].toString(),"Preview lattice");
        top->addWidget(sectionChoice,3);
        top->addWidget(kind,2);
        auto *preview=new Diagram(section());
        auto *summary=text(preview->summary,"muted");
        summary->setWordWrap(true);
        body->addWidget(preview);
        body->addWidget(summary);
        const auto redraw=[=]{
            Obj current=sections.at(sectionChoice->currentData().toInt()-1).toObject();
            Obj focus=current.value("focusing").toObject();
            focus["kind"]=kind->currentData().toString();
            current["focusing"]=focus;
            preview->setSection(current);
            summary->setText(preview->summary+"     ·     Preview only");
        };
        connect(sectionChoice,&QComboBox::activated,preview,redraw);
        connect(kind,&QComboBox::activated,preview,redraw);
        redraw();
        auto *line=horizontal(nullptr,0,16);
        host->addLayout(line);
        auto taskCard=[&](QString title,QString glyph,QString desc,QString button,QString task){
            auto *layout=card(line,title,glyph);
            hint(layout,desc);
            layout->addStretch();
            auto *b=btn(button,"run");
            connect(b,&QPushButton::clicked,this,[this,task]{start(task);});
            layout->addWidget(b);
            return b;
        };
        taskCard("Uniform lattices","sections",
                 "Rematch every section to the same family and compare all four designs with your current line.",
                 "Compare lattices","compare");
        const bool many=sections.size()>4;
        auto *mixed=taskCard("Mixed lattices","layout",many ?
                 "Use the parameter grid to vary up to four sections independently, or link their lattice choices." :
                 QString("Try %1 combinations of doublets, triplets, FODO and solenoids. Keep the shortest feasible design.")
                   .arg(1<<(2*sections.size())),"Find shortest","mixed");
        mixed->setEnabled(!many);
        const auto patterns=std::count_if(sections.constBegin(),sections.constEnd(),[](auto v){return v.toObject().contains("cavity_pattern");});
        auto *quick=taskCard("Cavity counts","stack",patterns ?
                 "Vary uniform counts by one for the shortest layout. To compare repeating patterns, use Cavity pattern in the parameter grid." : sections.size()<=2 ?
                 "Vary each count by one cavity per module and keep the shortest feasible combination." :
                 "Vary one section at a time by one cavity per module and keep the shortest feasible design.",
                 "Optimize counts","optimize");
        quick->setEnabled(patterns<sections.size());
        return;
    }

    auto *line=horizontal(nullptr,0,16);
    host->addLayout(line);
    auto *controls=card(line,"RF amplitude errors","rf");
    auto *distribution=card(line,"Relative error density","results");
    auto *profile=new ErrorProfile(study);
    distribution->addWidget(profile,1);
    auto *explanation=text("","muted");
    explanation->setWordWrap(true);
    distribution->addWidget(explanation);
    auto updateProfile=[this,profile,explanation]{
        const double rms=study.value("rms_pct").toDouble(.5);
        const QString info=rms==0 ? "Zero error sends the nominal amplitude to every cavity." :
              study.value("distribution")=="uniform" ?
              QString("Each cavity receives an independent uniform amplitude error within ±%1%.")
                  .arg(QString::number(std::sqrt(3.)*rms,'g',6)) :
              QString("Each cavity receives an independent Gaussian amplitude error with σ = %1%.").arg(number(rms));
        explanation->setText(info);
        profile->setAccessibleDescription(info);
        profile->update();
    };
    auto addInput=[&](QString label,QWidget *editor){
        auto *row=horizontal(nullptr);
        auto *l=text(label);
        l->setBuddy(editor);
        row->addWidget(l);
        editor->setAccessibleName(label);
        editor->setMinimumWidth(ui::size*10);
        editor->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
        row->addStretch();
        row->addWidget(editor);
        controls->addLayout(row);
    };
    auto *trials=new QSpinBox;
    trials->setRange(1,100000);
    trials->setValue(study.value("trials").toInt(32));
    addInput("Trials",trials);
    auto *error=new QDoubleSpinBox;
    error->setDecimals(6);error->setRange(0,100);error->setSingleStep(.1);
    error->setValue(study.value("rms_pct").toDouble(.5));
    addInput("RMS error (%)",error);
    auto *law=choice({{"gaussian","Gaussian"},{"uniform","Uniform"}},study.value("distribution").toString("gaussian"),"Distribution");
    addInput("Distribution",law);
    auto *seed=new QSpinBox;
    seed->setRange(std::numeric_limits<int>::min(),std::numeric_limits<int>::max());
    seed->setValue(study.value("seed").toInt(17));
    addInput("Random seed",seed);
    connect(trials,&QSpinBox::valueChanged,this,[this](int n){study["trials"]=n;});
    connect(seed,&QSpinBox::valueChanged,this,[this](int n){study["seed"]=n;});
    connect(error,&QDoubleSpinBox::valueChanged,this,[this,updateProfile](double x){study["rms_pct"]=x;updateProfile();});
    connect(law,&QComboBox::activated,this,[this,law,updateProfile]{study["distribution"]=law->currentData().toString();updateProfile();});
    updateProfile();
    hint(controls,"Track the longitudinal response to independent cavity errors. Reuse a seed to repeat a study.");
    auto *actions=horizontal(nullptr);
    controls->addLayout(actions);
    auto *raw=btn("JSON","more","","Edit RF study settings");
    auto *go=btn("Run study","run","primary");
    actions->addWidget(raw);actions->addWidget(go,1);
    connect(raw,&QPushButton::clicked,this,[this]{editRaw("study");});
    connect(go,&QPushButton::clicked,this,[this]{start("study");});

    auto *bottom=horizontal(nullptr);
    host->addLayout(bottom);
    auto *conversion=card(bottom,"RF phase convention","bolt");
    hint(conversion,"Convert the solved cavity drives into a fixed replay project. Release replay settings in Edit before optimizing again.");
    auto *row=horizontal(nullptr);
    conversion->addLayout(row);
    row->addWidget(text(project.value("phase_model")=="slope" ? "Current convention   ·   Energy slope" : "Current convention   ·   Work","accent"));
    row->addStretch();
    for (const auto &task:QStringList{"work","slope"}) {
        auto *b=btn(task=="work" ? "Convert to work" : "Convert to slope","right");
        row->addWidget(b);
        connect(b,&QPushButton::clicked,this,[this,task]{start(task);});
    }
}
