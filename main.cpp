// SPDX-License-Identifier: GPL-3.0-or-later
#include "window.h"
#include <iostream>
#include <cstring>
#if defined(Q_OS_MACOS)
#include <mach-o/dyld.h>
#include <vector>
#endif
namespace {
int batch(const QStringList &args){
    const QString op=args.value(1);
    if(args.size()<4)ll::fail("Use --run PROJECT OUTPUT [ZIP], --replay DAT OUTPUT [ZIP], or --scan PROJECT GRID OUTPUT [ZIP].");
    ll::Context ctx;
    auto p=op=="--replay"?ll::replayDat(args.at(2)):ll::jsonFile(args.at(2));ll::validate(p);
    int dest=3;Obj r;
    if(op=="--scan"){
        if(args.size()<5)ll::fail("Provide grid and output paths.");
        const auto best=ll::search(p,ll::jsonFile(args.at(3)),ctx);p=best.project;r=best.result;dest=4;
    }else r=ll::run(p,ctx);
    ll::addProfiles(p,r);
    ll::saveFile(args.at(dest),QJsonDocument(r).toJson(QJsonDocument::Indented));
    if(args.size()>dest+1)ll::saveFile(args.at(dest+1),ll::bundle(p,r));
    return 0;
}
}
int main(int argc,char **argv){
    try{
        if(argc>1 && (!std::strcmp(argv[1],"--run")||!std::strcmp(argv[1],"--scan")||!std::strcmp(argv[1],"--replay"))){
            QCoreApplication app(argc,argv);return batch(app.arguments());
        }
#if defined(Q_OS_MACOS)
        // Locate the platform plugins relative to the Mach-O binary in both
        // Launch Services and direct CLI launches, before Qt loads Cocoa.
        uint32_t capacity=0;
        _NSGetExecutablePath(nullptr,&capacity);
        std::vector<char> exe(capacity);
        if(capacity && _NSGetExecutablePath(exe.data(),&capacity)==0){
            const QDir dir=QFileInfo(QFile::decodeName(exe.data())).absoluteDir();
            const QString plugins=QDir(dir.absoluteFilePath("../PlugIns")).canonicalPath();
            if(!plugins.isEmpty() && QFileInfo::exists(plugins+"/platforms/libqcocoa.dylib"))
                QCoreApplication::setLibraryPaths({plugins});
        }
#endif
        QApplication app(argc,argv);
        app.setOrganizationName("LinacLab");app.setApplicationName("LinacLab");app.setApplicationVersion(LINACLAB_VERSION);
        app.setStyle("Fusion");app.setWindowIcon(QIcon(ui::mark(256)));
        const auto args=app.arguments();const QString op=args.value(1);
        if(op=="--icons"){
            auto folder=args.value(2);if(folder.isEmpty()||!QDir().mkpath(folder))ll::fail("Specify an icon folder.");
            for(bool tick:{false,true}){
                QPixmap image(48,48);image.fill(Qt::transparent);
                QPainter g(&image);g.setRenderHint(QPainter::Antialiasing);
                g.setPen(QPen(QColor(tick?"#0a302c":"#7c97b3"),5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                g.drawPolyline(tick?QPolygonF{{11,24},{20,33},{37,15}}:QPolygonF{{9,17},{24,32},{39,17}});g.end();
                if(!image.save(folder+(tick?"/check.png":"/arrow.png")))ll::fail("Could not write controls.");
            }
            for(int n:{16,32,128,256,512})for(int d:{1,2})
                if(!ui::mark(n*d).save(folder+QString("/icon_%1x%1%2.png").arg(n).arg(d==1?"":"@2x")))ll::fail("Could not write icons.");
            return 0;
        }
        bool test=op=="--smoke"||op=="--capture";
        Window w(test);
        if(test){w.inspectDesktop(args.value(2));return 0;}
        w.show();
        if(op=="--orion")w.loadExample("Orion");
        if(op=="--orion-optimized")w.loadExample("Orion optimized");
        if(op=="--orion-alternate")w.loadExample("Orion alternate");
        if(op=="--transit"){w.loadExample("balanced-power");w.showTransit();}
        if(op=="--phase-advance" || op=="--structure"){
            if(args.value(2)=="--orion")w.loadExample("Orion");
            else if(args.value(2)=="--orion-optimized")w.loadExample("Orion optimized");
            else if(args.value(2)=="--orion-alternate")w.loadExample("Orion alternate");
            else if(args.size()>2)w.loadPath(args.at(2));
            else w.loadExample("balanced-power");
            if(op=="--structure")w.start("structure");else w.showPhaseAdvance();
        }
        if(!op.isEmpty()&&QFileInfo(op).isFile()){
            try{w.loadPath(op);}catch(const std::exception &e){QMessageBox::warning(&w,"Open project",QString::fromUtf8(e.what()));}
        }
        return app.exec();
    }catch(const std::exception &e){std::cerr<<"LinacLab: "<<e.what()<<std::endl;return 1;}
}
