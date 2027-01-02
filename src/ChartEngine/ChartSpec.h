// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartSpec_h
#define GC_ChartEngine_ChartSpec_h

#include "DrawList.h"

#include <QLineF>
#include <QVector>
#include <functional>
#include <optional>

// A chart, described. It says what to draw and nothing about what is on screen
// now: that is ViewState. It holds handles to samples, so copying it is cheap.
//
// It has what the engine demo and the User, Python and R charts need. Section 4.2
// of doc/agents/CHARTING.md lists the rest, which comes with the charts that use it.
namespace ChartEngine {

struct Theme
{
    QColor background = Qt::white, text = Qt::black, marker = Qt::black, grid = QColor(0, 0, 0, 30), unselected = Qt::gray;
    QFont labels, legend;                   // of the axes, and of the legend and other text
    double lineWidth = 1;
};

constexpr double gl_margin = 6;             // around all there is on a chart

struct AxisSpec
{
    // Time is elapsed, in seconds, and has marks where they are looked for when it is log: 5s, 1m, 20m. Date is days
    // since 1 January 1900. Minutes are written with their seconds, as a pace is
    enum Kind { Linear, Time, Category, Date, Minutes };
    QString id, name;
    Kind kind = Linear;
    bool vertical = true, opposite = false; // opposite is the top. Vertical ones are all on the left, and seen one at a time
    QColor color = Qt::gray;
    std::optional<double> from, to;         // the end that is not given fits the data
    int decimals = 2;                       // of a value read from it
    bool zero = false;                      // what fits the data also has zero in it
    bool log = false;                       // to base 10. What is not above zero is not drawn
    QColor labels;                          // when not the colour of the axis
    QStringList categories;                 // the names along it, before those the samples have as keys
    bool shown = true;                      // or nothing is drawn of it, and no room left for it
    QString unit;                           // written after a value read from it
    double margin = 0.05;                   // left beyond the data by what fits it, as a part of the range
    int weekstart = 0;                      // of dates: days after Monday that a week starts
    QString named;                          // what a value read from it is in, when that is only said in the legend as it is the name of the axis
    std::optional<double> clock;            // of Time: the time of day where it is 0, in seconds, when that is what is written along it
    bool lines = false;                     // a line can be dragged from it on to the plot, see ChartGroup::placed()
    enum Dated { Undated, Periods, Days };
    Dated dated = Undated;                  // its categories are dates, one after the other: weeks, months or years, or how long after a start they are, or days

    QString in() const { return unit.isEmpty() ? named : unit.trimmed(); } // what the legend says after a value
};

struct SeriesSpec
{
    enum Type { Line, Area, Scatter, Bar, Pie };
    enum Change { Crossfade, Morph, None };
    QString id, name;
    Type type = Line;
    QString xaxis, yaxis;
    Dataset::Handle data;
    int x = 0, y = 1, low = -1;             // columns. Bars and slices have only y
    QColor color;
    double width = 0;                       // 0 for the theme's
    double opacity = 1;                     // of the points, and of a line with no area under it
    double fill = 0.25;                     // opacity of the area under a line
    bool fades = true;                      // the area does, towards the bottom
    QColor under;                           // of the area, when not the colour of the line
    Qt::PenStyle line = Qt::SolidLine;      // NoPen for none. A scatter chart joins its points with it
    bool steps = false;                     // a line stays at each value until the next x, and then goes straight to the next
    Symbol symbol = Symbol::None;           // on a line, at each sample
    double size = 4;
    Change change = Crossfade;              // Morph needs keys in the dataset
    double base = 0;                        // where bars that are not stacked start, and the area under a line
    bool shaded = false;                    // bars that are not stacked are darker the higher up the plot they go
    QVector<QColor> colors;                 // of each slice
    bool legend = true;                     // has an entry in it
    bool hidden = false;                    // until its name is clicked
    bool behind = false;                    // drawn before those that are not
    bool values = false;                    // written beside each sample, or above each bar
    // When several things are compared, whose this is: an id, and its name. The name of the series is then
    // what they have in common, and all those of a subject have one entry in the legend, which is who it is
    QString subject, who;
    int tint = -1;                          // the column with that of each point, as in Points. Of an area, it is what is under the line from there on
    int moment = -1;                        // or the column with when each sample was, in seconds, to link it to other charts by
    int dates = -1;                         // the column with the day each sample is from, when x counts from a start
    double until = std::numeric_limits<double>::infinity(); // among dates, a zero that is further along x than this is not its last, as there is nothing there yet, or no more
    std::optional<bool> passes;             // x is time or distance that goes by, so that there is an average over it. Unless this says, it is when the axis is of time or there are moments
    std::function<QString(double)> also;    // what is said with a value besides what it is, as the pace at a speed
    Dataset::Handle drawn;                  // what the line and the area under it go through, x and then y, when that is not the samples
};

// A part of an axis, shaded across the chart. Either end may be infinite
struct BandSpec
{
    QString id, axis;
    double from = 0, to = 0;
    QColor color;
    QString label;
    QString along;                          // the other axis, when it is only from start to stop on that one
    double start = 0, stop = 0;
    QColor text;                            // of a large label in the middle, or one of the usual size is at the side
};

struct MarkerSpec
{
    enum Kind { Level,                      // a line across the chart at a value on an axis
                Trend,                      // the straight line that fits a series, and its equation
                Segments,                   // lines between points on a series' axes
                Points,                     // some of the samples of a series
                Note,                       // text under the legend
                Corner };                   // text in a corner of the plot, below any other there
    QString id, axis;
    double at = 0;
    QColor color;
    QString label;
    QColor text;                            // of the label of a level, when not the same
    Kind kind = Level;
    QString series;                         // hidden when this is
    Qt::PenStyle line = Qt::DashLine;
    QVector<QLineF> segments;
    double width = 1;                       // of a level, or the segments
    QVector<int> samples;                   // for Points, the first matter most
    double size = 6;                        // of those, or 0 for nothing but what is written
    QStringList texts;                      // written beside each of the samples, or large in place of a series with no symbols. In the tint they have
    bool values = false;                    // written above them, where there is room
    Qt::Alignment corner = Qt::AlignLeft | Qt::AlignTop;
};

struct ChartSpec
{
    enum Bars { Grouped, Stacked, Percent };
    enum Legend { Bottom, Left, Top, Right, Nowhere }; // which is saved, and that scripts ask for. It is above the plot for all, but Nowhere
    QString title;
    QString panel;                          // what this one is, when it is one of several that a window shows
    Theme theme;
    QVector<AxisSpec> axes;
    QVector<SeriesSpec> series;
    QVector<BandSpec> bands;
    QVector<MarkerSpec> markers;
    Legend legend = Top;
    Bars bars = Grouped;
    double scale = 1;                       // the user's, of text and symbols. Everything above already has it
    int chart = 0;                          // another number is another chart, which has nothing hidden of the one before
    int row = -1;                           // which it is, when it is one of several that each have a part of the time. What fits a series is of all
                                            // of rowsFrom to rowsTo, and so is the average in the legend
    double rowsFrom = -std::numeric_limits<double>::infinity(), rowsTo = std::numeric_limits<double>::infinity();
    bool animate = false;                   // the user asked for this chart to be animated as it appears
    bool tile = false;                      // on a page of them, where a legend has one low row

    const AxisSpec *axis(const QString &id) const
    {
        for (const AxisSpec &a : axes) if (a.id == id) return &a;
        return nullptr;
    }
    const SeriesSpec *find(const QString &id) const
    {
        for (const SeriesSpec &s : series) if (s.id == id) return &s;
        return nullptr;
    }
};

}
#endif
