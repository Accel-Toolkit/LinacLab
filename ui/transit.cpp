#include "window.h"
#include <QtConcurrent>
#include <array>

using namespace ui;
namespace {
struct SweepResult { Arr rows; QString error; };
struct SweepJob {
    std::shared_ptr<ll::Context> token;
    void cancel(){if(token)token->stop=true;}
    ~SweepJob(){cancel();}
};
}

void Window::showTransit(){
    rfPage=transitPage;
    choosePage(2);
}

void Window::buildTransit(QVBoxLayout *pageLayout){
    auto *layout=horizontal(nullptr,0,16);
    pageLayout->addLayout(layout,1);
    auto *controls=new QWidget;
    auto *left=vertical(controls,0,12);
    layout->addWidget(controls);
    auto *range=box();
    auto *body=vertical(range,13,7);
    auto *heading=horizontal(nullptr);
    body->addLayout(heading);
    heading->addWidget(text("Velocity range","cardTitle"),1);
    auto *reset=btn("Auto","", "autoGrid","Use the design’s automatic β range and peak refinement");
    reset->setCheckable(true);
    heading->addWidget(reset);
    std::array<QLineEdit*,3> edits{};
    const QStringList labels{"Start β","End β","Step Δβ"};
    const QStringList ids{"betaStart","betaEnd","betaStep"};
    for(int n=0;n<3;n++){
        auto *row=horizontal(nullptr);
        auto *label=text(labels[n]);
        auto *field=new QLineEdit;
        field->setObjectName(ids[n]);field->setAccessibleName(labels[n]);
        field->setAlignment(Qt::AlignRight);field->setMaxLength(26);
        field->setMinimumWidth(ui::size*8);field->setMaximumWidth(ui::size*10);
        label->setBuddy(field);
        row->addWidget(label);row->addStretch();row->addWidget(field);
        body->addLayout(row);
        edits[n]=field;
    }
    auto *sampling=text("","muted");
    sampling->setWordWrap(true);body->addWidget(sampling);
    left->addWidget(range);
    auto *cavity=box();
    auto *edit=vertical(cavity,13,7);
    const bool mapped=section().contains("map");
    edit->addWidget(text(mapped?"Imported 1D field":"Analytic cavity","cardTitle"));
    field(edit,"Geometric β","beta_g");
    field(edit,"Frequency","frequency_mhz","MHz");
    field(edit,"Cells per cavity","cells","",2);
    if(!mapped)field(edit,"Gradient","gradient_mv_m","MV/m");
    hint(edit,mapped?"Edits apply to this section. Voltage uses the map’s original amplitude.":
                     "Edits apply to this section. Voltage uses the nominal field at unit scale.");
    left->addWidget(cavity);left->addStretch();
    controls->setMinimumWidth(ui::size*19);
    controls->setSizePolicy(QSizePolicy::Minimum,QSizePolicy::Preferred);

    auto *right=vertical(nullptr,0,14);
    layout->addLayout(right,1);
    auto display=transitDisplay(right);
    auto job=std::make_shared<SweepJob>();
    connect(controls,&QObject::destroyed,[job]{job->cancel();});
    // Workers capture an immutable cavity and never touch a widget. Superseded
    // requests cannot replace newer samples, even if they finish out of order.
    refreshSweep=[this,edits,controls,reset,sampling,job,display]{
        job->cancel();
        const auto s=section();
        const int number=index+1;
        const bool automatic=betaGrid.isEmpty();
        reset->setChecked(automatic);
        std::array<double,3> grid{};
        if(automatic){
            const double bg=s.value("beta_g").toDouble();
            const double lo=.3*bg,hi=std::min(1.,2.*bg);
            const std::array<double,3> defaults{lo,hi,(hi-lo)/128};
            for(int n=0;n<3;n++){
                QSignalBlocker guard(edits[n]);
                edits[n]->setText(QString::number(defaults[n],'g',13));
            }
            sampling->setText("Edit any value to use a custom grid.");
        }else{
            sampling->setText("Custom grid for all section previews. Both endpoints are included.");
            for(int n=0;n<3;n++){
                QSignalBlocker guard(edits[n]);
                if(edits[n]->text()!=betaGrid[n])edits[n]->setText(betaGrid[n]);
                bool ok=false;
                grid[n]=betaGrid[n].trimmed().toDouble(&ok);
                if(!ok||!std::isfinite(grid[n])||grid[n]<=0){
                    display({},"Enter positive numbers for start β, end β and step Δβ.");
                    return;
                }
            }
        }
        display({},{});
        if(ctx)return;
        auto token=std::make_shared<ll::Context>();
        job->token=token;
        QTimer::singleShot(automatic?0:160,controls,[=]{
            if(token->stop)return;
            auto *watch=new QFutureWatcher<SweepResult>(controls);
            connect(watch,&QFutureWatcher<SweepResult>::finished,controls,[watch,token,display]{
                watch->deleteLater();
                if(token->stop)return;
                auto out=watch->result();
                display(out.rows,out.error);
            });
            watch->setFuture(QtConcurrent::run([s,number,grid,token]()->SweepResult{
                try{
                    return {ll::transitCurve(s,number,grid[0],grid[1],grid[2],token.get()),{}};
                }catch(const std::exception &e){return {{},QString::fromUtf8(e.what())};}
            }));
        });
    };
    for(auto *field:edits)connect(field,&QLineEdit::textChanged,controls,[this,controls,edits]{
        if(!central||!central->isAncestorOf(controls)||!refreshSweep)return;
        betaGrid={edits[0]->text(),edits[1]->text(),edits[2]->text()};
        refreshSweep();
    });
    connect(reset,&QPushButton::clicked,controls,[this]{
        betaGrid.clear();
        if(refreshSweep)refreshSweep();
    });
    refreshSweep();
}
