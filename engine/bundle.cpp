#include "bundle.h"
#include <QFile>
#include <QSaveFile>
#include <QSet>
#include <QDataStream>
#include <QDateTime>
namespace ll {
QByteArray readFile(const QString &path,qint64 maximum){
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) fail(file.errorString());
    if(file.size()>maximum) fail("File exceeds the allowed size");
    auto bytes=file.read(maximum+1);
    if(file.error()!=QFile::NoError||bytes.size()>maximum) fail("Cannot read file");
    return bytes;
}
void saveFile(const QString &path,const QByteArray &data){
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit())fail(file.errorString());
}
Obj jsonFile(const QString &path){
    QJsonParseError e;
    auto doc=QJsonDocument::fromJson(readFile(path,128*1024*1024),&e);
    if(!doc.isObject())fail("Expected a JSON object. "+e.errorString());
    return doc.object();
}
QString display(const QJsonValue &v,int precision){
    if(v.isDouble())return QString::number(v.toDouble(),'g',precision);
    if(v.isBool())return v.toBool()?"true":"false";
    if(v.isArray())return QString::fromUtf8(QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact));
    if(v.isObject())return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
    return v.toString();
}
QByteArray csv(const Arr &rows,QStringList keys,QChar sep){
    QStringList matrix{"m11","m12_rad_mev","m21_mev_rad","m22"};
    if(keys.isEmpty()){
        for(auto row:rows)for(auto k:row.toObject().keys())if(!keys.contains(k))keys<<k;
        for(auto k:{"module","period","section","index"})if(keys.removeAll(k))keys.prepend(k);
        if(keys.removeAll("matrix")) keys+=matrix;
    }
    auto quote=[&](const QJsonValue &v){
        QString t=display(v,17);
        if(v.isString()&&!t.trimmed().isEmpty()&&QString("+-=@").contains(t.trimmed().front()))t.prepend(QChar(39));
        if(t.contains('"')||t.contains(sep)||t.contains('\n')||t.contains('\r')) t='"'+t.replace("\"","\"\"")+'"';
        return t;
    };
    QByteArray data;
    QStringList header;
    for(auto &k:keys) header<<quote(k);
    data+=header.join(sep).toUtf8()+"\r\n";
    for(auto row:rows){
        auto o=row.toObject();
        if(o.contains("matrix")){
            auto m=o["matrix"].toArray();
            for(int i=0;i<4;++i)o[matrix[i]]=m.at(i);
        }
        QStringList line;
        for(auto &k:keys)line<<quote(o.value(k));
        data+=line.join(sep).toUtf8()+"\r\n";
    }
    return data;
}
// Portable ZIP store writer. Entries use generated ASCII names and a single disk.
static QByteArray zip(const QMap<QString,QByteArray> &files){
    QByteArray data,central;
    QDataStream out(&data,QIODevice::WriteOnly),dir(&central,QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);dir.setByteOrder(QDataStream::LittleEndian);
    quint32 lut[256];
    for(quint32 i=0;i<256;++i){
        quint32 x=i;
        for(int bit=0;bit<8;++bit)x=(x>>1)^((x&1)?0xedb88320u:0);
        lut[i]=x;
    }
    for(auto it=files.cbegin();it!=files.cend();++it){
        const QByteArray name=it.key().toLatin1(),&bytes=it.value();
        if(data.size()+bytes.size()>2000000000LL) fail("Archive exceeds 2 GB");
        quint32 crc=~0u,offset=data.size(),n=bytes.size();
        for(auto b:bytes)crc=(crc>>8)^lut[(crc^quint8(b))&255];
        auto common=[&](QDataStream &s){s<<quint16(20)<<quint16(0)<<quint16(0)<<quint16(0)<<quint16(33)
            <<quint32(~crc)<<n<<n<<quint16(name.size())<<quint16(0);};
        out<<quint32(0x04034b50);common(out);
        out.writeRawData(name.constData(),name.size());out.writeRawData(bytes.constData(),bytes.size());
        dir<<quint32(0x02014b50)<<quint16(20);common(dir);
        dir<<quint16(0)<<quint16(0)<<quint16(0)<<quint32(0)<<offset;dir.writeRawData(name.constData(),name.size());
    }
    quint32 offset=data.size();
    out.writeRawData(central.constData(),central.size());
    out<<quint32(0x06054b50)<<quint32(0)<<quint16(files.size())<<quint16(files.size())
       <<quint32(central.size())<<offset<<quint16(0);
    return data;
}
QByteArray bundle(const Obj &project,const Obj &r){
    validate(project);
    auto ss=project["sections"].toArray(),sum=r["sections"].toArray();
    auto periods=r["periods"].toArray(),cavs=r["cavities"].toArray();
    bool optics=project.contains("optics");
    if(ss.size()!=sum.size()||optics!=r.contains("optics")) fail("Run this project before exporting");
    QMap<QString,QByteArray> files;
    files["project.json"]=QJsonDocument(project).toJson();
    files["results.json"]=QJsonDocument(r).toJson();
    for(QString k:{"sections","periods","cavities","envelope","profiles","axis","candidates","comparisons","costs","trials"}){
        auto a=r[k].toArray();
        if(!a.isEmpty())files[k+".csv"]=QByteArray::fromHex("efbbbf")+csv(a);
    }
    auto json=[](Obj o){return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));};
    auto num=[](double x){return QString::number(x,'g',16);};
    Obj b=project["beam"].toObject();
    QStringList lines={"FIELD_MAP_PATH .","; LinacLab design. Supply beam settings in a separate TraceWin project.",
        "; Input energy(MeV): "+display(b["energy_mev"])+", Output energy (MeV): "+display(ss.at(ss.size()-1)["target_mev"]),
        "; Particle: reference, Mass(MeV): "+display(b["mass_mev"])+", Charge: "+display(b["charge"]),
        "; Beam current (mA): "+display(b["current_ma"]),
        "; Computed exit (MeV): "+display(r["energy_mev"])+", Length (m): "+display(r["length_m"]),
        "; Warnings in results.json: "+QString::number(r["warnings"].toArray().size()),
        "; LinacLab substeps "+display(project["substeps"]),
        "; LinacLab phase model "+project["phase_model"].toString("work")};
    if(optics)lines<<"; LinacLab optics "+json(project["optics"].toObject());
    int pi=0,ci=0;
    Arr layout;
    for(int i=0;i<ss.size();++i){
        Obj s=ss[i].toObject(),meta=s,f=focusing(s);
        Field field=fieldFor(s);
        const int cycle=qMax(1,int(s.value("cavity_pattern").toArray().size()));
        QString base=QString("section_%1").arg(i+1,2,10,QChar('0'));
        files[base+".edz"]=writeEdz(field);
        files[base+"_axis.csv"]=writeAxisTable(field);
        if(s.contains("program"))files[base+"_program.csv"]=writeProgram(s["program"].toObject());
        for(auto k:{"map","settings","magnet_settings","tube_profile","program","balance_goal"})meta.remove(k);
        if(meta.value("finish")=="balance")meta.remove("finish");
        auto header=[&](int width){return QString("LATTICE %1 %2").arg(width).arg(s["macro_periods"].toInt(1));};
        auto elements=components(periodSection(s,0),field.length);
        lines<<"; Section #"+QString::number(i+1)<<"; LinacLab "+json(meta)<<header(elements.size()+1);
        if(!optics&&f["mode"]=="match")lines<<"SET_ADV "+display(f["target_deg"]);
        lines<<"FREQ "+display(s["frequency_mhz"]);
        int count=sum.at(i)["periods"].toInt();
        for(int j=0;j<count;++j){
            // LATTICE declares a fixed element count. Reopen it whenever
            // the repeating sequence changes that width.
            if(j && cycle>1) {
                const auto next=components(periodSection(s,j),field.length);
                if(next.size()!=elements.size()) lines<<"LATTICE_END"<<header(next.size()+1);
                elements=next;
            }
            if(periods.at(pi)["section"].toInt()!=i+1)fail("Inconsistent period order");
            auto strengths=optics?periods.at(pi).toObject():f;pi++;
            int id=0; double z=0;
            for(const auto &e:elements){
                if(j<cycle) layout.append(Obj{{"section",i+1},{"pattern_step",j+1},{"module",e.module+1},{"index",++id},{"kind",e.name},
                    {"start_m",z},{"length_m",e.length},{"end_m",z+e.length},{"aperture_m",e.aperture},{"category",e.category}});
                z+=e.length;
                auto l=num(e.length*1000),a=num(e.aperture*1000);
                if(e.name=="RF"){
                    auto row=cavs.at(ci++).toObject();
                    if(row["period"].toInt()!=pi)fail("Inconsistent RF order");
                    lines<<"SET_SYNC_PHASE"<<"FIELD_MAP 100 "+l+" "+display(row["phase_deg"],16)+" "+a+" 0 "+display(row["scale"],16)+" 0 0 "+base+" 0";
                }else if(e.name=="SOL") lines<<"SOLENOID "+l+" "+display(strengths["solenoid_t"])+" "+a;
                else if(e.name.startsWith('Q')) lines<<"QUAD "+l+" "+display(strengths[e.name=="Q1"?"quad1_tm":"quad2_tm"])+" "+a+" 0 0 0 0 0 0";
                else lines<<"DRIFT "+l+" "+a+" 0 0 0";
            }
            lines<<"DRIFT 0 "+num(f["aperture_m"].toDouble()*1000)+" 0 0 0";
        }
        lines<<"LATTICE_END"<<"DRIFT "+num(s["tail_m"].toDouble()*1000)+" "+num(f["aperture_m"].toDouble()*1000)+" 0 0 0";
    }
    if(pi!=periods.size()||ci!=cavs.size())fail("Inconsistent project counts");
    lines<<"END"<<"";
    files["lattice.dat"]=lines.join("\r\n").toUtf8();
    files["period_layout.csv"]=csv(layout);
    return zip(files);
}
}
