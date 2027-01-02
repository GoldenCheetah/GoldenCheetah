// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartScene_h
#define GC_ChartEngine_ChartScene_h

#include "ChartSpec.h"
#include "Legend.h"

#include <QCoreApplication>
#include <QHash>
#include <QSet>
#include <array>
#include <optional>
#include <span>
#include <utility>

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
    Q_DECLARE_TR_FUNCTIONS(ChartEngine::ChartScene)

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
    Redraw drop(bool undo);             // what the mouse is doing with the button down, which may be as if it had not begun to select
    std::optional<Redraw> wheel(QPointF at, double steps, bool zoom); // nothing if it was not wanted
    Redraw doubleClick(QPointF at);

    // What can be done with a stretch that is selected, besides zooming in to it, on a bar above the plot. Whoever has
    // the chart does it: that which was asked for is given once
    struct Action { QString id, text; int key = 0; bool operator==(const Action &) const = default; };
    Redraw setActions(const QVector<Action> &actions);
    QString takeAction() { return std::exchange(acted_, QString()); }

    // A line that was dragged on to the plot from an axis that has lines, and where it was let go. Or the axis was double
    // clicked, to change those there are. It is given once, and whoever has the chart keeps it
    struct Placed { QString axis; double at = 0; bool change = false; };
    std::optional<Placed> takePlaced() { return std::exchange(placed_, std::nullopt); }
    QRectF buttonRect(const QString &action) const; // "zoom" is there as well. Empty when it is not
    Redraw deselect();

    // Of those one above the other with the same x axis, the first has the bar and the last a strip of all there is,
    // which is there while zoomed in. Those that are lanes have one x axis, under the last
    Redraw setEdges(bool first, bool last, bool lane);
    std::pair<double, double> sides() const { return sides_; } // the room that it needs to the left and right of the plot
    Redraw setSides(double left, double right); // and has at least, so that plots are one above the other
    bool blank() const;                 // everything in it is hidden, so it needs no room
    double needs() const;               // of its height, besides an equal share: for the x axis, the bar and the strip of a lane. Less than 0 when it is blank
    void setZooms(bool on) { zooms_ = on; }

    // For one that is a part of something longer, as a row is of a ride. In the units of the x axis
    double xAt(QPointF p) const;        // or the end that is nearest
    Range whole() const;
    std::optional<double> pointerX() const;
    Redraw pointTo(double x);           // as the keyboard does
    Redraw pick(const std::optional<Range> &x);
    bool sizing() const { return mouse_ == Sizing || mouse_ == Shifting; }
    bool shifting() const { return mouse_ == Shifting; }
    Redraw mirror(const ChartScene &other);

    QRectF strip() const { return strip_; }
    QRectF window() const;              // the part of it that is seen

    // The keyboard: a Qt::Key, and whether shift is down. Nothing if it was not wanted
    std::optional<Redraw> key(int key, bool shift);
    Redraw letGo();                     // of the pin, the selection, the one kept in front, and then the zoom

    Redraw zoomTo(const QString &axis, Range range, bool animate = true);
    Redraw zoomToSelection();
    Redraw resetZoom();
    Redraw setFront(const QString &series); // or that which is first, when it is empty
    Redraw setHidden(const QString &series, bool hidden);
    Redraw setHidden(const QStringList &series, bool hidden);
    QHash<QString, bool> toggled() const;   // those that the user has hidden, or shown, unlike how they are set
    void setToggled(const QHash<QString, bool> &hidden); // at once, and the others are as they are set
    Redraw setKind(const QString &name);    // the series of each subject that has this name, or none

    // The legend is above the plot, unless whoever has this one has a legend for it and others. That needs what is asked for here
    Redraw setNamed(bool on);               // it has its own
    const Legend::End &widestEnd() const { return widestEnd_; }
    Redraw setPointed(const QStringList &all); // in the legend, so the others are grey

    // The rules of a legend, for one chart or for several that have one for them all. In rows, those of the first say what is
    // hidden and kept, and the values are of the row that the pointer is in
    using Lanes = std::span<const ChartScene *const>;
    static QVector<Legend::Entry> entries(Lanes lanes);
    static bool off(Lanes lanes, const Legend::Entry &entry);
    static QVector<int> ranks(Lanes lanes, const Legend &legend);
    static QStringList pointed(Lanes lanes, const Legend &legend); // the series that are
    static Legend::Values values(Lanes lanes, Lanes row, const Legend &legend);
    static Redraw act(std::span<ChartScene *const> all, Lanes lanes, const Legend &legend, Legend::Hit hit); // what a click on one does to them
    const QString &front() const { return front_; }
    bool keepsAny() const { return !front_.isEmpty() || !kind_.isEmpty(); }
    bool letsKept() const;                  // that is what letGo() is for next
    Redraw letKept();
    bool pointing() const { return pointedAt().has_value(); }

    // Without a clock nothing in the legend waits, see Legend
    void setPaced(bool on) { legend_.setPaced(on); }
    Redraw pass(double ms);
    bool busy() const { return named_ && legend_.busy(); }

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

    // Series that are drawn over the others for a while, by one that has no time in it to show a stretch of. They fit the
    // axes there are, and are not in the legend or pointed at. Nothing that was zoomed or selected is lost
    Redraw setOver(const QVector<SeriesSpec> &series);

    void draw(DrawList &list) const;
    void drawOverlay(DrawList &list) const;
    void drawWords(DrawList &list) const; // those of the legend that are in the overlay, for what is not on the screen

    // view state, to be looked at
    bool hidden(const QString &series) const { return hidden_.contains(series); }
    QString along() const { return along_; } // the axis that the pointer is on
    int spreadsMade() const { return spreadsMade_; }
    int restsMade() const { return restsMade_; } // what the legend has at rest, so many times
    const Legend &legend() const { return legend_; }
    QString beyond() const;             // how much of the series in front is above the pointer then
    const SeriesSpec *inFront() const;   // the one whose y axis is seen, and that is drawn over the others when it is pointed at
    std::optional<double> pinned() const { return pin_; } // where on the x axis
    QString sentence() const;           // the values there are, for those who can't see them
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
    QString readout(const QString &series) const; // its value at the pointer, or empty. "" is the x axis
    Pick picked() const { return pick_; }   // under the pointer
    Pick clicked() const { return click_; } // by the last press and release
    QRectF nameRect(const QString &series) const;   // its entry in the legend, empty when there is no room for it. "" is the right end
    QRectF eyeRect(const QString &series) const;    // in it, that hides the curve
    QRectF axisRect(const QString &axis) const;
    QPointF position(const QString &series, int sample) const; // of a slice, its middle

private:
    struct AxisState { Moving from, to; Range full; QRectF rect; };
    struct Leaving { SeriesSpec series; Moving opacity; }; // on its way out
    struct Note { QString text; QColor color; QRectF rect; };
    enum Resting { Neither, Average, Last };
    struct Found { Range over; double value = std::nan(""); int sample = -1; double from = 0, to = 0; }; // from where to where on the x axis
    struct Measured { Range x, y; Stats stats; };
    struct Widest { QString number, more; }; // what a series has in the legend, at its longest
    struct Best { size_t lane = 0; const SeriesSpec *series = nullptr; };
    // How much there is of a series at each value of an axis, for as long as the pointer is on it
    struct Spread
    {
        Dataset::Handle data;
        QString axis, series;
        Range along, of, other;
        double least = 0;
        double first = 0, wide = 0;     // of the bins
        std::vector<double> bins;
        std::vector<std::pair<double, double>> above; // each value, the highest first, and how much is there or above
    };
    struct Logged { Column::Handle from, to; };
    struct Stepped { Column::Handle fromx, fromy, x, y; };
    enum Mouse { Idle, Pressed, Sizing, Shifting, Panning, Placing, Along, Starting, Ending }; // the last three are of the strip

    void layout();
    void refit();
    double barHeight() const;
    void settleAlong();
    bool wantsBar() const;
    bool wantsStrip() const;
    bool bare() const { return lane_ && !last_; } // the x axis is under another
    QVector<QPair<Action, QRectF>> buttons() const;
    void drawBar(DrawList &list) const;
    void drawStrip(DrawList &list) const;
    void showPart(double from, double to, bool animate); // of all there is, from 0 to 1
    Curve line(const SeriesSpec &series) const;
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
    bool ends() const;
    bool pins() const;
    bool spreads(const AxisSpec &axis) const;
    const Spread &spread(const AxisSpec &axis, const SeriesSpec &series, double least) const;
    void drawSpread(DrawList &list) const;
    void dot(DrawList &list, QPointF at, const QColor &color, double by = 1) const; // on a sample
    int nearTo(const SeriesSpec &series, double x) const;
    QString difference(const AxisSpec &axis, double by) const;
    std::optional<Redraw> nextFront(int by);
    QVector<Legend::Entry> entries() const;
    void layoutLegend(const QRectF &at, double high);
    void rankLegend();
    void layoutNotes(QRectF &space);
    void drawLegend(DrawList &list) const;
    Redraw followLegend();
    std::array<const ChartScene *, 1> alone() const { return { this }; }
    static const Legend::Entry *pointedIn(Lanes lanes, const Legend &legend); // unless it is hidden
    static bool keeps(Lanes lanes, const Legend::Entry &entry);
    static QString kind(Lanes lanes, const Legend &legend);
    static Best best(Lanes lanes, const QStringList &ids, const QString &kind);
    QString kind() const;                   // the name of the series in front, when each subject has one
    QString keptKind() const;
    bool pressLegend(QPointF at);
    Legend::Value now(const SeriesSpec &series, const ChartScene &whole) const;
    Legend::End legendEnd(const ChartScene &whole) const;
    Found last(bool all, bool any = false) const; // of the dates that numbers at rest are from, or also of those that are hidden
    bool dated() const;                     // there are dates along it
    std::optional<Range> selected() const;  // along the x axis, as it is drawn
    QString across(double from, double to) const; // how long that is
    QString placed(double x) const;         // where that is, among categories too
    QString where() const;                  // what the pointer is at
    double level(const SeriesSpec &series, double y, int sample) const;
    Resting resting(const SeriesSpec &series) const;
    Found rest(const SeriesSpec &series, bool all) const;
    bool forward(const SeriesSpec &series) const; // drawn over the others
    SeriesSpec greyed(const SeriesSpec &series) const;
    QString widestNumber(const SeriesSpec &series) const;
    bool said(const SeriesSpec &series) const;
    QStringList noted(const SeriesSpec &series, int sample) const;
    QString widestNoted(const SeriesSpec &series) const;
    Legend::End findWidestEnd() const;
    Stats measure(const SeriesSpec &series, Range x, Range y, bool fit = true) const;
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
    QString figure(const AxisSpec &axis, double value) const; // with no unit after it
    QString length(const AxisSpec &axis, double value) const; // of a part of it, which has no time of day
    void hover();
    QString lined(QPointF at) const;        // the axis there that a line can be dragged from, or empty
    double valueAt(const AxisSpec &axis, QPointF at) const;
    std::optional<double> lineAt() const;   // where the one that is dragged is, when it is on the plot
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
    bool seen(const AxisSpec &axis) const; // as only one y axis is, on the left
    const SeriesSpec *named() const;     // that whose entry the pointer has rested on
    const SeriesSpec *series(const QString &id) const;
    const AxisSpec *xAxis() const;
    bool scatter() const;
    bool bars() const;
    bool pie() const;
    bool visible(const SeriesSpec &s) const { return !hidden_.contains(s.id); }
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
    Legend legend_;
    bool named_ = true;
    QVector<Note> notes_;
    QString front_;                     // the series that a click on its entry keeps there
    QString kind_;                      // or that of each subject with this name
    QStringList pointed_;               // the series of the entry that the pointer has rested on
    QSet<QString> hidden_;
    QHash<QString, Widest> widest_;     // of each series
    Legend::End widestEnd_;             // how wide the right end of the legend may get, for what the numbers are of
    mutable QHash<QString, Found> rests_[2]; // of all there is, and of what is seen
    mutable int restsMade_ = 0;
    mutable QHash<QString, Measured> measured_; // of what is selected
    QString along_;
    mutable Spread spread_;
    mutable int spreadsMade_ = 0;
    bool animated_ = true, moving_ = false;

    double grain_ = 1;
    Mouse mouse_ = Idle;
    QPointF pressed_, pointer_;
    bool inside_ = false;
    QRectF selectionStart_;
    QRectF bar_, strip_;                // empty when they are not wanted, or there is no room
    bool lane_ = false, zooms_ = true;
    std::optional<Range> run_; // all that is selected, of which selection_ is the part in here, see pick()
    std::pair<double, double> sides_, least_;
    bool first_ = true, last_ = true, barred_ = false, stripped_ = false;
    Range windowStart_;                 // on the strip, 0 to 1
    QVector<Action> actions_;
    QString placing_;                   // the axis that a line is dragged from
    std::optional<Placed> placed_;
    QString armed_, acted_;             // the button that is down, and what was asked for
    QHash<QString, Range> panStart_;
    struct Selection { Range x, y; bool operator==(const Selection &) const = default; }; // as parts of each axis's full range, 0 to 1, so that it moves with the data
    std::optional<Selection> selection_, selectionWas_, cleared_; // as the mouse was pressed, and cleared by the last click, which may be the first of a double click
    std::optional<Selection> asSelection(QRectF pixels) const;
    std::optional<double> pin_, unpinned_; // what the legend has the difference from, and what it was before the last click
    std::optional<double> from_;        // where a stretch that is picked with the keyboard starts
    bool byKey_ = false;                // the keyboard moved the pointer

    struct View { Range x; std::optional<Selection> selection; std::optional<double> pin; bool operator==(const View &) const = default; };
    View view() const { const AxisSpec *x = xAxis(); return { x ? range(x->id) : Range(), selection_, pin_ }; }
    View told_;

    Linked linked_;                     // from another chart
    bool own_ = false;                  // the mouse was pressed in here since
    std::optional<double> followed_;    // where on the x axis the pointer is in one beside it
    QHash<QString, Dataset::Handle> chosen_; // of a scatter, what is in the stretch that is linked
    QVector<SeriesSpec> above_;

    QHash<QString, int> hovered_;       // the sample of each series
    QString nearest_;                   // the one whose sample is nearest to the pointer
    Pick pick_, click_;
};

}
#endif
