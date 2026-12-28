// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_TileCompare_h
#define _GC_TileCompare_h 1

#include "Specification.h"

#include <QColor>
#include <QFont>
#include <QRectF>
#include <QStringList>
#include <QVector>

class Context;
class QPainter;
class RideItem;

// What tiles on an Overview share when they show what is in the compare pane.
// See section 9.3 of doc/agents/CHARTING.md

// One of the things being compared. The activity is not to be kept, as it belongs to the compare pane
struct TileSubject
{
    QString name;
    QColor color;
    Context *context;               // whose it is
    RideItem *ride;                 // the activity or interval, or one to run programs with when it is a range of dates
    DateRange range;
    FilterSet only;                 // which activities, from when the range was chosen and the tile's own filter
    Specification specification() const { return Specification(range, only, PlanFilterType::IncludeIfChosen); }
};

// Values beside each other, with how much each differs from the first. Has a row for each subject,
// or a column for each when there are many values
struct ComparedValues
{
    struct Row { QString name; QColor color; QStringList values, changes; };

    QStringList headings;           // of the columns, or none
    QVector<QColor> colors;         // of the headings, when they are subjects
    QVector<Row> rows;
    QString units;

    // one value for each subject
    static ComparedValues of(const QVector<TileSubject> &subjects, const QStringList &values, const QString &units, bool numbers = true);

    // what fits in an area of this size, in the largest font that it can
    struct Fit
    {
        QFont font;
        double line = 0, name = 0, column = 0;  // height of a row, and widths
        int rows = 0, columns = 0, more = 0;    // how many are shown, and how many rows are not
        bool changes = true;
    };
    Fit fit(QSizeF size, const QList<QFont> &fonts) const;
    double height(double width, const QList<QFont> &fonts) const; // to show all of them, as large as the width allows
    void paint(QPainter *painter, const QRectF &area, const QList<QFont> &fonts, const QColor &text) const;
};

// How far one value is from another, both as they are written: numbers or times. Blank if they are neither
QString valueChange(const QString &value, const QString &from);

// Who each color is, in one line, for tiles that draw them over each other
void paintSubjects(QPainter *painter, const QVector<TileSubject> &subjects, const QRectF &area, const QFont &font, const QColor &text);

#endif
