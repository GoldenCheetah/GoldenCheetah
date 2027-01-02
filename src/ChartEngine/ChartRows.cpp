// SPDX-License-Identifier: GPL-2.0-or-later

#include "ChartRows.h"

#include <algorithm>
#include <cmath>

using namespace ChartEngine;

// Every series is of one activity, in the order it was recorded, and they have an x axis in common. What is compared has
// no moments, and nor has anything in Trends
bool
ChartEngine::laned(const QList<ChartSpec> &plots)
{
    bool any = false; // or they are all empty
    for (const ChartSpec &plot : plots) {
        if (plot.series.isEmpty()) return false;
        for (const SeriesSpec &s : plot.series) {
            any |= s.moment >= 0;
            if ((s.moment < 0 && s.data->column(s.y)->count()) || (s.type != SeriesSpec::Line && s.type != SeriesSpec::Area) || s.xaxis != plots[0].series[0].xaxis || !s.data->column(s.x)->ascending()) return false;
        }
    }
    return any;
}

// The same plots for each part of the time, which have the same samples. An x axis has another name in each row, as those
// with the same are taken to show the same part
QList<ChartSpec>
ChartEngine::inRows(const QList<ChartSpec> &plots, double each, int &rows, bool any)
{
    double low = 1e99, high = -1e99;
    for (const ChartSpec &plot : plots) for (const SeriesSpec &s : plot.series) {
        const Column::Handle &x = s.data->column(s.x);
        if (s.moment < 0) continue; // it has nothing
        if (!any && x != s.data->column(s.moment)) return plots; // by distance
        if (x->count()) { low = qMin(low, x->lowest()); high = qMax(high, x->highest()); }
    }
    // or the part that the axis is of
    const AxisSpec *along = plots[0].axis(plots[0].series[0].xaxis);
    if (along && along->from) low = *along->from;
    if (along && along->to) high = *along->to;
    if (!(high > low)) return plots;
    while ((high - low) / each > 300) each *= 2; // days of it
    const double first = along && along->from ? low : std::floor(low / each) * each;
    rows = qMax(1, int(std::ceil((high - first) / each)));
    if (rows == 1) return plots;

    QList<ChartSpec> all;
    const QString id = plots[0].series[0].xaxis;
    for (int r=0; r<rows; r++) for (const ChartSpec &plot : plots) {
        ChartSpec spec = plot;
        const QString own = id + QString("#%1").arg(r);
        const auto rename = [&](QString &axis) { if (axis == id) axis = own; };
        for (AxisSpec &a : spec.axes) if (a.id == id) {
            a.id = own;
            a.from = first + r * each;
            a.to = first + (r + 1) * each;
            if (r < rows - 1) a.name.clear();
        }
        for (SeriesSpec &s : spec.series) rename(s.xaxis);
        for (BandSpec &b : spec.bands) { rename(b.axis); rename(b.along); }
        for (MarkerSpec &m : spec.markers) rename(m.axis);
        if (r) spec.markers.removeIf([](const MarkerSpec &m) { return m.kind == MarkerSpec::Note; }); // once is enough, see ChartSpec::row
        spec.row = r;
        spec.rowsFrom = low;
        spec.rowsTo = high;
        all << spec;
    }
    return all;
}
