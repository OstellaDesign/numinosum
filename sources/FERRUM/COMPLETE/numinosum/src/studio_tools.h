#pragma once
#include "architectus_studio.h"
#include "armistice/armistice_studio_style.h"
#include "armistice/armistice_dialog.h"
#include <QPainter>
#include <QMouseEvent>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QDir>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>

// One grid for every inspector row: label column, control, value.
inline constexpr int LabelColumn=72;
inline constexpr int RowGap=6;

namespace tone {
using Armistice::Palette;
inline QString hex(const QColor& c){return Armistice::toHex(c);}
inline QString mono(){return QString::fromLatin1(Armistice::Fonts::MONO_CHAIN);}
inline QString title(){return QString::fromLatin1(Armistice::Fonts::TITLE_CHAIN);}
inline QFont monoFont(int px){QFont f(QString::fromLatin1(Armistice::Fonts::MONO));f.setPixelSize(px);return f;}
// Identity ink that still reads as text on the panel surface.
inline QString on(const QColor& accent){return Armistice::ensureContrast(accent,Palette::SERAPH,4.5);}
inline QString tint(const QColor& accent,double t){return hex(Armistice::blend(Palette::SERAPH,accent,t));}
// Row labels and toggle captions: regular weight, so the actions beside them read as actions.
inline QString label(){
    return Armistice::labelCss(Armistice::LabelRole::Body,Palette::ASPHODEL,12);
}
// Measurements and live status.
inline QString data(const QColor& c=Palette::ASPHODEL){
    return Armistice::labelCss(Armistice::LabelRole::MonoStat,c,11);
}
// Help prose, kept inside Notes.
inline QString prose(){return Armistice::labelCss(Armistice::LabelRole::Body,Palette::CINIS,12);}
// Borderless tertiary action.
inline QString quiet(const QColor& accent){
    if(Armistice::prefersHighContrast())return {};
    return Armistice::studioQuietCss(accent)+"QPushButton{padding:4px 8px;}";
}
// Exclusive choice: text with an identity underline when chosen.
inline QString tab(const QColor& accent){
    if(Armistice::prefersHighContrast())return {};
    return QStringLiteral(
        "QPushButton{font:600 12px 'Inter';color:%1;background:transparent;border:none;"
        "border-bottom:2px solid transparent;border-radius:0px;padding:5px 6px 4px 6px;}"
        "QPushButton:hover{color:%2;background:rgba(255,255,255,0.04);}"
        "QPushButton:focus{border-bottom:2px solid %4;}"
        "QPushButton:checked{color:%3;border-bottom:2px solid %3;}"
        "QPushButton:disabled{color:%5;}")
        .arg(hex(Palette::CINIS),hex(Palette::PRUINA),on(accent),hex(Palette::OBOLUS),
             hex(Armistice::blend(Palette::SERAPH,Palette::CINIS,.6)));
}
// Selectable swatch: quiet at rest, tinted when chosen.
inline QString chip(const QColor& accent){
    if(Armistice::prefersHighContrast())return {};
    return QStringLiteral(
        "QPushButton{font:600 11px 'Inter';color:%1;background:transparent;border:1px solid transparent;"
        "border-radius:3px;padding:0px 5px;text-align:left;}"
        "QPushButton:hover{background:rgba(255,255,255,0.04);}"
        "QPushButton:focus{border-color:%5;}"
        "QPushButton:checked{color:%2;background:%3;border-color:%4;}")
        .arg(hex(Palette::PRUINA),on(accent),tint(accent,.13),tint(accent,.55),hex(Palette::OBOLUS));
}
// One sign or function of the live equation.
inline QString term(const QColor& accent){
    if(Armistice::prefersHighContrast())return {};
    return QStringLiteral(
        "QPushButton{font-family:%1;font-size:12px;color:%2;background:%3;border:1px solid %4;"
        "border-radius:3px;padding:0px;}"
        "QPushButton:hover{border-color:%5;}"
        "QPushButton:checked{color:%6;background:%7;border-color:%8;}"
        "QPushButton:focus{border-color:%6;}")
        .arg(mono(),hex(Palette::PRUINA),hex(Palette::SERAPH),hex(Palette::EIGENGRAU),hex(Palette::OBOLUS),
             on(accent),tint(accent,.13),tint(accent,.55));
}
inline QString editor(const QColor& accent){
    if(Armistice::prefersHighContrast())return {};
    return QStringLiteral(
        "QPlainTextEdit{font-family:%1;font-size:12px;color:%2;background:%3;border:1px solid %4;"
        "border-radius:2px;padding:3px;selection-background-color:%5;selection-color:%3;}"
        "QPlainTextEdit:hover,QPlainTextEdit:focus{border-color:%5;}")
        .arg(mono(),hex(Palette::PRUINA),hex(Palette::SERAPH),hex(Palette::OBOLUS),hex(accent))
        +Armistice::scrollBarCss();
}
// Thumbnail strips and completer popups.
inline QString list(const QColor& accent,const char* kind="QListWidget"){
    if(Armistice::prefersHighContrast())return {};
    return QStringLiteral(
        "%1{font-family:%2;font-size:11px;color:%3;background:%7;border:1px solid %4;"
        "border-radius:2px;outline:none;padding:2px;}"
        "%1::item{border:1px solid transparent;border-radius:2px;padding:3px 6px;}"
        "%1::item:hover{background:rgba(255,255,255,0.04);}"
        "%1::item:selected{color:%5;background:rgba(255,255,255,0.06);border-color:%6;}")
        .arg(QString::fromLatin1(kind),mono(),hex(Palette::ASPHODEL),hex(Palette::EIGENGRAU),on(accent),tint(accent,.55),
             hex(Palette::STYGIAN))
        +Armistice::scrollBarCss();
}
}

class Plot final:public QWidget{
public:
    QImage img;
    QString title;
    std::function<void(QPointF)> select;
    std::function<void(QPainter&)> overlay;
    Plot(){
        setMouseTracking(true);setCursor(Qt::CrossCursor);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.fillRect(rect(),Armistice::Palette::SERAPH);
        if(!img.isNull())p.drawImage(rect(),img);
        if(overlay)overlay(p);
        p.setPen(QPen(Armistice::Palette::EIGENGRAU,1));p.setBrush(Qt::NoBrush);
        p.drawRect(rect().adjusted(0,0,-1,-1));
        if(!title.isEmpty()){
            p.setFont(tone::monoFont(11));
            auto text=p.fontMetrics().elidedText(title,Qt::ElideRight,std::max(0,width()-16));
            p.fillRect(1,1,p.fontMetrics().horizontalAdvance(text)+14,20,QColor(5,4,4,204));
            p.setPen(Armistice::Palette::PRUINA);p.drawText(8,15,text);
        }
    }
    void mousePressEvent(QMouseEvent* e)override{
        if(select)select({std::clamp(e->position().x()/width(),0.,.999999),std::clamp(e->position().y()/height(),0.,.999999)});
    }
    void mouseMoveEvent(QMouseEvent* e)override{if(e->buttons()&Qt::LeftButton)mousePressEvent(e);}
};
// A status line that shortens instead of widening its band. It closes up its
// separators first, then gives up whole leading names, never half a word, so
// what was changed last stays readable.
class ElideLabel final:public QLabel{
public:
    QColor ink=Armistice::Palette::CINIS;
    ElideLabel(){
        setFont(tone::monoFont(11));
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);setMinimumWidth(0);
    }
    QSize minimumSizeHint()const override{return {0,fontMetrics().height()};}
    void paintEvent(QPaintEvent*)override{
        if(width()<60)return;
        QPainter p(this);p.setPen(ink);
        const auto metrics=fontMetrics();
        QString line=text();
        if(metrics.horizontalAdvance(line)>width()){
            line=line.simplified();
            auto names=line.split(" / ");
            while(metrics.horizontalAdvance(line)>width() && names.size()>1){
                names.removeFirst();
                line=QStringLiteral("… / ")+names.join(" / ");
            }
            line=metrics.elidedText(line,Qt::ElideLeft,width());
        }
        p.drawText(rect(),Qt::AlignVCenter|Qt::AlignRight,line);
    }
};
inline QHBoxLayout* row(QVBoxLayout* l,int gap=RowGap){
    auto r=new QHBoxLayout;r->setSpacing(gap);l->addLayout(r);return r;
}
inline QVBoxLayout* stack(QWidget* w){
    auto b=new QVBoxLayout(w); b->setContentsMargins(0,0,0,0);b->setSpacing(RowGap);return b;
}
inline QLabel* wrapped(QVBoxLayout* box,QString message,QString css){
    auto label=new QLabel(message);label->setTextFormat(Qt::PlainText);
    label->setStyleSheet(css);
    label->setWordWrap(true);label->setMinimumWidth(0);
    label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    box->addWidget(label);return label;
}
// Live status under the control it reports on.
inline QLabel* info(QVBoxLayout* box,QString message={}){return wrapped(box,message,tone::data());}
inline QLabel* prose(QVBoxLayout* box,QString message){return wrapped(box,message,tone::prose());}
inline QLabel* caption(QString name,int width=LabelColumn){
    auto label=new QLabel(name);label->setFixedWidth(width);label->setStyleSheet(tone::label());return label;
}
// A row that starts with a label in the dial grid's label column.
inline QHBoxLayout* labelled(QVBoxLayout* l,QString name){
    auto r=row(l);r->addWidget(caption(name));return r;
}
// A row aligned with the sliders above it, for the presets of one dial.
inline QHBoxLayout* presetRow(QVBoxLayout* l){
    auto r=row(l,2);r->addSpacing(LabelColumn+RowGap);return r;
}
// A fixed-width control must also be Fixed in its layout, or a row with a
// stretching neighbour allots it no room and the controls overlap.
inline void pin(QWidget* w,int width){
    w->setFixedWidth(width);w->setSizePolicy(QSizePolicy::Fixed,w->sizePolicy().verticalPolicy());
}
inline void sectionTitle(QVBoxLayout* l,QString name){
    if(l->count())l->addSpacing(12);
    l->addWidget(new Armistice::ArmisticeSectionLabel(name));
}
inline void setIndex(Armistice::ArmisticeDropdown* b,int i){QSignalBlocker stop(b);b->setCurrentIndex(i);}
inline QColor rgb(QVector3D c){return QColor::fromRgbF(c.x(),c.y(),c.z());}
inline QVector3D vec(QColor c){return {float(c.redF()),float(c.greenF()),float(c.blueF())};}
