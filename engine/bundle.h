#pragma once
#include "engine.h"
namespace ll {
QByteArray csv(const Arr &rows, QStringList keys={},QChar separator=',');
QByteArray bundle(const Obj &project,const Obj &result);
QByteArray readFile(const QString &path,qint64 maximum=32*1024*1024);
Obj jsonFile(const QString &path);
void saveFile(const QString &path,const QByteArray &data);
QString display(const QJsonValue &v,int precision=14);
}
