// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartScene.h"

#include <QEasingCurve>
#include <gsl/gsl_fit.h>
#include <gsl/gsl_statistics.h>

#include <QCoreApplication>
#include <QDate>
#include <QFontMetricsF>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <numeric>

namespace ChartEngine {

namespace {

constexpr double gl_fast = 150, gl_slow = 250;          // ms, of a fade and of a move
const QRectF gl_nowhere(-1e6, -1e6, 1, 1);               // for a selection that has nothing in it
constexpr double gl_near = 10;                          // pixels, to find a point
constexpr double gl_strip = 0.14, gl_lanestrip = 28, gl_leastplot = 140, gl_leastrow = 100; // of the height, or of a lane in pixels, and what has to be left for a bar or a strip
constexpr double gl_lead = 14, gl_names = 0.3;           // from the plot to the names beside it, and the most of the width that they take
constexpr double gl_margin = 6, gl_tick = 5, gl_marker = 7;
constexpr double gl_pie = 0.7, gl_apart = 0.05;         // of the room there is, and how far slices are moved out
constexpr double gl_hole = 0.7;                         // of a pie
constexpr int gl_written = 300;                         // the most samples to write values beside

// of an eye beside a name, and of an axis that is not vertical, with its name
double eyeRoom(const QFontMetricsF &fm) { return fm.height() * 1.1 + 4; }
double axisRoom(const AxisSpec &a, const QFontMetricsF &fm) { return gl_tick + fm.height() * (a.name.isEmpty() ? 1 : 2); }

// text on a box, centred. That is as wide as the text with this much on each side
double boxed(const QString &text, const QFont &font, double beside) { return QFontMetricsF(font).horizontalAdvance(text) + 2 * beside; }
void box(DrawList &list, const QString &text, const QFont &font, const QColor &color, const QColor &under, QPointF centre, double beside)
{
    const QPointF half(boxed(text, font, beside) / 2, QFontMetricsF(font).height() / 2);
    list.push_back(Shape { Shape::Rect, centre - half, centre + half, under, QColor(), 1, {} });
    list.push_back(Text { text, font, color, centre, Qt::AlignCenter });
}

double niceStep(double span, int about, bool time)
{
    const double want = span / std::max(1, about);
    if (time) {
        static const double steps[] = { 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 14400, 21600, 43200, 86400 };
        for (double s : steps) if (s >= want) return s;
        return std::ceil(want / 86400) * 86400;
    }
    if (!(want > 0) || !std::isfinite(want)) return 1;
    const double ten = std::pow(10, std::floor(std::log10(want))), part = want / ten;
    return (part <= 1 ? 1 : part <= 2 ? 2 : part <= 5 ? 5 : 10) * ten;
}

QString duration(double secs)
{
    const qint64 s = qint64(std::llround(std::abs(secs)));
    const QString sign = secs <= -0.5 ? "-" : "";
    return sign + QString("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
}

QString minutes(double v)
{
    const qint64 s = qint64(std::llround(std::abs(v) * 60));
    const QString sign = v * 60 <= -0.5 ? "-" : "", hours = s >= 3600 ? QString("%1:").arg(s / 3600) : QString();
    return sign + hours + QString("%1:%2").arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
}

// As briefly as it can be, for a log axis: 5s, 1m, 1m15s, 2h
QString brief(double secs)
{
    const qint64 s = qint64(std::llround(secs));
    QString out;
    if (s >= 3600) out += QString("%1h").arg(s / 3600);
    if (s / 60 % 60) out += QString("%1m").arg(s / 60 % 60);
    if (s % 60 || out.isEmpty()) out += QString("%1s").arg(s % 60);
    return out;
}

// where efforts are compared
constexpr int gl_durations[] = { 1, 5, 15, 30, 60, 120, 180, 300, 600, 1200, 1800, 3600, 7200, 10800, 18000, 36000, 72000 };

QString day(double days)
{
    return std::abs(days) < 1e6 ? QDate(1900, 1, 1).addDays(qint64(std::floor(days))).toString("dd MMM yy") : QString();
}

QString number(double v, int decimals) // with no zeros on the end
{
    QString s = QString::number(v, 'f', decimals);
    if (s.contains('.')) {
        while (s.endsWith('0')) s.chop(1);
        if (s.endsWith('.')) s.chop(1);
    }
    return s == "-0" ? "0" : s;
}

Dash dash(Qt::PenStyle style, double width)
{
    switch (style) {
    case Qt::DashLine: return { 4 * width, 2 * width };
    case Qt::DotLine: return { 1.5 * width, 1.5 * width }; // any less is hard to see when it is thin
    case Qt::DashDotLine: return { 4 * width, 5 * width, width };
    case Qt::DashDotDotLine: return { 4 * width, 8 * width, width };
    default: return {};
    }
}

bool same(const Dataset::Handle &a, const Dataset::Handle &b)
{
    if (a == b) return true;
    if (!a || !b || a->columns() != b->columns() || a->keys() != b->keys() || a->origins() != b->origins()) return false;
    for (int i = 0; i < a->columns(); i++) {
        const auto x = a->column(i)->values(), y = b->column(i)->values();
        if (x.size() != y.size() || (!x.empty() && memcmp(x.data(), y.data(), x.size_bytes()))) return false;
    }
    return true;
}

// The same samples, with the columns that have not changed those that there were, which have been sent already
Dataset::Handle keeping(const Dataset::Handle &now, const Dataset::Handle &was)
{
    if (same(now, was)) return was;
    if (!now || !was) return now;
    std::vector<Column::Handle> columns;
    for (int i = 0; i < now->columns(); i++) {
        columns.push_back(now->column(i));
        if (i >= was->columns()) continue;
        const auto x = now->column(i)->values(), y = was->column(i)->values();
        if (x.size() == y.size() && !x.empty() && !memcmp(x.data(), y.data(), x.size_bytes())) columns[size_t(i)] = was->column(i);
    }
    return Dataset::make(std::move(columns), now->keys(), now->origins());
}

QString trendText(const ChartScene::Stats &k) { return QString("y = %1 x + %2   r² = %3").arg(k.slope, 0, 'f', 3).arg(k.intercept, 0, 'f', 3).arg(k.r2, 0, 'f', 3); }

QColor faded(QColor c, double by) { c.setAlphaF(c.alphaF() * by); return c; }

double part(const Range &full, double v) { return full.span() ? (v - full.from) / full.span() : 0; }
double at(const Range &full, double p) { return full.from + p * full.span(); }
Range part(const Range &full, const Range &r) { return { part(full, r.from), part(full, r.to) }; }
Range at(const Range &full, const Range &r) { return { at(full, r.from), at(full, r.to) }; }
Range inside(const Range &r) { return { std::clamp(r.from, 0.0, 1.0), std::clamp(r.to, 0.0, 1.0) }; }

}

bool Moving::advance(double ms)
{
    if (now_ == to_) return false;
    at_ += ms;
    static const QEasingCurve easing(QEasingCurve::OutCubic); // slows as it arrives
    const double t = ms_ > 0 ? std::min(1.0, at_ / ms_) : 1;
    now_ = t >= 1 ? to_ : from_ + (to_ - from_) * easing.valueForProgress(t);
    return now_ != to_;
}

const SeriesSpec *ChartScene::series(const QString &id) const
{
    return spec_.find(id);
}

const AxisSpec *ChartScene::xAxis() const
{
    for (const AxisSpec &a : spec_.axes) if (!a.vertical) return &a;
    return nullptr;
}

bool ChartScene::scatter() const { return !spec_.series.isEmpty() && spec_.series[0].type == SeriesSpec::Scatter; }
// there may be lines over them, which are then placed by the number of the category
bool ChartScene::bars() const { return std::any_of(spec_.series.begin(), spec_.series.end(), [](const SeriesSpec &s) { return s.type == SeriesSpec::Bar; }); }
bool ChartScene::pie() const { return !spec_.series.isEmpty() && spec_.series[0].type == SeriesSpec::Pie; }

double ChartScene::toScale(const AxisSpec &a, double v) { return !a.log ? v : v > 0 ? std::log10(v) : std::nan(""); }
double ChartScene::fromScale(const AxisSpec &a, double at) { return a.log ? std::pow(10, at) : at; }

const Column::Handle &ChartScene::column(const Dataset::Handle &data, int i, const QString &axis) const
{
    const Column::Handle &c = data->column(i);
    const AxisSpec *a = spec_.axis(axis);
    if (!a || !a->log) return c;
    auto found = logs_.constFind(c.get());
    return found == logs_.constEnd() ? c : found->to;
}

// A log axis is drawn from a column of its own, so that nothing after this need know
void ChartScene::useLogs()
{
    QHash<const Column*, Logged> keep;
    auto need = [&](const Dataset::Handle &data, int i, const QString &axis) {
        const AxisSpec *a = spec_.axis(axis);
        if (i < 0 || !a || !a->log) return;
        const Column::Handle &c = data->column(i);
        if (keep.contains(c.get())) return;
        auto had = logs_.constFind(c.get());
        if (had != logs_.constEnd()) { keep.insert(c.get(), *had); return; }
        std::vector<double> to;
        to.reserve(size_t(c->count()));
        for (double v : c->values()) to.push_back(toScale(*a, v));
        keep.insert(c.get(), Logged { c, Column::make(std::move(to)) });
    };
    auto all = [&](const SeriesSpec &s) {
        if (!s.data || s.type == SeriesSpec::Bar || s.type == SeriesSpec::Pie) return;
        need(s.data, s.x, s.xaxis);
        need(s.data, s.y, s.yaxis);
        need(s.data, s.low, s.yaxis);
        if (!s.drawn) return;
        need(s.drawn, 0, s.xaxis);
        need(s.drawn, 1, s.yaxis);
    };
    for (const SeriesSpec &s : spec_.series) all(s);
    for (const SeriesSpec &s : above_) all(s);
    for (const Leaving &l : leaving_) all(l.series);
    logs_ = keep;
    useSteps();
}

// So is a line with steps. Its samples are still those it was given, so that nothing is counted twice
void ChartScene::useSteps()
{
    QHash<QPair<const Column*, const Column*>, Stepped> keep;
    auto need = [&](const SeriesSpec &s) {
        if (!s.data || !s.steps || (s.type != SeriesSpec::Line && s.type != SeriesSpec::Area)) return;
        const Column::Handle &x = column(s, s.x, s.xaxis), &y = column(s, s.y, s.yaxis);
        const QPair<const Column*, const Column*> id(x.get(), y.get());
        if (keep.contains(id)) return;
        auto had = steps_.constFind(id);
        if (had != steps_.constEnd()) { keep.insert(id, *had); return; }
        const auto [xs, ys] = stepped(*x, *y);
        keep.insert(id, Stepped { x, y, xs, ys });
    };
    for (const SeriesSpec &s : spec_.series) need(s);
    for (const SeriesSpec &s : above_) need(s);
    for (const Leaving &l : leaving_) need(l.series);
    steps_ = keep;
}

// how many there are, named or not
int ChartScene::categories(const AxisSpec &a) const
{
    int n = int(a.categories.size());
    for (const SeriesSpec &s : spec_.series) {
        if (!s.data || (a.vertical ? s.yaxis : s.xaxis) != a.id) continue;
        n = std::max(n, s.type == SeriesSpec::Bar ? s.data->column(s.y)->count() : int(std::min(1e6, s.data->column(a.vertical ? s.y : s.x)->highest())) + 1);
    }
    return n;
}

QString ChartScene::category(const AxisSpec &a, int i) const
{
    if (i < 0) return QString();
    QString name = QString::number(i + 1);
    if (i < a.categories.size()) name = a.categories[i];
    else for (const SeriesSpec &s : spec_.series) if (s.xaxis == a.id && s.data && i < s.data->keys().size()) { name = s.data->keys()[i]; break; }
    return name.isEmpty() ? "(blank)" : name;
}

// ---- what is shown -----------------------------------------------------------

void ChartScene::setSpec(const ChartSpec &spec, bool animate)
{
    // one kind of chart does not turn into another
    const bool alike = !spec_.series.isEmpty() && !spec.series.isEmpty() && spec_.series[0].type == spec.series[0].type && spec_.bars == spec.bars;
    const double slow = animate && animated_ && alike ? gl_slow : 0;
    const ChartSpec old = spec_;

    // bars start from the height they are at now
    QHash<QString, QHash<QString, double>> before;
    for (const SeriesSpec &s : old.series)
        if ((s.type == SeriesSpec::Bar || s.type == SeriesSpec::Pie) && s.data)
            for (int i = 0; i < std::min(int(s.data->keys().size()), s.data->column(s.y)->count()); i++) before[s.id][s.data->keys()[i]] = morphed(s, i);

    spec_ = spec;
    const bool another = spec.chart != old.chart;
    if (another) { hidden_.clear(); front_.clear(); }
    // a chart that is told the same thing again does not send it to the GPU again, or fade
    for (SeriesSpec &s : spec_.series) {
        const SeriesSpec *was = old.find(s.id);
        if (was) {
            s.data = keeping(s.data, was->data);
            s.drawn = keeping(s.drawn, was->drawn);
        }
        // the user can hide one, and show it, until it is set to be otherwise
        if (another || !was ? s.hidden : was->hidden != s.hidden) s.hidden ? void(hidden_.insert(s.id)) : void(hidden_.remove(s.id));
    }
    along_.clear();
    selection_.reset();
    run_.reset();
    cleared_.reset();
    pin_.reset();
    unpinned_.reset();
    byKey_ = false;
    from_.reset();
    // it may be another activity, so whoever links them has to say it again
    linked_ = Linked();
    followed_.reset();
    above_.clear();
    chosen_.clear();
    hovered_.clear();
    pick_ = Pick();
    mouse_ = Idle;
    before_ = before;
    morph_.jump(slow > 0 ? 0 : 1);
    morph_.go(1, slow);

    for (const SeriesSpec &was : old.series) {
        const SeriesSpec *now = series(was.id);
        const bool unchanged = now && now->data == was.data && now->x == was.x && now->y == was.y && now->type == was.type;
        const bool morphs = now && now->type == was.type && (was.type == SeriesSpec::Bar || was.type == SeriesSpec::Pie) && now->change == SeriesSpec::Morph;
        if (unchanged || morphs) continue;
        const double shown = opacity(was.id);
        opacity_.remove(was.id);
        if (slow <= 0 || shown <= 0 || was.change == SeriesSpec::None || !spec_.axis(was.xaxis) || !spec_.axis(was.yaxis)) continue;
        Leaving l { was, Moving(shown) };
        l.opacity.go(0, slow);
        leaving_.push_back(l);
    }
    if (slow <= 0) leaving_.clear();
    for (const SeriesSpec &s : spec_.series) {
        if (opacity_.contains(s.id)) continue;
        Moving m(slow > 0 && s.change != SeriesSpec::None ? 0 : 1);
        m.go(visible(s) ? 1 : 0, slow); // as long as the old one takes to go
        opacity_.insert(s.id, m);
    }

    QHash<QString, AxisState> axes;
    for (const AxisSpec &a : spec_.axes) if (axes_.contains(a.id)) axes.insert(a.id, axes_[a.id]);
    const QHash<QString, AxisState> had = axes;
    axes_ = axes;
    useLogs();
    fit();
    for (const AxisSpec &a : spec_.axes) {
        AxisState &s = axes_[a.id];
        if (had.contains(a.id) && slow > 0) { s.from.go(s.full.from, slow); s.to.go(s.full.to, slow); }
        else { s.from.jump(s.full.from); s.to.jump(s.full.to); }
    }
    fade();
    for (Moving &m : opacity_) if (slow <= 0) m.jump(m.target());
    moving_ = slow > 0;

    widestMore_.clear();
    for (const SeriesSpec &s : spec_.series) if (said(s)) widestMore_.insert(s.id, widestMore(s.data->keys()));

    // a trend is of what the whole chart shows, and does not change when it is zoomed
    trends_.clear();
    for (const MarkerSpec &m : spec_.markers) {
        const SeriesSpec *s = m.kind == MarkerSpec::Trend ? series(m.series) : nullptr;
        if (!s || !s->data || s->type == SeriesSpec::Bar || s->type == SeriesSpec::Pie || !spec_.axis(s->xaxis) || !spec_.axis(s->yaxis)) continue;
        const AxisSpec &x = *spec_.axis(s->xaxis), &y = *spec_.axis(s->yaxis);
        const Range fx = axes_[x.id].full, fy = axes_[y.id].full;
        const Stats k = measure(*s, spec_.row >= 0 ? Range { spec_.rowsFrom, spec_.rowsTo } : Range { fromScale(x, fx.from), fromScale(x, fx.to) }, { fromScale(y, fy.from), fromScale(y, fy.to) });
        if (k.count > 1) trends_.insert(m.id, k);
    }
    layout();
}

void ChartScene::setTheme(const Theme &theme)
{
    // what was drawn in the marker colour still is
    const QColor was = spec_.theme.marker;
    auto follow = [&](QColor &c) { if (c == was) c = theme.marker; };
    for (AxisSpec &a : spec_.axes) { follow(a.color); follow(a.labels); }
    for (MarkerSpec &m : spec_.markers) if (m.kind == MarkerSpec::Level) follow(m.color);
    spec_.theme = theme;
    layout();
}

// the full range of each axis
void ChartScene::fit()
{
    for (const AxisSpec &a : spec_.axes) {
        // an end that cannot be on the axis was not given, and neither were two that are the same
        std::optional<double> from = a.from, to = a.to;
        if (a.kind == AxisSpec::Category) from = to = std::nullopt;
        if (a.log && from && *from <= 0) from.reset();
        if (a.log && to && *to <= 0) to.reset();
        if (from && to && *from == *to) { from.reset(); to.reset(); }

        Range r;
        bool any = false, bar = false;
        auto include = [&](double v) {
            if (!std::isfinite(v)) return;
            r = any ? Range { std::min(r.from, v), std::max(r.to, v) } : Range { v, v };
            any = true;
        };
        double pad = 0, highest = 0;
        if (a.zero && !a.log) include(0);
        for (const SeriesSpec &s : spec_.series) {
            if (!s.data || s.type == SeriesSpec::Pie || (a.vertical ? s.yaxis : s.xaxis) != a.id || a.kind == AxisSpec::Category) continue;
            if (s.type == SeriesSpec::Bar) {
                if (!a.vertical) continue;
                bar = true;
                for (int i = 0; i < s.data->column(s.y)->count(); i++) {
                    const Range ends = barEnds(s, i, true);
                    include(toScale(a, ends.from));
                    include(toScale(a, ends.to));
                    highest = std::max(highest, ends.to);
                }
                pad = a.margin;
                continue;
            }
            auto all = [&](int i) {
                const Column &c = *column(s, i, a.id);
                bool some = c.lowest() != 0 || c.highest() != 0; // which is also what a column with nothing in it says
                for (int k = 0; !some && k < c.count(); k++) some = std::isfinite(c[k]);
                if (some) { include(c.lowest()); include(c.highest()); }
            };
            all(a.vertical ? s.y : s.x);
            if (a.vertical && s.low >= 0) all(s.low);
            if (a.vertical && s.type == SeriesSpec::Area && a.margin > 0 && !a.log) include(0);
            if (a.vertical || s.type == SeriesSpec::Scatter) pad = a.margin;
        }
        if (a.kind == AxisSpec::Category) { r = { -0.5, std::max(1, categories(a)) - 0.5 }; any = true; pad = 0; }
        if (!any) r = { 0, 1 };
        if (r.span() == 0) r = r.from == 0 && a.zero ? Range { 0, 1 } : Range { r.from - 1, r.to + 1 };
        const double more = r.span() * pad;
        r = { r.from == 0 && !a.log ? 0 : r.from - more, r.to == 0 && !a.log ? 0 : r.to + more };

        if (from) r.from = toScale(a, *from);
        if (to) r.to = toScale(a, *to);
        // the end that was given may be beyond the data
        if (r.from >= r.to) r = from && to ? Range { r.to, r.from } : from ? Range { r.from, r.from + 1 } : Range { r.to - 1, r.to };
        // bars on top of each other always fit, and percentages always go up to 100
        if (bar && spec_.bars == ChartSpec::Stacked) r.to = std::max(r.to, toScale(a, highest));
        if (bar && spec_.bars == ChartSpec::Percent) r = { 0, 100 };
        axes_[a.id].full = r;
    }
}

void ChartScene::setRect(const QRectF &rect)
{
    if (rect == rect_) return;
    const bool moved = rect.size() == rect_.size();
    const QPointF by = rect.topLeft() - rect_.topLeft();
    rect_ = rect;
    if (!moved) { layout(); return; }
    // nothing changes but the place, as when a page scrolls
    for (QRectF *r : { &plot_, &bar_, &strip_, &selectionStart_ }) r->translate(by);
    for (AxisState &a : axes_) a.rect.translate(by);
    for (Name &n : names_) { n.rect.translate(by); n.eye.translate(by); n.text += by; n.value += by; n.end += by.y(); }
    pointer_ += by;
    pressed_ += by;
}

// how wide a value may get, with the date it is from when that is not on the axis
QString ChartScene::widestValue(const SeriesSpec &s) const
{
    const AxisSpec *y = spec_.axis(s.yaxis);
    QString widest = !y || y->kind != AxisSpec::Date ? "00000.00" : "00 MMM 00";
    const AxisSpec *x = xAxis();
    if (s.dates >= 0) widest += " (00 MMM 00)";
    else if (said(s) && !ends()) widest += " (" + widestMore_.value(s.id).join(", ") + ")";
    else if (s.type == SeriesSpec::Bar && !s.subject.isEmpty() && s.data) {
        QString longest;
        for (int i = 0; x && i < s.data->keys().size(); i++) if (const QString &key = s.data->keys()[i]; key.size() > longest.size() && key != category(*x, i)) longest = key;
        if (!longest.isEmpty()) widest += " (" + longest + ")";
    }
    return widest;
}

// the lines of what is said with them, each as wide as it gets
QStringList ChartScene::widestMore(const QStringList &keys)
{
    QStringList widest;
    for (const QString &one : keys) {
        const QStringList lines = one.split('\n');
        for (int i = 0; i < lines.size(); i++) if (i >= widest.size()) widest << lines[i]; else if (lines[i].size() > widest[i].size()) widest[i] = lines[i];
    }
    return widest;
}

// what is said with the value that is written with a name, when that is of a sample
QStringList ChartScene::more(const Name &n) const
{
    if (!pin_) for (const QString &id : n.all)
        if (const SeriesSpec *s = series(id); s && s->dates < 0 && said(*s) && hovered_.contains(id)) return s->data->keys().value(hovered_[id]).split('\n', Qt::SkipEmptyParts);
    return QStringList();
}

// Of a line or a scatter the keys are what is said with the values, unless they are the places along the x axis
bool ChartScene::said(const SeriesSpec &s) const
{
    const AxisSpec *x = xAxis();
    return x && x->kind != AxisSpec::Category && s.data && s.type != SeriesSpec::Bar && s.type != SeriesSpec::Pie && !s.data->keys().isEmpty();
}

// whether a curve has an end to write its name at. A histogram is a line with steps, along something other than time
bool ChartScene::ends() const
{
    const AxisSpec *x = xAxis();
    const bool time = x && (x->kind == AxisSpec::Time || x->kind == AxisSpec::Date);
    return !bars() && !scatter() && !pie() && std::none_of(spec_.series.begin(), spec_.series.end(), [&](const SeriesSpec &s) { return s.steps && !time && s.dates < 0; });
}

// A name for each series, or for each subject when there are several, with room for its value and an eye that hides
// it. Then any text there is to show, above the plot. Takes the room it needs from space
void ChartScene::layoutNames(QRectF &space)
{
    names_.clear();
    over_ = -1;
    beside_ = 0;
    lines_ = 2;
    if (spec_.legend == ChartSpec::Nowhere || pie()) return;
    const QFontMetricsF fm(spec_.theme.legend);
    const double h = fm.height(), eye = eyeRoom(fm);
    QVector<Name> notes, names;
    for (const MarkerSpec &m : spec_.markers) {
        Name n;
        if (m.kind == MarkerSpec::Note) { n.note = m.label; n.color = m.color; }
        if (m.kind == MarkerSpec::Trend && trends_.contains(m.id) && spec_.row <= 0) { n.note = trendText(trends_[m.id]); n.color = series(m.series)->color; }
        if (!n.note.isEmpty()) notes << n;
    }
    QHash<QString, int> whose; // the lines of a subject have a style each, and one name
    QVector<double> wide;
    for (const SeriesSpec &s : spec_.series) {
        if (!s.legend) continue;
        const auto had = whose.constFind(s.subject);
        if (!s.subject.isEmpty() && had != whose.constEnd()) { names[*had].all << s.id; continue; }
        whose[s.subject] = int(names.size());
        Name n;
        n.all << s.id;
        n.name = s.subject.isEmpty() ? s.name : s.who;
        n.color = s.color;
        names << n;
        wide << fm.horizontalAdvance(widestValue(s));
        const QStringList under = widestMore_.value(s.id);
        lines_ = std::max(lines_, 2 + int(under.size()));
        if (ends()) for (const QString &one : under) wide.last() = std::max(wide.last(), fm.horizontalAdvance(one));
    }

    // from left to right, with as many lines as it takes
    const auto along = [&](QVector<Name> &all, const QVector<double> &widths) {
        QPointF p = space.topLeft();
        for (int i = 0; i < all.size(); i++) {
            if (p.x() > space.left() && p.x() + widths[i] > space.right()) p = QPointF(space.left(), p.y() + h + 4);
            all[i].rect = QRectF(p, QSizeF(std::min(widths[i], space.width()), h + 2));
            p.rx() += widths[i] + 10;
        }
        if (!all.isEmpty()) space.setTop(p.y() + h + 2 + gl_margin);
    };
    if (ends() && !names.isEmpty()) {
        double most = 0;
        for (int i = 0; i < names.size(); i++) most = std::max({ most, fm.horizontalAdvance(names[i].name), wide[i] });
        beside_ = std::min(gl_lead + eye + most, space.width() * gl_names);
        if (beside_ < gl_lead + eye + fm.horizontalAdvance("00000.00")) beside_ = 0; // there is only room for the plot
        if (!beside_) names.clear();
        space.setRight(space.right() - beside_);
    } else if (!names.isEmpty()) {
        // where it is along the x axis is said here too, as not every category has its name there
        if (const AxisSpec *x = xAxis()) {
            QString widest = x->kind == AxisSpec::Time ? "00:00:00" : x->kind == AxisSpec::Date ? "00 MMM 00" : "00000.00";
            if (x->kind == AxisSpec::Category) for (int i = 0; i < std::min(1000, categories(*x)); i++)
                if (fm.horizontalAdvance(category(*x, i)) > fm.horizontalAdvance(widest)) widest = category(*x, i);
            Name n;
            n.name = x->name;
            n.color = spec_.theme.marker;
            names.prepend(n);
            wide.prepend(fm.horizontalAdvance(widest));
        }
        const QVector<double> values = wide;
        for (int i = 0; i < names.size(); i++) wide[i] += fm.horizontalAdvance(names[i].name) + 6 + (names[i].all.isEmpty() ? 0 : eye);
        along(names, wide);
        for (int i = 0; i < names.size(); i++) {
            Name &n = names[i];
            if (!n.all.isEmpty()) n.eye = QRectF(n.rect.left(), n.rect.top(), eye - 4, n.rect.height());
            n.text = QPointF(n.rect.left() + (n.all.isEmpty() ? 0 : eye), n.rect.top() + 1);
            n.value = n.text + QPointF(std::max(0.0, std::min(fm.horizontalAdvance(n.name), n.rect.right() - n.text.x() - 6 - values[i])) + 6, 0);
        }
    }
    QVector<double> widths;
    for (const Name &n : notes) widths << fm.horizontalAdvance(n.note) + 10;
    along(notes, widths);
    for (Name &n : notes) n.text = n.rect.topLeft();
    names_ = names + notes;
}

// Where each curve ends, or as near to it as the others leave room for. When there is not room for them all, that in
// front comes first, and then those that are hidden, as a click on the name brings one back. Shift and H brings them all back
void ChartScene::placeNames()
{
    if (!beside_) return;
    const QFontMetricsF fm(spec_.theme.legend);
    const double h = fm.height(), eye = eyeRoom(fm);
    const int count = int(std::count_if(names_.begin(), names_.end(), [](const Name &n) { return !n.all.isEmpty(); }));
    under_ = lines_ > 2 && count * lines_ * h <= plot_.height();
    const double tall = (under_ ? lines_ : 2) * h;
    const int room = std::max(1, int(plot_.height() / tall)); // a lane may be lower than its name
    const SeriesSpec *front = series(front_);
    if (!front) front = inFront();
    std::vector<int> order;
    for (int i = 0; i < names_.size(); i++) if (!names_[i].all.isEmpty()) order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        const auto after = [&](int i) { return front && names_[i].all.contains(front->id) ? 0 : off(names_[i]) ? 1 : 2; };
        return after(a) < after(b);
    });
    for (size_t k = 0; k < order.size(); k++) names_[order[k]].rect = names_[order[k]].eye = QRectF();
    if (int(order.size()) > room) order.resize(size_t(room));

    for (int i : order) {
        const SeriesSpec &s = *series(names_[i].all.first());
        const Range x = shown(s.xaxis);
        const Scale sy = scale(s.yaxis);
        names_[i].end = plot_.bottom();
        if (!s.data) continue;
        const Column &xs = *column(s, s.x, s.xaxis), &ys = *column(s, s.y, s.yaxis);
        const auto [first, end] = visibleSamples(xs, x.from, x.to);
        for (int k = std::min(end, ys.count()) - 1; k >= first; k--)
            if (xs[k] <= x.to && std::isfinite(ys[k])) { names_[i].end = std::clamp(sy.map(ys[k]), plot_.top(), plot_.bottom()); break; }
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return names_[a].end < names_[b].end; });
    std::vector<double> at;
    double low = plot_.top();
    for (int i : order) { at.push_back(std::max(low, names_[i].end - h / 2)); low = at.back() + tall; }
    double high = std::max(plot_.bottom(), plot_.top() + tall * double(order.size()));
    for (size_t k = order.size(); k-- > 0;) { at[k] = std::min(at[k], high - tall); high = at[k]; }
    for (size_t k = 0; k < order.size(); k++) {
        Name &n = names_[order[k]];
        n.rect = QRectF(plot_.right() + gl_lead, at[k], beside_ - gl_lead, tall);
        n.eye = QRectF(n.rect.left(), n.rect.top(), eye - 4, h);
        n.text = QPointF(n.rect.left() + eye, n.rect.top());
        n.value = n.text + QPointF(0, h);
    }
}

void ChartScene::layout()
{
    if (rect_.isEmpty()) return;
    const QFontMetricsF labels(spec_.theme.labels), names(spec_.theme.legend);
    QRectF r = rect_.adjusted(gl_margin, gl_margin, -gl_margin, -gl_margin);
    if (!spec_.title.isEmpty() || !spec_.panel.isEmpty()) r.setTop(r.top() + names.height() + gl_margin);
    layoutNames(r);
    bar_ = strip_ = QRectF();
    const double least = lane_ ? 0 : spec_.row >= 0 ? gl_leastrow : gl_leastplot; // a lane is given room for them, see needs()
    if (const double h = barHeight(); wantsBar() && r.height() - h > least) {
        bar_ = QRectF(r.left(), r.top(), r.width(), h);
        r.setTop(r.top() + h + 4);
    }
    if (const double h = lane_ ? gl_lanestrip : std::clamp(r.height() * gl_strip, 20.0, 56.0); wantsStrip() && r.height() - h > least) {
        strip_ = QRectF(r.left(), r.bottom() - h, r.width(), h);
        r.setBottom(strip_.top() - gl_margin);
    }
    barred_ = wantsBar();
    stripped_ = wantsStrip();
    if (pie()) { // which has no axes
        plot_ = QRectF(r.topLeft(), QPointF(std::max(r.right(), r.left() + 1), std::max(r.bottom(), r.top() + 1)));
        for (AxisState &a : axes_) a.rect = QRectF();
        return;
    }
    r.setTop(r.top() + labels.height() / 2);
    for (const SeriesSpec &s : spec_.series) if (s.type == SeriesSpec::Bar && s.values) { r.setTop(r.top() + names.height()); break; }

    // the axes that are not vertical, then each vertical one outside the last
    for (const AxisSpec &a : spec_.axes) {
        if (a.vertical || !a.shown || bare()) continue;
        const double h = axisRoom(a, labels);
        if (a.opposite) r.setTop(r.top() + h); else r.setBottom(r.bottom() - h);
    }
    plot_ = r;
    double left = r.left(), right = r.right(), widest = 0; // the y axes take turns in one place, so what is drawn does not move
    for (const AxisSpec &a : spec_.axes) {
        if (!a.vertical || !a.shown) continue;
        const Range target = range(a.id);
        double w = 0;
        for (double v : ticks(a, target)) w = std::max(w, labels.horizontalAdvance(format(a, v)));
        // and for the pointer's value, which has more decimals
        for (double v : { fromScale(a, target.from), fromScale(a, target.to) })
            w = std::max(w, labels.horizontalAdvance(a.kind == AxisSpec::Time || a.kind == AxisSpec::Date || a.kind == AxisSpec::Minutes ? value(a, v) : QString::number(qint64(std::clamp(v, -1e15, 1e15))) + (a.decimals ? "." + QString(a.decimals, '0') : "")));
        w += gl_tick + 4 + (a.name.isEmpty() ? 0 : labels.height());
        widest = std::max(widest, w);
    }
    left += widest;
    // and room for half of the last label along the bottom
    for (const AxisSpec &a : spec_.axes) {
        if (a.vertical || a.kind == AxisSpec::Category) continue;
        double w = 0;
        for (double v : ticks(a, range(a.id))) w = std::max(w, labels.horizontalAdvance(format(a, v)));
        right = std::min(right, rect_.right() - w / 2 - 2);
        left = std::max(left, rect_.left() + w / 2 + 2);
    }
    sides_ = { left - rect_.left(), rect_.right() - right };
    left = std::max(left, rect_.left() + least_.first);
    right = std::min(right, rect_.right() - least_.second);
    plot_ = QRectF(QPointF(std::min(left, r.right() - 1), r.top()), QPointF(std::max(right, left + 1), std::max(r.bottom(), r.top() + 1)));
    for (const AxisSpec &a : spec_.axes) {
        QRectF &at = axes_[a.id].rect;
        if (!a.shown) { at = QRectF(); continue; }
        const double h = axisRoom(a, labels);
        if (!a.vertical) at = QRectF(plot_.left(), a.opposite ? plot_.top() - h : plot_.bottom(), plot_.width(), h);
        else at = QRectF(plot_.left() - widest, plot_.top(), widest, plot_.height());
    }
    if (!strip_.isEmpty()) strip_ = QRectF(plot_.left(), strip_.top(), plot_.width(), strip_.height());
    placeNames();
}

// ---- what is above and below the plot, when there is a use for it ------------

// Not while the mouse is doing something, as the plot would move under it
void ChartScene::refit()
{
    if (mouse_ == Idle && (barred_ != wantsBar() || stripped_ != wantsStrip())) layout();
}

bool ChartScene::wantsBar() const { return first_ && selection_ && !scatter() && (zooms_ || !actions_.isEmpty()); } // the points would move under a box as it is let go

bool ChartScene::wantsStrip() const
{
    const AxisSpec *x = xAxis();
    return last_ && x && ends() && !x->log && axes_.contains(x->id) && range(x->id) != axes_[x->id].full;
}

ChartScene::Redraw ChartScene::setEdges(bool first, bool last, bool lane)
{
    if (first == first_ && last == last_ && lane == lane_) return Nothing;
    const bool was = bare(), one = lane != lane_;
    first_ = first;
    last_ = last;
    lane_ = lane;
    if (one || was != bare()) layout(); else refit();
    return Everything;
}

ChartScene::Redraw ChartScene::setSides(double left, double right)
{
    if (least_ == std::pair(left, right)) return Nothing;
    least_ = { left, right };
    layout();
    return Everything;
}

bool ChartScene::blank() const
{
    return !names_.isEmpty() && std::all_of(spec_.series.begin(), spec_.series.end(), [this](const SeriesSpec &s) { return hidden(s.id); });
}

double ChartScene::barHeight() const { return QFontMetricsF(spec_.theme.legend).height() + 6; }

double ChartScene::needs() const
{
    const QFontMetricsF labels(spec_.theme.labels);
    double h = blank() ? QFontMetricsF(spec_.theme.legend).height() * 2 + labels.height() / 2 + 2 * gl_margin + 2 : 0;
    if (!lane_) return h;
    if (last_) for (const AxisSpec &a : spec_.axes) if (!a.vertical && a.shown) h += axisRoom(a, labels);
    return h + (barred_ ? barHeight() + 4 : 0) + (stripped_ ? gl_lanestrip + gl_margin : 0);
}

double ChartScene::xAt(QPointF p) const
{
    const AxisSpec *x = xAxis();
    return x ? scale(x->id).invert(std::clamp(p.x(), plot_.left(), plot_.right())) : 0;
}

Range ChartScene::whole() const { const AxisSpec *x = xAxis(); return x ? axes_[x->id].full : Range(); }

std::optional<double> ChartScene::pointerX() const { return inside_ && plot_.contains(pointer_) ? std::optional(xAt(pointer_)) : std::nullopt; }

ChartScene::Redraw ChartScene::pointTo(double x)
{
    const AxisSpec *a = xAxis();
    if (!a) return Nothing;
    move(QPointF(std::clamp(scale(a->id).map(x), plot_.left() + 0.01, plot_.right() - 0.01), plot_.center().y()));
    byKey_ = true;
    return Everything;
}

// the part of this that there is in here
ChartScene::Redraw ChartScene::pick(const std::optional<Range> &r)
{
    const Range all = whole();
    const std::optional<Selection> was = selection_;
    selection_.reset();
    const bool other = std::exchange(run_, r) != r;
    if (r && r->from < all.to && r->to > all.from) selection_ = Selection { inside(part(all, *r)), { 0, 1 } };
    return selection_ == was && !other ? Nothing : Everything;
}

// One that has the same series: what is hidden, in front and pinned is the same in both
ChartScene::Redraw ChartScene::mirror(const ChartScene &other)
{
    bool changed = pin_ != other.pin_, faded = false;
    pin_ = other.pin_;
    if (!spec_.series.isEmpty() && other.series(spec_.series[0].id)) {
        if (front_ != other.front_) { front_ = other.front_; changed = true; }
        if (hidden_ != other.hidden_) { hidden_ = other.hidden_; changed = faded = true; }
    }
    if (faded) fade();
    if (changed) { settleAlong(); placeNames(); hover(); }
    return changed ? Everything : Nothing;
}

ChartScene::Redraw ChartScene::setActions(const QVector<Action> &actions)
{
    if (actions == actions_) return Nothing;
    actions_ = actions;
    refit();
    return bar_.isEmpty() ? Nothing : Everything;
}

ChartScene::Redraw ChartScene::deselect()
{
    if (!selection_) return Nothing;
    selection_.reset();
    from_.reset();
    refit();
    return Everything;
}

// what can be done with what is selected, over the middle of it
QVector<QPair<ChartScene::Action, QRectF>> ChartScene::buttons() const
{
    QVector<QPair<Action, QRectF>> list;
    if (bar_.isEmpty() || !selection_) return list;
    QVector<Action> all;
    if (!actions_.isEmpty() && linked().stretch) all = actions_;
    if (zooms_) all << Action { "zoom", tr("Zoom in"), 0 };
    const QFontMetricsF fm(spec_.theme.legend);
    double wide = 0;
    for (const Action &a : all) { list << qMakePair(a, QRectF(wide, bar_.top(), fm.horizontalAdvance(a.text) + 16, bar_.height())); wide = list.last().second.right() + 6; }
    const double left = std::clamp(selection().center().x() - (wide - 6) / 2, bar_.left(), std::max(bar_.left(), bar_.right() - wide + 6));
    for (auto &b : list) b.second.translate(left, 0);
    return list;
}

QRectF ChartScene::buttonRect(const QString &id) const
{
    for (const auto &b : buttons()) if (b.first.id == id) return b.second;
    return QRectF();
}

void ChartScene::drawBar(DrawList &list) const
{
    const Theme &t = spec_.theme;
    for (const auto &[action, r] : buttons()) {
        list.push_back(Shape { Shape::Rect, r.topLeft(), r.bottomRight(), faded(t.text, 0.12), QColor(), 1, {} });
        list.push_back(Text { action.text, t.legend, t.text, r.center(), Qt::AlignCenter });
    }
}

// where on the strip the part is that is seen
QRectF ChartScene::window() const
{
    const AxisSpec *x = xAxis();
    if (strip_.isEmpty() || !x) return QRectF();
    const Range seen = part(axes_[x->id].full, shown(x->id));
    return QRectF(QPointF(strip_.left() + strip_.width() * seen.from, strip_.top()), QPointF(strip_.left() + strip_.width() * seen.to, strip_.bottom()));
}

// All there is of the curve in front, with the part that is seen in its color
void ChartScene::drawStrip(DrawList &list) const
{
    const SeriesSpec *s = inFront();
    const AxisSpec *x = xAxis();
    if (strip_.isEmpty() || !x) return;
    const Theme &t = spec_.theme;
    const QRectF w = window();
    list.push_back(Clip { strip_ });
    list.push_back(Shape { Shape::Rect, w.topLeft(), w.bottomRight(), faded(t.text, 0.1), QColor(), 1, {} });
    if (s && s->data) {
        const Range full = axes_[x->id].full, y = shown(s->yaxis);
        Curve c = line(*s);
        c.sx = Scale { full.from, strip_.width() / full.span(), strip_.left() };
        c.sy = Scale { y.from, -strip_.height() / (y.span() > 0 ? y.span() : 1), strip_.bottom() };
        c.clip = strip_;
        c.width = 1;
        c.color = s->color;
        c.selecting = true;
        c.from = w.left();
        c.to = w.right();
        c.unselected = t.unselected;
        list.push_back(c);
    }
    for (double at : { w.left(), w.right() }) list.push_back(Shape { Shape::Line, QPointF(at, w.top()), QPointF(at, w.bottom()), t.text, QColor(), 2, {} });
    list.push_back(Clip { rect_ });
}

// all that is along the bottom is shown for the same part
void ChartScene::showPart(double from, double to, bool animate)
{
    for (const AxisSpec &a : spec_.axes) {
        if (a.vertical) continue;
        zoomTo(a.id, at(axes_[a.id].full, Range { from, to }), animate);
    }
}

Range ChartScene::range(const QString &id) const
{
    auto a = axes_.constFind(id);
    return a == axes_.constEnd() ? Range() : Range { a->from.target(), a->to.target() };
}

Range ChartScene::shown(const QString &id) const
{
    auto a = axes_.constFind(id);
    return a == axes_.constEnd() ? Range() : Range { a->from.now(), a->to.now() };
}

double ChartScene::opacity(const QString &id) const { return opacity_.value(id, Moving(0)).now(); }
QRectF ChartScene::axisRect(const QString &id) const
{
    const AxisSpec *a = spec_.axis(id);
    return a && seen(*a) ? axes_.value(id).rect : QRectF();
}
QRectF ChartScene::nameRect(const QString &id) const
{
    for (const Name &n : names_) if (id.isEmpty() ? n.all.isEmpty() && n.note.isEmpty() : n.all.contains(id)) return n.rect;
    return QRectF();
}
QRectF ChartScene::eyeRect(const QString &id) const
{
    for (const Name &n : names_) if (n.all.contains(id)) return n.eye;
    return QRectF();
}

bool ChartScene::off(const Name &n) const
{
    return !n.all.isEmpty() && std::all_of(n.all.begin(), n.all.end(), [this](const QString &id) { return hidden(id); });
}

Scale ChartScene::scaleFor(const AxisSpec &a, Range r) const
{
    if (r.span() == 0) r.to = r.from + 1;
    return a.vertical ? Scale { r.from, -plot_.height() / r.span(), plot_.bottom() } : Scale { r.from, plot_.width() / r.span(), plot_.left() };
}

Scale ChartScene::scale(const QString &id) const
{
    const AxisSpec *a = spec_.axis(id);
    return a ? scaleFor(*a, shown(id)) : Scale();
}

QPointF ChartScene::position(const QString &id, int i) const
{
    const SeriesSpec *s = series(id);
    if (!s) return QPointF();
    if (s->type == SeriesSpec::Pie) {
        const Wedge w = wedge(*s, i);
        const double mid = w.start + w.sweep / 2, r = w.radius * (1 + gl_hole) / 2;
        return w.centre + QPointF(std::cos(mid), std::sin(mid)) * r;
    }
    if (s->type == SeriesSpec::Bar) return QPointF(scale(s->xaxis).map(i), scale(s->yaxis).map(toScale(*spec_.axis(s->yaxis), barEnds(*s, i, false).to)));
    return QPointF(scale(s->xaxis).map((*column(*s, s->x, s->xaxis))[i]), scale(s->yaxis).map((*column(*s, s->y, s->yaxis))[i]));
}

double ChartScene::morphed(const SeriesSpec &s, int i) const
{
    const double v = (*s.data->column(s.y))[i];
    if (morph_.now() >= 1 || s.change != SeriesSpec::Morph || i >= s.data->keys().size()) return v;
    return v * morph_.now() + before_.value(s.id).value(s.data->keys()[i], 0) * (1 - morph_.now());
}

// Where a bar starts and ends. Those on top of each other close up as one of them goes.
// Settled is once everything has stopped moving, with every series showing
Range ChartScene::barEnds(const SeriesSpec &s, int i, bool settled) const
{
    auto now = [&](const SeriesSpec &o) {
        if (!o.data || i >= o.data->column(o.y)->count()) return 0.0;
        const double v = settled ? (*o.data->column(o.y))[i] : morphed(o, i);
        return std::isfinite(v) ? v : 0.0;
    };
    const double mine = now(s);
    if (spec_.bars == ChartSpec::Grouped) return { mine == 0 ? 0 : s.base, mine }; // there is no bar for nothing
    double below = 0, total = 0, here = 0;
    bool reached = false;
    for (const SeriesSpec &o : spec_.series) {
        if (o.type != SeriesSpec::Bar) continue;
        const double v = now(o) * (settled ? 1 : opacity(o.id));
        total += std::abs(v);
        if (o.id == s.id) { reached = true; here = v; }
        else if (!reached && (v < 0) == (mine < 0)) below += v; // those below zero go down from it
    }
    const double each = spec_.bars == ChartSpec::Percent ? (total > 0 ? 100 / total : 0) : 1;
    return { below * each, (below + here) * each };
}

// Where a slice is. When there is more than one pie they are side by side
ChartScene::Wedge ChartScene::wedge(const SeriesSpec &s, int i) const
{
    int count = 0;
    const int index = among(s, count);
    Wedge w;
    const double room = plot_.width() / std::max(1, count);
    w.centre = QPointF(plot_.left() + room * (index + 0.5), plot_.center().y());
    w.radius = std::min(room, plot_.height()) * gl_pie / 2;
    double total = 0, before = 0;
    const int n = s.data->column(s.y)->count();
    for (int k = 0; k < n; k++) {
        const double v = morphed(s, k);
        if (!(v > 0)) continue;
        total += v;
        if (k < i) before += v;
    }
    const double v = i < n ? morphed(s, i) : 0;
    if (!(total > 0) || !(v > 0)) return w;
    w.start = (before / total * 2 - 0.5) * M_PI; // from the top, clockwise
    w.sweep = v / total * 2 * M_PI;
    if (v < total) w.centre += QPointF(std::cos(w.start + w.sweep / 2), std::sin(w.start + w.sweep / 2)) * w.radius * gl_apart;
    return w;
}

const SeriesSpec *ChartScene::named() const
{
    if (over_ >= 0 && !overEye_) for (const QString &id : names_[over_].all) if (!hidden(id)) return series(id);
    return nullptr;
}

const SeriesSpec *ChartScene::inFront() const
{
    const auto has = [&](const SeriesSpec &s) { const AxisSpec *a = spec_.axis(s.yaxis); return a && a->shown; };
    if (const SeriesSpec *s = named(); s && has(*s)) return s;
    if (const SeriesSpec *s = series(front_); s && has(*s) && !hidden(front_)) return s;
    const SeriesSpec *first = nullptr;
    for (const SeriesSpec &s : spec_.series) {
        if (!has(s)) continue;
        if (!hidden_.contains(s.id)) return &s;
        if (!first) first = &s;
    }
    return first;
}

bool ChartScene::seen(const AxisSpec &a) const
{
    if (!a.shown || !a.vertical) return a.shown && !bare();
    if (const SeriesSpec *s = inFront()) return s->yaxis == a.id;
    for (const AxisSpec &o : spec_.axes) if (o.vertical && o.shown) return o.id == a.id; // there is nothing on any of them
    return false;
}

// what is over an axis stays there when that has the axis of another
void ChartScene::settleAlong()
{
    const AxisSpec *a = along_.isEmpty() ? nullptr : spec_.axis(along_);
    if (!a || !a->vertical || seen(*a)) return;
    const SeriesSpec *s = inFront();
    along_ = s && spreads(*spec_.axis(s->yaxis)) ? s->yaxis : QString();
}

void ChartScene::fade()
{
    for (const SeriesSpec &s : spec_.series) opacity_[s.id].go(visible(s) ? 1 : 0, time(gl_fast));
    moving_ = true;
}

bool ChartScene::advance(double ms)
{
    if (!moving_) return false;
    bool more = morph_.advance(ms);
    for (AxisState &a : axes_) { more |= a.from.advance(ms); more |= a.to.advance(ms); }
    placeNames();
    for (Moving &m : opacity_) more |= m.advance(ms);
    for (Leaving &l : leaving_) more |= l.opacity.advance(ms);
    std::erase_if(leaving_, [](const Leaving &l) { return l.opacity.now() <= 0; }); // lets go of the old data
    if (!more) { before_.clear(); useLogs(); }
    return moving_ = more;
}

// ---- the mouse ---------------------------------------------------------------

std::optional<ChartScene::Selection> ChartScene::asSelection(QRectF r) const
{
    const AxisSpec *x = xAxis();
    if (!x) return std::nullopt;
    Selection s;
    const Scale sx = scale(x->id);
    s.x = { part(axes_[x->id].full, sx.invert(r.left())), part(axes_[x->id].full, sx.invert(r.right())) };
    s.y = { 0, 1 };
    // zooming moves every vertical axis by the same part of its range, so any one will do
    if (scatter()) for (const AxisSpec &a : spec_.axes) if (a.vertical) {
        const Scale sy = scale(a.id);
        s.y = { part(axes_[a.id].full, sy.invert(r.bottom())), part(axes_[a.id].full, sy.invert(r.top())) };
        break;
    }
    return s;
}

QRectF ChartScene::selection() const
{
    const AxisSpec *x = xAxis();
    if (!selection_ || !x) return QRectF();
    const Scale sx = scale(x->id);
    double top = plot_.top(), bottom = plot_.bottom();
    if (scatter()) for (const AxisSpec &a : spec_.axes) if (a.vertical) {
        const Scale sy = scale(a.id);
        bottom = sy.map(at(axes_[a.id].full, selection_->y.from));
        top = sy.map(at(axes_[a.id].full, selection_->y.to));
        break;
    }
    return QRectF(QPointF(sx.map(at(axes_[x->id].full, selection_->x.from)), top), QPointF(sx.map(at(axes_[x->id].full, selection_->x.to)), bottom));
}

// what is under the pointer
std::optional<QPointF> ChartScene::pointedAt() const
{
    if (inside_) return plot_.contains(pointer_) ? std::optional(pointer_) : std::nullopt;
    const AxisSpec *x = xAxis();
    if (!x || scatter() || bars() || pie()) return std::nullopt;
    double at = std::nan("");
    if (followed_) at = *followed_;
    else if (linked_.moment) {
        // of the first that has a sample then
        for (const SeriesSpec &s : spec_.series) {
            const int i = visible(s) && inTime(s) ? sampleAt(s, *linked_.moment) : -1;
            if (i >= 0) { at = toScale(*x, (*s.data->column(s.x))[i]); break; }
        }
    }
    const QPointF p(scale(x->id).map(at), plot_.center().y());
    return std::isfinite(p.x()) && plot_.contains(p) ? std::optional(p) : std::nullopt;
}

bool ChartScene::timed(const SeriesSpec &s) const { return s.data && s.moment >= 0 && s.moment < s.data->columns() && s.data->column(s.moment); }

// its samples are in the order they were recorded, so a stretch of time is one of its x axis
bool ChartScene::inTime(const SeriesSpec &s) const
{
    return timed(s) && (s.type == SeriesSpec::Line || s.type == SeriesSpec::Area)
        && s.data->column(s.moment)->ascending() && s.data->column(s.x)->ascending();
}

// the one nearest to a moment, or -1 when that is where there are none
int ChartScene::sampleAt(const SeriesSpec &s, double moment) const
{
    if (!timed(s)) return -1;
    const Column &when = *s.data->column(s.moment);
    const int count = std::min(when.count(), s.data->column(s.y)->count());
    if (count < 1) return -1;
    const int best = nearestSample(when, moment, count).sample;
    const double apart = count > 1 ? (when.highest() - when.lowest()) / (count - 1) : 1; // on average
    return best >= 0 && std::abs(when[best] - moment) <= std::max(1.0, apart) ? best : -1;
}

ChartScene::Linked ChartScene::linked() const
{
    Linked l;
    const auto when = [&](const QString &id, int i) {
        const SeriesSpec *s = series(id);
        if (!s || i < 0 || !timed(*s) || i >= s->data->column(s->moment)->count()) return std::nan("");
        return (*s->data->column(s->moment))[i];
    };
    if (inside_) {
        double m = when(nearest_, hovered_.value(nearest_, -1));
        for (const SeriesSpec &s : spec_.series) if (!std::isfinite(m)) m = when(s.id, hovered_.value(s.id, -1)); // or another that says when
        if (std::isfinite(m)) l.moment = m;
    }
    if (selection_ && !scatter()) for (const SeriesSpec &s : spec_.series) {
        if (!visible(s) || !inTime(s)) continue;
        const Range full = axes_[s.xaxis].full;
        const Column &xs = *column(s, s.x, s.xaxis);
        const Range r = at(full, selection_->x);
        const auto [a, b] = samplesWithin(xs, r.from, r.to, xs.count());
        if (a >= 0 && b > a) l.stretch = Range { when(s.id, a), when(s.id, b) };
        break;
    }
    return l;
}

ChartScene::Redraw ChartScene::setLinked(const Linked &from)
{
    if (from == linked_) return Nothing;
    const bool other = from.stretch != linked_.stretch || from.pointed != linked_.pointed;
    linked_ = from;
    if (other) own_ = false;
    // one that has no time in it has nothing to show it on
    if (std::none_of(spec_.series.constBegin(), spec_.series.constEnd(), [&](const SeriesSpec &s) { return timed(s); })) return Nothing;
    if (other) choose();
    hover();
    return other ? Everything : Overlay;
}

// The samples of a scatter that are in the stretch, once, as they may be anywhere in it
void ChartScene::choose()
{
    chosen_.clear();
    if (!linked_.stretch) return;
    for (const SeriesSpec &s : spec_.series) {
        if (s.type != SeriesSpec::Scatter || !timed(s)) continue;
        const Column &when = *s.data->column(s.moment);
        const Column::Handle from[] = { column(s, s.x, s.xaxis), column(s, s.y, s.yaxis), s.tint >= 0 ? s.data->column(s.tint) : nullptr };
        std::vector<double> to[3];
        for (int i = 0; i < std::min({ when.count(), from[0]->count(), from[1]->count() }); i++) {
            if (!linked_.stretch->contains(when[i])) continue;
            for (int k = 0; k < 3; k++) if (from[k]) to[k].push_back((*from[k])[i]);
        }
        chosen_.insert(s.id, Dataset::make({ Column::make(std::move(to[0])), Column::make(std::move(to[1])), from[2] ? Column::make(std::move(to[2])) : nullptr }));
    }
}

// where a stretch of time is on the chart, for a series that is in that order. Empty when it has nothing then
QRectF ChartScene::stretch(const SeriesSpec &s, const Range &r) const
{
    const Column &when = *s.data->column(s.moment), &xs = *column(s, s.x, s.xaxis);
    const auto [a, b] = samplesWithin(when, r.from, r.to, xs.count());
    if (a < 0) return gl_nowhere;
    const Scale sx = scale(s.xaxis);
    return QRectF(QPointF(sx.map(xs[a]), plot_.top()), QPointF(sx.map(xs[b]), plot_.bottom()));
}

bool ChartScene::follows(const ChartScene &other) const
{
    const AxisSpec *a = xAxis(), *b = other.xAxis();
    const auto lines = [](const ChartScene &s) { return !s.scatter() && !s.bars() && !s.pie(); };
    return a && b && a->id == b->id && a->kind == b->kind && a->log == b->log && lines(*this) && lines(other);
}

ChartScene::Redraw ChartScene::follow(const ChartScene &other)
{
    if (!follows(other)) return Nothing;
    const QString id = xAxis()->id;
    int what = Nothing;

    const auto same = [&](const Range &a, const Range &b) { const double by = 1e-9 * std::max(1e-300, axes_[id].full.span()); return std::abs(a.from - b.from) <= by && std::abs(a.to - b.to) <= by; };
    // only what was done to the other one, as this may not have all that it shows
    if (const Range to = other.range(id), r = within(id, to == other.axes_[id].full ? axes_[id].full : to); other.view().x != other.told_.x && !same(range(id), r)) {
        // where that is still on its way, so is this
        const bool there = other.axes_[id].from.now() == to.from && other.axes_[id].to.now() == to.to;
        zoomTo(id, r, !there);
        what |= Everything;
    }
    std::optional<Selection> chosen;
    if (other.selection_) {
        chosen = Selection { inside(part(axes_[id].full, at(other.axes_[id].full, other.selection_->x))), { 0, 1 } };
    }
    if (other.reselected() && (chosen.has_value() != selection_.has_value() || (chosen && (chosen->x != selection_->x)))) {
        selection_ = chosen;
        what |= Everything;
    }
    // nor while the mouse is doing something in that one
    if (const QRectF was = plot_; other.mouse_ == Idle) { refit(); if (plot_ != was) what |= Everything; }
    if (other.view().pin != other.told_.pin && pins() && pin_ != other.pin_) { pin_ = other.pin_; what |= Everything; }
    if (const std::optional<double> pointed = other.pointerX(); pointed != followed_ || what != Nothing) {
        followed_ = pointed;
        hover();
        what |= Overlay;
    }
    return Redraw(what);
}

ChartScene::Redraw ChartScene::setOver(const QVector<SeriesSpec> &series)
{
    if (series.isEmpty() && above_.isEmpty()) return Nothing;
    above_.clear();
    for (const SeriesSpec &s : series) if (s.data && spec_.axis(s.xaxis) && spec_.axis(s.yaxis)) above_ << s;
    useLogs();
    return Everything;
}

// the sample of a line at a place on its axis, or -1
int ChartScene::nearTo(const SeriesSpec &s, double v) const
{
    const Column &xs = *column(s, s.x, s.xaxis), &ys = *column(s, s.y, s.yaxis);
    auto [best, between] = nearestSample(xs, v, ys.count());
    // a step is the value of all that it covers
    if (s.steps && best > 0 && xs[best] > v && std::isfinite(xs[best-1])) best--;
    if (best < 0 || !std::isfinite(ys[best])) return -1;
    return between || std::abs(xs[best] - v) * std::abs(scale(s.xaxis).scale) <= gl_near * grain_ ? best : -1;
}

void ChartScene::hover()
{
    hovered_.clear();
    nearest_.clear();
    pick_ = Pick();
    const std::optional<QPointF> at = pointedAt();
    if (!at) return;
    const QPointF pointer = *at;

    if (pie()) {
        for (const SeriesSpec &s : spec_.series) for (int i = 0; s.data && i < s.data->column(s.y)->count(); i++) {
            const Wedge w = wedge(s, i);
            const QPointF p = pointer - w.centre;
            const double r = std::hypot(p.x(), p.y());
            if (w.sweep <= 0 || r > w.radius || r < w.radius * gl_hole) continue;
            const double turn = std::atan2(p.y(), p.x()) - w.start;
            if (turn - 2 * M_PI * std::floor(turn / (2 * M_PI)) <= w.sweep) { hovered_[s.id] = i; pick_ = { s.id, i, 0, (*s.data->column(s.y))[i] }; }
        }
        return;
    }
    const AxisSpec *x = xAxis();
    if (!x) return;

    if (bars()) {
        const int i = int(std::floor(scale(x->id).invert(pointer.x()) + 0.5));
        for (const SeriesSpec &s : spec_.series) {
            if (!visible(s) || !s.data || i < 0) continue;
            if (s.type == SeriesSpec::Bar) {
                if (i < s.data->column(s.y)->count()) { hovered_[s.id] = i; nearest_ = s.id; }
                continue;
            }
            const Column &xs = *s.data->column(s.x), &ys = *s.data->column(s.y);
            for (int k = 0; k < std::min(xs.count(), ys.count()); k++)
                if (std::isfinite(xs[k]) && std::isfinite(ys[k]) && std::lround(xs[k]) == i) { hovered_[s.id] = k; if (nearest_.isEmpty()) nearest_ = s.id; break; }
        }

    } else if (scatter()) {
        double best = gl_near * grain_ * gl_near * grain_;
        for (const SeriesSpec &s : spec_.series) {
            if (!visible(s) || !s.data) continue;
            const Scale sx = scale(s.xaxis), sy = scale(s.yaxis);
            auto xs = column(s, s.x, s.xaxis)->values(), ys = column(s, s.y, s.yaxis)->values();
            for (size_t i = 0; i < std::min(xs.size(), ys.size()); i++) {
                const double dx = sx.map(xs[i]) - pointer.x(), dy = sy.map(ys[i]) - pointer.y(), d = dx * dx + dy * dy;
                if (d < best) { best = d; pick_ = { s.id, int(i), (*s.data->column(s.x))[int(i)], (*s.data->column(s.y))[int(i)] }; }
            }
        }
        if (pick_.sample >= 0) { hovered_[pick_.series] = pick_.sample; nearest_ = pick_.series; }

    } else {
        // Each has the nearest of its own samples, however far apart they are, but
        // nothing where one is missing or beyond its ends
        double closest = 1e99;
        for (const SeriesSpec &s : spec_.series) {
            if (!visible(s) || !s.data) continue;
            const Scale sx = scale(s.xaxis);
            const int best = nearTo(s, sx.invert(pointer.x()));
            if (best < 0) continue;
            const double away = std::abs(sx.map((*column(s, s.x, s.xaxis))[best]) - pointer.x());
            hovered_[s.id] = best;
            if (away < closest) { closest = away; nearest_ = s.id; }
        }
    }
}

ChartScene::Redraw ChartScene::move(QPointF p)
{
    pointer_ = p;
    inside_ = true;
    byKey_ = false;
    from_.reset();
    const double most = std::max(plot_.width(), 1.0);

    switch (mouse_) {
    case Pressed:
        if (std::abs(p.x() - pressed_.x()) < 3 * grain_ && std::abs(p.y() - pressed_.y()) < 3 * grain_) return Overlay;
        mouse_ = selection_ && selectionStart_.contains(pressed_) ? Shifting : Sizing;
        [[fallthrough]];
    case Sizing:
    case Shifting: {
        QRectF r;
        if (mouse_ == Shifting) r = selectionStart_.translated(p.x() - pressed_.x(), scatter() ? p.y() - pressed_.y() : 0);
        else {
            const QPointF q(std::clamp(p.x(), plot_.left(), plot_.right()), std::clamp(p.y(), plot_.top(), plot_.bottom()));
            r = QRectF(pressed_, q).normalized();
        }
        selection_ = asSelection(r);
        if (mouse_ == Shifting && selection_) for (Range *one : { &selection_->x, &selection_->y }) { // no further than there is
            const double by = std::max(0.0, -one->from) - std::max(0.0, one->to - 1);
            *one = { one->from + by, one->to + by };
        }
        hover();
        return Everything;
    }
    case Along:
    case Starting:
    case Ending: {
        const double by = (p.x() - pressed_.x()) / std::max(strip_.width(), 1.0), least = 8 * grain_ / std::max(strip_.width(), 1.0);
        double from = windowStart_.from, to = windowStart_.to;
        if (mouse_ == Starting) from = std::clamp(from + by, 0.0, to - std::min(least, to - from));
        else if (mouse_ == Ending) to = std::clamp(to + by, from + std::min(least, to - from), 1.0);
        else { const double d = std::clamp(by, -from, 1 - to); from += d; to += d; }
        showPart(from, to, false);
        for (AxisState &a : axes_) { a.from.jump(a.from.target()); a.to.jump(a.to.target()); }
        placeNames();
        hover();
        return Everything;
    }
    case Panning: {
        const double by = (pressed_.x() - p.x()) / most;
        for (const AxisSpec &a : spec_.axes) {
            if (a.vertical && !scatter()) continue;
            const Range was = panStart_[a.id], full = axes_[a.id].full;
            const double d = std::clamp(a.vertical ? was.span() * (p.y() - pressed_.y()) / std::max(plot_.height(), 1.0) : was.span() * by,
                                        std::min(full.from - was.from, 0.0), std::max(full.to - was.to, 0.0)); // it may be beyond them while it moves
            axes_[a.id].from.jump(was.from + d);
            axes_[a.id].to.jump(was.to + d);
        }
        placeNames();
        hover();
        return Everything;
    }
    case Idle: break;
    }

    // over an axis, there is how much was at each value along it
    QString over;
    for (const AxisSpec &a : spec_.axes) if (seen(a) && spreads(a) && axes_[a.id].rect.contains(p)) over = a.id;
    const SeriesSpec *was = inFront(), *name = named();
    over_ = -1;
    for (int i = 0; i < names_.size(); i++) if (!names_[i].all.isEmpty() && names_[i].rect.contains(p)) over_ = i;
    overEye_ = over_ >= 0 && names_[over_].eye.contains(p);
    const bool changed = over != along_;
    along_ = over;
    if (over.isEmpty()) spread_ = Spread();
    hover();
    return changed || !along_.isEmpty() || inFront() != was || named() != name ? Everything : Overlay;
}

bool ChartScene::press(QPointF p)
{
    move(p);
    cleared_.reset();
    if (over_ >= 0) {
        const Name &n = names_[over_];
        if (overEye_ || off(n)) setHidden(n.all, !off(n)); // one that is hidden comes back wherever it is clicked
        else setFront(n.all.contains(front_) ? QString() : named()->id);
        return true;
    }
    for (const auto &b : buttons()) if (b.second.contains(p)) { armed_ = b.first.id; return true; }
    if (const AxisSpec *x = xAxis(); x && strip_.contains(p)) {
        const Range full = axes_[x->id].full, now = range(x->id);
        const QRectF w = window();
        const double near = 6 * grain_, a = std::abs(p.x() - w.left()), b = std::abs(p.x() - w.right());
        windowStart_ = part(full, now);
        pressed_ = p;
        const bool narrow = w.width() < 4 * near && w.contains(p); // its ends would leave nothing to drag it by
        if (std::min(a, b) <= near && !narrow) mouse_ = a < b ? Starting : Ending;
        else {
            mouse_ = Along;
            if (!w.contains(p)) { // it goes there first
                const double wide = windowStart_.span(), from = std::clamp((p.x() - strip_.left()) / strip_.width() - wide / 2, 0.0, 1 - wide);
                windowStart_ = { from, from + wide };
                showPart(from, from + wide, true);
            }
        }
        return true;
    }
    if (!plot_.contains(p) || bars() || pie()) return false;
    mouse_ = Pressed;
    own_ = true;
    pressed_ = p;
    selectionStart_ = selection_ ? selection().normalized() : QRectF();
    selectionWas_ = selection_;
    return true;
}

ChartScene::Redraw ChartScene::hold()
{
    if (mouse_ != Pressed) return Nothing;
    mouse_ = Panning;
    for (const AxisSpec &a : spec_.axes) panStart_[a.id] = shown(a.id);
    return Nothing;
}

ChartScene::Redraw ChartScene::release(QPointF p)
{
    const Mouse was = mouse_;
    if (was == Sizing || was == Shifting || was == Panning) move(p);
    mouse_ = Idle;
    refit();
    if (const QString armed = std::exchange(armed_, QString()); !armed.isEmpty()) {
        click_ = Pick();
        if (!buttonRect(armed).contains(p)) return Overlay;
        if (armed == "zoom") return zoomToSelection();
        acted_ = armed;
        return Overlay;
    }
    click_ = was == Pressed ? pick_ : Pick();
    if (was == Pressed) { // a click. On a point it is for the owner to follow
        if (pick_.sample >= 0) return Overlay;
        if (pins()) { // a double click on a selection begins with one, and pins nothing
            unpinned_ = pin_;
            pin_ = xAt(p);
            return Everything;
        }
        if (!selection_) return Overlay;
        cleared_ = selection_;
        selection_.reset();
        refit();
        return Everything;
    }
    return was == Idle ? Overlay : Everything;
}

ChartScene::Redraw ChartScene::drop(bool undo)
{
    if (undo && sizing()) selection_ = selectionWas_;
    mouse_ = Idle;
    armed_.clear();
    refit();
    return Everything;
}

ChartScene::Redraw ChartScene::leave()
{
    inside_ = false;
    const bool front = named();
    over_ = -1;
    overEye_ = false;
    hover();
    if (along_.isEmpty()) return front ? Everything : Overlay;
    along_.clear();
    spread_ = Spread();
    return Everything;
}

std::optional<ChartScene::Redraw> ChartScene::wheel(QPointF p, double steps, bool zoom)
{
    pointer_ = p;
    if (!plot_.contains(p) || bars() || pie() || steps == 0) return std::nullopt;
    if (!zoom) {
        if (!scatter() || !selection_) return std::nullopt;
        const double by = 1 + 0.1 * steps;
        QRectF r = selection().normalized();
        const QPointF c = r.center();
        r = QRectF(0, 0, std::max(8.0, r.width() * by), std::max(8.0, r.height() * by));
        r.moveCenter(c);
        selection_ = asSelection(r);
        return Everything;
    }
    const double by = std::pow(0.8, steps);
    for (const AxisSpec &a : spec_.axes) {
        if (a.vertical && !scatter()) continue;
        const Range was = range(a.id);
        const double about = scaleFor(a, was).invert(a.vertical ? p.y() : p.x());
        zoomTo(a.id, { about + (was.from - about) * by, about + (was.to - about) * by });
    }
    return Everything;
}

ChartScene::Redraw ChartScene::doubleClick(QPointF p)
{
    mouse_ = Idle;
    if (!plot_.contains(p) || pie()) return Nothing;
    if (pins()) pin_ = std::exchange(unpinned_, std::nullopt);
    if (!zooms_) return Everything;
    if (!selection_) selection_ = cleared_;
    cleared_.reset();
    if (selection_ && selection().contains(p)) return zoomToSelection();
    selection_.reset();
    refit();
    return resetZoom();
}

// no closer than a millionth of it, and never past the ends
Range ChartScene::within(const QString &id, Range r) const
{
    const Range full = axes_[id].full;
    const double least = full.span() * 1e-6;
    if (r.span() < least) { const double c = (r.from + r.to) / 2; r = { c - least / 2, c + least / 2 }; }
    if (r.span() >= full.span()) return full;
    if (r.from < full.from) return { full.from, full.from + r.span() };
    if (r.to > full.to) return { full.to - r.span(), full.to };
    return r;
}

ChartScene::Redraw ChartScene::zoomTo(const QString &id, Range r, bool animate)
{
    if (!axes_.contains(id)) return Nothing;
    AxisState &a = axes_[id];
    r = zooms_ ? within(id, r) : a.full;
    const double ms = animate ? time(gl_slow) : 0;
    a.from.go(r.from, ms);
    a.to.go(r.to, ms);
    moving_ = true;
    refit();
    return Everything;
}

ChartScene::Redraw ChartScene::zoomToSelection()
{
    if (!selection_ || !zooms_) return Nothing;
    const Selection s = *selection_;
    for (const AxisSpec &a : spec_.axes) {
        if (a.vertical && !scatter()) continue;
        zoomTo(a.id, at(axes_[a.id].full, a.vertical ? s.y : s.x));
    }
    selection_.reset();
    refit();
    return Everything;
}

ChartScene::Redraw ChartScene::resetZoom()
{
    for (const AxisSpec &a : spec_.axes) zoomTo(a.id, axes_[a.id].full);
    return Everything;
}

ChartScene::Redraw ChartScene::setFront(const QString &id)
{
    front_ = id;
    settleAlong();
    placeNames();
    return Everything;
}

// a place along a line of what happened, but not among dates, as there is nothing at a moment in them
bool ChartScene::pins() const
{
    const AxisSpec *x = xAxis();
    return x && ends() && x->kind != AxisSpec::Date && std::none_of(spec_.series.begin(), spec_.series.end(), [](const SeriesSpec &s) { return s.dates >= 0; });
}

// one thing each time, and nothing when there is none left
ChartScene::Redraw ChartScene::letGo()
{
    const AxisSpec *x = xAxis();
    if (sizing()) return drop(true);
    if (byKey_ && !along_.isEmpty()) { byKey_ = false; return leave(); }
    if (pin_) { pin_.reset(); return Everything; }
    if (selection_) return deselect();
    if (!front_.isEmpty()) return setFront(QString());
    if (x && !pie()) for (const AxisSpec &a : spec_.axes) if ((!a.vertical || scatter()) && range(a.id) != axes_[a.id].full) return resetZoom();
    if (byKey_) { byKey_ = false; return leave(); }
    return Nothing;
}

// The next that can be brought to the front, or nothing beyond the last
std::optional<ChartScene::Redraw> ChartScene::nextFront(int by)
{
    QStringList can;
    QSet<QString> had;
    for (const SeriesSpec &s : spec_.series) {
        const AxisSpec *a = spec_.axis(s.yaxis);
        if (!s.data || !a || !a->shown || hidden(s.id) || (!s.subject.isEmpty() && had.contains(s.subject))) continue;
        had << s.subject;
        can << s.id;
    }
    const SeriesSpec *now = inFront();
    const int next = int(can.indexOf(now ? now->id : QString())) + by;
    if (next < 0 || next >= can.size()) return std::nullopt;
    return setFront(can[next]);
}

// The keyboard does what the mouse does, with a pointer of its own that starts in the middle
std::optional<ChartScene::Redraw> ChartScene::key(int key, bool shift)
{
    const AxisSpec *x = xAxis();
    if (byKey_ && !along_.isEmpty() && (key == Qt::Key_Up || key == Qt::Key_Down)) {
        const double step = std::max(grain_, plot_.height() / 100);
        move(QPointF(pointer_.x(), std::clamp(pointer_.y() + (key == Qt::Key_Up ? -step : step), plot_.top() + 0.01, plot_.bottom() - 0.01)));
        byKey_ = true;
        return Everything;
    }
    if (selection_ && !actions_.isEmpty() && linked().stretch) for (const Action &a : actions_) if (a.key == key) { acted_ = a.id; return Everything; }
    switch (key) {
    case Qt::Key_A: // up and down are then along the axis, until left, right or escape
        for (const AxisSpec &a : spec_.axes) if (a.vertical && seen(a) && spreads(a)) {
            move(QPointF(axes_[a.id].rect.center().x(), plot_.center().y()));
            byKey_ = true;
            return Everything;
        }
        return std::nullopt;
    case Qt::Key_Left:
    case Qt::Key_Right: {
        if (!x || pie() || plot_.isEmpty()) return std::nullopt;
        const int way = key == Qt::Key_Left ? -1 : 1;
        QPointF p = inside_ && plot_.contains(pointer_) ? pointer_ : QPointF(plot_.center());
        const QPointF was = p;
        const Scale sx = scale(x->id);
        Pick to;
        if (scatter()) { // from one point to the next
            const SeriesSpec *s = pick_.sample >= 0 ? series(pick_.series) : inFront();
            if (!s || !s->data) return std::nullopt;
            const int n = s->data->column(s->y)->count();
            for (int i = pick_.sample >= 0 ? pick_.sample + way : way > 0 ? 0 : n - 1; i >= 0 && i < n; i += way)
                if (const QPointF at = position(s->id, i); plot_.contains(at)) { p = at; to = { s->id, i, (*s->data->column(s->x))[i], (*s->data->column(s->y))[i] }; break; }
        } else if (bars()) p.setX(sx.map(std::round(sx.invert(p.x())) + (byKey_ ? way : 0)));
        else if (byKey_) p.rx() += way * std::max(grain_, plot_.width() / 200);
        // at the edge it is what is seen that moves
        if (const double beyond = p.x() - std::clamp(p.x(), plot_.left() + 0.01, plot_.right() - 0.01); byKey_ && beyond != 0 && range(x->id) != axes_[x->id].full) {
            const Range now = part(axes_[x->id].full, range(x->id));
            const double by = beyond / plot_.width() * now.span();
            showPart(now.from + by, now.to + by, false);
        }
        p.setX(std::clamp(p.x(), plot_.left() + 0.01, plot_.right() - 0.01));
        const bool picks = shift && !scatter() && !bars();
        const std::optional<double> from = picks ? (from_ ? from_ : std::optional(sx.invert(was.x()))) : std::nullopt;
        move(p);
        if (to.sample >= 0) { // others may be at the same place
            pick_ = to;
            hovered_ = { { to.series, to.sample } };
            nearest_ = to.series;
        }
        byKey_ = true;
        from_ = from;
        if (picks) selection_ = asSelection(QRectF(QPointF(scale(x->id).map(*from), plot_.top()), QPointF(p.x(), plot_.bottom())).normalized());
        if (picks) refit();
        return Everything;
    }
    case Qt::Key_Down: return nextFront(1);
    case Qt::Key_Up: return nextFront(-1);
    case Qt::Key_H: {
        if (shift) { // there may be no room for their names
            if (hidden_.isEmpty()) return std::nullopt;
            setHidden(QStringList(hidden_.values()), false);
            return Everything;
        }
        const SeriesSpec *s = inFront();
        if (!s || !s->legend) return std::nullopt;
        if (hidden(s->id)) { setHidden(QStringList(hidden_.values()), false); return Everything; } // there is no other left
        for (const Name &n : names_) if (n.all.contains(s->id)) return setHidden(n.all, true);
        return setHidden(s->id, true);
    }
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (selection_ && zooms_) { from_.reset(); return zoomToSelection(); }
        if (!pins() || !pointedAt()) return std::nullopt;
        pin_ = xAt(pointer_);
        return Everything;
    case Qt::Key_Escape:
        if (const Redraw what = letGo(); what != Nothing) return what;
        return std::nullopt;
    }
    return std::nullopt;
}

// what is seen, in words
QString ChartScene::sentence() const
{
    if (const QString what = beyond(); !what.isEmpty()) return inFront()->name + ": " + what;
    QStringList parts;
    const AxisSpec *x = xAxis();
    if (pie()) {
        if (const SeriesSpec *s = series(pick_.series); s && pick_.sample >= 0)
            return tr("%1: %2 percent").arg(s->data->keys().value(pick_.sample), readout(s->id + " %"));
        return QString();
    }
    for (const Name &n : names_) {
        if (n.all.isEmpty()) continue;
        if (off(n)) { parts << tr("%1 is hidden").arg(n.name); continue; }
        if (const QString v = said(n); !v.isEmpty()) parts << n.name + " " + v;
    }
    const SeriesSpec *front = inFront();
    const AxisSpec *axis = front ? spec_.axis(front->yaxis) : nullptr;
    if (axis && !axis->name.isEmpty()) parts << tr("axis: %1").arg(axis->name);
    QString when;
    if (const auto at = pointedAt(); at && x) {
        const double v = fromScale(*x, scale(x->id).invert(at->x()));
        when = pin_ ? tr("%1 from the pin").arg(difference(*x, v - fromScale(*x, *pin_))) : readout(QString()).isEmpty() ? value(*x, v) : readout(QString());
    } else if (pin_ && x) when = tr("Pinned at %1").arg(value(*x, fromScale(*x, *pin_)));
    else if (selection_ && x) when = tr("Average of what is selected");
    return when.isEmpty() ? parts.join(", ") : when + ": " + parts.join(", ");
}

ChartScene::Redraw ChartScene::setHidden(const QString &id, bool hide) { return setHidden(QStringList(id), hide); }

ChartScene::Redraw ChartScene::setHidden(const QStringList &ids, bool hide)
{
    for (const QString &id : ids) if (hide) hidden_.insert(id); else hidden_.remove(id);
    settleAlong();
    placeNames();
    fade();
    hover();
    return Everything;
}

// ---- values ------------------------------------------------------------------

ChartScene::Stats ChartScene::stats(const QString &id) const
{
    const SeriesSpec *s = series(id);
    if (!s || !s->data || !(selection_ || run_) || s->type == SeriesSpec::Bar || s->type == SeriesSpec::Pie) return Stats();
    const AxisSpec *ax = spec_.axis(s->xaxis), *ay = spec_.axis(s->yaxis);
    if (!ax || !ay) return Stats();
    const auto values = [](const AxisSpec &a, const Range &r) { return Range { fromScale(a, r.from), fromScale(a, r.to) }; };
    Range y { -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity() };
    if (!run_ && s->type == SeriesSpec::Scatter) y = values(*ay, at(axes_[ay->id].full, selection_->y));
    return measure(*s, values(*ax, run_ ? *run_ : at(axes_[ax->id].full, selection_->x)), y);
}

// of the samples in a range of values
ChartScene::Stats ChartScene::measure(const SeriesSpec &s, Range rx, Range ry) const
{
    Stats out;
    const double x0 = rx.from, x1 = rx.to, y0 = ry.from, y1 = ry.to;
    const Column &xc = *s.data->column(s.x), &yc = *s.data->column(s.y);
    auto [first, end] = visibleSamples(xc, x0, x1);

    end = std::min(end, yc.count());
    const auto counts = [&](int i) {
        const double x = xc[i], y = yc[i];
        return std::isfinite(x) && std::isfinite(y) && x >= x0 && x <= x1 && y >= y0 && y <= y1;
    };
    int from = -1, to = -1; // the first and the last that count
    for (int i = first; i < end; i++) {
        if (!counts(i)) continue;
        const double x = xc[i], y = yc[i];
        if (from < 0) from = i;
        to = i;
        if (!out.count++) {
            out.minx = out.maxx = x;
            out.miny = out.maxy = y;
        }
        out.minx = std::min(out.minx, x); out.maxx = std::max(out.maxx, x);
        out.miny = std::min(out.miny, y); out.maxy = std::max(out.maxy, y);
    }
    if (!out.count) return out;

    // They are used where they are, which is for each frame as a selection is dragged. Only when some
    // in between don't count are those that do put together
    const size_t n = out.count;
    const double *xs = xc.values().data() + from, *ys = yc.values().data() + from;
    std::vector<double> somex, somey;
    if (to - from + 1 != out.count) {
        for (int i = from; i <= to; i++) if (counts(i)) { somex.push_back(xc[i]); somey.push_back(yc[i]); }
        xs = somex.data();
        ys = somey.data();
    }
    out.meanx = gsl_stats_mean(xs, 1, n);
    out.meany = gsl_stats_mean(ys, 1, n);
    double intercept, slope, cov00, cov01, cov11, sumsq;
    gsl_fit_linear(xs, 1, ys, 1, n, &intercept, &slope, &cov00, &cov01, &cov11, &sumsq);
    if (n > 1 && std::isfinite(slope)) { // or every x is the same
        const double tss = gsl_stats_tss(ys, 1, n);
        out.slope = slope;
        out.intercept = intercept;
        out.r2 = tss > 0 ? 1 - sumsq / tss : 0;
        if (n > 2) out.see = std::sqrt(sumsq / (n - 2));
    }
    return out;
}

QString ChartScene::value(const AxisSpec &a, double v) const
{
    if (!std::isfinite(v)) return QString();
    return a.kind == AxisSpec::Time ? duration(v) : a.kind == AxisSpec::Minutes ? minutes(v) : a.kind == AxisSpec::Date ? day(v) : number(v, a.decimals) + a.unit;
}

QString ChartScene::difference(const AxisSpec &a, double v) const
{
    const QString size = value(a, std::abs(v));
    return size.isEmpty() || size == value(a, 0) ? size : (v < 0 ? QString(QChar(0x2212)) : QString("+")) + size;
}

// what is written with a name: the difference from the pin, the value at the pointer, that at the pin when there is no
// pointer, or the average of what is selected
QString ChartScene::said(const Name &n) const
{
    if (n.all.isEmpty()) return readout(QString());
    if (pin_) for (const QString &id : n.all) {
        const SeriesSpec *s = series(id);
        const AxisSpec *a = s && s->data && visible(*s) ? spec_.axis(s->yaxis) : nullptr;
        const int then = a ? nearTo(*s, *pin_) : -1;
        if (then < 0) continue;
        const double was = (*s->data->column(s->y))[then];
        if (!pointedAt()) return value(*a, was);
        if (hovered_.contains(id)) return difference(*a, (*s->data->column(s->y))[hovered_[id]] - was);
    }
    for (const QString &id : n.all) if (const QString v = readout(id); !v.isEmpty()) return v;
    if (!pointedAt() && ends()) for (const QString &id : n.all) {
        const SeriesSpec *s = series(id);
        const AxisSpec *a = hidden(id) ? nullptr : spec_.axis(s->yaxis);
        if (const Stats k = a ? stats(id) : Stats(); k.count > 0) return value(*a, k.meany);
        if (a && spec_.row >= 0 && !selection_ && !run_ && s->data) {
            const Range all = whole(), y = axes_[a->id].full;
            if (const Stats k = measure(*s, all, { fromScale(*a, y.from), fromScale(*a, y.to) }); k.count > 0) return value(*a, k.meany);
        }
    }
    return QString();
}

QString ChartScene::readout(const QString &id) const
{
    if (id.isEmpty()) {
        const AxisSpec *x = xAxis();
        const SeriesSpec *s = series(nearest_);
        if (!x || !s) return QString();
        const int i = hovered_.value(nearest_);
        if (s->type == SeriesSpec::Bar) return category(*x, i);
        const double v = (*s->data->column(s->x))[i];
        return x->kind == AxisSpec::Category ? category(*x, int(std::lround(v))) : value(*x, v);
    }
    const bool share = pie() && id.endsWith(" %");
    const QString name = share ? id.chopped(2) : id;
    const SeriesSpec *s = series(name);
    if (!s || !hovered_.contains(name)) return QString();
    const Column &ys = *s->data->column(s->y);
    const double v = ys[hovered_[name]];
    if (pie()) {
        double total = 0;
        for (double each : ys.values()) if (each > 0) total += each;
        return number(share ? (total > 0 ? v / total * 100 : 0) : v, share ? 1 : 2);
    }
    const AxisSpec *a = spec_.axis(s->yaxis);
    const QString text = a ? value(*a, v) : QString();
    if (text.isEmpty()) return text;
    // subjects that began on different days have been lined up, so say which day this is
    const int i = hovered_[name];
    if (s->dates >= 0) return text + " (" + day((*s->data->column(s->dates))[i]) + ")";
    if (said(*s)) { const QString more = s->data->keys().value(i); return more.isEmpty() ? text : text + " (" + QString(more).replace('\n', ", ") + ")"; }
    if (s->type == SeriesSpec::Bar && !s->subject.isEmpty() && i < s->data->keys().size() && !s->data->keys()[i].isEmpty() && s->data->keys()[i] != category(*xAxis(), i)) return text + " (" + s->data->keys()[i] + ")";
    return text;
}

// where they are, as the axis is drawn
QVector<double> ChartScene::ticks(const AxisSpec &a, Range r) const
{
    QVector<double> out;
    if (a.kind == AxisSpec::Category) {
        const int n = categories(a);
        const int by = std::max(1, int(std::ceil(4 * r.span() / std::max(1.0, a.vertical ? plot_.height() : plot_.width())))); // no closer than this many pixels
        for (int i = (std::max(0, int(std::ceil(r.from))) + by - 1) / by * by; i <= r.to && i < n; i += by) out << i;
        return out;
    }
    const int room = std::clamp(int(a.vertical ? plot_.height() / 40 : plot_.width() / 90), 1, 20);

    if (a.log && a.kind == AxisSpec::Time) {
        for (int secs : gl_durations) if (const double v = std::log10(secs); v >= r.from - 1e-9 && v <= r.to + 1e-9) out << v;
        if (out.size() > 2) return out;
        out.clear(); // zoomed in too far for those
    } else if (a.log) {
        const bool few = r.span() * 3 <= room; // so there is space for some between the powers of ten
        const double step = std::max(1.0, std::ceil(r.span() / room));
        for (double d = std::floor(r.from); d <= r.to && out.size() < 100; d += few ? 1 : step)
            for (int m : { 1, 2, 5 }) if (const double v = d + std::log10(m); (m == 1 || few) && v >= r.from - 1e-9 && v <= r.to + 1e-9) out << v;
        if (out.size() > 1) return out;
        out.clear(); // zoomed in too far for that
    }
    if (a.log) {
        const double from = fromScale(a, r.from), to = fromScale(a, r.to), by = niceStep(to - from, room, a.kind == AxisSpec::Time);
        for (double v = std::ceil(from / by) * by; v <= to && out.size() < 100; v += by) if (v > 0) out << std::log10(v);
        return out;
    }
    if (a.kind == AxisSpec::Date) {
        if (r == Range { 0, 1 }) return out; // there are no dates
        const double days = r.span() / room;
        if (!(days < 1e5) || std::abs(r.from) > 1e6) return out;
        if (days <= 14) { // the first of 1900 was a Monday
            const double step = days <= 1 ? 1 : days <= 2 ? 2 : days <= 7 ? 7 : 14;
            const double first = step < 7 ? 0 : a.weekstart;
            for (double v = first + std::ceil((r.from - first) / step - 1e-9) * step; v <= r.to && out.size() < 100; v += step) out << v;
            return out;
        }
        const double months = days / 30.44;
        const int step = months <= 1 ? 1 : months <= 2 ? 2 : months <= 3 ? 3 : months <= 6 ? 6 : 12 * int(std::ceil(months / 12));
        const QDate start(1900, 1, 1), first = start.addDays(qint64(std::floor(r.from)));
        for (int m = (first.year() * 12 + first.month() - 1) / step * step; out.size() < 100; m += step) {
            const double v = double(start.daysTo(QDate(m / 12, m % 12 + 1, 1)));
            if (v > r.to) break;
            if (v >= r.from) out << v;
        }
        return out;
    }
    // nothing is written between whole numbers when that is all there are
    const double step = a.kind == AxisSpec::Minutes ? niceStep(r.span() * 60, room, true) / 60
                                                    : std::max(a.kind == AxisSpec::Linear && a.decimals == 0 ? 1.0 : 0.0, niceStep(r.span(), room, a.kind == AxisSpec::Time));
    for (double v = std::ceil(r.from / step - 1e-9) * step; v <= r.to + step * 1e-9 && out.size() < 100; v += step) out << v;
    return out;
}

QString ChartScene::format(const AxisSpec &a, double at) const
{
    if (a.kind == AxisSpec::Time) return a.log ? brief(fromScale(a, at)) : duration(at);
    if (a.kind == AxisSpec::Minutes) return minutes(fromScale(a, at));
    if (a.kind == AxisSpec::Date) return day(at);
    if (a.kind == AxisSpec::Category) return category(a, int(at));
    const double v = fromScale(a, at);
    return number(std::abs(v) < 1e-9 ? 0 : v, 6);
}

// ---- drawing -----------------------------------------------------------------

void ChartScene::drawAxis(DrawList &list, const AxisSpec &a) const
{
    const Theme &t = spec_.theme;
    const Scale s = scale(a.id);
    const QRectF r = axes_[a.id].rect;
    const QFontMetricsF fm(t.labels);
    const QColor color = a.labels.isValid() ? a.labels : a.color;
    double last = -1e9;
    for (double v : ticks(a, shown(a.id))) {
        const double p = s.map(v);
        const QString label = format(a, v);
        if (a.vertical) { // with no line or ticks
            if (p < plot_.top() - 1 || p > plot_.bottom() + 1) continue;
            list.push_back(Text { label, t.labels, color, QPointF(r.right() - gl_tick - 3, p), Qt::AlignRight | Qt::AlignVCenter });
        } else {
            const double w = fm.horizontalAdvance(label), y = a.opposite ? r.bottom() : r.top(), out = a.opposite ? -1 : 1;
            if (p < plot_.left() - 1 || p > plot_.right() + 1) continue;
            list.push_back(Shape { Shape::Line, QPointF(p, y), QPointF(p, y + out * gl_tick), a.color, QColor(), 1, {} });
            if (p - w / 2 < last + 4) continue; // no room for it
            last = p + w / 2;
            list.push_back(Text { label, t.labels, color, QPointF(p, y + out * (gl_tick + 1)), Qt::AlignHCenter | (a.opposite ? Qt::AlignBottom : Qt::AlignTop) });
        }
    }
    if (a.vertical) {
        list.push_back(Text { a.name, t.labels, color, QPointF(r.left(), r.center().y()), Qt::AlignHCenter | Qt::AlignTop, -90 });
    } else {
        const double y = a.opposite ? r.bottom() : r.top();
        list.push_back(Shape { Shape::Line, QPointF(r.left(), y), QPointF(r.right(), y), a.color, QColor(), 1, {} });
        // in the middle, but not off the edge of a narrow chart
        const double half = fm.horizontalAdvance(a.name) / 2;
        const double x = std::max(rect_.left() + half, std::min(rect_.right() - half, r.center().x()));
        list.push_back(Text { a.name, t.labels, color, QPointF(x, a.opposite ? r.top() : r.top() + gl_tick + 1 + fm.height()), Qt::AlignHCenter | Qt::AlignTop });
    }
}

int ChartScene::among(const SeriesSpec &s, int &count) const
{
    int index = count = 0;
    for (const SeriesSpec &o : spec_.series) if (o.type == s.type) { if (o.id == s.id) index = count; count++; }
    return index;
}

ChartScene::Beside ChartScene::beside(const SeriesSpec &s) const
{
    Beside b;
    const double all = std::abs(scale(s.xaxis).scale) * 0.8;
    const int index = spec_.bars == ChartSpec::Grouped ? among(s, b.count) : 0;
    b.wide = all / std::max(1, b.count);
    b.aside = (index + 0.5) * b.wide - all / 2;
    return b;
}

QRectF ChartScene::labelAt(QPointF p, double up, double wide, double high, double aside) const
{
    QRectF r(aside ? p.x() + aside : p.x() - wide / 2, p.y() - up - high, wide, high);
    if (r.top() < plot_.top()) r.moveTop(p.y() + up);
    if (aside && r.right() > plot_.right()) r.moveRight(p.x() - aside);
    r.moveLeft(std::max(plot_.left(), std::min(r.left(), plot_.right() - wide)));
    return r;
}

void ChartScene::drawBars(DrawList &list, const SeriesSpec &s, double opacity) const
{
    const AxisSpec *y = spec_.axis(s.yaxis);
    if (!y) return;
    const bool grouped = spec_.bars == ChartSpec::Grouped;
    const Scale sx = scale(s.xaxis), sy = scale(s.yaxis);
    const auto [w, aside, count] = beside(s);
    const double apart = grouped ? 0 : std::min(1.0, spec_.scale); // so that those on top of each other can be told apart
    const bool shaded = s.shaded && grouped && plot_.height() > 0;
    const QColor color = faded(s.color, grouped ? opacity : std::min(1.0, opacity * 4)), dark = color.darker();
    const auto shade = [&](double y) { // half as bright at the top of the plot, and what is behind shows through at the bottom
        const float p = std::clamp((y - plot_.top()) / plot_.height(), 0.0, 1.0);
        return QColor::fromRgbF(std::lerp(dark.redF(), color.redF(), p), std::lerp(dark.greenF(), color.greenF(), p), std::lerp(dark.blueF(), color.blueF(), p), color.alphaF() * std::lerp(1.0f, 200 / 255.0f, p));
    };
    for (int i = 0; i < s.data->column(s.y)->count(); i++) {
        const Range ends = barEnds(s, i, false);
        if (ends.span() == 0) continue;
        double from = toScale(*y, ends.from), to = toScale(*y, ends.to);
        if (!std::isfinite(to)) continue;
        from = std::isfinite(from) ? sy.map(from) : plot_.bottom();
        to = sy.map(to);
        const double top = std::min(from, to) + apart, bottom = std::max(from, to) - apart;
        // with a gap between them, unless there is hardly room for the bars
        const double wide = std::max(1.0, w - 2 * std::min(1.0, w / (shaded ? 20 : 4))), left = sx.map(i) + aside - wide / 2;
        if (bottom > top) list.push_back(Shape { Shape::Rect, QPointF(left, top), QPointF(left + wide, bottom), shaded ? shade(top) : color, shaded ? shade(bottom) : QColor(), 1, {} });
    }
    if (!s.values || !grouped) return;

    // with as many decimals as there is room for. When there are several bars at each place there may be none
    AxisSpec as = *y;
    const QFontMetricsF fm(spec_.theme.legend);
    const double room = count > 1 ? w : std::abs(sx.scale) - 2;
    const auto widest = [&]() {
        double wide = 0;
        for (const SeriesSpec &o : spec_.series) if (o.type == SeriesSpec::Bar && o.values && o.data) for (double v : o.data->column(o.y)->values()) wide = std::max(wide, fm.horizontalAdvance(value(as, v)));
        return wide;
    };
    while (as.decimals > 0 && widest() > room) as.decimals--;
    if (count > 1 && !s.subject.isEmpty() && as.decimals == 0 && widest() > room) return;
    list.push_back(Clip { rect_ }); // the highest may be above the plot
    for (int i = 0; i < s.data->column(s.y)->count(); i++) {
        if (value(as, (*s.data->column(s.y))[i]) == value(as, 0)) continue; // there is no bar for it to be above
        const double at = sy.map(toScale(*y, barEnds(s, i, false).to));
        if (std::isfinite(at)) list.push_back(Text { value(as, (*s.data->column(s.y))[i]), spec_.theme.legend, s.color,
                                                     QPointF(sx.map(i) + aside, at - 3), Qt::AlignHCenter | Qt::AlignBottom, 0, opacity });
    }
    list.push_back(Clip { plot_ });
}

void ChartScene::drawPie(DrawList &list, const SeriesSpec &s, double opacity) const
{
    const Theme &t = spec_.theme;
    const double h = QFontMetricsF(t.legend).height();
    double low[2] = { -1e9, -1e9 }; // the last label on the right, going down, and on the left, going up
    struct Label { QString name; QPointF from, to; bool right; double y; };
    std::vector<Label> labels;
    for (int i = 0; i < s.data->column(s.y)->count(); i++) {
        const Wedge w = wedge(s, i);
        if (w.sweep <= 0) continue;
        const QPointF r(w.radius, w.radius);
        const QColor color = i < s.colors.size() && s.colors[i].isValid() ? s.colors[i] : QColor(Qt::red);
        Shape slice { Shape::Slice, w.centre - r, w.centre + r, faded(color, opacity), QColor(), 0, {} };
        slice.start = w.start;
        slice.sweep = w.sweep;
        slice.hole = w.radius * gl_hole;
        list.push_back(slice);

        // its name, joined to it by a line, clear of the one before
        const double mid = w.start + w.sweep / 2;
        const QPointF way(std::cos(mid), std::sin(mid)), from = w.centre + way * w.radius, to = w.centre + way * (w.radius * 1.12);
        const bool right = way.x() >= 0;
        double y = right ? std::max(to.y(), low[0] + h) : low[1] > -1e8 ? std::min(to.y(), low[1] - h) : to.y();
        low[right ? 0 : 1] = y;
        labels.push_back({ i < s.data->keys().size() ? s.data->keys()[i] : QString::number(i), from, to, right, y });
    }

    // Those that went beyond the end of the plot push the others back, or they would be over the title. The first
    // to be placed is the furthest from that end
    double top = plot_.top() + h / 2, bottom = plot_.bottom() - h / 2;
    for (auto l = labels.rbegin(); l != labels.rend(); ++l) {
        if (l->right) { l->y = std::min(l->y, bottom); bottom = l->y - h; }
        else { l->y = std::max(l->y, top); top = l->y + h; }
    }
    for (const Label &l : labels) {
        const QPointF end(l.to.x() + (l.right ? 10 : -10), l.y);
        list.push_back(Shape { Shape::Line, l.from, QPointF(l.to.x(), l.y), faded(t.marker, opacity), QColor(), 1, {} });
        list.push_back(Shape { Shape::Line, QPointF(l.to.x(), l.y), end, faded(t.marker, opacity), QColor(), 1, {} });
        list.push_back(Text { l.name, t.legend, t.marker, end + QPointF(l.right ? 4 : -4, 0), (l.right ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter, 0, opacity });
    }
}

// beside each sample, where there is room
void ChartScene::drawValues(DrawList &list, const SeriesSpec &s, double opacity) const
{
    const AxisSpec *y = spec_.axis(s.yaxis);
    if (!y) return;
    const Column &ys = *s.data->column(s.y), &xs = *column(s, s.x, s.xaxis);
    const Range x = shown(s.xaxis);
    const QFontMetricsF fm(spec_.theme.legend);
    const double up = (s.symbol == Symbol::None ? 0 : s.size / 2) + 3;
    auto [first, end] = visibleSamples(xs, x.from, x.to);
    const Scale sx = scale(s.xaxis), sy = scale(s.yaxis);
    const Column &placed = *column(s, s.y, s.yaxis);
    QRectF last;
    int written = 0;
    for (int i = first; i < std::min(end, ys.count()) && written < gl_written; i++) {
        const QPointF p(sx.map(xs[i]), sy.map(placed[i]));
        if (!std::isfinite(p.x()) || !std::isfinite(p.y()) || !plot_.adjusted(-1, -1, 1, 1).contains(p)) continue;
        const double high = labelAt(p, up, 0, fm.height()).top();
        if (last.contains(QRectF(p.x(), high, 0.1, 1)) || last.contains(QRectF(p.x(), high + fm.height() - 1, 0.1, 1))) continue; // however short it is
        const QString text = value(*y, ys[i]);
        const double w = fm.horizontalAdvance(text);
        // above it, or below when that is beyond the plot, as it is for the highest
        const QRectF r = labelAt(p, up, w, fm.height());
        if (r.intersects(last)) continue;
        last = r;
        written++;
        list.push_back(Text { text, spec_.theme.legend, s.color, r.bottomLeft(), Qt::AlignLeft | Qt::AlignBottom, 0, opacity });
    }
}

// a straight line through values, which on a log axis is a curve
void ChartScene::drawFit(DrawList &list, const SeriesSpec &s, const Stats &fit, Range x, QColor color, double width, Dash dash) const
{
    const AxisSpec *ax = spec_.axis(s.xaxis), *ay = spec_.axis(s.yaxis);
    if (!ax || !ay) return;
    const Scale sx = scale(s.xaxis), sy = scale(s.yaxis);
    const int parts = ax->log || ay->log ? 64 : 1;
    QPointF last;
    for (int i = 0; i <= parts; i++) {
        const double at = x.from + x.span() * i / parts;
        const QPointF p(sx.map(at), sy.map(toScale(*ay, fit.intercept + fit.slope * fromScale(*ax, at))));
        if (i && std::isfinite(p.y()) && std::isfinite(last.y())) list.push_back(Shape { Shape::Line, last, p, color, QColor(), width, dash });
        last = p;
    }
}

// How many texts there are in a corner, or before this one
int ChartScene::cornered(Qt::Alignment corner, const MarkerSpec *before) const
{
    int found = 0;
    for (const MarkerSpec &m : spec_.markers) {
        if (&m == before) break;
        if (m.kind == MarkerSpec::Corner && m.corner == corner && (m.series.isEmpty() || opacity(m.series) > 0)) found++;
    }
    return found;
}

QVector<double> ChartScene::levelLabels() const
{
    const double k = spec_.scale;
    const QFontMetricsF fm(spec_.theme.labels);
    QVector<double> down(spec_.markers.size(), 4 * k);
    QHash<QString, QVector<QRectF>> before; // along each axis
    for (int i = 0; i < spec_.markers.size(); i++) {
        const MarkerSpec &m = spec_.markers[i];
        const AxisSpec *a = m.kind == MarkerSpec::Level && !m.label.isEmpty() ? spec_.axis(m.axis) : nullptr;
        if (!a || a->vertical || !(m.series.isEmpty() || opacity(m.series) > 0)) continue;
        QRectF r(scale(a->id).map(toScale(*a, m.at)) + 4 * k, 4 * k, fm.horizontalAdvance(m.label), fm.height());
        while (std::any_of(before[a->id].cbegin(), before[a->id].cend(), [&](const QRectF &b) { return b.intersects(r); })) r.translate(0, fm.height());
        before[a->id] << r;
        down[i] = r.top();
    }
    return down;
}

void ChartScene::drawMarker(DrawList &list, const MarkerSpec &m, double down) const
{
    const Theme &t = spec_.theme;
    const double k = spec_.scale, seen = m.series.isEmpty() ? 1 : opacity(m.series);
    const SeriesSpec *s = series(m.series);
    if (seen <= 0) return;

    if (m.kind == MarkerSpec::Trend && s && trends_.contains(m.id)) {
        drawFit(list, *s, trends_[m.id], shown(s->xaxis), faded(m.color, seen), 2 * k, dash(m.line, 2 * k));
    } else if (m.kind == MarkerSpec::Segments && s) {
        const AxisSpec *x = spec_.axis(s->xaxis), *y = spec_.axis(s->yaxis);
        if (!x || !y) return;
        const Scale sx = scale(x->id), sy = scale(y->id);
        for (const QLineF &l : m.segments) {
            const QPointF a(sx.map(toScale(*x, l.x1())), sy.map(toScale(*y, l.y1()))), b(sx.map(toScale(*x, l.x2())), sy.map(toScale(*y, l.y2())));
            if (std::isfinite(a.x() + a.y() + b.x() + b.y())) list.push_back(Shape { Shape::Line, a, b, faded(m.color, seen), QColor(), m.width * k, {} });
        }
    } else if (m.kind == MarkerSpec::Points && s && s->data) {
        const AxisSpec *x = spec_.axis(s->xaxis), *y = spec_.axis(s->yaxis);
        if (!x || !y) return;
        const bool bar = s->type == SeriesSpec::Bar;
        const Scale sx = scale(x->id), sy = scale(y->id);
        const Column &ys = *s->data->column(s->y);
        const QFontMetricsF fm(t.legend);
        const double r = m.size * k / 2, aside = bar ? beside(*s).aside : 0;
        QVector<QRectF> written;
        const auto fits = [&](const QRectF &at) { // where nothing is written yet
            if (std::any_of(written.constBegin(), written.constEnd(), [&](const QRectF &o) { return o.intersects(at); })) return false;
            written << at;
            return true;
        };
        QFont large(t.labels);
        large.setBold(true);
        large.setPointSizeF(20 * k);
        for (int which = 0; which < m.samples.size(); which++) {
            const int i = m.samples[which];
            if (i < 0 || i >= ys.count()) continue;
            const QPointF p(sx.map(bar ? i : toScale(*x, (*s->data->column(s->x))[i])) + aside, sy.map(toScale(*y, bar ? barEnds(*s, i, false).to : ys[i])));
            if (!std::isfinite(p.x() + p.y()) || !plot_.adjusted(-1, -1, 1, 1).contains(p)) continue;
            if (const QString text = m.texts.value(which); !text.isEmpty()) {
                const double tint = s->tint >= 0 ? (*s->data->column(s->tint))[i] : std::nan("");
                const QColor color = std::isfinite(tint) ? QColor(QRgb(tint)) : m.color;
                if (s->symbol == Symbol::None) { // all of it is in the plot
                    const double half = std::min(QFontMetricsF(large).horizontalAdvance(text), plot_.width()) / 2;
                    list.push_back(Text { text, large, color, QPointF(std::clamp(p.x(), plot_.left() + half, plot_.right() - half), p.y()), Qt::AlignCenter, 0, seen });
                }
                else { // above it and to the right, or the other way where there is no room
                    const QStringList lines = text.split('\n');
                    const QFontMetricsF metrics(t.labels);
                    double wide = 0;
                    for (const QString &line : lines) wide = std::max(wide, metrics.horizontalAdvance(line));
                    const double away = s->size / 2 + 2;
                    const QRectF at = labelAt(p, away, wide, lines.size() * metrics.height(), away);
                    if (fits(at)) {
                        for (int n = 0; n < lines.size(); n++) list.push_back(Text { lines[n], t.labels, color, at.topLeft() + QPointF(0, n * metrics.height()), Qt::AlignLeft | Qt::AlignTop, 0, seen });
                    }
                }
            }
            if (m.size <= 0) continue;
            list.push_back(Shape { s->symbol == Symbol::Square ? Shape::Rect : Shape::Ellipse, p - QPointF(r, r), p + QPointF(r, r), faded(m.color, seen), QColor(), 1, {} });
            if (!m.values) continue;
            // above it, or below where that is beyond the plot
            AxisSpec as = *y; // with no more decimals than tell it from the others
            const double large = std::abs(ys[i]);
            as.decimals = std::min(as.decimals, large >= 100 ? 0 : large >= 10 ? 1 : large >= 1 ? 2 : 3);
            const QString text = value(as, ys[i]);
            const QRectF at = labelAt(p, r + 2, fm.horizontalAdvance(text), fm.height());
            if (!fits(at)) continue;
            list.push_back(Text { text, t.legend, s->color, at.bottomLeft(), Qt::AlignLeft | Qt::AlignBottom, 0, seen });
        }
    } else if (m.kind == MarkerSpec::Corner) {
        const bool right = m.corner & Qt::AlignRight, bottom = m.corner & Qt::AlignBottom;
        // clear of what a selection writes along the bottom
        const double line = QFontMetricsF(t.legend).height(), in = 6 * k, from = in + (bottom && selection_ ? line : 0)
                     + line * (bottom ? cornered(m.corner) - cornered(m.corner, &m) - 1 : cornered(m.corner, &m)); // the first is highest
        list.push_back(Text { m.label, t.legend, m.color, QPointF(right ? plot_.right() - in : plot_.left() + in, bottom ? plot_.bottom() - from : plot_.top() + from), m.corner, 0, seen });
    } else if (m.kind == MarkerSpec::Level) {
        const AxisSpec *a = spec_.axis(m.axis);
        const double p = a ? scale(a->id).map(toScale(*a, m.at)) : std::nan("");
        if (!std::isfinite(p)) return;
        list.push_back(Shape { Shape::Line, a->vertical ? QPointF(plot_.left(), p) : QPointF(p, plot_.top()), a->vertical ? QPointF(plot_.right(), p) : QPointF(p, plot_.bottom()),
                               faded(m.color, seen), QColor(), k, dash(m.line, k) });
        list.push_back(Text { m.label, t.labels, m.text.isValid() ? m.text : m.color, a->vertical ? QPointF(plot_.left() + 4 * k, p - 4 * k) : QPointF(p + 4 * k, plot_.top() + down),
                              Qt::AlignLeft | (a->vertical ? Qt::AlignBottom : Qt::AlignTop), 0, seen });
    }
}

Curve ChartScene::line(const SeriesSpec &s) const
{
    const Column::Handle x = column(s, s.x, s.xaxis), y = column(s, s.y, s.yaxis);
    const auto stepped = s.steps ? steps_.constFind({ x.get(), y.get() }) : steps_.constEnd();
    Curve c;
    c.x = s.drawn ? column(s.drawn, 0, s.xaxis) : stepped == steps_.constEnd() ? x : stepped->x;
    c.y = s.drawn ? column(s.drawn, 1, s.yaxis) : stepped == steps_.constEnd() ? y : stepped->y;
    c.sx = scale(s.xaxis);
    c.sy = scale(s.yaxis);
    c.clip = plot_;
    c.width = s.width > 0 ? s.width : spec_.theme.lineWidth;
    c.dash = dash(s.line, c.width);
    return c;
}

void ChartScene::drawSeries(DrawList &list, const SeriesSpec &s, double opacity) const
{
    if (!s.data || opacity <= 0) return;
    if (s.type == SeriesSpec::Bar) { drawBars(list, s, opacity); return; }
    if (s.type == SeriesSpec::Pie) { drawPie(list, s, opacity); return; }

    // what is not selected here, or not in the stretch that is in another chart, is grey
    const bool theirs = byLink() && timed(s), apart = theirs && s.type == SeriesSpec::Scatter;
    const bool grey = byLink() ? theirs && (apart || inTime(s)) : selecting();
    const QRectF chosen = !grey ? QRectF() : apart ? gl_nowhere : theirs ? stretch(s, *linked_.stretch) : selection().normalized();
    const Column::Handle x = column(s, s.x, s.xaxis), y = column(s, s.y, s.yaxis);
    auto symbols = [&]() {
        if (s.symbol == Symbol::None) return;
        Points p;
        p.x = x;
        p.y = y;
        if (s.tint >= 0 && s.type != SeriesSpec::Area) p.colors = s.data->column(s.tint);
        p.sx = scale(s.xaxis);
        p.sy = scale(s.yaxis);
        p.clip = plot_;
        p.symbol = s.symbol;
        p.size = s.size;
        p.color = faded(s.color, s.opacity);
        p.opacity = opacity;
        p.selecting = grey;
        p.selection = chosen;
        p.unselected = spec_.theme.unselected;
        list.push_back(p);
        const Dataset::Handle in = apart ? chosen_.value(s.id) : nullptr;
        if (!in) return;
        p.x = in->column(0);
        p.y = in->column(1);
        p.colors = in->column(2);
        p.selecting = false;
        list.push_back(p);
    };
    Curve c = line(s);
    c.opacity = opacity;
    c.color = s.type == SeriesSpec::Area ? s.color : faded(s.color, s.opacity);
    c.selecting = grey;
    c.from = chosen.left();
    c.to = chosen.right();
    c.unselected = spec_.theme.unselected;
    if (s.type == SeriesSpec::Area) {
        Curve f = c;
        f.fill = true;
        const QColor under = s.under.isValid() ? s.under : s.color;
        f.color = faded(under, s.fill);
        const AxisSpec *a = spec_.axis(s.yaxis);
        if (s.low >= 0) f.low = column(s, s.low, s.yaxis);
        else {
            if (s.fades) f.bottom = faded(under, s.fill * 0.15);
            f.base = a && a->log ? plot_.bottom() : f.sy.map(s.base);
        }
        if (s.tint < 0) list.push_back(f);
        else { // a piece for each run of one colour, which all have the same samples
            const Column &tints = *s.data->column(s.tint), &xs = *x;
            const int n = std::min(tints.count(), xs.count());
            auto same = [&](int i, int k) { return tints[i] == tints[k] || (!std::isfinite(tints[i]) && !std::isfinite(tints[k])); };
            for (int i = 0, to; i < n; i = to) {
                for (to = i + 1; to < n && same(i, to); to++) {}
                Curve piece = f;
                // it goes on to where the next begins
                const double left = f.sx.map(xs[i]), right = f.sx.map(xs[std::min(to, n - 1)]);
                piece.clip = QRectF(QPointF(std::max(left, plot_.left()), plot_.top()), QPointF(std::min(right, plot_.right()), plot_.bottom()));
                if (!(piece.clip.width() > 0)) continue;
                if (std::isfinite(tints[i])) {
                    const QColor tint = QColor(QRgb(tints[i]));
                    piece.color = faded(tint, s.fill);
                    if (s.fades) piece.bottom = faded(tint, s.fill * 0.15);
                }
                list.push_back(piece);
            }
        }
    }
    // what a line joins is drawn over it, and what it only decorates is too
    if (s.line != Qt::NoPen) {
        if (s.type == SeriesSpec::Scatter) c.selecting = false; // it is not in order, so has no part that is outside
        list.push_back(c);
    }
    symbols();
    if (s.values) drawValues(list, s, opacity);
}

void ChartScene::drawSelection(DrawList &list) const
{
    const AxisSpec *x = xAxis();
    if (!selection_ || !x || byLink()) return;
    const Theme &t = spec_.theme;
    const QRectF r = selection().normalized();
    list.push_back(Shape { Shape::Rect, r.topLeft(), r.bottomRight(), faded(t.marker, 0.07), QColor(), 1, {} });

    double line = plot_.top() + 4 + cornered(Qt::AlignLeft | Qt::AlignTop) * QFontMetricsF(t.legend).height();
    bool first = true;
    for (const SeriesSpec &s : spec_.series) {
        if (!visible(s)) continue;
        const Stats k = stats(s.id);
        if (k.count < 2) continue;
        const Scale sx = scale(s.xaxis), sy = scale(s.yaxis);
        const AxisSpec &y = *spec_.axis(s.yaxis);
        const double left = sx.map(toScale(*x, k.minx)), right = sx.map(toScale(*x, k.maxx));

        // the trend: across the chart for a scatter, and only in the selection for a line
        const Range ends = scatter() ? shown(s.xaxis) : Range { toScale(*x, k.minx), toScale(*x, k.maxx) };
        drawFit(list, s, k, ends, scatter() ? s.color : t.marker, 1, {});

        if (scatter()) {
            const QFontMetricsF fm(t.labels);
            list.push_back(Text { QString("y = %1 x + %2   r² = %3   see = %4").arg(k.slope, 0, 'f', 3).arg(k.intercept, 0, 'f', 3).arg(k.r2, 0, 'f', 3).arg(k.see, 0, 'f', 3),
                                  t.labels, s.color, QPointF(plot_.left() + 6, line), Qt::AlignLeft | Qt::AlignTop });
            line += fm.height();
            for (double v : { k.miny, k.meany, k.maxy })
                list.push_back(Text { value(y, v), t.labels, s.color, QPointF(plot_.left() + 4, sy.map(toScale(y, v))), Qt::AlignLeft | Qt::AlignVCenter });
        }
        if (!first) continue;
        first = false;
        const double low = plot_.bottom() - 3;
        if (!lane_ || last_) {
            list.push_back(Text { value(*x, k.minx), t.labels, t.marker, QPointF(left, low), Qt::AlignRight | Qt::AlignBottom });
            list.push_back(Text { value(*x, k.maxx), t.labels, t.marker, QPointF(right, low), Qt::AlignLeft | Qt::AlignBottom });
        }
        if (lane_ && !first_) continue;
        // in rows it is of all of it, in the one where it starts
        if (run_ && !whole().contains(run_->from)) continue;
        const double across = k.maxx - k.minx;
        const QString middle = scatter() ? value(*x, k.meanx) : x->kind == AxisSpec::Date ? tr("%1 days").arg(std::lround(across)) : value(*x, across);
        list.push_back(Text { middle, t.labels, t.marker, QPointF(scatter() ? sx.map(toScale(*x, k.meanx)) : r.center().x(), scatter() ? low : plot_.top() + 3),
                              Qt::AlignHCenter | (scatter() ? Qt::AlignBottom : Qt::AlignTop) });
    }
}

void ChartScene::draw(DrawList &list) const
{
    if (rect_.isEmpty()) return;
    const Theme &t = spec_.theme;
    list.push_back(Clip { rect_ });
    list.push_back(Shape { Shape::Rect, rect_.topLeft(), rect_.bottomRight(), t.background, QColor(), 1, {} });
    const QString title = spec_.title.isEmpty() || spec_.panel.isEmpty() ? spec_.title + spec_.panel : spec_.title + ", " + spec_.panel;
    if (!title.isEmpty()) list.push_back(Text { title, t.legend, t.text, QPointF(rect_.center().x(), rect_.top() + gl_margin), Qt::AlignHCenter | Qt::AlignTop });

    list.push_back(Clip { plot_ });
    for (const BandSpec &b : spec_.bands) {
        const AxisSpec *a = spec_.axis(b.axis);
        if (!a) continue;
        const Scale s = scale(a->id);
        const Range r = shown(a->id);
        auto end = [&](double v) { const double at = toScale(*a, v); return s.map(std::clamp(std::isnan(at) ? r.from : at, r.from, r.to)); }; // on a log axis, 0 has no place
        const double low = end(b.from), high = end(b.to);
        if (low == high) continue;
        QPointF from = a->vertical ? QPointF(plot_.left(), high) : QPointF(low, plot_.top());
        QPointF to = a->vertical ? QPointF(plot_.right(), low) : QPointF(high, plot_.bottom());
        if (const AxisSpec *o = b.along.isEmpty() ? nullptr : spec_.axis(b.along)) {
            const Scale so = scale(o->id);
            const Range ro = shown(o->id);
            auto within = [&](double v) { const double at = toScale(*o, v); return so.map(std::clamp(std::isnan(at) ? ro.from : at, ro.from, ro.to)); };
            const double start = within(b.start), stop = within(b.stop);
            if (start == stop) continue;
            if (a->vertical) { from.setX(start); to.setX(stop); }
            else { from.setY(stop); to.setY(start); }
        }
        if (b.color.isValid()) list.push_back(Shape { Shape::Rect, from, to, b.color, QColor(), 1, {} });
        const QFontMetricsF fm(t.labels);
        if (b.text.isValid()) {
            QFont large(t.labels);
            large.setBold(true);
            large.setPointSizeF(20 * spec_.scale);
            if (QFontMetricsF(large).capHeight() < to.y() - from.y()) list.push_back(Text { b.label, large, b.text, (from + to) / 2, Qt::AlignCenter });
        } else if (a->vertical) list.push_back(Text { b.label, t.labels, faded(t.text, 0.6), QPointF(to.x() - 4, (from.y() + to.y()) / 2), Qt::AlignRight | Qt::AlignVCenter });
        else if (fm.horizontalAdvance(b.label) + 4 < to.x() - from.x()) // or there is no room for it
            list.push_back(Text { b.label, t.labels, faded(t.text, 0.6), QPointF((from.x() + to.x()) / 2, plot_.top() + 4), Qt::AlignHCenter | Qt::AlignTop });
    }
    // the grid is that of the y axis that is seen, and of the x axis of a scatter chart
    for (const AxisSpec &a : spec_.axes) {
        if (pie() || !seen(a) || a.kind == AxisSpec::Category || (!a.vertical && !scatter())) continue;
        const Scale s = scale(a.id);
        for (double v : ticks(a, shown(a.id))) {
            const double p = s.map(v);
            list.push_back(a.vertical ? Shape { Shape::Line, QPointF(plot_.left(), p), QPointF(plot_.right(), p), t.grid, QColor(), 1, {} }
                                      : Shape { Shape::Line, QPointF(p, plot_.top()), QPointF(p, plot_.bottom()), t.grid, QColor(), 1, {} });
        }
    }
    if (pie()) list.push_back(Clip { rect_ }); // the names may need more room
    for (const Leaving &l : leaving_) if (spec_.bars == ChartSpec::Grouped || l.series.type != SeriesSpec::Bar) drawSeries(list, l.series, l.opacity.now());
    // lines are over the bars, whichever comes first
    for (const SeriesSpec &s : spec_.series) if (s.type == SeriesSpec::Bar) drawSeries(list, greyed(s), opacity(s.id));
    for (const SeriesSpec &s : spec_.series) if (s.type != SeriesSpec::Bar && !forward(s)) drawSeries(list, greyed(s), opacity(s.id));
    for (const SeriesSpec &s : spec_.series) if (s.type != SeriesSpec::Bar && forward(s)) drawSeries(list, s, opacity(s.id));
    for (const SeriesSpec &s : above_) drawSeries(list, s, 1);
    const QVector<double> down = levelLabels();
    for (int i = 0; i < spec_.markers.size(); i++) drawMarker(list, spec_.markers[i], down[i]);
    drawSelection(list);

    list.push_back(Clip { rect_ });
    if (!pie()) for (const AxisSpec &a : spec_.axes) if (seen(a)) drawAxis(list, a);
    drawBar(list);
    drawStrip(list);
    drawSpread(list); // not over it all, as there are no curves there
    drawNames(list);
    list.push_back(Clip {});
}

void ChartScene::drawNames(DrawList &list) const
{
    const Theme &t = spec_.theme;
    const QFontMetricsF fm(t.legend);
    for (const Name &n : names_) {
        if (n.rect.isEmpty()) continue; // there was no room for it
        if (!n.note.isEmpty()) { list.push_back(Text { fm.elidedText(n.note, Qt::ElideRight, n.rect.width() + 1), t.legend, n.color, n.text, Qt::AlignLeft | Qt::AlignTop }); continue; }
        const bool hides = off(n);
        const QString name = fm.elidedText(n.name, Qt::ElideRight, (beside_ ? n.rect.right() : n.value.x() - 6) - n.text.x() + 1);
        list.push_back(Text { name, t.legend, hides ? QColor(Qt::gray) : t.text, n.text, Qt::AlignLeft | Qt::AlignTop });
        if (n.all.isEmpty()) continue;
        // the eye has the color of the curve, and a line through it when that is hidden
        const QColor color = hides ? QColor(Qt::gray) : n.color;
        const QPointF c(n.eye.center());
        const double w = n.eye.width() / 2 - 1;
        const auto oval = [&](double rx, double ry, const QColor &fill) { list.push_back(Shape { Shape::Ellipse, c - QPointF(rx, ry), c + QPointF(rx, ry), fill, QColor(), 1, {} }); };
        oval(w, w * 0.62, color);
        oval(w * 0.42, w * 0.42, t.background);
        if (hides) list.push_back(Shape { Shape::Line, c + QPointF(-w, w * 0.8), c + QPointF(w, -w * 0.8), color, QColor(), 1.5, {} });
        // joined to a curve that ends somewhere else
        if (const double y = n.text.y() + fm.height() / 2; beside_ && !hides && std::abs(y - n.end) > 2)
            list.push_back(Shape { Shape::Line, QPointF(plot_.right() + 2, n.end), QPointF(n.rect.left() - 2, y), color, QColor(), 1, {} });
    }
}

bool ChartScene::forward(const SeriesSpec &s) const
{
    if (over_ >= 0 && !overEye_) return names_[over_].all.contains(s.id);
    return s.id == front_;
}

// the others, while a name is pointed at
SeriesSpec ChartScene::greyed(const SeriesSpec &s) const
{
    if (along_.isEmpty() && (!named() || forward(s))) return s; // over an axis, what is beyond the pointer is drawn again in its color
    SeriesSpec grey = s;
    grey.color = spec_.theme.grid;
    for (QColor &c : grey.colors) c = spec_.theme.grid;
    grey.under = QColor();
    grey.tint = -1;
    grey.values = false;
    return grey;
}

// time or distance along a line, or the number of points. Durations are not time that was spent
bool ChartScene::spreads(const AxisSpec &a) const
{
    const AxisSpec *x = xAxis();
    return x && (scatter() || (a.vertical && ends() && !x->log && inFront()));
}

// How much of what is seen of a series is at each value. The bins are round numbers wide, as whole watts in bins of 2.3
// are two in one and three in the next. Worked out once for what is seen, and not each time the pointer moves
const ChartScene::Spread &ChartScene::spread(const AxisSpec &a, const SeriesSpec &s, double least) const
{
    const Range along = shown(s.xaxis), of = shown(a.id), other = scatter() ? shown(s.yaxis) : Range();
    if (Spread &had = spread_; had.data == s.data && had.axis == a.id && had.series == s.id && had.along == along && had.of == of && had.other == other && had.least == least) return had;
    spread_ = Spread { s.data, a.id, s.id, along, of, other, least };
    Spread &k = spread_;
    spreadsMade_++;
    if (!s.data) return k;
    k.wide = niceStep(least * 0.999, 1, false);
    k.first = std::floor(of.from / k.wide) * k.wide;
    k.bins.assign(size_t(std::ceil((of.to - k.first) / k.wide)) + 1, 0);

    const Column &xs = *column(s, s.x, s.xaxis), &ys = *column(s, s.y, s.yaxis), &vs = a.vertical ? ys : xs;
    const auto [first, end] = scatter() ? std::pair(0, xs.count()) : visibleSamples(xs, along.from, along.to);
    const int last = std::min(end, ys.count()) - 1;
    for (int i = first; i <= last; i++) {
        const double x = xs[i], v = vs[i];
        if (!std::isfinite(v) || !std::isfinite(x) || x < along.from || x > along.to) continue;
        if (scatter() && !(ys[i] >= other.from && ys[i] <= other.to)) continue;
        double much = 1;
        if (!scatter()) {
            const double before = i > first ? x - xs[i - 1] : 1;
            much = i < last ? xs[i + 1] - x : before;
            if (i > first && !(much <= 10 * before)) much = before; // it was not recording
            if (i > first + 1 && before > 10 * (xs[i - 1] - xs[i - 2]) && i == last) much = 0; // one on its own after a stop
        }
        k.above.push_back({ v, much });
        if (const double bin = std::floor((v - k.first) / k.wide + 1e-9); bin >= 0 && bin < double(k.bins.size())) k.bins[size_t(bin)] += much;
    }
    // from the highest down, how much there is from there up
    std::sort(k.above.begin(), k.above.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    double sum = 0;
    for (auto &one : k.above) one.second = sum += one.second;
    return k;
}

// of the series that this axis is for
QString ChartScene::beyond() const
{
    const AxisSpec *a = along_.isEmpty() ? nullptr : spec_.axis(along_), *x = xAxis();
    const SeriesSpec *front = inFront();
    if (!a || !front) return QString();
    const double at = scale(a->id).invert(a->vertical ? pointer_.y() : pointer_.x());
    const Spread &k = spread(*a, *front, 4 * grain_ / std::abs(scale(a->id).scale));
    const double total = k.above.empty() ? 0 : k.above.back().second;
    if (total <= 0) return QString();
    const auto end = std::partition_point(k.above.begin(), k.above.end(), [at](const auto &one) { return one.first > at; });
    const double much = end == k.above.begin() ? 0 : std::prev(end)->second;
    const QString share = number(much / total * 100, 0), level = value(*a, fromScale(*a, at));
    if (scatter() || x->kind == AxisSpec::Time) return tr("%1 above %2, %3%").arg(scatter() ? number(much, 0) : value(*x, much), level, share);
    if (x->kind == AxisSpec::Date) return tr("%1 days above %2, %3%").arg(number(much, 0), level, share);
    return tr("%1% above %2").arg(share, level);
}

void ChartScene::drawSpread(DrawList &list) const
{
    const AxisSpec *a = along_.isEmpty() ? nullptr : spec_.axis(along_);
    const SeriesSpec *front = inFront();
    if (!a || !front) return;
    const Theme &t = spec_.theme;
    const QRectF r = axes_[along_].rect;
    list.push_back(Shape { Shape::Rect, r.topLeft(), r.bottomRight(), faded(t.marker, 0.2), QColor(), 1, {} });

    // the parts beyond the pointer, in color
    const double level = a->vertical ? pointer_.y() : pointer_.x();
    QRectF part = plot_;
    if (a->vertical) part.setBottom(std::clamp(level, plot_.top(), plot_.bottom())); else part.setLeft(std::clamp(level, plot_.left(), plot_.right()));
    const size_t from = list.size();
    SeriesSpec lit = *front;
    lit.values = false;
    drawSeries(list, lit, opacity(front->id));
    for (size_t i = from; i < list.size(); i++) {
        if (Curve *c = std::get_if<Curve>(&list[i])) c->clip = c->clip.intersected(part);
        else if (Points *p = std::get_if<Points>(&list[i])) p->clip = p->clip.intersected(part);
    }

    list.push_back(Clip { plot_ });
    const Scale along = scale(a->id);
    const double deep = (a->vertical ? plot_.width() : plot_.height()) * 0.25;
    const Spread &k = spread(*a, *front, 4 * grain_ / std::abs(along.scale));
    const double most = k.bins.empty() ? 0 : *std::max_element(k.bins.begin(), k.bins.end());
    for (size_t i = 0; i < k.bins.size() && most > 0; i++) {
        const double tall = k.bins[i] / most * deep, from = along.map(k.first + double(i) * k.wide), to = along.map(k.first + double(i + 1) * k.wide);
        if (tall <= 0) continue;
        const QRectF bar = (a->vertical ? QRectF(QPointF(plot_.left(), from), QPointF(plot_.left() + tall, to)) : QRectF(QPointF(from, plot_.bottom() - tall), QPointF(to, plot_.bottom()))).normalized();
        const bool past = a->vertical ? bar.center().y() < level : bar.center().x() > level;
        list.push_back(Shape { Shape::Rect, bar.topLeft(), bar.bottomRight(), faded(past ? front->color : t.marker, past ? 0.7 : 0.25), QColor(), 1, {} });
    }
    list.push_back(a->vertical ? Shape { Shape::Line, QPointF(plot_.left(), level), QPointF(plot_.right(), level), a->color, QColor(), 1, {} }
                               : Shape { Shape::Line, QPointF(level, plot_.top()), QPointF(level, plot_.bottom()), a->color, QColor(), 1, {} });

    // and how much that is, on the side of the line where there is room
    const QString text = beyond();
    const double w = boxed(text, t.legend, 4), h = QFontMetricsF(t.legend).height();
    QPointF at = a->vertical ? QPointF(plot_.center().x() - w / 2, level - h - 3) : QPointF(level + 5, plot_.top() + 3);
    if (at.y() < plot_.top()) at.setY(level + 3);
    if (at.x() + w > plot_.right()) at.setX(level - w - 5);
    box(list, text, t.legend, t.text, t.background, at + QPointF(w, h) / 2, 4);
    list.push_back(Clip { rect_ });
}

// Where the pointer is in another chart
void ChartScene::drawLinked(DrawList &list) const
{
    if (inside_) return;
    const Theme &t = spec_.theme;
    list.push_back(Clip { plot_ });
    if (const std::optional<QPointF> p = pointedAt())
        list.push_back(Shape { Shape::Line, QPointF(p->x(), plot_.top()), QPointF(p->x(), plot_.bottom()), t.marker, QColor(), 1, {} });
    // which on a scatter is a dot for each series
    if (linked_.moment && scatter()) for (const SeriesSpec &s : spec_.series) {
        const int i = visible(s) ? sampleAt(s, *linked_.moment) : -1;
        if (i < 0) continue;
        dot(list, position(s.id, i), t.background, 1.6);
        dot(list, position(s.id, i), t.text);
    }
    list.push_back(Clip {});
}

void ChartScene::dot(DrawList &list, QPointF p, const QColor &color, double by) const
{
    const QPointF half = QPointF(1, 1) * (gl_marker / 2 * spec_.scale * by);
    list.push_back(Shape { Shape::Ellipse, p - half, p + half, color, QColor(), 1, {} });
}

void ChartScene::drawOverlay(DrawList &list) const
{
    if (rect_.isEmpty()) return;
    const Theme &t = spec_.theme;
    list.push_back(Clip { rect_ });
    for (int i = 0; i < names_.size(); i++) {
        const Name &n = names_[i];
        if (!n.note.isEmpty() || n.rect.isEmpty()) continue;
        if (i == over_) {
            const QRectF r = overEye_ ? n.eye : n.rect;
            list.push_back(Shape { Shape::Rect, r.topLeft(), r.bottomRight(), faded(t.marker, 0.2), QColor(), 1, {} });
        }
        const QStringList under = beside_ && under_ ? more(n) : QStringList();
        QStringList lines(said(n));
        if (!under.isEmpty()) lines = QStringList(lines[0].left(lines[0].indexOf(" ("))) + under;
        const QFontMetricsF fm(t.legend);
        for (int k = 0; k < lines.size(); k++)
            list.push_back(Text { beside_ ? fm.elidedText(lines[k], Qt::ElideRight, n.rect.right() - n.value.x() + 1) : lines[k], t.legend, t.text, n.value + QPointF(0, k * fm.height()), Qt::AlignLeft | Qt::AlignTop });
    }
    if (pin_ && xAxis()) {
        const double x = scale(xAxis()->id).map(*pin_);
        if (x >= plot_.left() && x <= plot_.right()) {
            list.push_back(Shape { Shape::Line, QPointF(x, plot_.top()), QPointF(x, plot_.bottom()), t.text, QColor(), 1, dash(Qt::DashLine, 1) });
            for (const SeriesSpec &s : spec_.series) if (const int i = s.data && visible(s) ? nearTo(s, *pin_) : -1; i >= 0) {
                if (const QPointF p = position(s.id, i); plot_.contains(p)) dot(list, p, s.color);
            }
            const QString v = lane_ && !first_ ? QString() : value(*xAxis(), fromScale(*xAxis(), *pin_));
            const double half = boxed(v, t.labels, 3) / 2, at = std::clamp(x, plot_.left() + half, std::max(plot_.left() + half, plot_.right() - half));
            if (!v.isEmpty()) box(list, v, t.labels, t.background, t.text, QPointF(at, plot_.top() + QFontMetricsF(t.labels).height() / 2), 3);
        }
    }
    for (const auto &b : buttons()) if (inside_ && b.second.contains(pointer_)) list.push_back(Shape { Shape::Rect, b.second.topLeft(), b.second.bottomRight(), faded(t.marker, 0.25), QColor(), 1, {} });
    if (inside_ && !bars() && !pie() && (plot_.contains(pointer_) || !along_.isEmpty())) {
        // where the pointer is, on the axes that are seen
        for (const AxisSpec &a : spec_.axes) {
            if (a.vertical && !seen(a)) continue;
            const QRectF r = axes_[a.id].rect;
            if (a.vertical) {
                const QString v = value(a, fromScale(a, scale(a.id).invert(pointer_.y())));
                box(list, v, t.labels, t.marker, t.background, QPointF(r.right() - gl_tick - 1 - boxed(v, t.labels, 2) / 2, pointer_.y()), 2);
            } else if (plot_.contains(pointer_) && !bare()) {
                const double at = fromScale(a, scale(a.id).invert(pointer_.x()));
                QString v = a.kind == AxisSpec::Category ? category(a, int(std::lround(at))) : value(a, at);
                if (pin_) v += " (" + difference(a, at - fromScale(a, *pin_)) + ")";
                box(list, v, t.labels, t.marker, t.background, QPointF(pointer_.x(), plot_.bottom() - 3 - QFontMetricsF(t.labels).height() / 2), 2);
            }
        }
    }
    // the share is in the middle and the name above
    if (pie()) if (const SeriesSpec *s = series(pick_.series); s && s->data) {
        const Wedge w = wedge(*s, pick_.sample);
        QFont large = t.legend;
        large.setPointSizeF(std::min(large.pointSizeF() * 3, large.pointSizeF() * w.radius * gl_hole * 0.6 / QFontMetricsF(large).height()));
        list.push_back(Text { number(std::round(w.sweep / (2 * M_PI) * 100), 0) + "%", large, s->color, wedge(*s, s->data->column(s->y)->count()).centre, Qt::AlignHCenter | Qt::AlignVCenter });
        list.push_back(Text { pick_.sample < s->data->keys().size() ? s->data->keys()[pick_.sample] : QString(), t.legend, t.marker, QPointF(plot_.center().x(), plot_.top()), Qt::AlignHCenter | Qt::AlignTop });
    }
    drawLinked(list);
    list.push_back(Clip { plot_ });
    if (!pie()) for (auto i = hovered_.constBegin(); i != hovered_.constEnd(); ++i) {
        const SeriesSpec *s = series(i.key());
        if (!s || s->type == SeriesSpec::Bar || (s->type == SeriesSpec::Line && s->line == Qt::NoPen && s->symbol == Symbol::None)) continue; // or only what is written there
        dot(list, position(i.key(), i.value()), t.text);
    }
    list.push_back(Clip {});
}

}
