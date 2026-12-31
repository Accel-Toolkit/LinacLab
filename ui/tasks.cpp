#include "window.h"
#include <QtConcurrent>
using namespace ui;
void Window::updateRunTiming(){
    if(!runTiming || !runNumber)return;
    const auto ms=ctx?runClock.elapsed():runMs;
    QStringList parts;
    if(runTotal){
        QString count=QString("%1 of %2").arg(runDone).arg(runTotal);
        if(ctx){
            const double percent=100.*runDone/runTotal;
            count+=runDone && percent<.1?"  (<0.1%)":runDone<runTotal && percent>99.9?
                "  (>99.9%)":QString("  (%1%)").arg(fmt(percent,1));
        }
        parts<<count;
    }
    parts<<(ms<1000?QString::number(ms)+" ms":fmt(ms/1000.,2)+" s");
    if(!ctx)parts<<(outcome==Outcome::Complete?"Finished ":"Stopped ")+runEnded.toString("HH:mm:ss");
    runTiming->setText(parts.join("    ·    "));
}
void Window::updateRunStrip(){
    if(!runStrip)return;
    runStrip->setVisible(runNumber>0);
    if(!runNumber)return;
    const bool stale=!result.isEmpty() && project!=computed;
    const bool stopping=ctx && ctx->stop.load();
    const bool attention=ctx?stopping:outcome!=Outcome::Complete || stale;
    QString title=runName+" #"+QString::number(runNumber);
    if(ctx){
        title+=stopping?" cancelling…":" running…";
        runButton->setEnabled(!stopping);
    }else if(outcome==Outcome::Cancelled)title+=" cancelled";
    else if(outcome==Outcome::Failed)title+=" failed";
    else if(stale)title="Inputs changed   ·   Run again to update results";
    else title+=" complete";
    runIcon->setPixmap(icon(attention?"info":ctx?"clock":"check",attention?orange():aqua()).pixmap(ui::size+4));
    runLabel->setText(title);
    const QString style=attention?"notice":"accent";
    if(runLabel->objectName()!=style){
        runLabel->setObjectName(style);
        runLabel->style()->unpolish(runLabel);runLabel->style()->polish(runLabel);
    }
    progress->setVisible(bool(ctx));
    progress->setRange(0,runTotal);progress->setValue(runDone);
    updateRunTiming();
}
void Window::endRun(Outcome state,QString error){
    runTick.stop();runMs=runClock.elapsed();runEnded=QTime::currentTime();
    outcome=state;
    if(state==Outcome::Complete)runDone=runTotal;
    else{
        requestedPhase=-1;
        message=state==Outcome::Cancelled?"Calculation cancelled.":error.simplified();
        if(!result.isEmpty())message+=project==computed?" Previous results retained.":" Previous results are out of date.";
    }
    updateState();queue();
}
void Window::start(QString task) {
    if(ctx)return;
    if(auto *w=QApplication::focusWidget())w->clearFocus();
    static const QHash<QString,QString> names{
        {"run","Design run"},{"structure","Structure run"},{"layout","Section run"},
        {"scan","Parameter scan"},{"optimize","Cavity optimization"},{"study","RF error study"},
        {"mixed","Lattice scan"},{"compare","Lattice comparison"},{"work","Phase conversion"},{"slope","Slope conversion"}
    };
    runName=names.value(task,"Calculation");++runNumber;
    runDone=runTotal=0;runClock.start();
    try{ll::validate(project);}catch(const std::exception &e){
        const auto error=QString::fromUtf8(e.what());endRun(Outcome::Failed,error);warn(error);return;
    }
    auto token=std::make_shared<ll::Context>();ctx=token;
    std::weak_ptr<ll::Context> weak=token;
    token->progress=[this,weak](int done,int count){
        if(done<count && done%qMax(1,count/150))return;
        QMetaObject::invokeMethod(this,[this,weak,done,count]{
            if(!ctx||ctx!=weak.lock())return;
            runDone=done;runTotal=count;
            if(progress){progress->setRange(0,count);progress->setValue(done);}
            updateRunTiming();
        },Qt::QueuedConnection);
    };
    Obj p=project,g=grid,errors=study;
    message.clear();runTick.start(100);updateState();queue();
    watcher.setFuture(QtConcurrent::run([p,g,errors,token,task]() mutable ->Output{
        try{
            Obj r;
            if(task=="mixed"){
                Arr ss=p["sections"].toArray();Obj axes;
                if(!p.contains("optics"))ll::fail("Enable transverse optics in Beam before comparing focusing layouts.");
                if(ss.size()>4)ll::fail("Choose up to four sections for the full combination search. Use a parameter grid for longer machines.");
                for(int i=0;i<ss.size();++i)axes[QString::number(i+1)+".kind"]=Arr{"doublet","triplet","fodo","solenoid"};
                g=Obj{{"objective","length"},{"axes",axes}};
            }
            if(task=="optimize"||task=="scan"||task=="mixed"){
                auto winner=task=="optimize"?ll::optimize(p,*token):ll::search(p,g,*token);
                p=winner.project;r=winner.result;
            }else if(task=="compare")r=ll::compare(p,*token);
            else{
                if(task=="work"||task=="slope")p=ll::rephase(p,task,*token);
                r=ll::run(p,*token);
                if(task=="study"){
                    auto report=ll::errorStudy(p,errors["trials"].toInt(32),errors["rms_pct"].toDouble(.5),
                        errors["distribution"].toString("gaussian"),errors["seed"].toInt(17),*token);
                    for(auto k:{"trials","summary","nominal"})r[k]=report.value(k);
                    r["study_parameters"]=errors;
                }else if(task!="run"&&task!="layout"&&task!="structure"&&task!="work"&&task!="slope") ll::fail("Unknown operation "+task);
            }
            token->check();ll::addProfiles(p,r);token->check();
            std::optional<Diagram::Scope> layout;
            if(task=="layout")layout=Diagram::Section;
            if(task=="structure")layout=Diagram::Structure;
            return {p,r,{},layout};
        }catch(const std::exception &e){return {{},{},QString::fromUtf8(e.what())};}
    }));
}
void Window::finish(){
    if(!ctx)return;
    auto out=watcher.result();bool stopped=ctx->stop.load();ctx.reset();
    if(stopped){endRun(Outcome::Cancelled);return;}
    if(!out.error.isEmpty()){endRun(Outcome::Failed,out.error);warn(out.error);return;}
    bool changed=out.project!=project;
    if(changed)change(out.project,index);
    computed=project;result=out.result;page=4;plotIndex=0;
    if(out.layout && requestedPhase<0){
        page=1;layoutSection=index;diagramScope=*out.layout;unitIndex=0;
    }
    message=changed?"Applied the selected design. Use Undo to restore the previous inputs.":"Run complete";
    if(result["warnings"].toArray().size())message+=QString("    ·    %1 warnings").arg(result["warnings"].toArray().size());
    endRun(Outcome::Complete);
}
