// SPDX-License-Identifier: GPL-2.0-or-later
#include "DrawList.h"

#include <QFontMetricsF>
#include <algorithm>
#include <cmath>

namespace ChartEngine {

CurveSamples curveSamples(const Curve &c, double pixelRatio, bool everything)
{
    CurveSamples out;
    if (!c.x || !c.y || c.sx.scale == 0) return out;
    double from = c.sx.invert(c.clip.left()), to = c.sx.invert(c.clip.right());
    if (from > to) std::swap(from, to);
    auto [first, end] = visibleSamples(*c.x, from, to);
    // as many as all of its columns have
    end = std::min(end, c.y->count());
    if (c.low) end = std::min(end, c.low->count());
    out.first = first;
    out.count = std::max(0, end - first);
    if (everything || c.low || !c.x->ascending() || out.count < 2) return out;

    // over the part the samples cover, which may be less than the whole chart
    const double covered = std::abs((*c.x)[end-1] - (*c.x)[first]) * std::abs(c.sx.scale) * pixelRatio;
    out.bucket = c.bucket ? c.bucket : thinningBucket(out.count / std::max(1.0, covered));
    if (out.bucket == 1) return out;

    auto keep = c.y->thinned(out.bucket);
    const int a = int(std::lower_bound(keep.begin(), keep.end(), uint32_t(first)) - keep.begin());
    const int b = int(std::upper_bound(keep.begin(), keep.end(), uint32_t(end - 1)) - keep.begin());
    out.first = std::max(0, a - 1);
    out.count = std::min(int(keep.size()), b + 1) - out.first;
    return out;
}

void within(DrawList &list, size_t first, const QRectF &area)
{
    size_t to = first;
    bool seen = true;
    for (size_t i = first; i < list.size(); i++) {
        if (Clip *c = std::get_if<Clip>(&list[i])) {
            c->rect = c->rect.isEmpty() ? area : c->rect.intersected(area);
            seen = !c->rect.isEmpty(); // an empty one would be no clip
        }
        if (!seen) continue;
        if (to != i) list[to] = std::move(list[i]);
        to++;
    }
    list.resize(to);
}

void place(DrawList &list, size_t first, QPointF to, double k)
{
    auto point = [&](QPointF p) { return p * k + to; };
    auto area = [&](const QRectF &r) { return QRectF(point(r.topLeft()), r.size() * k); };
    auto across = [&](Scale &s) { s.pixel = s.pixel * k + to.x(); s.scale *= k; };
    auto down = [&](Scale &s) { s.pixel = s.pixel * k + to.y(); s.scale *= k; };
    auto dash = [&](Dash &d) { d.on *= k; d.off *= k; d.dot *= k; };
    for (size_t i = first; i < list.size(); i++) {
        if (auto c = std::get_if<Curve>(&list[i])) {
            across(c->sx);
            down(c->sy);
            c->clip = area(c->clip);
            c->base = c->base * k + to.y();
            c->width *= k;
            dash(c->dash);
            c->from = c->from * k + to.x();
            c->to = c->to * k + to.x();
        } else if (auto c = std::get_if<Points>(&list[i])) {
            across(c->sx);
            down(c->sy);
            c->clip = area(c->clip);
            c->size *= k;
            c->selection = area(c->selection);
        } else if (auto c = std::get_if<Shape>(&list[i])) {
            c->a = point(c->a);
            c->b = point(c->b);
            c->width *= k;
            dash(c->dash);
            c->hole *= k;
            c->radius *= k;
            c->blur *= k;
            c->ring *= k;
        } else if (auto c = std::get_if<Text>(&list[i])) {
            c->at = point(c->at);
            c->scale *= k;
        } else if (auto c = std::get_if<Picture>(&list[i])) {
            c->rect = area(c->rect);
        } else if (auto c = std::get_if<Clip>(&list[i])) {
            if (!c->rect.isEmpty()) c->rect = area(c->rect);
        }
    }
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

QColor faded(QColor c, double by) { c.setAlphaF(c.alphaF() * by); return c; }

QPointF textOffset(const Text &t)
{
    const QFontMetricsF fm(t.font);
    const double w = fm.horizontalAdvance(t.text);
    double x = 0, y = fm.ascent();
    if (t.align & Qt::AlignRight) x = -w;
    else if (t.align & Qt::AlignHCenter) x = -w / 2;
    if (t.align & Qt::AlignVCenter) y = fm.capHeight() / 2; // the middle of the digits, not of the line
    else if (t.align & Qt::AlignBottom) y = -fm.descent();
    return QPointF(x, y) * t.scale;
}

}
