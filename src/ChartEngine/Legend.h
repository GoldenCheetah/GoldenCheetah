// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_Legend_h
#define GC_ChartEngine_Legend_h

#include "ChartSpec.h"

#include <QCoreApplication>
#include <cmath>

// The row above a plot: for each series its name, a number and a gauge in its color, and at the right what the numbers
// are of. A chart has one, and so do lanes and rows, for all of them. It has no data, so whoever has it says what each
// entry is and what its number is now. The gauges and the names only change with the layout, so they are drawn with the
// curves, and the rest is drawn over them.
namespace ChartEngine {

class Legend
{
    Q_DECLARE_TR_FUNCTIONS(ChartEngine::Legend)

public:
    // A series, or a subject with all of its series. One that is a key has no number: it is what several subjects each have
    struct Entry
    {
        QStringList all;                    // the series
        QString subject, name;
        QString widest, unit;               // the longest that its number gets, and what follows it
        bool key = false;
        QString more;                       // the longest of what else is said, as it is written after the name
    };
    enum Look { Line, Thick, Dots };
    struct Value
    {
        QString number, unit;
        QStringList more;                   // what else there is to say of the number, as the day it is from
        bool apart = false;                 // and that is not what the right end says
        QColor color;
        Look look = Line;
        Qt::PenStyle style = Qt::SolidLine;
        double level = std::nan("");        // how full the gauge is, from 0 to 1. It is full, and only a key, when that is missing
        double tick = std::nan(""), pin = std::nan(""); // where the number is on it, and what is pinned
        bool hidden = false, kept = false, behind = false; // behind is while another is pointed at
    };
    struct End { QString what, of; bool always = false; bool operator==(const End &) const = default; };
    struct Values { QVector<Value> all; End end; };

    struct Room
    {
        QRectF at;                          // as wide as the plot, from where it may begin
        double plot = 0;                    // how high the plot is with no legend
        bool tile = false;                  // which has one low row
        End widest;                         // that the right end gets. It is there however little room there is when that is always
    };
    void clear();
    void layout(const QVector<Entry> &entries, const Theme &theme, double scale, const Room &room);
    void rank(const QVector<int> &ranks);   // the lowest come first when there is not room for all of them
    void translate(QPointF by);
    double height() const { return height_; } // with what is left under it, or 0 when there is none
    bool low() const { return low_; }
    const QVector<Entry> &entries() const { return entries_; }

    void draw(DrawList &list, const Values &now) const;
    void drawOverlay(DrawList &list, const Values &now) const;
    void drawWords(DrawList &list, const Values &now) const; // all that is in the overlay, for one that is drawn once

    // The mouse. What is pointed at is that which the pointer has rested on, or was clicked
    enum Hit { Nothing, Name, Eye, More };
    void move(QPointF at);
    Hit press(QPointF at);                  // of over()
    void leave();
    const Entry *over() const;
    bool within() const { return over_ >= 0 || target_ >= 0 || active_ >= 0; } // also on how many more there are
    const Entry *pointed() const;

    // Whoever has a clock says how long it was since the last time. Without one nothing waits. True when the words are to be
    // drawn again
    void setPaced(bool on) { paced_ = on; }
    bool pass(double ms);
    bool busy() const { return paced_ && (target_ != active_ || pending_ || wait_ > 0); }
    void now() { wait_ = 0; }               // what is said next is said at once

    // to be looked at
    QRectF rect(const QString &series) const; // of the entry, or empty when there is no room for it. "" is the right end
    QRectF eye(const QString &series) const;
    QRectF key(const QString &name) const;
    QRectF more() const;
    int spoken() const { return spoken_; }  // how often the words have changed

private:
    enum { Rest = -1 };                     // the box that says how many more there are
    struct Box { int of; QRectF rect, eye, name, gauge; QPointF number; }; // the name may have the room of the eye until that is there
    const Box *box(const QString &series) const;
    int hit(QPointF at) const;
    bool flow(const QVector<int> &which, int rows, double cap, bool more, bool end);
    enum Stay { No, Full, Yes };        // what is there: not, while there is no room for another, or while it fits
    void choose(Stay stay);
    int rowsThatFit() const;            // of the low form
    Box fullBox(int of, QPointF at, double wide) const;
    Box lowBox(int of, QPointF at, double wide) const;
    double nameWide(const Box &b, bool eye) const; // that there is for it, beside an eye
    bool says(int entry, const QStringList &more) const; // there is room for all of this after its name
    void write(DrawList &list, const Values &fresh, const Values &words) const;
    double wide(const Entry &e) const;      // its number, with nothing after it
    double unit(const Entry &e) const;
    double key(const Entry &e) const;
    double endWide() const;
    QString restText(int count) const { return tr("%1 more").arg(count); }
    void drawEye(DrawList &list, const QRectF &at, const QColor &color, bool off) const;
    QRectF lineOf(const Box &b, const Value &v) const; // of the gauge
    void drawMark(DrawList &list, const QRectF &at, const Value &v, const QColor &color) const;

    Theme theme_;
    QFont number_, small_, end_;            // of the numbers, those of the low form, and of what is at the right
    double scale_ = 1, height_ = 0;
    double line_ = 0, down_ = 0, lowrow_ = 0; // how high the words are, how far under the top of the low form, and how high that is
    Room room_;
    QVector<Entry> entries_;
    QVector<int> ranks_;
    QVector<Box> boxes_;
    QRectF endRect_;
    bool low_ = false, short_ = false;      // short is when some have no room
    int page_ = 0;

    int over_ = -1, target_ = -1, active_ = -1; // boxes: what the pointer is on, what it has to rest on, and has
    bool overEye_ = false, paced_ = false;
    double rest_ = 0;
    mutable double wait_ = 0;               // until the words may change again
    mutable bool pending_ = false;          // and they would have
    mutable Values said_;
    mutable int spoken_ = 0;
};

}
#endif
