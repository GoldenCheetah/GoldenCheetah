/*
 * Copyright (c) 2020 Mark Liversedge (liversedge@gmail.com)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc., 51
 * Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#ifndef _GC_GenericChart_h
#define _GC_GenericChart_h 1

#include "TimeUtils.h"
#include "GoldenCheetah.h"
#include "Settings.h"
#include "Context.h"
#include "Athlete.h"
#include "Colors.h"
#include "RCanvas.h"
#include "RideMetric.h"

#include "ChartGroup.h"

#include <functional>

// keep aligned to library.py
#define GC_CHART_LINE      1
#define GC_CHART_SCATTER   2
#define GC_CHART_BAR       3
#define GC_CHART_PIE       4
#define GC_CHART_STACK     5 // stacked bar
#define GC_CHART_PERCENT   6 // stacked percentage
#define GC_CHART_STEPS     7 // a line with steps. Only of a series, not a chart

// a chart annotation
class GenericAnnotationInfo {

    public:

        enum annotationType { None, Label, VLine, HLine, LR, Voronoi, Corner, VBands, HBands, Points };
        typedef annotationType AnnotationType;
        AnnotationType type;

        GenericAnnotationInfo(AnnotationType type) : type(type) {}

        // labels, one for each point with Points
        QStringList labels;
        Qt::Alignment corner = Qt::AlignLeft | Qt::AlignTop; // of the plot, for Corner

        // voronoi
        QString vname;
        QVector<double> vx, vy; //voronoi digram

        // vbands and hbands, with a label for each: where it starts, up to the next one, and its colour as 0xRRGGBB
        QVector<double> starts, colors;

        // vline and hline
        Qt::PenStyle linestyle; // also used by LR
        double value;
        QString text;

        QString color; // color name eg. red or #fefefe

        // linear regression
        double slope, intercept, r2;
};

// a line up the chart at a place on an x axis, which is not of any series. The color is of its text
struct GenericLine { QString axis; double at; QString text; Qt::PenStyle style; QColor color; };

// a part of a y axis that is shaded, from one place along the x axis to another. See ChartEngine::BandSpec
struct GenericBand { QString yaxis; double from, to; QString xaxis; double start, stop; QColor color; QString text; };

// keeping track of the series info
class GenericSeriesInfo {

    public:

        GenericSeriesInfo(QString name, QVector<double> xseries, QVector<double> yseries, QVector<QString> fseries, QString xname, QString yname,
                      QStringList labels, QStringList colors, int line, int symbol, int size, QString color, int opacity, bool opengl,
                      bool legend, bool datalabels, bool fill, RideMetric::MetricType aggregateby, QList<GenericAnnotationInfo> annotations) :
                      user1(NULL), user2(NULL), user3(NULL), user4(NULL),
                      name(name), xseries(xseries), yseries(yseries), fseries(fseries), xname(xname), yname(yname),
                      labels(labels), colors(colors),
                      line(line), symbol(symbol), size(size), color(color), opacity(opacity), opengl(opengl), legend(legend), datalabels(datalabels), fill(fill),
                      aggregateby(aggregateby), annotations(annotations)
                      {}

        GenericSeriesInfo() :
            user1(NULL), user2(NULL), user3(NULL), user4(NULL),
            line(static_cast<int>(Qt::PenStyle::SolidLine)),
            symbol(0), size(2.00), //XXX todo
            color("red"), opacity(100.0), opengl(true), legend(true), datalabels(false), fill(false),
            aggregateby(RideMetric::Average)
        {}

        // available for use (e.g. UserChartSettings)
        void *user1, *user2, *user3, *user4;
        QString string1, string2, string3, string4;
        QHash<QString, QVariant> values; // of the parameters its program declares
        QString filter; // in trends, of the activities it is of, besides those of the chart. As that of the chart is

        // properties, from setCurve(...)
        QString name;
        QString group;
        QVector<double> xseries;
        QVector<double> yseries;
        QVector<QString> fseries;
        QString xname;
        QString yname;
        QStringList labels;
        QStringList colors;
        int line;
        int symbol;
        double size;
        QString color;
        int opacity;
        bool opengl;
        bool legend;
        bool datalabels;
        bool fill;
        RideMetric::MetricType aggregateby;

        QList<GenericAnnotationInfo> annotations;

        // When several things are compared, whose this is: an id and a name. The dates are those
        // of the samples, when xseries counts from the start of what is compared
        QString subject, who;
        QVector<double> dates;

        QStringList texts; // what is said with the value of each sample when it is pointed at, or empty
        QVector<double> moments; // when each sample was, in seconds from the start of its activity, or empty. See ChartHost::link()
        bool durations = false; // x is how long, and not when
        double until = std::numeric_limits<double>::infinity(); // see ChartEngine::SeriesSpec
        QVector<double> pointcolors; // of each sample, as 0xRRGGBB, or empty when they are all the same

        // GC_CHART_LINE, GC_CHART_STEPS, GC_CHART_SCATTER or GC_CHART_BAR, when it is not drawn as the type of the chart says. A line on
        // a chart with bars has the place of each point among the categories for x
        int draw = 0;

        // What the user has not typed follows the parameters of the program, see ChartNames. Those here say how
        // to make the name and units, and are empty when they were typed
        QString nameis, xis, yis;
        bool colorfollows = false, drawfollows = false;
        bool skipzeros = false; // when it is a line
        bool gaps = false; // where those zeros were, rather than a line across
        bool shaded = false; // bars that are not stacked are darker towards the top
        bool hidden = false; // until it is clicked on the legend
        bool smooth = false; // a curve through the points, when it is a line
        double base = 0; // where bars start that are not stacked, and what fills a line
        bool eachinterval = false; // of an activity: its program is run for each interval that is selected, and draws a curve for each
        bool tinted = false; // its program says what color each point is, so it is not filled where that is not used, as when comparing

        // what is drawn on top of it
        enum TrendLine { NoTrend, Linear, Quadratic, Moving, Mean };
        int trendline = NoTrend;
        int highest = 0, lowest = 0, outliers = 0; // how many are marked
        bool peaks = false; // the highest and lowest are only of peaks and troughs
        bool barlabels = false; // datalabels are over bars too. They were not once, so a chart may have them ticked and show none
};


class GenericChartInfo {

    // not actually used by genericchart as the info
    // is all maintained within the chart itself, but
    // can be used by others when configuring a chart
    // so for example is used by the UserChartSettings
    // dialog
    public:

        // default values, better here than spread across the codebase.
        GenericChartInfo() : localinfo(NULL), type(1), animate(false), legendpos(2), stack(false), orientation(Qt::Vertical), scale(1.0), intervalrefresh(false) {}

        // available for use (e.g. UserChartSettings)
        void *localinfo;

        QString kind; // it was made as, see ChartKinds.h, or empty for a formula of your own

        // what the programs of all the series share, and the values given
        QString parameters;
        QHash<QString, QVariant> values;

        DateSetting dates; // in trends, those selected or its own
        QString filter; // in trends, of the activities, as search:text or filter:formula, or empty for all
        bool pagefilter = false; // and those the page leaves out are, which was not so of charts from before there was a filter

        QString title;
        QString description;
        bool preset = false; // in trends, it is what is selected in the list of charts in the sidebar
        bool zones = false; // in trends, power zones are shaded where there is an axis of watts
        bool table = false; // it is shown as a table
        bool events = false, today = false; // in trends, lines where seasons start and at the events in them, and today

        int type;
        bool animate;
        int legendpos;
        bool stack; // stack series instead of on same chart
        int rows = 0; // of an activity, how many minutes there are in each. 0 for all on one
        int orientation; // layout horizontal or vertical
        double scale; // scale font sizes
        QColor bgcolor; // background color of plots and legends
        bool intervalrefresh; // connect to interval refresh signals
};

// general axis info
class GenericAxisInfo {

    public:
        enum axisinfoType { CONTINUOUS=0,                 // Continious range
                            DATERANGE=1,                  // Date
                            TIME=2,                       // Duration, Time
                            CATEGORY=3,                   // labelled with categories
                            LAST=3,                       // of those above to choose from, which are the first three
                            MINUTES=4                     // written with their seconds, as a pace is
                          };
        typedef enum axisinfoType AxisInfoType;

        enum axisgroupbyType { NONE=0,                    // no grouping
                               DAY=1,                     // group to day, e.g. aggregate 2-a-days
                               WEEK=2,                    // week, starting on Monday (make configurable later?)
                               MONTH=3,                   // calendar month
                               YEAR=4                     // calendar year
                          };

        typedef enum axisgroupbyType AxisGroupBy;

        // used for settings / user interaction
        static QString axisTypeDescription(AxisInfoType x) {
            switch (x) {
            default:
            case CONTINUOUS: return (QObject::tr("Continuous")); break;
            case DATERANGE: return (QObject::tr("Date")); break;
            case TIME: return (QObject::tr("Time")); break;
            case CATEGORY: return (QObject::tr("Category")); break;
            case MINUTES: return (QObject::tr("Minutes and seconds")); break;
            }
        }

        GenericAxisInfo(QString name, bool visible, int align, double min, double max,
                      int type, QString labelcolor, QString color, bool log, QStringList categories, double smooth=0, int groupby=0) :
                      type(static_cast<AxisInfoType>(type)),
                      name(name), align(static_cast<Qt::AlignmentFlag>(align)),
                      minx(min), maxx(max), visible(visible), log(log),
                      labelcolorstring(labelcolor), axiscolorstring(color), categories(categories),
                      smooth(smooth), groupby(static_cast<AxisGroupBy>(groupby))
                      {}

        GenericAxisInfo() : type(AxisInfoType::CONTINUOUS), orientation(Qt::Vertical), align(Qt::AlignLeft),
                            miny(0), maxy(0), minx(0), maxx(0), visible (true), fixed(false), log(false),
                            minorgrid(false), majorgrid(true), labelcolor(GColor(CPLOTMARKER)),
                            axiscolor(GColor(CPLOTMARKER)), smooth(0), groupby(NONE) {}

        static int findAxis(QList<GenericAxisInfo>infos, QString name) {
            for (int i=0; i<infos.count(); i++)
                if (infos[i].name == name)
                    return i;
            return -1; // not found
        }

        GenericAxisInfo(Qt::Orientations orientation, QString name) : name(name), orientation(orientation) {
            miny=maxy=minx=maxx=0;
            fixed=log=false;
            visible=minorgrid=majorgrid=true;
            type=CONTINUOUS;
            smooth=0;
            groupby=NONE;
            axiscolor=labelcolor=GColor(CPLOTMARKER);
        }

        void point(double x, double y) {
            if (fixed) return;
            if (x>maxx) maxx=x;
            if (x<minx) minx=x;
            if (y>maxy) maxy=y;
            if (y<miny) miny=y;
        }

        double min() {
            if (orientation == Qt::Horizontal) return minx;
            else return miny;
        }
        double max() {
            if (orientation == Qt::Horizontal) return maxx;
            else return maxy;
        }

        Qt::AlignmentFlag locate() {
            return align;
        }

        // data is all public to avoid tedious get/set
        AxisInfoType type; // what type of axis is this?
        QString name;
        Qt::Orientations orientation;
        Qt::AlignmentFlag align;
        double miny, maxy, minx, maxx; // updated as we see points, set the range
        bool visible,fixed, log, minorgrid, majorgrid; // settings
        QColor labelcolor, axiscolor; // aesthetics
        QString labelcolorstring, axiscolorstring;
        QStringList categories;
        QString title; // when it is not the name
        bool zero = false; // always has zero on it, when it is not fixed
        bool plain = false; // in the color of the theme, whatever that of its series
        ChartEngine::AxisSpec::Dated dated = ChartEngine::AxisSpec::Undated; // its categories are dates

        // aggregation and smoothing
        double smooth;
        AxisGroupBy groupby;
};

// The chart. It collects what a User Chart or a script says, describes it as a ChartSpec
// for each plot, and has them drawn. See doc/agents/CHARTING.md section 5.
class ChartSpace;
class ChartWidget;
class GenericChart : public QWidget {

    Q_OBJECT

    public:

        // has bars, of one type of chart or another
        static bool barred(int type) { return type == GC_CHART_BAR || type == GC_CHART_STACK || type == GC_CHART_PERCENT; }

        // can't be drawn on top of each other, so when comparing there is a plot for each subject
        static bool apart(int type) { return type == GC_CHART_PIE || type == GC_CHART_STACK || type == GC_CHART_PERCENT; }

        GenericChart(QWidget *parent, Context *context);

    public slots:

        // set chart settings
        bool initialiseChart(QString title, int type, bool animate, int legendpos, bool stack, int orientation, double scale=1.0f);

        // add a curve, associating an axis
        bool addCurve(QString name, QVector<double> xseries, QVector<double> yseries, QVector<QString> fseries, QString xname, QString yname,
                      QStringList labels, QStringList colors,
                      int line, int symbol, int size, QString color, int opacity, bool opengl, bool legend, bool datalabels,
                      bool fill, RideMetric::MetricType mtype, QList<GenericAnnotationInfo>annotations);

        // the same, for one of several things being compared
        void addCurve(const GenericSeriesInfo &series) { newSeries << series; }

        // helper for Python and R charts fseries is a stringlist
        bool addCurve(QString name, QVector<double> xseries, QVector<double> yseries, QStringList fseries, QString xname, QString yname,
                      QStringList labels, QStringList colors,
                      int line, int symbol, int size, QString color, int opacity, bool opengl, bool legend, bool datalabels, bool fill);

        // configure axis, after curves added
        bool configureAxis(QString name, bool visible, int align, double min, double max,
                      int type, QString labelcolor, QString color, bool log, QStringList categories);

        // of so many minutes each, one under the other, when it is along time. 0 for none
        void setRows(int minutes) { rowminutes = minutes; }

        // what the axis just configured counts, in place of its name
        void setAxisTitle(QString title) { if (!newAxes.isEmpty()) newAxes.last().title = title; }

        // and whether it always has zero on it
        void setAxisZero(bool zero) { if (!newAxes.isEmpty()) newAxes.last().zero = zero; }
        void setAxisDated(ChartEngine::AxisSpec::Dated dated) { if (!newAxes.isEmpty()) newAxes.last().dated = dated; }

        void addLine(const GenericLine &line) { newLines << line; }
        void addBand(const GenericBand &band) { newBands << band; }

        // where the highest and then the lowest of a series are in it, as many as it asks for
        static QVector<int> extremes(const GenericSeriesInfo &series, const QVector<double> &y);

        // plot background
        void setBackgroundColor(QColor);

        // to draw on a tile, in this much room, rather than in here
        void setTile(ChartEngine::ChartGroup *group, std::function<bool()> seen);
        void setTileSize(QSizeF size);

        // what is pointed at and selected in other charts, and the curves of a stretch or interval that is
        void setLinked(const ChartEngine::ChartScene::Linked &what) { charts()->setLinked(what); }
        void setOver(const QList<GenericSeriesInfo> &series);
        void setActions(const QVector<ChartEngine::ChartScene::Action> &list); // with a stretch that is selected, see acted()
        void deselect() { charts()->deselect(); }
        bool timed() const; // does any series say when its samples were

        // what comes next is another chart, so the curves that are hidden now are not hidden in it
        void becomeAnother() { number++; }

        // post processing clean up / add decorations / helpers etc
        void finaliseChart();

        // config changed?
        void configChanged(qint32);

        // go to the ride a sample came from, if we were told
        void sampleClicked(int plot, QString series, int sample);

    signals:

        // On a sample that is not of one activity. X is as the chart has it, which is the place along the axis of a bar
        void pointClicked(QString series, int sample, double x);

        void linked(ChartEngine::ChartScene::Linked what); // something else is pointed at or selected
        void acted(QString action); // is wanted, for the stretch that is linked

    protected:

        // chart settings
        QString title;
        int type;
        bool animate;
        int legendpos;
        bool stack; // stack series instead of on same chart
        int orientation; // layout horizontal or vertical
        int rowminutes = 0;
        double scale;
        int number = 0; // of this chart, among those that it has been
        QColor bgcolor;

        // which series share a plot, and what that plot is to show
        QList<QList<GenericSeriesInfo>> arrange() const;
        static bool laned(const QList<ChartEngine::ChartSpec> &plots); // along the same time or distance
        QList<ChartEngine::ChartSpec> inRows(const QList<ChartEngine::ChartSpec> &plots, int &rows) const;
        ChartEngine::ChartSpec describe(const QList<GenericSeriesInfo> &series, QVector<ChartEngine::Column::Handle> &shared) const;

        // when we get new settings/calls we
        // collect together to prepare before
        // actually creating plots since we want
        // to see the whole picture
        QList<GenericSeriesInfo> newSeries;
        QList<GenericAxisInfo> newAxes;
        QVector<GenericLine> newLines;
        QVector<GenericBand> newBands;

        // active plots
        QList<ChartEngine::ChartSpec> currentPlots;

    private:
        Context *context;
        ChartEngine::ChartGroup *charts() const;
        ChartEngine::ChartGroup *tile = NULL;
        std::function<bool()> seen;
        QVector<ChartEngine::ChartScene::Action> actions;
        QSizeF tileSize;
        bool blocked;

        // what draws them, when not on a tile
        ChartWidget *engine;
};
#endif
