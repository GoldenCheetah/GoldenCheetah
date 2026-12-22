// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartScene_h
#define GC_ChartEngine_ChartScene_h

#include "ChartSpec.h"

#include <QHash>
#include <QSet>
#include <optional>

// One chart on a surface: where everything goes, what the mouse does, and what is
// moving. It knows nothing of widgets or of who draws it. Positions are in the
// surface's logical pixels.
namespace ChartEngine {

struct Range
{
    double from = 0, to = 1;
    double span() const { return to - from; }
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
    };

    // a sample, for whoever wants to follow a click to a ride
    struct Pick { QString series; int sample = -1; double x = 0, y = 0; };

    void setSpec(const ChartSpec &spec, bool animate);
    const ChartSpec &spec() const { return spec_; }
    void setRect(const QRectF &rect);
    QRectF rect() const { return rect_; }
    QRectF plot() const { return plot_; }
    void setAnimated(bool on) { animated_ = on; }

    // The mouse. A press that returns true was wanted, and so are the moves and release after it
    Redraw move(QPointF at);
    bool press(QPointF at);
    Redraw release(QPointF at);
    Redraw hold();                      // the button has been down for a while, without moving
    Redraw leave();
    std::optional<Redraw> wheel(QPointF at, double steps, bool zoom); // nothing if it was not wanted
    Redraw doubleClick(QPointF at);

    Redraw zoomTo(const QString &axis, Range range, bool animate = true);
    Redraw zoomToSelection();
    Redraw resetZoom();
    Redraw setHidden(const QString &series, bool hidden);

    // moves everything on by this long. True if there is more to come
    bool advance(double ms);
    bool moving() const { return moving_; }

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
    Stats stats(const QString &series) const;
    QString readout(const QString &series) const; // its value in the legend, or empty. "" is the x axis
    Pick picked() const { return pick_; }   // under the pointer
    Pick clicked() const { return click_; } // by the last press and release
    QRectF legendRect(const QString &series) const;
    QRectF axisRect(const QString &axis) const;
    QPointF position(const QString &series, int sample) const;

private:
    struct AxisState { Moving from, to; Range full; QRectF rect; };
    struct Leaving { SeriesSpec series; Moving opacity; }; // on its way out
    struct LegendItem { QString series; QRectF rect; double valueAt; };
    enum Mouse { Idle, Pressed, Sizing, Shifting, Panning };

    void layout();
    void fit();
    Scale scale(const QString &axis) const;
    Scale scaleFor(const AxisSpec &axis, Range range) const;
    void drawAxis(DrawList &list, const AxisSpec &axis) const;
    void drawSeries(DrawList &list, const SeriesSpec &series, double opacity) const;
    void drawBars(DrawList &list, const SeriesSpec &series, double opacity) const;
    void drawSelection(DrawList &list) const;
    QVector<double> ticks(const AxisSpec &axis, Range range) const;
    QString format(const AxisSpec &axis, double value) const;
    QString value(const AxisSpec &axis, double value) const;
    void hover();
    void fade();
    const SeriesSpec *series(const QString &id) const;
    const AxisSpec *xAxis() const;
    bool scatter() const;
    bool bars() const;
    bool visible(const SeriesSpec &s) const { return !hidden_.contains(s.id) && (isolated_.isEmpty() || s.yaxis == isolated_); }
    double barValue(const SeriesSpec &s, int i) const;
    double time(double ms) const { return animated_ ? ms : 0; }

    ChartSpec spec_;
    QRectF rect_, plot_;
    QHash<QString, AxisState> axes_;
    QHash<QString, Moving> opacity_;
    QHash<QString, QHash<QString, double>> before_; // bars, by series and key, as they were
    Moving morph_ = 1;
    std::vector<Leaving> leaving_;
    QVector<LegendItem> legend_;
    QSet<QString> hidden_;
    QString isolated_;
    bool animated_ = true, moving_ = false;

    Mouse mouse_ = Idle;
    QPointF pressed_, pointer_;
    bool inside_ = false;
    QRectF selectionStart_;
    QHash<QString, Range> panStart_;
    struct Selection { Range x, y; };   // as parts of each axis's full range, 0 to 1, so that it moves with the data
    std::optional<Selection> selection_;
    std::optional<Selection> asSelection(QRectF pixels) const;

    QHash<QString, int> hovered_;       // the sample of each series
    Pick pick_, click_;
    QString underLegend_;
};

}
#endif
