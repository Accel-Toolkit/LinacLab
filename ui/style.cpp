#include "style.h"
namespace ui {
QPixmap mark(int n){
    QPixmap m(n,n);m.fill(Qt::transparent);QPainter p(&m);p.setRenderHint(QPainter::Antialiasing);
    p.scale(n/64.,n/64.);
    QLinearGradient g(12,4,54,64);g.setColorAt(0,QColor("#203b56"));g.setColorAt(1,QColor("#071523"));
    p.setPen(Qt::NoPen);p.setBrush(g);p.drawRoundedRect(QRectF(1,1,62,62),15,15);
    p.setBrush(Qt::NoBrush);
    for(int i=0;i<3;++i){
        p.setPen(QPen(QColor(i==1?"#80deff":"#50e4c3"),3.2));
        p.drawRoundedRect(QRectF(14+i*14,12+(i!=1)*8,8,40-(i!=1)*16),4,4);
    }
    p.setPen(QPen(Qt::white,2.7,Qt::SolidLine,Qt::RoundCap));p.drawLine(7,32,57,32);return m;
}
QIcon icon(const QString &name,QColor tint){
    static const QHash<QString,QString> strokes{
        {"open","M3 19V5h7l2 3h9v3M3 19l4-7h15l-4 7Z"},
        {"save","M4 3h13l4 4v14H3V3h1 M7 3v6h9V3 M7 21v-8h10v8"},
        {"export","M12 3v12m-5-5 5 5 5-5M4 15v5h16v-5"},
        {"run","M6 4v16l13-8Z"},{"stop","M5 5h14v14H5Z"},
        {"beam","M2 12h20M15 8l4 4-4 4M6 5q-4 7 0 14M10 3q-6 9 0 18"},
        {"sections","M1 12h22M4 6h3v12H4ZM11 3h3v18h-3ZM18 6h3v12h-3Z"},
        {"rf","M1 12h3q2-18 5 0t5 0t5 0h4"},
        {"opt","M3 6h6m4 0h8M3 18h10m4 0h4M11 4a2 2 0 1 0 .01 0M15 16a2 2 0 1 0 .01 0M3 12h2m4 0h12M7 10a2 2 0 1 0 .01 0"},
        {"results","M3 3v18h19M7 15l4-5 3 2 7-8"},
        {"plus","M4 12h16M12 4v16"},{"minus","M4 12h16"},
        {"copy","M8 8h13v13H8ZM16 5V3H3v13h2"},
        {"bin","M3 6h18M9 6V3h6v3m4 0-1 15H6L5 6M10 10v7m4-7v7"},
        {"sun","M16 12a4 4 0 1 0-8 0 4 4 0 1 0 8 0M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1.4 1.4m11.2 11.2L19 19M5 19l1.4-1.4M17.6 6.4 19 5"},
        {"moon","M21 14A9 9 0 0 1 10 3 9 9 0 1 0 21 14Z"},
        {"layout","M2 4h20v16H2ZM2 10h20M11 10v10"},
        {"magnet","M4 3v11a8 8 0 0 0 16 0V3h-5v11a3 3 0 0 1-6 0V3ZM4 8h5m6 0h5"},
        {"bolt","M14 2 4 14h7l-1 8 10-13h-7Z"},
        {"ruler","M2 8h20v9H2ZM6 8v5m4-5v3m4-3v5m4-5v3"},
        {"clock","M21 12a9 9 0 1 0-18 0 9 9 0 1 0 18 0M12 6v6l4 2"},
        {"left","M14 5l-7 7 7 7"},{"right","M10 5l7 7-7 7"},
        {"info","M21 12a9 9 0 1 0-18 0 9 9 0 1 0 18 0M12 11v6m0-10v.5"},
        {"more","M5 12h.5m6.5 0h.5m6.5 0h.5"},
        {"new","M13 3H5v18h14V9l-6-6Zm0 0v6h6M9 14h6m-3-3v6"},
        {"check","M4 12l5 5 11-11"},{"stack","M12 3 2 8l10 5 10-5ZM2 12l10 5 10-5M2 16l10 5 10-5"},
        {"book","M12 6Q6 2 2 5v14q4-3 10 1 6-4 10-1V5q-4-3-10 1v14"}
    };
    if(!strokes.contains(name))return {};
    auto xml=QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path d='%1' fill='%2' stroke='%3' stroke-width='%4' stroke-linecap='round' stroke-linejoin='round'/></svg>")
        .arg(strokes[name],(name=="run"||name=="stop")?tint.name():"none",tint.name(),name=="more"?"3":"1.85");
    QSvgRenderer r(xml.toUtf8());QPixmap p(64,64);p.fill(Qt::transparent);QPainter g(&p);r.render(&g);g.end();
    return QIcon(p);
}
void theme(){
    QPalette pal;
    auto input=col("#101b2b","#f8fbff"),select=col("#203b50","#d9f2f5");
    for(auto [role,c]:std::initializer_list<std::pair<QPalette::ColorRole,QColor>>{
        {QPalette::Window,base()},{QPalette::WindowText,ink()},{QPalette::Base,input},
        {QPalette::Button,panel()},{QPalette::ButtonText,ink()},{QPalette::Text,ink()},
        {QPalette::Light,line()},{QPalette::Mid,line()},{QPalette::Dark,base()},{QPalette::AlternateBase,panel()},
        {QPalette::Highlight,select},{QPalette::HighlightedText,ink()},{QPalette::Link,blue()},
        {QPalette::ToolTipBase,panel()},{QPalette::ToolTipText,ink()},{QPalette::PlaceholderText,dim()}}){
        pal.setColor(role,c);
    }
    QApplication::setPalette(pal);QApplication::setFont(font());
    QString css=R"CSS(
    QMainWindow,QDialog,QMessageBox,QWidget#root{background:@base}
    QWidget{font-size:@normalpx;color:@ink;selection-background-color:@sel;selection-color:@ink}
    QLabel{background:transparent;border:none}
    QLabel#brand{font-size:@titlepx;font-weight:700}
    QLabel#title{font-size:@titlepx;font-weight:650}
    QLabel#cardTitle{font-size:@headpx;font-weight:600}
    QLabel#value{font-size:@valuepx;font-weight:650}
    QLabel#muted{color:@dim;font-size:@smallpx}
    QLabel#accent{color:@accent;font-weight:600}
    QLabel#notice{color:@warn}
    QFrame#panel,QFrame#toolbar{background:@panel;border:1px solid @line;border-radius:12px}
    QFrame#toolbar{border:none;border-bottom:1px solid @line;border-radius:0}
    QFrame#runStrip{background:@sel;border-bottom:1px solid @line}
    QFrame#runStrip QLabel#notice{font-weight:600}
    QFrame#footer{background:@panel;border-top:1px solid @line}
    QFrame#divider{border:none;background:@line}
    QScrollArea,QWidget#sheet,QStackedWidget,QScrollArea>QWidget>QWidget{background:transparent;border:none}
    QAbstractButton,QComboBox,QLineEdit,QSpinBox,QDoubleSpinBox,QPlainTextEdit{
        border:1px solid @edge;border-radius:7px;background:@input;color:@ink;padding:6px 9px;min-height:@controlpx}
    QPushButton{font-weight:550;padding:7px 13px}
    QPushButton[variant="plain"]{padding:7px 9px}
    QPushButton[variant="plain"],QPushButton#nav{background:transparent;border-color:transparent;color:@dim}
    QPushButton#nav{border-radius:0;padding:10px 18px;border:none;border-bottom:3px solid transparent;font-weight:600}
    QPushButton#nav:checked{color:@accent;border-bottom:3px solid @accent;background:@sel}
    QPushButton:hover,QPushButton[variant="plain"]:hover,QPushButton#nav:hover,QComboBox:hover{background:@sel;color:@ink;border-color:@blue}
    QPushButton[variant="primary"]{background:@mint;border-color:@mint;color:#071d22;font-weight:650;padding:8px 18px}
    QPushButton[variant="primary"]:hover{background:#84f3db}
    QPushButton:checked{background:@sel;border-color:@accent;color:@accent}
    QPushButton:disabled,QLineEdit:disabled,QComboBox:disabled,QPushButton[variant="plain"]:disabled,QPushButton[variant="primary"]:disabled{color:@disabled;border-color:@line;background:@base}
    QPushButton:focus,QPushButton[variant="plain"]:focus,QComboBox:focus,QLineEdit:focus,QPlainTextEdit:focus,QSpinBox:focus,QDoubleSpinBox:focus,QTabBar::tab:focus{border-color:@blue}
    QCheckBox{background:transparent;border:none;padding:4px 0;spacing:8px}
    QCheckBox::indicator{width:17px;height:17px;border:1px solid @dim;border-radius:4px;background:@input}
    QCheckBox::indicator:checked{background:#53ddc1;border-color:#53ddc1;image:url(:/check.png)}
    QCheckBox::indicator:hover{border:1px solid @accent}
    QLineEdit#project{background:transparent;border-color:transparent;font-size:@headpx;font-weight:550}
    QLineEdit#project:hover,QLineEdit#project:focus{background:@input;border-color:@edge}
    QComboBox{padding-right:22px}
    QComboBox::drop-down{width:27px;border:0}
    QComboBox::down-arrow{image:url(:/arrow.png);width:14px;height:14px}
    QComboBox QAbstractItemView,QMenu,QToolTip{background:@panel;color:@ink;border:1px solid @edge;border-radius:6px;padding:5px}
    QMenu::item{padding:7px 21px} QMenu::item:selected{background:@sel}
    QMenu::separator{height:1px;background:@line;margin:5px}
    QTabBar::tab{background:@input;color:@dim;border-radius:7px;margin-right:6px;padding:9px 17px;border:1px solid @line}
    QTabBar::tab:selected{color:@accent;border-color:@accent;background:@sel}
    QTabBar::tab:hover{border-color:@blue}
    QTabBar#layoutScope::tab{padding:8px 13px;margin-right:4px;font-weight:550}
    QTabBar#layoutScope::tab:selected{background:@sel;color:@accent;border-color:@accent}
    QTabBar#layoutScope::tab:selected:focus{border-color:@blue}
    QTabBar::tear{width:0px}
    QTableView{background:@input;alternate-background-color:@panel;gridline-color:@line;border:1px solid @line;border-radius:7px;outline:none}
    QTableView::item{padding:5px 9px;border:none}
    QTableView::item:hover{background:@sel}
    QHeaderView::section{background:@panel;color:@dim;border:none;border-bottom:1px solid @edge;padding:8px 10px;font-weight:600}
    QTableCornerButton::section{background:@panel;border:none}
    QScrollBar:vertical{width:11px;background:transparent}
    QScrollBar:horizontal{height:11px;background:transparent}
    QScrollBar::handle{background:@edge;border-radius:5px;min-height:24px;min-width:24px}
    QScrollBar::add-line,QScrollBar::sub-line{width:0;height:0}
    QProgressBar{border:0;background:@edge;border-radius:2px}QProgressBar::chunk{background:@accent}
    QSplitter::handle{background:@line}
    QStatusBar{background:@panel;border:none}
    )CSS";
    for(auto [k,v]:std::initializer_list<std::pair<QString,QString>>{
        {"@normal",QString::number(size)},{"@title",QString::number(size+5)},{"@head",QString::number(size+2)},{"@value",QString::number(size+8)},
        {"@small",QString::number(size-1)},{"@control",QString::number(size+6)},{"@base",base().name()},
        {"@panel",panel().name()},{"@edge",col("#3c5169","#b2c5d8").name()},{"@line",line().name()},
        {"@input",input.name()},{"@ink",ink().name()},{"@dim",dim().name()},{"@blue",blue().name()},
        {"@accent",aqua().name()},{"@mint","#53ddc1"},{"@warn",orange().name()},{"@sel",select.name()},
        {"@disabled",col("#8496a9","#61778c").name()}})css.replace(k,v);
    qApp->setStyleSheet(css);
}
QLabel* text(QString label,QString type){
    auto *l=new QLabel(label);l->setTextFormat(Qt::PlainText);l->setObjectName(type);return l;
}
QPushButton* btn(QString label,QString glyph,QString type,QString tip){
    auto *b=new QPushButton(label);b->setObjectName(type);b->setProperty("variant",type);b->setCursor(Qt::PointingHandCursor);
    if(!glyph.isEmpty()){b->setIcon(icon(glyph,type=="primary"?QColor("#071d22"):ink()));b->setIconSize(QSize(size+3,size+3));}
    b->setAutoDefault(false);
    if(!tip.isEmpty()){b->setToolTip(tip);b->setAccessibleName(tip);}
    return b;
}
QFrame *box(QString type){auto *f=new QFrame;f->setObjectName(type);return f;}
QVBoxLayout* vertical(QWidget *parent,int margin,int space){
    auto *l=new QVBoxLayout(parent);l->setContentsMargins(margin,margin,margin,margin);l->setSpacing(space);return l;
}
QHBoxLayout* horizontal(QWidget *parent,int margin,int space){
    auto *l=new QHBoxLayout(parent);l->setContentsMargins(margin,margin,margin,margin);l->setSpacing(space);return l;
}
QWidget *scroll(QWidget *page){
    auto *s=new QScrollArea;s->setWidgetResizable(true);s->setFrameShape(QFrame::NoFrame);
    page->setObjectName("sheet");s->setWidget(page);return s;
}
QString pretty(const QString &key){
    QString s=key;
    for(auto suffix:{"_mev_ns","_deg_m","_mv_m","_tm","_kw","_mv","_mev","_deg","_mhz","_mm","_m","_ns","_hz","_t","_pct","_ohm","_ps","_j"})
        if(s.endsWith(suffix)){s.chop(QString(suffix).size());break;}
    s.replace('_',' ');if(!s.isEmpty())s[0]=s.at(0).toUpper();
    for(auto name:{"rf","ttf","rms","ez","ql"})if(s.compare(name,Qt::CaseInsensitive)==0)s=s.toUpper();
    return s;
}
QString quantity(const QString &key){
    for(auto [suffix,u]:std::initializer_list<std::pair<QString,QString>>{{"_mev_ns","MeV·ns"},{"_deg_m","°/m"},{"_mv_m","MV/m"},{"_tm","T/m"},{"_kw","kW"},{"_mv","MV"},{"_mev","MeV"},{"_deg","°"},{"_mhz","MHz"},{"_mm","mm"},{"_m","m"},{"_ns","ns"},{"_hz","Hz"},{"_t","T"},{"_pct","%"},{"_ohm","Ω"},{"_ps","ps"},{"_j","J"}})
        if(key.endsWith(suffix))return u;
    return {};
}
}
