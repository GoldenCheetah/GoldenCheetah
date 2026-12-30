// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartScene_h
#define GC_ChartEngine_ChartScene_h

#include "ChartSpec.h"

#include <QHash>
#include <QSet>
#include <optional>

// One chart on a surface: where everything goes, what the mouse does, and what is
// moving. It knows nothing of widgets or of who draws it. Positions are in the
// surface's logical pixels. Ranges are in the units of the axis, or powers of ten on
// one that is logarithmic, so that zooming and moving are the same for both.
namespace ChartEngine {

struct Range
{
    double from = 0, to = 1;
    double span() const { return to - from; }
    bool contains(double v) const { return v >= from && v <= to; }
    bool operator==(const Range &) const = default;
};

// a value on its way to another one
class Moving
{
public:
    Moving(double v = 0) : from_(v), to_(v), now_(v) {}
    void go(double to, double ms) { if (to == to_) return; from_ = now_; to_ = to; at_ = 0; ms_ = ms; if (ms <= 0) now_ = to; }
    void jump(double to) { from_ = to_ = now_ = to; }
    bool advance(double ms);            // true while it has further to go
    double now() const { return now_; }
    double target() const { return to_; }

private:
    double from_, to_, now_, at_ = 0, ms_ = 0;
};

class ChartScene
{
public:
    // what has to be drawn again
    enum Redraw { Nothing = 0, Overlay = 1, Everything = 3 };

    struct Stats
    {
        int count = 0;
        double minx = 0, maxx = 0, meanx = 0, miny = 0, maxy = 0, meany = 0;
        double slope = 0, intercept = 0, r2 = 0, see = 0;
        bool operator==(const Stats &) const = default;
    };

    // a sample, for whoever wants to follow a click to a ride
    struct Pick { QString series; int sample = -1; double x = 0, y = 0; };

    void setSpec(const ChartSpec &spec, bool animate);
    void setTheme(const Theme &theme); // only how it looks, so nothing that was zoomed or selected is lost
    const ChartSpec &spec() const { return spec_; }
    void setRect(const QRectF &rect);
    QRectF rect() const { return rect_; }
    QRectF plot() const { return plot_; }
    void setGrain(double grain) { grain_ = grain; } // pixels of ours to one that the mouse moves by
    void setAnimated(bool on) { animated_ = on; }

    // The mouse. A press that returns true was wanted, and so are the moves and release after it
    Redraw move(QPointF at);
    bool press(QPointF at);
    Redraw release(QPointF at);
    Redraw hold();                      // the button has been down for a while, without moving
    bool panning() const { return mouse_ == Panning; }
    Redraw leave();
    std::optional<Redraw> wheel(QPointF at, double steps, bool zoom); // nothing if it was not wanted
    Redraw doubleClick(QPointF at);

    Redraw zoomTo(const QString &axis, Range range, bool animate = true);
    Redraw zoomToSelection();
    Redraw resetZoom();
    Redraw setHidden(const QString &series, bool hidden);
    Redraw setHidden(const QStringList &series, bool hidden);

    // moves everything on by this long. True if there is more to come
    bool advance(double ms);
    bool moving() const { return moving_; }

    // What charts of the same activity share, in seconds from its start. A series with a moment says when each of its samples was
    struct Linked
    {
        std::optional<double> moment;       // that is pointed at
        std::optional<Range> stretch;       // that is selected, or an interval that is pointed at
        bool pointed = false;               // it is pointed at, which comes before what was selected here until then
        bool operator==(const Linked &) const = default;
    };
    Linked linked() const;                  // what this one has to share. A selection on a scatter is no stretch of time
    Redraw setLinked(const Linked &from);   // what another has, which changes nothing of what is selected in this one

    // One beside it with the same x axis: it has the same pointer and selection, and shows the same part
    Redraw follow(const ChartScene &other);
    bool follows(const ChartScene &other) const;
    bool reselected() const { return view().selection != told_.selection; } // since then
    void settle() { told_ = view(); }       // others have the part it shows, and what is selected, as they are now

    // Drawn over it, for as long as an interval is pointed at, by one that has no time in it to show a stretch of
    struct Trace { QString xaxis, yaxis; QVector<double> x, y; bool steps = false; };
    Redraw setTraces(const QVector<Trace> &traces);

    void draw(DrawList &list) const;
    void drawOverlay(DrawList &list) const;

    // view state, to be looked at
    bool hidden(const QString &series) const { return hidden_.contains(series); }
    QString isolated() const { return isolated_; }
    bool selecting() const { return selection_.has_value(); }
    QRectF selection() const;           // in pixels
    Range range(const QString &axis) const; // where it is going to, or is
    Range shown(const QString &axis) const; // where it is now
    double opacity(const QString &series) const;
    struct Beside { double wide = 0, aside = 0; int count = 1; };
    Beside beside(const SeriesSpec &s) const; // how wide its bars are, how far from the middle of their places, and how many there are at each
    int among(const SeriesSpec &s, int &count) const; // which it is of those of its type
    QRectF labelAt(QPointF p, double up, double wide, double high, double aside = 0) const; // above a point, or below it when that is beyond the plot. To its right, or left, when that is aside
    Stats stats(const QString &series) const;
    QString readout(const QString &series) const; // its value in the legend, or empty. "" is the x axis
    Pick picked() const { return pick_; }   // under the pointer
    Pick clicked() const { return click_; } // by the last press and release
    QRectF legendRect(const QString &series) const;
    QRectF legendRowRect(const QString &subject) const;     // of the name of one, when there is a row for each
    QRectF legendColumnRect(const QString &name) const;     // and of what is above a column
    QRectF axisRect(const QString &axis) const;
    QPointF position(const QString &series, int sample) const; // of a slice, its middle

private:
    struct AxisState { Moving from, to; Range full; QRectF rect; };
    struct Leaving { SeriesSpec series; Moving opacity; }; // on its way out
    // An entry for a series or for the x axis, or some text when it has a note. In a table, the name of a
    // row or column stands for all the series in it, and has no value
    struct LegendItem
    {
        QString series, name, note;
        QColor color;
        QRectF rect;
        double valueAt = 0;
        bool x = false;
        QStringList all = {};              // the series that a click on it shows or hides
        QString row = {}, column = {};
        Qt::PenStyle line = Qt::SolidLine;
        bool heads() const { return !row.isEmpty() || !column.isEmpty(); }
    };
    struct Logged { Column::Handle from, to; };
    struct Stepped { Column::Handle fromx, fromy, x, y; };
    enum Mouse { Idle, Pressed, Sizing, Shifting, Panning };

    void layout();
    void fit();
    Scale scale(const QString &axis) const;
    Scale scaleFor(const AxisSpec &axis, Range range) const;
    void drawAxis(DrawList &list, const AxisSpec &axis) const;
    void drawSeries(DrawList &list, const SeriesSpec &series, double opacity) const;
    void drawBars(DrawList &list, const SeriesSpec &series, double opacity) const;
    void drawPie(DrawList &list, const SeriesSpec &series, double opacity) const;
    void drawValues(DrawList &list, const SeriesSpec &series, double opacity) const;
    void drawMarker(DrawList &list, const MarkerSpec &marker, double down) const;
    QVector<double> levelLabels() const; // how far down the label of each marker is, so that none is over another
    int cornered(Qt::Alignment corner, const MarkerSpec *before = nullptr) const;
    void drawFit(DrawList &list, const SeriesSpec &series, const Stats &fit, Range x, QColor color, double width, Dash dash) const;
    void layoutLegend(QRectF &space);
    bool layoutTable(QRectF &space);
    QString widestValue(const SeriesSpec &series) const;
    bool off(const LegendItem &item) const;
    Stats measure(const SeriesSpec &series, Range x, Range y) const;
    void useLogs();
    void useSteps();
    const Column::Handle &column(const Dataset::Handle &data, int i, const QString &axis) const; // as it is drawn on that axis
    const Column::Handle &column(const SeriesSpec &series, int i, const QString &axis) const { return column(series.data, i, axis); }
    static double toScale(const AxisSpec &axis, double value);
    static double fromScale(const AxisSpec &axis, double at);
    QString category(const AxisSpec &axis, int i) const;
    int categories(const AxisSpec &axis) const;
    Range barEnds(const SeriesSpec &series, int i, bool settled) const;
    struct Wedge { double start = 0, sweep = 0; QPointF centre; double radius = 0; };
    Wedge wedge(const SeriesSpec &series, int i) const;
    void drawSelection(DrawList &list) const;
    QVector<double> ticks(const AxisSpec &axis, Range range) const;
    QString format(const AxisSpec &axis, double value) const;
    QString value(const AxisSpec &axis, double value) const;
    void hover();
    std::optional<QPointF> pointedAt() const; // by the mouse, or by a chart that is linked to this one
    int sampleAt(const SeriesSpec &series, double moment) const;
    bool timed(const SeriesSpec &series) const;
    bool inTime(const SeriesSpec &series) const;
    bool byLink() const { return linked_.stretch && ((linked_.pointed && !own_) || !selection_); }
    Range within(const QString &axis, Range range) const; // the nearest to it that can be shown
    void choose();
    QRectF stretch(const SeriesSpec &series, const Range &when) const;
    void drawLinked(DrawList &list) const;
    void fade();
    const SeriesSpec *series(const QString &id) const;
    const AxisSpec *xAxis() const;
    bool scatter() const;
    bool bars() const;
    bool pie() const;
    bool visible(const SeriesSpec &s) const { return !hidden_.contains(s.id) && (isolated_.isEmpty() || s.yaxis == isolated_); }
    double morphed(const SeriesSpec &s, int i) const; // the value of a bar or slice, on its way from what it was
    double time(double ms) const { return animated_ ? ms : 0; }

    ChartSpec spec_;
    QRectF rect_, plot_;
    QHash<QString, AxisState> axes_;
    QHash<QString, Moving> opacity_;
    QHash<QString, QHash<QString, double>> before_; // bars, by series and key, as they were
    Moving morph_ = 1;
    std::vector<Leaving> leaving_;
    QHash<const Column*, Logged> logs_; // what is drawn on a log axis, made once
    QHash<QPair<const Column*, const Column*>, Stepped> steps_; // and with steps, by its x and y
    QHash<QString, Stats> trends_;      // by marker
    QVector<LegendItem> legend_;
    QSet<QString> hidden_;
    QString isolated_;
    bool animated_ = true, moving_ = false;

    double grain_ = 1;
    Mouse mouse_ = Idle;
    QPointF pressed_, pointer_;
    bool inside_ = false;
    QRectF selectionStart_;
    QHash<QString, Range> panStart_;
    struct Selection { Range x, y; bool operator==(const Selection &) const = default; }; // as parts of each axis's full range, 0 to 1, so that it moves with the data
    std::optional<Selection> selection_, cleared_; // cleared by the last click, which may be the first of a double click
    std::optional<Selection> asSelection(QRectF pixels) const;

    struct View { Range x; std::optional<Selection> selection; bool operator==(const View &) const = default; };
    View view() const { const AxisSpec *x = xAxis(); return { x ? range(x->id) : Range(), selection_ }; }
    View told_;

    Linked linked_;                     // from another chart
    bool own_ = false;                  // the mouse was pressed in here since
    std::optional<double> followed_;    // where on the x axis the pointer is in one beside it
    QHash<QString, Dataset::Handle> chosen_; // of a scatter, what is in the stretch that is linked
    struct Drawn { QString xaxis, yaxis; Column::Handle x, y; };
    QVector<Drawn> traces_;

    QHash<QString, int> hovered_;       // the sample of each series
    QString nearest_;                   // the one whose sample is nearest to the pointer
    Pick pick_, click_;
    int underLegend_ = -1;              // which entry
};

}
#endif
