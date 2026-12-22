// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartScene.h"

#include <QFontMetricsF>
#include <algorithm>
#include <cmath>

namespace ChartEngine {

namespace {

constexpr double gl_fast = 150, gl_slow = 250;          // ms, of a fade and of a move
constexpr double gl_near = 10;                          // pixels, to find a point
constexpr double gl_margin = 6, gl_tick = 5, gl_marker = 7;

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
    case Qt::DotLine: return { width, 2 * width };
    case Qt::DashDotLine: case Qt::DashDotDotLine: return { 4 * width, 4 * width }; // (M3)
    default: return {};
    }
}

QColor faded(QColor c, double by) { c.setAlphaF(c.alphaF() * by); return c; }

double part(const Range &full, double v) { return full.span() ? (v - full.from) / full.span() : 0; }
double at(const Range &full, double p) { return full.from + p * full.span(); }

}

bool Moving::advance(double ms)
{
    if (now_ == to_) return false;
    at_ += ms;
    const double t = ms_ > 0 ? std::min(1.0, at_ / ms_) : 1, left = 1 - t;
    now_ = t >= 1 ? to_ : from_ + (to_ - from_) * (1 - left * left * left); // slows as it arrives
    return now_ != to_;
}

const SeriesSpec *ChartScene::series(const QString &id) const
{
    for (const SeriesSpec &s : spec_.series) if (s.id == id) return &s;
    return nullptr;
}

const AxisSpec *ChartScene::xAxis() const
{
    for (const AxisSpec &a : spec_.axes) if (!a.vertical) return &a;
    return nullptr;
}

bool ChartScene::scatter() const { return !spec_.series.isEmpty() && spec_.series[0].type == SeriesSpec::Scatter; }
bool ChartScene::bars() const { return !spec_.series.isEmpty() && spec_.series[0].type == SeriesSpec::Bar; }

// ---- what is shown -----------------------------------------------------------

void ChartScene::setSpec(const ChartSpec &spec, bool animate)
{
    const bool first = spec_.series.isEmpty();
    const double slow = animate && animated_ && !first ? gl_slow : 0;
    const ChartSpec old = spec_;

    // bars start from the height they are at now
    QHash<QString, QHash<QString, double>> before;
    for (const SeriesSpec &s : old.series)
        if (s.type == SeriesSpec::Bar && s.data)
            for (int i = 0; i < s.data->keys().size(); i++) before[s.id][s.data->keys()[i]] = barValue(s, i);

    spec_ = spec;
    isolated_.clear();
    selection_.reset();
    hovered_.clear();
    pick_ = Pick();
    mouse_ = Idle;
    before_ = before;
    morph_.jump(slow > 0 ? 0 : 1);
    morph_.go(1, slow);

    for (const SeriesSpec &was : old.series) {
        const SeriesSpec *now = series(was.id);
        const bool same = now && now->data == was.data && now->x == was.x && now->y == was.y && now->type == was.type;
        const bool morphs = now && now->type == SeriesSpec::Bar && was.type == SeriesSpec::Bar && now->change == SeriesSpec::Morph;
        if (same || morphs) continue;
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
    fit();
    for (const AxisSpec &a : spec_.axes) {
        AxisState &s = axes_[a.id];
        if (had.contains(a.id) && slow > 0) { s.from.go(s.full.from, slow); s.to.go(s.full.to, slow); }
        else { s.from.jump(s.full.from); s.to.jump(s.full.to); }
    }
    fade();
    for (Moving &m : opacity_) if (slow <= 0) m.jump(m.target());
    moving_ = slow > 0;
    layout();
}

// the full range of each axis
void ChartScene::fit()
{
    for (const AxisSpec &a : spec_.axes) {
        Range r;
        if (!a.from || !a.to) {
            bool any = false;
            auto include = [&](double v) {
                r = any ? Range { std::min(r.from, v), std::max(r.to, v) } : Range { v, v };
                any = true;
            };
            double pad = 0;
            for (const SeriesSpec &s : spec_.series) {
                if (!s.data || (a.vertical ? s.yaxis : s.xaxis) != a.id) continue;
                if (s.type == SeriesSpec::Bar && !a.vertical) {
                    include(-0.5);
                    include(s.data->keys().size() - 0.5);
                    continue;
                }
                const Column &c = *s.data->column(a.vertical ? s.y : s.x);
                include(c.lowest());
                include(c.highest());
                if (a.vertical && s.low >= 0) include(s.data->column(s.low)->lowest());
                if (a.vertical && (s.type == SeriesSpec::Bar || s.type == SeriesSpec::Area)) include(0);
                if (a.vertical || s.type == SeriesSpec::Scatter) pad = 0.05;
            }
            if (!any) r = { 0, 1 };
            if (r.span() == 0) r = { r.from - 1, r.to + 1 };
            const double more = r.span() * pad;
            r = { r.from == 0 ? 0 : r.from - more, r.to == 0 ? 0 : r.to + more };
        }
        if (a.from) r.from = *a.from;
        if (a.to) r.to = *a.to;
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
    plot_.translate(by);
    for (AxisState &a : axes_) a.rect.translate(by);
    for (LegendItem &i : legend_) { i.rect.translate(by); i.valueAt += by.x(); }
    pointer_ += by;
}

void ChartScene::layout()
{
    if (rect_.isEmpty()) return;
    const QFontMetricsF labels(spec_.theme.labels), names(spec_.theme.legend);
    QRectF r = rect_.adjusted(gl_margin, gl_margin, -gl_margin, -gl_margin);
    if (!spec_.title.isEmpty()) r.setTop(r.top() + names.height() + gl_margin);

    // the legend, with room kept for each value so that nothing shifts
    legend_.clear();
    if (spec_.legend != ChartSpec::Nowhere) {
        const double h = names.height() + 6;
        QPointF p = r.topLeft();
        auto add = [&](const QString &id, const QString &name, const QString &widest) {
            const double text = names.horizontalAdvance(name) + 6, w = text + names.horizontalAdvance(widest) + 10;
            if (p.x() > r.left() && p.x() + w > r.right()) p = QPointF(r.left(), p.y() + h + 2);
            legend_ << LegendItem { id, QRectF(p, QSizeF(w, h)), p.x() + text };
            p.rx() += w + 4;
        };
        if (const AxisSpec *x = xAxis()) {
            QString widest = x->kind == AxisSpec::Time ? "00:00:00" : "00000.00";
            if (bars()) for (const QString &k : spec_.series[0].data->keys()) if (names.horizontalAdvance(k) > names.horizontalAdvance(widest)) widest = k;
            add("", x->name, widest);
        }
        for (const SeriesSpec &s : spec_.series) add(s.id, s.name, "00000.00");
        r.setTop(p.y() + h + gl_margin);
    }
    r.setTop(r.top() + labels.height() / 2);

    // the axes that are not vertical, then each vertical one outside the last
    for (const AxisSpec &a : spec_.axes) if (!a.vertical) r.setBottom(r.bottom() - gl_tick - labels.height() - (a.name.isEmpty() ? 0 : labels.height()));
    plot_ = r;
    double left = r.left(), right = r.right();
    QHash<QString, double> widths;
    for (const AxisSpec &a : spec_.axes) {
        if (!a.vertical) continue;
        const Range target = range(a.id);
        double w = 0;
        for (double v : ticks(a, target)) w = std::max(w, labels.horizontalAdvance(format(a, v)));
        // and for the pointer's value, which has more decimals
        for (double v : { target.from, target.to }) w = std::max(w, labels.horizontalAdvance(QString::number(int(v)) + (a.decimals ? "." + QString(a.decimals, '0') : "")));
        w += gl_tick + 4 + (a.name.isEmpty() ? 0 : labels.height());
        widths[a.id] = w;
        if (a.opposite) right -= w; else left += w;
    }
    plot_ = QRectF(QPointF(std::min(left, r.right() - 1), r.top()), QPointF(std::max(right, left + 1), std::max(r.bottom(), r.top() + 1)));
    left = plot_.left();
    right = plot_.right();
    for (const AxisSpec &a : spec_.axes) {
        QRectF &at = axes_[a.id].rect;
        if (!a.vertical) at = QRectF(plot_.left(), plot_.bottom(), plot_.width(), rect_.bottom() - plot_.bottom());
        else if (a.opposite) { at = QRectF(right, plot_.top(), widths[a.id], plot_.height()); right += widths[a.id]; }
        else { left -= widths[a.id]; at = QRectF(left, plot_.top(), widths[a.id], plot_.height()); }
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
QRectF ChartScene::axisRect(const QString &id) const { return axes_.value(id).rect; }
QRectF ChartScene::legendRect(const QString &id) const
{
    for (const LegendItem &i : legend_) if (i.series == id) return i.rect;
    return QRectF();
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
    if (s->type == SeriesSpec::Bar) return QPointF(scale(s->xaxis).map(i), scale(s->yaxis).map(barValue(*s, i)));
    return QPointF(scale(s->xaxis).map((*s->data->column(s->x))[i]), scale(s->yaxis).map((*s->data->column(s->y))[i]));
}

double ChartScene::barValue(const SeriesSpec &s, int i) const
{
    const double v = (*s.data->column(s.y))[i];
    if (morph_.now() >= 1 || s.change != SeriesSpec::Morph) return v;
    return v * morph_.now() + before_.value(s.id).value(s.data->keys()[i], 0) * (1 - morph_.now());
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
    for (Moving &m : opacity_) more |= m.advance(ms);
    for (Leaving &l : leaving_) more |= l.opacity.advance(ms);
    std::erase_if(leaving_, [](const Leaving &l) { return l.opacity.now() <= 0; }); // lets go of the old data
    if (!more) before_.clear();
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
void ChartScene::hover()
{
    hovered_.clear();
    pick_ = Pick();
    if (!inside_ || !plot_.contains(pointer_)) return;
    const AxisSpec *x = xAxis();
    if (!x) return;

    if (bars()) {
        const int i = int(std::floor(scale(x->id).invert(pointer_.x()) + 0.5));
        for (const SeriesSpec &s : spec_.series) if (visible(s) && i >= 0 && i < s.data->keys().size()) hovered_[s.id] = i;

    } else if (scatter()) {
        double best = gl_near * gl_near;
        for (const SeriesSpec &s : spec_.series) {
            if (!visible(s)) continue;
            const Scale sx = scale(s.xaxis), sy = scale(s.yaxis);
            auto xs = s.data->column(s.x)->values(), ys = s.data->column(s.y)->values();
            for (size_t i = 0; i < std::min(xs.size(), ys.size()); i++) {
                const double dx = sx.map(xs[i]) - pointer_.x(), dy = sy.map(ys[i]) - pointer_.y(), d = dx * dx + dy * dy;
                if (d < best) { best = d; pick_ = { s.id, int(i), xs[i], ys[i] }; }
            }
        }
        if (pick_.sample >= 0) hovered_[pick_.series] = pick_.sample;

    } else for (const SeriesSpec &s : spec_.series) { // the nearest of its own samples
        if (!visible(s)) continue;
        const Scale sx = scale(s.xaxis);
        const Column &xs = *s.data->column(s.x), &ys = *s.data->column(s.y);
        const double v = sx.invert(pointer_.x());
        auto [first, end] = visibleSamples(xs, v, v);
        int best = -1;
        for (int i = first; i < end; i++)
            if (best < 0 || std::abs(xs[i] - v) < std::abs(xs[best] - v)) best = i;
        if (best >= 0 && std::isfinite(ys[best]) && std::abs(sx.map(xs[best]) - pointer_.x()) <= gl_near) hovered_[s.id] = best;
    }
}

ChartScene::Redraw ChartScene::move(QPointF p)
{
    pointer_ = p;
    inside_ = true;
    const double most = std::max(plot_.width(), 1.0);

    switch (mouse_) {
    case Pressed:
        if (std::abs(p.x() - pressed_.x()) < 3 && std::abs(p.y() - pressed_.y()) < 3) return Overlay;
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
        hover();
        return Everything;
    }
    case Panning: {
        const double by = (pressed_.x() - p.x()) / most;
        for (const AxisSpec &a : spec_.axes) {
            if (a.vertical && !scatter()) continue;
            const Range was = panStart_[a.id], full = axes_[a.id].full;
            const double d = std::clamp(a.vertical ? was.span() * (p.y() - pressed_.y()) / std::max(plot_.height(), 1.0) : was.span() * by,
                                        full.from - was.from, full.to - was.to);
            axes_[a.id].from.jump(was.from + d);
            axes_[a.id].to.jump(was.to + d);
        }
        hover();
        return Everything;
    }
    case Idle: break;
    }

    // over a vertical axis, only its series are shown
    QString over;
    for (const AxisSpec &a : spec_.axes) if (a.vertical && axes_[a.id].rect.contains(p)) over = a.id;
    underLegend_.clear();
    for (const LegendItem &i : legend_) if (!i.series.isEmpty() && i.rect.contains(p)) underLegend_ = i.series;
    const bool changed = over != isolated_;
    if (changed) { isolated_ = over; fade(); }
    hover();
    return changed ? Everything : Overlay;
}

bool ChartScene::press(QPointF p)
{
    move(p);
    if (!underLegend_.isEmpty()) { setHidden(underLegend_, !hidden(underLegend_)); return true; }
    if (!plot_.contains(p) || bars()) return false;
    mouse_ = Pressed;
    pressed_ = p;
    selectionStart_ = selection_ ? selection().normalized() : QRectF();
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
    click_ = was == Pressed ? pick_ : Pick();
    if (was == Pressed) { // a click. On a point it is for the owner to follow
        if (pick_.sample >= 0) return Overlay;
        if (!selection_) return Overlay;
        selection_.reset();
        return Everything;
    }
    return was == Idle ? Overlay : Everything;
}

ChartScene::Redraw ChartScene::leave()
{
    inside_ = false;
    underLegend_.clear();
    hover();
    if (isolated_.isEmpty()) return Overlay;
    isolated_.clear();
    fade();
    return Everything;
}

std::optional<ChartScene::Redraw> ChartScene::wheel(QPointF p, double steps, bool zoom)
{
    pointer_ = p;
    if (!plot_.contains(p) || bars() || steps == 0) return std::nullopt;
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
    if (!plot_.contains(p)) return Nothing;
    return selection_ && selection().contains(p) ? zoomToSelection() : resetZoom();
}

ChartScene::Redraw ChartScene::zoomTo(const QString &id, Range r, bool animate)
{
    if (!axes_.contains(id)) return Nothing;
    AxisState &a = axes_[id];
    // no closer than a millionth of it, and never past the ends
    const double least = a.full.span() * 1e-6;
    if (r.span() < least) { const double c = (r.from + r.to) / 2; r = { c - least / 2, c + least / 2 }; }
    if (r.span() >= a.full.span()) r = a.full;
    else if (r.from < a.full.from) r = { a.full.from, a.full.from + r.span() };
    else if (r.to > a.full.to) r = { a.full.to - r.span(), a.full.to };
    const double ms = animate ? time(gl_slow) : 0;
    a.from.go(r.from, ms);
    a.to.go(r.to, ms);
    moving_ = true;
    return Everything;
}

ChartScene::Redraw ChartScene::zoomToSelection()
{
    if (!selection_) return Nothing;
    const Selection s = *selection_;
    for (const AxisSpec &a : spec_.axes) {
        if (a.vertical && !scatter()) continue;
        const Range full = axes_[a.id].full, r = a.vertical ? s.y : s.x;
        zoomTo(a.id, { at(full, r.from), at(full, r.to) });
    }
    selection_.reset();
    return Everything;
}

ChartScene::Redraw ChartScene::resetZoom()
{
    for (const AxisSpec &a : spec_.axes) zoomTo(a.id, axes_[a.id].full);
    return Everything;
}

ChartScene::Redraw ChartScene::setHidden(const QString &id, bool hide)
{
    if (hide) hidden_.insert(id); else hidden_.remove(id);
    fade();
    hover();
    return Everything;
}

// ---- values ------------------------------------------------------------------

ChartScene::Stats ChartScene::stats(const QString &id) const
{
    Stats out;
    const SeriesSpec *s = series(id);
    if (!s || !selection_ || s->type == SeriesSpec::Bar) return out;
    const Range fx = axes_[s->xaxis].full, fy = axes_[s->yaxis].full;
    const double x0 = at(fx, selection_->x.from), x1 = at(fx, selection_->x.to), y0 = at(fy, selection_->y.from), y1 = at(fy, selection_->y.to);
    const Column &xc = *s->data->column(s->x), &yc = *s->data->column(s->y);
    const bool box = s->type == SeriesSpec::Scatter;
    auto [first, end] = visibleSamples(xc, x0, x1);

    // about the first point, so that nothing is lost to rounding
    double ox = 0, oy = 0, sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
    for (int i = first; i < std::min(end, yc.count()); i++) {
        const double x = xc[i], y = yc[i];
        if (!std::isfinite(x) || !std::isfinite(y) || x < x0 || x > x1 || (box && (y < y0 || y > y1))) continue;
        if (!out.count++) {
            ox = x; oy = y;
            out.minx = out.maxx = x;
            out.miny = out.maxy = y;
        }
        out.minx = std::min(out.minx, x); out.maxx = std::max(out.maxx, x);
        out.miny = std::min(out.miny, y); out.maxy = std::max(out.maxy, y);
        const double dx = x - ox, dy = y - oy;
        sx += dx; sy += dy; sxx += dx * dx; sxy += dx * dy; syy += dy * dy;
    }
    const double n = out.count;
    if (!out.count) return out;
    out.meanx = ox + sx / n;
    out.meany = oy + sy / n;
    const double vx = sxx - sx * sx / n, vy = syy - sy * sy / n, vxy = sxy - sx * sy / n;
    if (vx > 0) {
        out.slope = vxy / vx;
        out.intercept = out.meany - out.slope * out.meanx;
        out.r2 = vy > 0 ? vxy * vxy / (vx * vy) : 0;
        if (n > 2) out.see = std::sqrt(std::max(0.0, vy - out.slope * vxy) / (n - 2));
    }
    return out;
}

QString ChartScene::value(const AxisSpec &a, double v) const { return a.kind == AxisSpec::Time ? duration(v) : number(v, a.decimals); }

QString ChartScene::readout(const QString &id) const
{
    if (id.isEmpty()) {
        const AxisSpec *x = xAxis();
        if (!x || hovered_.isEmpty()) return QString();
        const SeriesSpec *s = series(hovered_.constBegin().key());
        const int i = hovered_.constBegin().value();
        return bars() ? s->data->keys()[i] : value(*x, (*s->data->column(s->x))[i]);
    }
    const SeriesSpec *s = series(id);
    if (!s || !hovered_.contains(id)) return QString();
    const AxisSpec *a = spec_.axis(s->yaxis);
    return a ? value(*a, (*s->data->column(s->y))[hovered_[id]]) : QString();
}

QVector<double> ChartScene::ticks(const AxisSpec &a, Range r) const
{
    QVector<double> out;
    if (a.kind == AxisSpec::Category) {
        for (int i = std::max(0, int(std::ceil(r.from))); i <= r.to && i < 1000; i++) out << i;
        return out;
    }
    const double room = a.vertical ? plot_.height() / 40 : plot_.width() / 90;
    const double step = niceStep(r.span(), std::clamp(int(room), 1, 20), a.kind == AxisSpec::Time);
    for (double v = std::ceil(r.from / step - 1e-9) * step; v <= r.to + step * 1e-9 && out.size() < 100; v += step) out << v;
    return out;
}

QString ChartScene::format(const AxisSpec &a, double v) const
{
    if (a.kind == AxisSpec::Time) return duration(v);
    if (a.kind == AxisSpec::Category) {
        for (const SeriesSpec &s : spec_.series) if (s.xaxis == a.id && v < s.data->keys().size()) return s.data->keys()[int(v)];
        return QString();
    }
    return number(std::abs(v) < 1e-9 ? 0 : v, 6);
}

// ---- drawing -----------------------------------------------------------------

void ChartScene::drawAxis(DrawList &list, const AxisSpec &a) const
{
    const Theme &t = spec_.theme;
    const Scale s = scale(a.id);
    const QRectF r = axes_[a.id].rect;
    const QFontMetricsF fm(t.labels);
    double last = -1e9;
    for (double v : ticks(a, shown(a.id))) {
        const double p = s.map(v);
        const QString label = format(a, v);
        if (a.vertical) {
            if (p < plot_.top() - 1 || p > plot_.bottom() + 1) continue;
            const double x = a.opposite ? r.left() : r.right(), out = a.opposite ? 1 : -1;
            list.push_back(Shape { Shape::Line, QPointF(x, p), QPointF(x + out * gl_tick, p), a.color, QColor(), 1, {} });
            list.push_back(Text { label, t.labels, a.color, QPointF(x + out * (gl_tick + 3), p), (a.opposite ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter });
        } else {
            const double w = fm.horizontalAdvance(label);
            if (p < plot_.left() - 1 || p > plot_.right() + 1) continue;
            list.push_back(Shape { Shape::Line, QPointF(p, r.top()), QPointF(p, r.top() + gl_tick), a.color, QColor(), 1, {} });
            if (p - w / 2 < last + 4) continue; // no room for it
            last = p + w / 2;
            list.push_back(Text { label, t.labels, a.color, QPointF(p, r.top() + gl_tick + 1), Qt::AlignHCenter | Qt::AlignTop });
        }
    }
    if (a.vertical) {
        const double x = a.opposite ? r.left() : r.right();
        list.push_back(Shape { Shape::Line, QPointF(x, r.top()), QPointF(x, r.bottom()), a.color, QColor(), 1, {} });
        list.push_back(Text { a.name, t.labels, a.color, QPointF(a.opposite ? r.right() - fm.height() : r.left(), r.center().y()), Qt::AlignHCenter | Qt::AlignTop, -90 });
    } else {
        list.push_back(Shape { Shape::Line, r.topLeft(), r.topRight(), a.color, QColor(), 1, {} });
        list.push_back(Text { a.name, t.labels, a.color, QPointF(r.center().x(), r.top() + gl_tick + 1 + fm.height()), Qt::AlignHCenter | Qt::AlignTop });
    }
}

void ChartScene::drawBars(DrawList &list, const SeriesSpec &s, double opacity) const
{
    int count = 0, index = 0; // of the bars side by side
    for (const SeriesSpec &o : spec_.series) if (o.type == SeriesSpec::Bar) { if (o.id == s.id) index = count; count++; }
    const Scale sx = scale(s.xaxis), sy = scale(s.yaxis);
    const double all = std::abs(sx.scale) * 0.8, w = all / std::max(1, count), base = sy.map(0);
    for (int i = 0; i < s.data->keys().size(); i++) {
        const double v = barValue(s, i);
        if (!std::isfinite(v)) continue;
        const double x = sx.map(i) - all / 2 + index * w, y = sy.map(v);
        list.push_back(Shape { Shape::Rect, QPointF(x + 1, std::min(y, base)), QPointF(x + w - 1, std::max(y, base)), faded(s.color, opacity), QColor(), 1, {} });
    }
}

void ChartScene::drawSeries(DrawList &list, const SeriesSpec &s, double opacity) const
{
    if (!s.data || opacity <= 0) return;
    if (s.type == SeriesSpec::Bar) { drawBars(list, s, opacity); return; }
    if (s.type == SeriesSpec::Pie) return; // (M3)

    const QRectF chosen = selection().normalized();
    if (s.type == SeriesSpec::Scatter) {
        if (s.symbol == Symbol::None) return;
        Points p;
        p.x = s.data->column(s.x);
        p.y = s.data->column(s.y);
        p.sx = scale(s.xaxis);
        p.sy = scale(s.yaxis);
        p.clip = plot_;
        p.symbol = s.symbol;
        p.size = s.size;
        p.color = faded(s.color, s.opacity);
        p.opacity = opacity;
        p.selecting = selecting();
        p.selection = chosen;
        p.unselected = spec_.theme.unselected;
        list.push_back(p);
        return;
    }
    Curve c;
    c.x = s.data->column(s.x);
    c.y = s.data->column(s.y);
    c.sx = scale(s.xaxis);
    c.sy = scale(s.yaxis);
    c.clip = plot_;
    c.width = s.width > 0 ? s.width : spec_.theme.lineWidth;
    c.dash = dash(s.line, c.width);
    c.opacity = opacity;
    c.color = s.color;
    c.selecting = selecting();
    c.from = chosen.left();
    c.to = chosen.right();
    c.unselected = spec_.theme.unselected;
    if (s.type == SeriesSpec::Area) {
        Curve f = c;
        f.fill = true;
        f.color = faded(s.color, s.fill);
        if (s.low >= 0) f.low = s.data->column(s.low);
        else { f.bottom = faded(s.color, s.fill * 0.15); f.base = f.sy.map(0); }
        list.push_back(f);
    }
    if (s.line != Qt::NoPen) list.push_back(c);
}

void ChartScene::drawSelection(DrawList &list) const
{
    const AxisSpec *x = xAxis();
    if (!selection_ || !x) return;
    const Theme &t = spec_.theme;
    const QRectF r = selection().normalized();
    list.push_back(Shape { Shape::Rect, r.topLeft(), r.bottomRight(), faded(t.marker, 0.07), QColor(), 1, {} });

    double line = plot_.top() + 4;
    bool first = true;
    for (const SeriesSpec &s : spec_.series) {
        if (!visible(s)) continue;
        const Stats k = stats(s.id);
        if (k.count < 2) continue;
        const Scale sx = scale(s.xaxis), sy = scale(s.yaxis);
        const AxisSpec &y = *spec_.axis(s.yaxis);

        // the trend: across the chart for a scatter, and only in the selection for a line
        const Range ends = scatter() ? shown(s.xaxis) : Range { k.minx, k.maxx };
        list.push_back(Shape { Shape::Line, QPointF(sx.map(ends.from), sy.map(k.intercept + k.slope * ends.from)),
                               QPointF(sx.map(ends.to), sy.map(k.intercept + k.slope * ends.to)), scatter() ? s.color : t.marker, QColor(), 1, {} });

        if (scatter()) {
            const QFontMetricsF fm(t.labels);
            list.push_back(Text { QString("y = %1 x + %2   r² = %3   see = %4").arg(k.slope, 0, 'f', 3).arg(k.intercept, 0, 'f', 3).arg(k.r2, 0, 'f', 3).arg(k.see, 0, 'f', 3),
                                  t.labels, s.color, QPointF(plot_.left() + 6, line), Qt::AlignLeft | Qt::AlignTop });
            line += fm.height();
            for (double v : { k.miny, k.meany, k.maxy })
                list.push_back(Text { value(y, v), t.labels, s.color, QPointF(plot_.left() + 4, sy.map(v)), Qt::AlignLeft | Qt::AlignVCenter });
        }
        if (!first) continue;
        first = false;
        const double low = plot_.bottom() - 3;
        list.push_back(Text { value(*x, k.minx), t.labels, t.marker, QPointF(sx.map(k.minx), low), Qt::AlignRight | Qt::AlignBottom });
        list.push_back(Text { value(*x, k.maxx), t.labels, t.marker, QPointF(sx.map(k.maxx), low), Qt::AlignLeft | Qt::AlignBottom });
        list.push_back(Text { value(*x, scatter() ? k.meanx : k.maxx - k.minx), t.labels, t.marker,
                              QPointF(scatter() ? sx.map(k.meanx) : r.center().x(), scatter() ? low : plot_.top() + 3), Qt::AlignHCenter | (scatter() ? Qt::AlignBottom : Qt::AlignTop) });
    }
}

void ChartScene::draw(DrawList &list) const
{
    if (rect_.isEmpty()) return;
    const Theme &t = spec_.theme;
    list.push_back(Clip { rect_ });
    list.push_back(Shape { Shape::Rect, rect_.topLeft(), rect_.bottomRight(), t.background, QColor(), 1, {} });
    if (!spec_.title.isEmpty()) list.push_back(Text { spec_.title, t.legend, t.text, QPointF(rect_.center().x(), rect_.top() + gl_margin), Qt::AlignHCenter | Qt::AlignTop });

    list.push_back(Clip { plot_ });
    for (const BandSpec &b : spec_.bands) {
        const AxisSpec *a = spec_.axis(b.axis);
        if (!a) continue;
        const Scale s = scale(a->id);
        const QPointF from = a->vertical ? QPointF(plot_.left(), s.map(b.to)) : QPointF(s.map(b.from), plot_.top());
        const QPointF to = a->vertical ? QPointF(plot_.right(), s.map(b.from)) : QPointF(s.map(b.to), plot_.bottom());
        list.push_back(Shape { Shape::Rect, from, to, b.color, QColor(), 1, {} });
        list.push_back(Text { b.label, t.labels, faded(t.text, 0.6), QPointF(to.x() - 4, (from.y() + to.y()) / 2), Qt::AlignRight | Qt::AlignVCenter });
    }
    // the grid is that of the x axis and the first y axis
    bool did = false;
    for (const AxisSpec &a : spec_.axes) {
        if (a.kind == AxisSpec::Category || (a.vertical && did)) continue;
        const Scale s = scale(a.id);
        for (double v : ticks(a, shown(a.id))) {
            const double p = s.map(v);
            list.push_back(a.vertical ? Shape { Shape::Line, QPointF(plot_.left(), p), QPointF(plot_.right(), p), t.grid, QColor(), 1, {} }
                                      : Shape { Shape::Line, QPointF(p, plot_.top()), QPointF(p, plot_.bottom()), t.grid, QColor(), 1, {} });
        }
        did |= a.vertical;
    }
    for (const Leaving &l : leaving_) drawSeries(list, l.series, l.opacity.now());
    for (const SeriesSpec &s : spec_.series) drawSeries(list, s, opacity(s.id));
    for (const MarkerSpec &m : spec_.markers) {
        const AxisSpec *a = spec_.axis(m.axis);
        if (!a || m.kind != MarkerSpec::Level) continue;
        const double p = scale(a->id).map(m.at);
        list.push_back(Shape { Shape::Line, a->vertical ? QPointF(plot_.left(), p) : QPointF(p, plot_.top()), a->vertical ? QPointF(plot_.right(), p) : QPointF(p, plot_.bottom()),
                               m.color, QColor(), 1, { 6, 4 } });
        list.push_back(Text { m.label, t.labels, m.color, a->vertical ? QPointF(plot_.left() + 4, p - 2) : QPointF(p - 2, plot_.top() + 4),
                              a->vertical ? Qt::AlignLeft | Qt::AlignBottom : Qt::AlignRight | Qt::AlignBottom, a->vertical ? 0.0 : -90.0 });
    }
    drawSelection(list);

    list.push_back(Clip { rect_ });
    for (const AxisSpec &a : spec_.axes) drawAxis(list, a);
    for (const LegendItem &i : legend_) {
        const SeriesSpec *s = series(i.series);
        const QColor c = !s ? t.marker : hidden(s->id) ? QColor(Qt::gray) : s->color;
        list.push_back(Text { s ? s->name : xAxis()->name, t.legend, s && hidden(s->id) ? QColor(Qt::gray) : t.text, i.rect.topLeft() + QPointF(2, 1), Qt::AlignLeft | Qt::AlignTop });
        list.push_back(Shape { Shape::Rect, QPointF(i.rect.left() + 2, i.rect.bottom() - 3), QPointF(i.rect.right() - 2, i.rect.bottom() - 1), c, QColor(), 1, {} });
    }
    list.push_back(Clip {});
}

void ChartScene::drawOverlay(DrawList &list) const
{
    if (rect_.isEmpty()) return;
    const Theme &t = spec_.theme;
    list.push_back(Clip { rect_ });
    for (const LegendItem &i : legend_) {
        if (!i.series.isEmpty() && i.series == underLegend_)
            list.push_back(Shape { Shape::Rect, i.rect.topLeft(), i.rect.bottomRight(), faded(t.marker, 0.2), QColor(), 1, {} });
        list.push_back(Text { readout(i.series), t.legend, t.text, QPointF(i.valueAt, i.rect.top() + 1), Qt::AlignLeft | Qt::AlignTop });
    }
    if (!isolated_.isEmpty()) {
        const QRectF r = axes_[isolated_].rect;
        list.push_back(Shape { Shape::Rect, r.topLeft(), r.bottomRight(), faded(t.marker, 0.2), QColor(), 1, {} });
        list.push_back(Shape { Shape::Line, QPointF(plot_.left(), pointer_.y()), QPointF(plot_.right(), pointer_.y()), spec_.axis(isolated_)->color, QColor(), 1, {} });
    }
    if (inside_ && !bars() && (plot_.contains(pointer_) || !isolated_.isEmpty())) {
        // where the pointer is, on every axis
        const QFontMetricsF fm(t.labels);
        for (const AxisSpec &a : spec_.axes) {
            const QRectF r = axes_[a.id].rect;
            if (a.vertical) {
                const QString v = value(a, scale(a.id).invert(pointer_.y()));
                const double w = fm.horizontalAdvance(v), x = a.opposite ? r.left() + gl_tick + 3 : r.right() - gl_tick - 3;
                const double left = a.opposite ? x : x - w, h = fm.height() / 2;
                list.push_back(Shape { Shape::Rect, QPointF(left - 2, pointer_.y() - h), QPointF(left + w + 2, pointer_.y() + h), t.background, QColor(), 1, {} });
                list.push_back(Text { v, t.labels, t.marker, QPointF(x, pointer_.y()), (a.opposite ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter });
            } else if (plot_.contains(pointer_)) {
                const QString v = value(a, scale(a.id).invert(pointer_.x()));
                const double w = fm.horizontalAdvance(v) / 2 + 2, low = plot_.bottom() - 3;
                list.push_back(Shape { Shape::Rect, QPointF(pointer_.x() - w, low - fm.height()), QPointF(pointer_.x() + w, low), t.background, QColor(), 1, {} });
                list.push_back(Text { v, t.labels, t.marker, QPointF(pointer_.x(), low), Qt::AlignHCenter | Qt::AlignBottom });
            }
        }
    }
    list.push_back(Clip { plot_ });
    if (!bars()) for (auto i = hovered_.constBegin(); i != hovered_.constEnd(); ++i) {
        const QPointF p = position(i.key(), i.value()), r(gl_marker / 2, gl_marker / 2);
        list.push_back(Shape { Shape::Ellipse, p - r, p + r, t.text, QColor(), 1, {} });
    }
    list.push_back(Clip {});
}

}
