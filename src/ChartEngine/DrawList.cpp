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

QPointF textOffset(const Text &t)
{
    const QFontMetricsF fm(t.font);
    const double w = fm.horizontalAdvance(t.text);
    double x = 0, y = fm.ascent();
    if (t.align & Qt::AlignRight) x = -w;
    else if (t.align & Qt::AlignHCenter) x = -w / 2;
    if (t.align & Qt::AlignVCenter) y = fm.capHeight() / 2; // the middle of the digits, not of the line
    else if (t.align & Qt::AlignBottom) y = -fm.descent();
    return QPointF(x, y);
}

}
