#pragma once
#include "style.h"

class Diagram final: public QWidget {
public:
    explicit Diagram(Obj s);
    void setSection(Obj s);
    enum Scope { Period, Cryomodule, Cycle, Section, Structure };
    void setView(Obj s,Scope scope,int unit,int periods);
    void setStructure(const Arr &sections,const QVector<int> &periods,int selected);
    std::function<void(int)> openSection;
    std::function<void(QString)> navigate;
    QString summary;
private:
    struct Layout {
        QVector<ll::Element> items;
        QVector<double> periodEnds;
        QVector<int> itemPeriods;
        int firstPeriod=0,firstCavity=0,cavities=0,solenoids=0,modules=0;
        double length=0,fieldLength=0;
    };
    static Layout build(const Obj &s,Scope view,int unit,int periods);
    struct Span {
        QString name;
        Obj focus;
        int cells;
        bool internal;
        double start;
        Layout line;
    };
    QVector<Span> spans;
    double totalLength=0;
    int selectedSection=0;
    void paintStructure(QPainter &p);
    Obj section;
    Layout line;
    QVector<QRectF> hits;
    Scope scope=Cycle;
    QString issue;
    int hovered=-1;
    void paintEvent(QPaintEvent*) override;
    void leaveEvent(QEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    int hitAt(QPointF position)const;
    QString description(int n) const;
};
