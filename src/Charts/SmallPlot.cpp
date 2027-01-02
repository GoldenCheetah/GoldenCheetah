// SPDX-License-Identifier: GPL-2.0-or-later

#include "SmallPlot.h"
#include "ActivityChart.h"
#include "ChartGroup.h"
#include "ChartView.h"
#include "Colors.h"

using namespace ChartEngine;

SmallPlot::SmallPlot(QWidget *parent) : ChartWidget(parent)
{
    setStill();
    connect(&view()->charts(), &ChartGroup::linked, this, [this](const ChartScene::Linked &what) {
        if (what.moment) emit pointed(*what.moment);
        else emit left();
    });
}

void
SmallPlot::setData(const RideFile *ride)
{
    ActivityChart::Subject subject;
    subject.data = std::make_shared<ActivityData>(ride, true);
    ActivityChart::Options options;
    options.shown = { "watts", "hr", "alt" };
    options.smoothing = 30;
    options.grid = options.zones = options.intervals = false; // there is no room for them
    options.theme = GCColor::chartTheme(GColor(CPLOTBACKGROUND), 1);
    const ActivityChart::Plots plots = ActivityChart::describe(ActivitySeries::table(), { subject }, options);
    spec = plots.specs.value(0);
    spec.legend = ChartSpec::Nowhere;
    for (AxisSpec &axis : spec.axes) axis.shown = !axis.vertical;
    place();
}

void
SmallPlot::setMarks(const QVector<BandSpec> &newBands, const QVector<MarkerSpec> &newLines)
{
    bands = newBands;
    lines = newLines;
    place();
}

BandSpec
SmallPlot::band(double from, double to, const QColor &color)
{
    BandSpec band;
    band.axis = "x";
    band.from = from;
    band.to = to;
    band.color = color;
    return band;
}

MarkerSpec
SmallPlot::line(double at, const QColor &color)
{
    MarkerSpec line;
    line.axis = "x";
    line.at = at;
    line.color = color;
    line.line = Qt::DashDotLine;
    return line;
}

void
SmallPlot::place()
{
    ChartSpec all = spec;
    all.bands = bands;
    all.markers += lines;
    for (int i = 0; i < all.bands.count(); i++) all.bands[i].id = QString("band %1").arg(i);
    for (int i = 0; i < all.markers.count(); i++) all.markers[i].id = QString("line %1").arg(i);
    setSpecs({ all }, false);
}
