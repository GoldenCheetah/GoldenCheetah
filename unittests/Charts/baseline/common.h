// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_common_h
#define GC_baseline_common_h

// What more than one part of the checks needs. Included by baseline.cpp

#include "LTMConvert.h"
#include "UserChart.h"
#include "UserChartData.h"

namespace {

// the same but for how it was added up
bool closeTo(double a, double b) { return std::abs(a-b) <= 1e-9 * qMax(1.0, std::abs(b)); }

// what is filtered in the sidebar, until this goes
struct Filtered
{
    Filtered(Context *context, const QStringList &files, bool on = true) : context(context) { context->ishomefiltered = on; context->homeFilters = on ? files : QStringList(); }
    ~Filtered() { context->ishomefiltered = false; context->homeFilters.clear(); }
    Q_DISABLE_COPY(Filtered)
    Context *context;
};

// what a formula gives, for an activity or for some dates
Result valueOf(Context *context, RideItem *item, const QString &y, const DateRange &range, bool trends)
{
    UserChartData data(context, NULL, "{ y { " + y + (y.endsWith(";") ? " } }" : "; } }"), trends);
    if (data.program->getErrors().count()) results.check(y + " can be read", false, data.program->getErrors().join("; "));
    else data.compute(item, Specification(), range);
    return data.y;
}

// a curve of a metric as LTM had it, and the User Chart that is made of some
MetricDetail ltmMetric(const QString &symbol, const QString &name, const QString &units, int style = QwtPlotCurve::Lines, bool stacked = false)
{
    MetricDetail m;
    m.type = METRIC_DB;
    m.symbol = symbol;
    m.metric = RideMetricFactory::instance().rideMetric(symbol); // or LTM takes the average of anything
    m.name = m.uname = name;
    m.uunits = units;
    m.penColor = QColor("#3399cc");
    m.curveStyle = QwtPlotCurve::CurveStyle(style);
    m.stack = stacked;
    return m;
}

// and of a best, for some minutes
MetricDetail ltmBest(const QString &name, RideFile::SeriesType series, int minutes = 5)
{
    MetricDetail m = ltmMetric("", name, RideFile::unitName(series, NULL));
    m.type = METRIC_BEST;
    m.series = series;
    m.duration = minutes;
    m.duration_units = 60;
    m.bestSymbol = QString(name).replace(" ", "_");
    return m;
}

LTMSettings ltmSettings(int group, const QList<MetricDetail> &metrics, bool events = false)
{
    LTMSettings settings;
    settings.groupBy = group;
    settings.events = events;
    settings.metrics = metrics;
    return settings;
}

struct Whole { GenericChartInfo info; QList<GenericSeriesInfo> all; QList<GenericAxisInfo> axes; QStringList without; QString saved; };

Whole convertedWhole(Context *context, const LTMSettings &settings, std::function<void(GenericChartInfo &)> change = {})
{
    Whole w;
    w.without = LTMConvert::chart(context, settings, w.info, w.all, w.axes);
    if (change) change(w.info);
    w.saved = UserChart::write(w.info, w.all, w.axes);
    return w;
}

QString converted(Context *context, int group, const QList<MetricDetail> &metrics, std::function<void(GenericChartInfo &)> change = {}, bool events = false)
{
    return convertedWhole(context, ltmSettings(group, metrics, events), change).saved;
}

// what a metric is called in a formula, or nothing when that is of another one or can't be written in it
QString inFormula(Context *context, const RideMetric *metric)
{
    const QString name = DataFilter::nameOf(metric);
    DataFilter known(NULL, context);
    return known.rt.lookupMap.value(DataFilter::parsedName(name)) == metric->symbol() && known.check("{ y { trend(" + name + ", day); } }").isEmpty() ? name : QString();
}

}
#endif
