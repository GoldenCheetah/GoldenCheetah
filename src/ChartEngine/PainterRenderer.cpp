// SPDX-License-Identifier: GPL-2.0-or-later
#include "PainterRenderer.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace ChartEngine {

namespace {

constexpr double gl_smalltext = 12; // pixels of the screen above the line


QPen pen(const QColor &color, double width, const Dash &dash)
{
    QPen p(color, width, Qt::SolidLine, dash.off > 0 ? Qt::FlatCap : Qt::RoundCap, Qt::RoundJoin);
    if (dash.off > 0) {
        QList<qreal> pattern { dash.on / width };
        double gap = dash.off;
        if (dash.dot > 0) for (; gap > dash.dot * 2.5; gap -= dash.dot * 3) pattern << dash.dot * 2 / width << dash.dot / width;
        p.setDashPattern(pattern << gap / width);
    }
    return p;
}

void paintCurve(QPainter &p, const Curve &c, double ratio, bool everything)
{
    const CurveSamples some = curveSamples(c, ratio, everything);
    std::span<const uint32_t> keep;
    if (some.bucket > 1) keep = c.y->thinned(some.bucket);
    auto sample = [&](int i) { return some.bucket > 1 ? int(keep[size_t(i)]) : i; };

    auto run = [&](const QPolygonF &top, const QPolygonF &low, const QBrush &brush, const QColor &color) {
        if (top.size() < 2) return;
        if (!c.fill) {
            p.setPen(pen(color, c.width, c.dash));
            p.setBrush(Qt::NoBrush);
            p.drawPolyline(top);
            return;
        }
        QPolygonF area = top;
        if (c.low) for (int i = int(low.size()) - 1; i >= 0; i--) area << low[i];
        else area << QPointF(top.last().x(), c.base) << QPointF(top.first().x(), c.base);
        p.setPen(Qt::NoPen);
        p.setBrush(brush);
        p.drawPolygon(area);
    };
    auto all = [&](const QBrush &brush, const QColor &color) {
        QPolygonF top, low;
        for (int i = some.first; i < some.first + some.count; i++) {
            const int s = sample(i);
            const double y = (*c.y)[s], l = c.low ? (*c.low)[s] : 0;
            if (!std::isfinite(y) || !std::isfinite(l)) { run(top, low, brush, color); top.clear(); low.clear(); continue; }
            const double x = c.sx.map((*c.x)[s]);
            top << QPointF(x, c.sy.map(y));
            if (c.low) low << QPointF(x, c.sy.map(l));
        }
        run(top, low, brush, color);
    };

    QBrush brush(c.color);
    if (c.fill && c.bottom.isValid()) {
        QLinearGradient g(c.clip.topLeft(), c.clip.bottomLeft());
        g.setColorAt(0, c.color);
        g.setColorAt(1, c.bottom);
        brush = g;
    }
    p.save();
    p.setOpacity(p.opacity() * c.opacity);
    if (!c.selecting) {
        p.setClipRect(c.clip, Qt::IntersectClip);
        all(brush, c.color);
    } else {
        const QRectF in = QRectF(QPointF(c.from, c.clip.top()), QPointF(c.to, c.clip.bottom())).intersected(c.clip);
        QColor grey = c.unselected;
        grey.setAlphaF(grey.alphaF() * c.color.alphaF());
        for (const QRectF &r : { QRectF(c.clip.topLeft(), QPointF(c.from, c.clip.bottom())), QRectF(QPointF(c.to, c.clip.top()), c.clip.bottomRight()) }) {
            if (r.width() <= 0) continue;
            p.save();
            p.setClipRect(r, Qt::IntersectClip);
            all(grey, grey);
            p.restore();
        }
        if (in.width() > 0) {
            p.setClipRect(in, Qt::IntersectClip);
            all(brush, c.color);
        }
    }
    p.restore();
}

void paintPoints(QPainter &p, const Points &c)
{
    p.save();
    p.setClipRect(c.clip, Qt::IntersectClip);
    p.setOpacity(p.opacity() * c.opacity);
    p.setPen(Qt::NoPen);
    const double r = c.size / 2;
    const QRectF seen = c.clip.adjusted(-r, -r, r, r);
    QColor grey = c.unselected;
    grey.setAlphaF(grey.alphaF() * c.color.alphaF());
    const int count = std::min({ c.x->count(), c.y->count(), c.colors ? c.colors->count() : c.x->count() });
    for (int i = 0; i < count; i++) {
        const QPointF at(c.sx.map((*c.x)[i]), c.sy.map((*c.y)[i]));
        if (!seen.contains(at)) continue; // or missing
        QColor color = c.color;
        if (c.colors && std::isfinite((*c.colors)[i])) {
            color = QColor(QRgb((*c.colors)[i]));
            color.setAlphaF(c.color.alphaF());
        }
        p.setBrush(c.selecting && !c.selection.contains(at) ? grey : color);
        switch (c.symbol) {
        case Symbol::Circle: p.drawEllipse(at, r, r); break;
        case Symbol::Square: p.drawRect(QRectF(at.x() - r, at.y() - r, 2 * r, 2 * r)); break;
        case Symbol::Triangle: p.drawPolygon(QPolygonF({ at + QPointF(0, -r), at + QPointF(r, r), at + QPointF(-r, r) })); break;
        case Symbol::Diamond: p.drawPolygon(QPolygonF({ at + QPointF(0, -r), at + QPointF(r, 0), at + QPointF(0, r), at + QPointF(-r, 0) })); break;
        case Symbol::Cross: {
            const double w = std::max(0.5, r * 0.2);
            QPainterPath path;
            path.setFillRule(Qt::WindingFill);
            path.addRect(QRectF(at.x() - r, at.y() - w, 2 * r, 2 * w));
            path.addRect(QRectF(at.x() - w, at.y() - r, 2 * w, 2 * r));
            p.drawPath(path);
            break;
        }
        case Symbol::None: break;
        }
    }
    p.restore();
}

// A shadow is made of outlines a pixel thick, each a little lighter than the one inside it
void paintCard(QPainter &p, const Shape &c, double ratio)
{
    const QRectF r(c.a, c.b);
    const double radius = std::min(c.radius + c.blur, std::min(r.width(), r.height()) / 2);
    auto edge = [&](double beyond) { const double at = std::max(0.0, radius + beyond); QPainterPath path; path.addRoundedRect(r.adjusted(-beyond, -beyond, beyond, beyond), at, at); return path; };
    if (c.blur <= 0) {
        QPainterPath path = edge(0);
        if (c.ring > 0) path = path.subtracted(edge(-c.ring));
        p.fillPath(path, c.color);
        return;
    }
    const double step = 1 / ratio;
    p.fillPath(edge(-c.blur), c.color);
    p.setBrush(Qt::NoBrush);
    for (double beyond = -c.blur + step / 2; beyond < c.blur; beyond += step) {
        const double k = (c.blur - beyond) / (2 * c.blur);
        QColor color = c.color;
        color.setAlphaF(color.alphaF() * k * k * (3 - 2 * k));
        p.setPen(QPen(color, step));
        p.drawPath(edge(beyond));
    }
}

}

void paintText(QPainter &p, const Text &t, bool screen)
{
    p.scale(t.scale, t.scale);
    // to pixels of the screen, whatever it was that scaled it
    const double scale = std::sqrt(std::abs(p.deviceTransform().determinant()));
    if (screen && scale < 1 && QFontMetricsF(t.font).ascent() * scale < gl_smalltext) {
        QPainterPath path;
        path.addText(QPointF(0, 0), t.font, t.text);
        p.fillPath(path, t.color);
        return;
    }
    p.setFont(t.font);
    p.setPen(t.color);
    p.drawText(QPointF(0, 0), t.text);
}

void paint(QPainter &p, const DrawList &list, double ratio, bool everything)
{
    p.save();
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    bool clipped = false;
    for (const auto &item : list) {
        if (auto c = std::get_if<Curve>(&item)) {
            if (c->x && c->y && c->opacity > 0) paintCurve(p, *c, ratio, everything);
        } else if (auto c = std::get_if<Points>(&item)) {
            if (c->x && c->y && c->opacity > 0) paintPoints(p, *c);
        } else if (auto c = std::get_if<Shape>(&item)) {
            if (c->kind == Shape::Line) {
                QPen line = pen(c->color, c->width, c->dash);
                line.setCapStyle(Qt::FlatCap);
                p.setPen(line);
                p.drawLine(c->a, c->b);
                continue;
            }
            const QRectF r(c->a, c->b);
            p.setPen(Qt::NoPen);
            p.setBrush(c->color);
            if (c->kind == Shape::Slice) {
                // Qt goes the other way round, in degrees
                const double from = -c->start * 180 / M_PI, by = -c->sweep * 180 / M_PI;
                const QRectF in(r.center() - QPointF(c->hole, c->hole), QSizeF(2 * c->hole, 2 * c->hole));
                QPainterPath path;
                if (c->sweep >= 2 * M_PI - 1e-4) { path.addEllipse(r); path.addEllipse(in); }
                else {
                    path.arcMoveTo(r, from);
                    path.arcTo(r, from, by);
                    path.arcTo(in, from + by, -by);
                    path.closeSubpath();
                }
                p.drawPath(path);
                continue;
            }
            if (c->kind == Shape::Card) {
                paintCard(p, *c, ratio);
                continue;
            }
            if (c->bottom.isValid() && c->bottom != c->color) {
                QLinearGradient g(r.topLeft(), r.bottomLeft());
                g.setColorAt(0, c->color);
                g.setColorAt(1, c->bottom);
                p.setBrush(g);
            }
            if (c->kind == Shape::Rect) p.drawRect(r);
            else p.drawEllipse(r);
        } else if (auto c = std::get_if<Text>(&item)) {
            if (c->text.isEmpty() || c->opacity <= 0) continue;
            p.save();
            QTransform turn;
            turn.rotate(c->angle);
            // on a whole pixel, as the GPU draws it
            const QPointF at = (c->at + turn.map(textOffset(*c))) * ratio;
            p.setOpacity(p.opacity() * c->opacity);
            p.translate(std::round(at.x()) / ratio, std::round(at.y()) / ratio);
            p.rotate(c->angle);
            paintText(p, *c, !everything);
            p.restore();
        } else if (auto c = std::get_if<Picture>(&item)) {
            if (!c->image || c->image->isNull() || c->opacity <= 0) continue;
            p.save();
            p.setOpacity(p.opacity() * c->opacity);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            // on whole pixels, as the GPU draws it
            const QRectF to(QPointF(std::round(c->rect.left() * ratio), std::round(c->rect.top() * ratio)), QPointF(std::round(c->rect.right() * ratio), std::round(c->rect.bottom() * ratio)));
            p.drawImage(QRectF(to.topLeft() / ratio, to.size() / ratio), *c->image, QRectF(c->image->rect()));
            p.restore();
        } else if (auto c = std::get_if<Clip>(&item)) {
            if (clipped) p.restore();
            clipped = !c->rect.isEmpty();
            if (clipped) { p.save(); p.setClipRect(c->rect, Qt::IntersectClip); }
        }
    }
    if (clipped) p.restore();
    p.restore();
}

}
