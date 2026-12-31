#pragma once
#include <QtWidgets>
#include <QSvgRenderer>
#include <functional>
#include "bundle.h"
using ll::Obj;
using ll::Arr;
namespace ui {
inline int size=16;
inline bool dark=true;
inline QColor col(const char *d,const char *l){return QColor(dark?d:l);}
inline QColor ink(){return col("#eaf2ff","#172c42");}
inline QColor dim(){return col("#adbed3","#465e75");}
inline QColor aqua(){return col("#61e3cc","#006d64");}
inline QColor blue(){return col("#78bfff","#1461b3");}
inline QColor orange(){return col("#ffb074","#a94812");}
inline QColor panel(){return col("#172334","#ffffff");}
inline QColor line(){return col("#31445a","#cbd8e5");}
inline QColor base(){return col("#0c1421","#f1f5f9");}
inline QFont font(int delta=0,QFont::Weight w=QFont::Normal){
    QFont f=QApplication::font();f.setPixelSize(size+delta);f.setWeight(w);return f;
}
QIcon icon(const QString &name,QColor tint=ink());
QPixmap mark(int n);
void theme();
QLabel* text(QString label,QString type="");
QPushButton* btn(QString label,QString glyph="",QString type="",QString tip="");
QFrame* box(QString type="panel");
QVBoxLayout* vertical(QWidget *parent,int margin=0,int space=12);
QHBoxLayout* horizontal(QWidget *parent,int margin=0,int space=10);
QWidget* scroll(QWidget *page);
QString pretty(const QString &key);
QString quantity(const QString &key);
inline QString fmt(double v,int n=3){return QString::number(v,'f',n);}
inline QString val(const QJsonValue &v){return ll::display(v,9);}
inline void save(const QString &path,const QByteArray &data){if(!path.isEmpty())ll::saveFile(path,data);}
}
