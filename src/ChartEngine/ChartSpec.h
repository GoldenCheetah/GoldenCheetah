// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartSpec_h
#define GC_ChartEngine_ChartSpec_h

#include "DrawList.h"

#include <QVector>

// A chart, described. It says what to draw and nothing about what is on screen
// now: that is ViewState. It holds handles to samples, so copying it is cheap.
//
// This is what the engine demo needs (M1). Section 4.2 of doc/agents/CHARTING.md
// lists the rest, which comes with the shim (M2).
namespace ChartEngine {

struct Theme
{
    QColor background = Qt::white, text = Qt::black, marker = Qt::black, grid = QColor(0, 0, 0, 30), unselected = Qt::gray;
    QFont labels, legend;
    double lineWidth = 1;
};

struct AxisSpec
{
    enum Kind { Linear, Time, Category };   // Time is elapsed, in seconds
    QString id, name;
    Kind kind = Linear;
    bool vertical = true, opposite = false; // opposite is the right hand side
    QColor color = Qt::gray;
    double from = 0, to = 0;                // both 0 to fit the data
    int decimals = 2;                       // of a value read from it
};

struct SeriesSpec
{
    enum Type { Line, Area, Scatter, Bar };
    enum Change { Crossfade, Morph, None };
    QString id, name;
    Type type = Line;
    QString xaxis, yaxis;
    Dataset::Handle data;
    int x = 0, y = 1, low = -1;             // columns
    QColor color;
    double width = 0;                       // 0 for the theme's
    double opacity = 1;                     // of the area or the points
    Dash dash;
    Symbol symbol = Symbol::Circle;
    double size = 4;
    Change change = Crossfade;              // Morph needs keys in the dataset
};

struct BandSpec { QString id, axis; double from = 0, to = 0; QColor color; QString label; };
struct MarkerSpec { QString id, axis; double at = 0; QColor color; QString label; };

struct ChartSpec
{
    QString title;
    Theme theme;
    QVector<AxisSpec> axes;
    QVector<SeriesSpec> series;
    QVector<BandSpec> bands;
    QVector<MarkerSpec> markers;
    bool legend = true;

    const AxisSpec *axis(const QString &id) const
    {
        for (const AxisSpec &a : axes) if (a.id == id) return &a;
        return nullptr;
    }
};

}
#endif
