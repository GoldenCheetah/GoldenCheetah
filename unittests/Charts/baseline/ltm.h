// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_ltm_h
#define GC_baseline_ltm_h

// The proof for M8, see 11.4 of CHARTING.md: every curve of every LTM chart in the repository as a formula, beside what
// LTM works out for it. Included by baseline.cpp.

#include "ChartKinds.h"
#include "ChartOptions.h"
#include "LTMConvert.h"
#include "LTMPlot.h"
#include "LTMPopup.h"
#include "GcPane.h"
#include "ChartTable.h"
#include "LTMWindow.h"
#include "LTMSidebar.h"
#include "UserChartWindow.h"
#include "Measures.h"
#include "RideFileCache.h"
#include "SearchFilterBox.h"
#include "Seasons.h"
#include "UserChartData.h"
#include "TreeMapWindow.h"
#include "RetiredCharts.h"
#include "RideFileCache.h"
#include "RideMetadata.h"
#include "ChartCurves.h"
#include <QTranslator>
#include <QFileDialog>

READER(LTMCurveData, LTMData, &LTMPlot::createCurveData)
READER(MetadataFields, QList<FieldDefinition> RideMetadata::*, &RideMetadata::fieldDefinitions)
READER(UserChartPopup, LTMPopupWindow UserChart::*, &UserChart::popup)
READER(TreeMapPopup, LTMPopupWindow TreeMapWindow::*, &TreeMapWindow::popup)
READER(TreeMapSettings, TMSettings TreeMapWindow::*, &TreeMapWindow::settings)

namespace {

struct LtmCurve { QString chart; MetricDetail detail; };

// what a curve is converted to, run for a period
struct Converted
{
    Converted(Context *context, UserChart *chart, const MetricDetail &m, const QString &period, const std::optional<FilterSet> &only = std::nullopt) : context(context), chart(chart)
    {
        can = LTMConvert::curve(context, m, series, why);
        shared.declared = FormulaParameters::in(ChartKind::find("trend", true).make().parameters);
        shared.values.insert("$group", period);
        if (!can) return;
        data.reset(new UserChartData(context, chart, series.string1, true, shared, series.values));
        // as UserChart::compute() does
        if (only) data->rt->only = only;
        if (!series.filter.isEmpty()) {
            if (!only) data->rt->only = DataFilter::filtersOf(context);
            data->rt->only->addFilter(true, SearchFilterBox::matches(context, series.filter));
        }
    }
    QStringList errors() const { return data->program->getErrors(); }

    // a time is in seconds, for an axis of times, and in LTM it was in hours
    QVector<double> run(RideItem *ride, const DateRange &range)
    {
        data->compute(ride, Specification(), range);
        QVector<double> y = data->y.asNumeric();
        const FormulaParameters own { FormulaParameters::in(series.string1), series.values };
        const FormulaParameter *of = series.yis.isEmpty() ? NULL : ChartNames::subject(own);
        if (of && ChartNames::isTime(of->kind, of->allowed(series.values.value(of->name)).toString())) for (double &v : y) v /= 3600;
        return y;
    }

    Context *context;
    UserChart *chart;
    GenericSeriesInfo series;
    FormulaParameters shared;
    std::unique_ptr<UserChartData> data;
    bool can;
    QString why;
};

// every LTM chart in the repository, those we ship first
QList<QPair<QString, LTMSettings>> ltmCharts()
{
    QList<QPair<QString, LTMSettings>> charts;
    const QString repo = qEnvironmentVariable("GC_BASELINE_REPO");
    QStringList files;
    // those we ship first, so that the others are only what they add
    for (const QString &where : { QString("src/Resources/xml"), QString("test/charts") }) {
        QStringList some;
        QDirIterator i(repo + "/" + where, QDir::Files);
        while (i.hasNext()) some << i.next();
        std::sort(some.begin(), some.end(), [](const QString &a, const QString &b) { return qMakePair(!a.contains("perspectives"), a) < qMakePair(!b.contains("perspectives"), b); });
        files << some;
    }
    for (const QString &f : files) {
        auto i = QRegularExpression("[A-Za-z0-9+/\\\\]{300,}=*").globalMatch(textOf(f));
        while (i.hasNext()) {
            const QByteArray bytes = QByteArray::fromBase64(i.next().captured().remove('\\').toLatin1());
            int version;
            const int count = countCurves(bytes, version);
            if (count < 1 || count > 50 || version > LTM_VERSION_NUMBER) continue;
            charts << qMakePair(QFileInfo(f).fileName(), decode(bytes));
        }
    }
    return charts;
}

QList<LtmCurve> ltmCurves()
{
    QList<LtmCurve> curves;
    QSet<QString> seen;
    for (const auto &chart : ltmCharts()) {
        const LTMSettings &settings = chart.second;
        for (const MetricDetail &m : settings.metrics) {
            const bool pd = m.type == METRIC_ESTIMATE;
            const QString key = QStringList({ QString::number(m.type), m.symbol, m.uunits == "Ramp" ? "Ramp" : "", m.type == METRIC_FORMULA ? m.formula + QString::number(m.formulaType) : "", m.datafilter,
                m.type == METRIC_BEST ? QString("%1 %2 %3").arg(m.duration).arg(m.duration_units).arg(m.series) : "", pd ? m.model + QString(" %1 %2 %3").arg(m.estimate).arg(m.wpk).arg(m.estimateDuration) : "",
                m.type == METRIC_STRESS || m.type == METRIC_BANISTER ? QString::number(m.stressType) : "", m.type == METRIC_D_MEASURE ? QString("%1/%2").arg(m.measureGroup).arg(m.measureField) : "",
                m.curveStyle == QwtPlotCurve::Steps ? "bars" : "" }).join("|");
            if (seen.contains(key)) continue;
            seen << key;
            curves << LtmCurve { chart.first + " " + settings.name, m };
        }
    }
    return curves;
}

// what can be drawn on top of a curve, for values that it is known for
void testOnTop(Context *context, Results &results)
{
    using namespace ChartEngine;
    std::unique_ptr<UserChart> chart;
    const auto draw = [&](const QString &y, const QString &options, int type = GC_CHART_LINE) -> const ChartSpec& {
        chart.reset(new UserChart(NULL, context, true));
        chart->resize(600, 400);
        chart->show();
        chart->applySettings(QString("{\"title\":\"T\",\"type\":%1,\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"legend\":true,\"line\":1,\"size\":1,\"opacity\":100,\"color\":\"#ff0000\",%2,"
                                     "\"program\":\"{ x { seq(46000,46019,1); } y { a <- seq(0,19,1); %3; } }\"}]}").arg(type).arg(options, y));
        chart->setDateRange(DateRange(QDate(2026, 1, 1), QDate(2026, 12, 31)));
        settle(20);
        return engines(chart.get()).value(0).scene()->spec();
    };
    const auto marker = [](const ChartSpec &spec, MarkerSpec::Kind kind) { for (const MarkerSpec &m : spec.markers) if (m.kind == kind) return m; return MarkerSpec(); };
    // the furthest that a trend line is from what it should be
    const auto off = [&](const QString &y, int which, std::function<double(double)> of, int type = GC_CHART_LINE) {
        const QVector<QLineF> lines = marker(draw(y, QString("\"trendline\":%1").arg(which), type), MarkerSpec::Segments).segments;
        double most = lines.isEmpty() ? 1e9 : 0;
        for (const QLineF &l : lines) for (const QPointF &p : { l.p1(), l.p2() }) most = std::max(most, std::abs(p.y() - of(type == GC_CHART_BAR ? p.x() : p.x() - 46000)));
        return most;
    };
    const double linear = off("2*a+3", GenericSeriesInfo::Linear, [](double x) { return 2 * x + 3; }), quadratic = off("a*a-4*a+7", GenericSeriesInfo::Quadratic, [](double x) { return x * x - 4 * x + 7; }),
                 mean = off("a+1", GenericSeriesInfo::Mean, [](double) { return 10.5; }), moving = off("a*0+6", GenericSeriesInfo::Moving, [](double) { return 6; }),
                 bars = off("2*a+3", GenericSeriesInfo::Linear, [](double x) { return 2 * x + 3; }, GC_CHART_BAR);
    results.check("trend lines are where they should be", linear < 1e-6 && quadratic < 1e-6 && mean < 1e-9 && moving < 1e-9 && bars < 1e-6, QString("off by %1 linear, %2 quadratic, %3 average, %4 moving, %5 over bars").arg(linear).arg(quadratic).arg(mean).arg(moving).arg(bars));
    // one that follows a rise is behind it, but goes up all the way
    const QVector<QLineF> rise = marker(draw("a+1", "\"trendline\":3"), MarkerSpec::Segments).segments;
    results.check("a moving average follows", rise.count() == 19 && std::all_of(rise.begin(), rise.end(), [](const QLineF &l) { return l.p2().y() > l.p1().y() && l.p2().y() <= l.p2().x() - 46000 + 1; }), QString::number(rise.count()));

    const QString spiky = "a[5] <- 90; a[12] <- 80; a[13] <- 85; a[16] <- -40; a";
    const QVector<int> some = marker(draw(spiky, "\"highest\":2,\"lowest\":1"), MarkerSpec::Points).samples, peaks = marker(draw(spiky, "\"highest\":3,\"lowest\":1,\"peaks\":true"), MarkerSpec::Points).samples,
                       outliers = marker(draw(spiky, "\"outliers\":2"), MarkerSpec::Points).samples, bar = marker(draw(spiky, "\"highest\":2", GC_CHART_BAR), MarkerSpec::Points).samples;
    const auto list = [](const QVector<int> &v) { QStringList s; for (int i : v) s << QString::number(i); return s.join(","); };
    results.check("the highest, the lowest and outliers are marked", some == QVector<int>({ 5, 13, 16 }) && peaks.mid(0, 2) == QVector<int>({ 5, 13 }) && !peaks.contains(12) && outliers.contains(5) && bar == QVector<int>({ 5, 13 }),
                  QStringList({ list(some), list(peaks), list(outliers), list(bar) }).join(" | "));

    const auto missing = [&](const QString &options) {
        const Column &c = *draw("a[7] <- 0; a[8] <- 0; a+bool(a=0)*0", options).series.value(0).data->column(1);
        int n = 0;
        for (int i=0; i<c.count(); i++) n += !std::isfinite(c[i]);
        return QString("%1 of %2").arg(n).arg(c.count());
    };
    const QString left = missing("\"skipzeros\":true"), gap = missing("\"skipzeros\":true,\"gaps\":true");
    results.check("zeros are left out, or leave a gap", left == "0 of 17" && gap == "3 of 20", left + ", " + gap);
    const auto hides = [&](const QString &options) { draw("a", options); return engines(chart.get()).value(0).scene()->hidden("A"); };
    results.check("a curve can be hidden at first", hides("\"hidden\":true") && !hides("\"hidden\":false"));
}

// How a chart is drawn that is not how LTM draws it: each curve, what is on top of it, and where its axis starts
// what kind of line it is, by what is drawn. Where along the axis its points are can differ
QString shapeOf(const QVector<QPointF> &line)
{
    double least = INFINITY, most = -INFINITY;
    for (const QPointF &p : line) { least = std::min(least, p.y()); most = std::max(most, p.y()); }
    const double near0 = 1e-6 * std::max(1.0, std::abs(most));
    if (most - least < near0) return "flat";
    int turns = 0, bends = 0;
    double way = 0;
    for (int i=1; i<line.count(); i++) {
        const double up = line[i].y() - line[i-1].y();
        if (std::abs(up) > near0) {
            if (way * up < 0) turns++;
            way = up;
        }
        const QPointF whole = line.last() - line.first();
        if (whole.x() && std::abs(line.first().y() + whole.y() * (line[i].x() - line.first().x()) / whole.x() - line[i].y()) > near0 * 100) bends++;
    }
    return !bends ? "straight" : turns <= 1 ? "a curve" : "wavy";
}

QStringList drawnOtherwise(LTMWindow &was, UserChart &now, const LTMSettings &settings, int &compared)
{
    using namespace ChartEngine;
    QStringList wrong;
    LTMPlot *plot = was.findChild<LTMPlot*>();
    const Engine engine = engines(&now).value(0);
    if (!plot) return QStringList("no LTM plot");
    const ChartSpec &spec = engine.scene()->spec();
    QList<QwtPlotCurve*> curves;
    for (QwtPlotItem *item : plot->itemList(QwtPlotItem::Rtti_PlotCurve)) curves << static_cast<QwtPlotCurve*>(item);
    const auto named = [&](const QString &name) -> QwtPlotCurve* { for (QwtPlotCurve *c : curves) if (c->title().text() == name) return c; return nullptr; };

    QStringList names;
    for (const MetricDetail &m : settings.metrics) names << m.uname;
    for (const MetricDetail &m : settings.metrics) {
        if (names.count(m.uname) > 1) continue; // can't be told apart in LTM
        const QwtPlotCurve *c = named(m.uname);
        const SeriesSpec *s = spec.find(m.uname);
        const auto differs = [&](const QString &what) { wrong << QString("%1, %2: %3").arg(settings.name, m.uname, what); };
        if (!c || !s) { if (c && c->dataSize() > 1 && c->maxYValue() != 0) differs("is not there"); continue; }
        compared++;

        const bool line = m.curveStyle == QwtPlotCurve::Lines, bar = m.curveStyle == QwtPlotCurve::Steps || m.curveStyle == QwtPlotCurve::Sticks;
        const bool symbol = !bar && c->style() != QwtPlotCurve::NoCurve && c->symbol() && c->symbol()->style() != QwtSymbol::NoSymbol;
        if ((s->type == SeriesSpec::Bar) != bar) differs("bars");
        if (bar && s->shaded != (c->brush().gradient() != nullptr)) differs("shading");
        if (!bar && (s->line != Qt::NoPen) != line) differs("a line");
        if (!bar && (s->symbol != Symbol::None) != symbol) differs("symbols");
        if (engine.scene()->hidden(s->id) == c->isVisible()) differs("hidden");
        if (!bar && (s->type == SeriesSpec::Area) != m.fillCurve) differs("filled");

        const AxisSpec *axis = spec.axis(s->yaxis);
        const double unit = axis->kind == AxisSpec::Time ? 3600 : 1;
        const bool any = s->data->column(s->y)->highest() != 0 || s->data->column(s->y)->lowest() != 0;
        const double from = plot->axisScaleDiv(c->yAxis()).lowerBound(), start = engine.scene()->range(s->yaxis).from / unit;
        // one that qwt fits starts at a round number, and we start at the lowest there is
        const bool fits = plot->axisAutoScale(c->yAxis()), flat = s->data->column(s->y)->highest() == s->data->column(s->y)->lowest();
        const double step = plot->axisStepSize(c->yAxis()) > 0 ? plot->axisStepSize(c->yAxis()) : plot->axisInterval(c->yAxis()).width() / 2;
        if (axis->zero == fits) differs("whether zero is on its axis");
        if (axis->labels != GColor(CPLOTMARKER) || axis->color != GColor(CPLOTMARKER)) differs("color of its axis, " + axis->labels.name() + " " + axis->color.name() + " not " + GColor(CPLOTMARKER).name());
        if (any && !flat && (fits ? start < from - 1e-6 || start - from > step : (from == 0) != (start == 0) || (from < 0) != (start < 0))) differs(QString("axis from %1 not %2").arg(start).arg(from));

        const MarkerSpec *trend = nullptr, *points = nullptr;
        for (const MarkerSpec &k : spec.markers) {
            if (k.series != s->id) continue;
            if (k.kind == MarkerSpec::Segments) trend = &k;
            if (k.kind == MarkerSpec::Points && k.values) points = &k;
        }
        int trends = 0;
        for (const MarkerSpec &k : spec.markers) trends += k.series == s->id && k.kind == MarkerSpec::Segments;
        const QwtPlotCurve *had = named(m.uname + " trend");
        if (!had) had = named(m.uname + " average");
        if (any && bool(had) != bool(trend)) differs("trend line");
        if (trends > 1) differs("more than one trend line");
        if (had && trend) {
            QVector<QPointF> theirs, ours;
            for (size_t i=0; i<had->dataSize(); i++) theirs << had->sample(i);
            for (const QLineF &l : trend->segments) { if (ours.isEmpty()) ours << l.p1(); ours << l.p2(); }
            if (shapeOf(theirs) != shapeOf(ours)) differs(QString("trend line is %1 not %2").arg(shapeOf(ours), shapeOf(theirs)));
        }
        if (had && trend && (trend->color.rgb() != had->pen().color().rgb() || trend->width != had->pen().widthF())) differs(QString("trend line %1 %2 not %3 %4").arg(trend->color.name()).arg(trend->width).arg(had->pen().color().name()).arg(had->pen().widthF()));
        const QwtPlotCurve *best = named(m.uname + " Best");
        if (!best) best = named("Best " + m.uname);
        if (best && any) for (size_t i=0; i<best->dataSize(); i++) {
            const double y = best->sample(i).y();
            if (y == 0) continue;
            bool found = false;
            if (points) for (int k : points->samples) found |= std::abs((*s->data->column(s->y))[k] / unit - y) <= std::abs(y) * 1e-6;
            if (!found) differs(QString("%1 is not marked").arg(y));
        }
        if (points && !best) differs("values are marked");
        if (points && best) {
            // LTM only showed as many as there are of the lowest when it had both, which are the highest. All that were asked for are here
            if (points->samples.count() > m.topN + m.lowestN) differs(QString("%1 are marked, not %2 and %3").arg(points->samples.count()).arg(m.topN).arg(m.lowestN));
            if (best->symbol() && points->color.rgb() != best->symbol()->brush().color().rgb()) differs(QString("marks are %1 not %2").arg(points->color.name(), best->symbol()->brush().color().name()));
        }
    }
    return wrong;
}

// What a chart of LTM could have besides its curves: zones, a table, a smooth curve, a baseline, and the activities of a point
void testExtras(Context *context, Results &results)
{
    using namespace ChartEngine;
    const QDate epoch(1900, 1, 1);
    const DateRange range(QDate(2026, 7, 1), QDate(2026, 11, 18), "Midweek");
    std::unique_ptr<UserChart> chart;
    int pictures = 0;
    const auto make = [&](int group, const QList<MetricDetail> &metrics, std::function<void(GenericChartInfo &)> change = {}) {
        chart.reset(new UserChart(NULL, context, true));
        chart->resize(700, 400);
        chart->show();
        chart->applySettings(converted(context, group, metrics, change)); // so it is also saved
        chart->setDateRange(range);
        settle(30);
        chart->grab().save(out.filePath(QString("ltm-extras-%1.png").arg(++pictures)));
        const auto shown = engines(chart.get()); // none when it is a table
        return shown.isEmpty() ? nullptr : shown[0].scene();
    };
    const MetricDetail distance = ltmMetric("total_distance", "Distance", "km", QwtPlotCurve::Lines), power = ltmMetric("average_power", "Power", "watts", QwtPlotCurve::Lines),
                       time = ltmMetric("workout_time", "Duration", "hours", QwtPlotCurve::Steps);
    const auto series = [&](int i) { return (chart.get()->*get(UserChartSeries())).value(i); };

    // zones that change on the way
    {
        Zones *zones = const_cast<Zones*>(context->athlete->zones("Bike"));
        const int had = zones->getRangeSize();
        const QDate first(2026, 7, 15), second(2026, 10, 7), began = zones->getStartDate(0);
        zones->setStartDate(0, first);
        zones->setZonesFromCP(zones->addZoneRange(second, zones->getCP(0) + 100, zones->getCP(0), zones->getCP(0) + 100, 20000, 1000));
        for (bool bars : { false, true }) {
            MetricDetail m = power;
            if (bars) m.curveStyle = QwtPlotCurve::Steps;
            const auto on = [](GenericChartInfo &info) { info.zones = true; };
            const ChartScene *scene = make(LTM_WEEK, { m }, on);
            const QVector<double> starts = series(0).xseries;
            // on the first day of the week that they start in, or where its bar is
            const auto place = [&](const QDate &day) { int i = -1; while (i+1 < starts.count() && starts[i+1] <= epoch.daysTo(day)) i++; return bars ? double(i) : starts.value(i); };
            QStringList wrong;
            int shaded = 0;
            QStringList names;
            for (const BandSpec &b : scene->spec().bands) {
                if (b.text.isValid()) { names << b.label; continue; }
                shaded++;
                const bool late = b.start == place(second);
                if (!late && (b.start != place(first) || b.stop != place(second))) wrong << QString("%1 to %2").arg(b.start).arg(b.stop);
                if (!zones->getZoneLows(late ? 1 : 0).contains(int(b.from))) wrong << QString("%1 W").arg(b.from);
            }
            const int each = zones->getZoneLows(0).count();
            // and they are drawn there, and nowhere before the first
            DrawList list;
            scene->draw(list);
            const Range dates = scene->range(scene->spec().series[0].xaxis);
            const double from = scene->plot().left() + (place(first) - dates.from) / dates.span() * scene->plot().width();
            int drawn = 0, early = 0;
            for (const auto &item : list) if (auto r = std::get_if<Shape>(&item)) for (const BandSpec &b : scene->spec().bands) if (b.color.isValid() && r->kind == Shape::Rect && r->color == b.color) {
                drawn++;
                early += r->a.x() < from - 0.5;
                break;
            }
            results.check(QString("power zones are shaded%1, each from when they start").arg(bars ? " behind bars" : ""), had == 1 && shaded == 2 * each && wrong.isEmpty() && names == zones->getZoneNames(1) && drawn >= 4 && !early,
                          QString("%1 there before, %2 of %3, %4 drawn, %5 too early, %6 | %7").arg(had).arg(shaded).arg(2 * each).arg(drawn).arg(early).arg(names.join(","), wrong.join(",")));
            const int without = make(LTM_WEEK, { m })->spec().bands.count(), others = make(LTM_WEEK, { distance }, on)->spec().bands.count();
            if (!bars) results.check("but not unless asked to, or without watts", !without && !others, QString("%1, %2").arg(without).arg(others));
        }
        zones->deleteRange(1);
        zones->setStartDate(0, began);
    }

    // a baseline
    {
        MetricDetail m = distance;
        m.curveStyle = QwtPlotCurve::Steps;
        m.baseline = 50;
        const ChartScene *scene = make(LTM_WEEK, { m });
        const SeriesSpec &s = scene->spec().series[0];
        const double base = scene->plot().bottom() - (50 - scene->range(s.yaxis).from) / scene->range(s.yaxis).span() * scene->plot().height();
        DrawList list;
        scene->draw(list);
        int bars = 0, off = 0;
        for (const auto &item : list) if (auto r = std::get_if<Shape>(&item)) {
            if (r->kind != Shape::Rect || !r->bottom.isValid()) continue;
            bars++;
            off += std::abs(r->a.y() - base) > 0.01 && std::abs(r->b.y() - base) > 0.01;
        }
        results.check("bars start at the baseline", bars > 5 && !off, QString("%1 bars, %2 do not").arg(bars).arg(off));
    }

    // a smooth curve goes through each of the points, and is not made of straight lines between them
    {
        MetricDetail m = distance;
        m.smooth = true;
        const ChartScene *scene = make(LTM_MONTH, { m });
        const SeriesSpec &s = scene->spec().series[0];
        const auto x = s.data->column(s.x)->values(), y = s.data->column(s.y)->values();
        QVector<QLineF> lines; // which are what is drawn, and not the samples
        if (s.drawn) for (int i=1; i<s.drawn->column(0)->count(); i++) lines << QLineF((*s.drawn->column(0))[i-1], (*s.drawn->column(1))[i-1], (*s.drawn->column(0))[i], (*s.drawn->column(1))[i]);
        int through = 0;
        double bend = 0;
        for (int i=0; i<int(x.size()); i++) for (const QLineF &l : lines) if (std::abs(l.x1() - x[i]) < 0.01 && std::abs(l.y1() - y[i]) < 0.01 * scene->range(s.yaxis).span()) { through++; break; }
        for (const QLineF &l : lines) for (int i=1; i<int(x.size()); i++) if (l.x1() >= x[i-1] && l.x1() < x[i])
            bend = std::max(bend, std::abs(l.y1() - (y[i-1] + (y[i] - y[i-1]) * (l.x1() - x[i-1]) / (x[i] - x[i-1]))));
        results.check("a smooth curve goes through the points", x.size() >= 4 && through >= int(x.size()) - 1 && s.line != Qt::NoPen && lines.count() > 3 * int(x.size()) && bend > 0.01 * scene->range(s.yaxis).span(),
                      QString("%1 of %2 points, %3 lines, %4 from straight").arg(through).arg(x.size()).arg(lines.count()).arg(bend));
    }

    // as a table, and as a file. What they have is added up from the activities here
    {
        MetricDetail high = distance;
        high.topN = 1;
        make(LTM_MONTH, { high, time }, [](GenericChartInfo &info) { info.table = true; });
        ChartTable *table = chart->findChild<ChartTable*>();
        QMap<QString, QPair<double, double>> want;
        for (RideItem *item : context->athlete->rideCache->rides()) if (!item->planned && range.pass(item->dateTime.date())) {
            auto &sum = want[item->dateTime.date().toString("yyyy-MM") + "-01"];
            sum.first += item->getForSymbol("total_distance", true);
            sum.second += item->getForSymbol("workout_time", true);
        }
        const auto seconds = [](const QString &text) { double all = 0; for (const QString &part : text.split(":")) all = all * 60 + part.toDouble(); return all; };
        const QStringList lines = Utils::csv(chart->rows()).split("\n", Qt::SkipEmptyParts);
        QStringList wrong;
        for (const QString &line : lines.mid(1)) {
            const QStringList cells = line.split(",");
            const auto sum = want.value(cells.value(0));
            if (cells.count() != 3 || std::abs(cells[1].toDouble() - sum.first) > 0.06 || std::abs(seconds(cells[2]) - sum.second) > 1.5) wrong << line + QString(" not %1 %2").arg(sum.first).arg(sum.second);
        }
        const QAbstractItemModel *model = table->model();
        int marked = -1, highest = -1;
        double most = 0;
        for (int row=0; row<model->rowCount(); row++) {
            const QModelIndex cell = model->index(row, 1);
            if (cell.data(Qt::BackgroundRole).isValid()) marked = marked == -1 ? row : -2;
            if (cell.data().toDouble() > most) { most = cell.data().toDouble(); highest = row; }
        }
        results.check("a chart can be a table", table->isVisible() && engines(chart.get()).isEmpty() && !chart->findChild<GenericChart*>()->isVisible() && model->rowCount() == 5 && model->index(0, 0).data().toString() == "Jul 2026" && marked == highest && marked >= 0,
                      QString("%1 rows from %2, %3 marked, %4 highest").arg(model->rowCount()).arg(model->index(0, 0).data().toString()).arg(marked).arg(highest));
        results.check("and is saved as CSV, with the values of its activities", lines.count() == 6 && lines[0].endsWith("Distance (km),Duration") && wrong.isEmpty(), lines.value(0) + " | " + wrong.join("; "));
        const auto turn = [&](bool on) {
            QJsonObject a = QJsonDocument::fromJson(chart->settings().toUtf8()).object();
            a["table"] = on;
            chart->applySettings(QString::fromUtf8(QJsonDocument(a).toJson()));
            chart->setDateRange(range);
            settle(30);
            return chart->findChild<ChartTable*>()->isVisible() == on && engines(chart.get()).isEmpty() == on;
        };
        const bool off = turn(false), on = turn(true);
        results.check("it can be a chart again, and a table", off && on, QString("%1 %2").arg(off).arg(on));
        make(LTM_MONTH, { distance, time });
        results.check("one that is not a table has the same to export", !chart->findChild<ChartTable*>()->isVisible() && chart->findChild<GenericChart*>()->isVisible() && Utils::csv(chart->rows()) == lines.join("\n") + "\n");
    }

    // a point has the activities of its period
    for (int group : { LTM_DAY, LTM_WEEK, LTM_MONTH, LTM_YEAR, LTM_ALL, LTM_TOD }) for (bool bars : { false, true }) {
        MetricDetail m = distance;
        if (bars) m.curveStyle = QwtPlotCurve::Steps;
        const ChartScene *scene = make(group, { m });
        const SeriesSpec &s = scene->spec().series[0];
        const auto y = s.data->column(s.y)->values();
        int most = 0;
        for (int i=0; i<int(y.size()); i++) if (y[i] > y[most]) most = i;
        chart->findChild<GenericChart*>()->sampleClicked(0, s.id, most);
        double sum = 0;
        int rows = 0;
        bool shown = false;
        if (QWidget *pane = (chart.get()->*get(UserChartPopup())).widget()) {
            shown = pane->isVisible();
            for (QTableWidget *t : (chart.get()->*get(UserChartPopup())).popup(context)->findChildren<QTableWidget*>()) if (t->columnCount() == 2) { rows = t->rowCount(); for (int i=0; i<rows; i++) sum += t->item(i, 1)->text().toDouble(); }
            pane->hide();
        }
        results.check(QString("a point by %1%2 has its activities").arg(LTMConvert::period(group), bars ? " with bars" : ""), shown && rows > 0 && std::abs(sum - y[most]) < 0.06 * rows + 0.01, QString("%1 of them, %2 km, the point is %3").arg(rows).arg(sum).arg(y[most]));
    }

    // and all this is on the pages of settings
    GenericChartInfo info;
    QList<GenericSeriesInfo> all(1);
    QList<GenericAxisInfo> axes;
    info.zones = info.table = all[0].smooth = true;
    all[0].base = 12.5;
    EditUserSeriesDialog dialog(context, true, all[0], FormulaParameters());
    dialog.okClicked();
    GenericChartInfo info2;
    QList<GenericSeriesInfo> all2;
    UserChart::read(UserChart::write(info, all, axes), info2, all2, axes);
    results.check("and it is kept by the dialog of a curve, and saved", info2.zones && info2.table && all2.value(0).smooth && all2.value(0).base == 12.5);
}

// A window of LTM as it was saved is a User Chart when it is opened
void testRetiredLTM(Context *context, Results &results)
{
    using namespace ChartEngine;
    typedef QList<QStringList> Saved;
    const auto settingsOf = [](GcChartWindow *chart) { for (const ChartProperty &p : ChartProperty::read(chart)) if (p.name == "settings") return p.value; return QString(); };
    const auto object = [&](GcChartWindow *chart) { return QJsonDocument::fromJson(settingsOf(chart).toUtf8()).object(); };

    // those of the layouts we ship
    int opened = 0;
    QStringList wrong;
    for (const QString &file : { "home-perspectives.xml", "plan-perspectives.xml" }) {
        const QString text = textOf(qEnvironmentVariable("GC_BASELINE_REPO") + "/src/Resources/xml/" + file);
        auto i = QRegularExpression("<chart id=\"7\"(.*?)</chart>", QRegularExpression::DotMatchesEverythingOption).globalMatch(text);
        while (i.hasNext()) {
            const QString body = i.next().captured(1);
            Saved saved;
            Properties had;
            auto k = QRegularExpression("<property name=\"(\\w+)\" type=\"(\\w+)\" value=\"([^\"]*)\"").globalMatch(body);
            while (k.hasNext()) {
                const auto m = k.next();
                saved << QStringList { m.captured(1), m.captured(2), m.captured(3) };
                had.insert(m.captured(1), { m.captured(2), m.captured(3) });
            }
            const auto chart = openSaved(context, GcWindowTypes::LTM, saved);
            opened++;
            Properties now;
            for (const ChartProperty &p : ChartProperty::read(chart.get())) now.insert(p.name, { p.type, p.value });
            QStringList bad = becameTrend(had, now, QString::number(chart->type()));
            for (const ChartProperty &p : ChartProperty::read(chart.get())) if (p.name == "bin" || p.name == "preset" || p.type == "LTMSettings") bad << "saves " + p.name;
            const auto again = openSaved(context, chart->type(), { { "settings", "QString", settingsOf(chart.get()) } });
            if (settingsOf(again.get()) != settingsOf(chart.get())) bad << "changes when loaded again";
            if (!bad.isEmpty()) wrong << had["title"].second + ": " + bad.join(", ");
        }
    }
    results.check("the LTM windows of a layout are opened as User Charts", opened > 10 && wrong.isEmpty(), QString("%1 of them. %2").arg(opened).arg(wrong.join("; ")));
    const auto pmc = openSaved(context, GcWindowTypes::PerformanceManager, {}), blank = openSaved(context, GcWindowTypes::LTM, {});
    results.check("so is a Performance Manager, and a new one", object(pmc.get())["SERIES"].toArray().count() == 3 && object(blank.get())["kind"].toString().trimmed() == "trend" && object(blank.get())["SERIES"].toArray().count() > 0,
                  QString("%1 curves, and %2 with %3").arg(object(pmc.get())["SERIES"].toArray().count()).arg(object(blank.get())["kind"].toString()).arg(object(blank.get())["SERIES"].toArray().count()));

    // a chart file ends any text with a space, so that is what no filter looks like in one
    QStringList filters;
    for (int id : { int(GcWindowTypes::LTM), 34 }) for (const char *none : { "search: ", "filter: ", "search:", "" }) {
        const auto chart = openSaved(context, id, { { "filter", "QString", none }, { "useSelected", "int", "0" } });
        if (!SearchFilterBox::isNull(object(chart.get())["filter"].toString()) || object(chart.get())["filter"].toString() != "") filters << QString("%1 '%2'").arg(id).arg(none);
    }
    results.check("a chart file with no filter has none", filters.isEmpty(), filters.join(", "));

    // one that follows the sidebar, and one that doesn't
    const QList<LTMSettings> presets = context->athlete->presets;
    context->athlete->presets.clear();
    for (const auto &one : ltmCharts()) if (one.first == "charts.xml" && context->athlete->presets.count() < 3) context->athlete->presets << one.second;
    const auto curvesOf = [&](GcChartWindow *chart) { QStringList names; for (const QJsonValue &v : object(chart)["SERIES"].toArray()) names << v.toObject()["name"].toString().trimmed(); return names; };
    QStringList followed;
    for (bool follows : { true, false }) {
        const QByteArray bytes = encode(context->athlete->presets[0]);
        const auto chart = openSaved(context, GcWindowTypes::LTM, { { "bin", "int", "2" }, { "events", "bool", "1" }, { "preset", "bool", follows ? "1" : "0" }, { "settings", "LTMSettings", QString(bytes.toBase64()) } });
        const auto saved = openSaved(context, chart->type(), { { "settings", "QString", settingsOf(chart.get()) } }); // and once it is saved as what it is now
        for (GcChartWindow *c : { chart.get(), saved.get() }) {
            const QStringList before = curvesOf(c);
            context->notifyPresetSelected(1);
            context->notifyPresetSelected(99);
            const QStringList after = curvesOf(c);
            QStringList want;
            for (const MetricDetail &m : context->athlete->presets[follows ? 1 : 0].metrics) want << m.uname;
            const QJsonObject a = object(c);
            if (after != want || (before == after) == follows || a["values"].toObject()["$group"].toString().trimmed() != "month" || !a["events"].toBool() || c->property("preset").toBool() != follows) followed << QString("%1: %2").arg(follows).arg(after.join(","));
            context->notifyPresetSelected(0);
        }
    }

    // what a window had besides its curves is what can be seen
    {
        const int lines = QwtPlotCurve::Lines, steps = QwtPlotCurve::Steps;
        const QDate from(2026,8,3), to(2026,10,4);
        const auto window = [&](const QList<MetricDetail> &metrics, const Saved &with) {
            LTMSettings of;
            of.metrics = metrics;
            Saved saved { { "bin", "int", "1" }, { "settings", "LTMSettings", QString(encode(of).toBase64()) } };
            saved << with;
            auto chart = openSaved(context, GcWindowTypes::LTM, saved);
            chart->resize(700, 400);
            chart->show();
            chart->setProperty("dateRange", QVariant::fromValue<DateRange>(DateRange(QDate(2026,6,22), QDate(2026,12,21), "Baseline")));
            settle(50);
            return chart;
        };
        const auto ofPower = window({ ltmMetric("average_power", "Power", "watts", lines) }, { { "shade", "bool", "1" } });
        const auto plain = window({ ltmMetric("average_power", "Power", "watts", lines) }, { { "shade", "bool", "0" } });
        const auto bands = [](GcChartWindow *w) { return engines(w).value(0).scene()->spec().bands.count(); };
        results.check("a window with zones shaded has them", bands(ofPower.get()) > 5 && !bands(plain.get()), QString("%1 and %2").arg(bands(ofPower.get())).arg(bands(plain.get())));
        const auto table = window({ ltmMetric("total_distance", "Distance", "km", lines) }, { { "data", "bool", "1" } });
        const ChartTable *numbers = table->findChild<ChartTable*>();
        results.check("one of data is a table", numbers && numbers->isVisible() && numbers->model()->rowCount() > 20, QString::number(numbers ? numbers->model()->rowCount() : -1));
        const auto stacked = window({ ltmMetric("total_distance", "Distance", "km", steps, true), ltmMetric("coggan_tss", "Stress", "km", steps, true) }, {});
        const ChartSpec &bars = engines(stacked.get()).value(0).scene()->spec();
        results.check("one with stacked bars has them on top of each other", bars.bars == ChartSpec::Stacked && bars.series.count() == 2 && bars.series[0].type == SeriesSpec::Bar, QString("%1 series").arg(bars.series.count()));
        const auto apart = window({ ltmMetric("total_distance", "Distance", "km", lines), ltmMetric("average_hr", "Heart", "bpm", lines) }, { { "stack", "bool", "1" } });
        results.check("and one of a stack has a plot for each", engines(apart.get()).value(0).count() == 2, QString::number(engines(apart.get()).value(0).count()));
        const auto dates = window({ ltmMetric("total_distance", "Distance", "km", lines) }, { { "fromDate", "QDate", from.toString() }, { "toDate", "QDate", to.toString() }, { "useSelected", "int", "2" } });
        const QVector<double> x = (dates->findChild<UserChart*>()->*get(UserChartSeries())).value(0).xseries;
        const QDate epoch(1900,1,1);
        results.check("one with dates of its own has those", !x.isEmpty() && epoch.addDays(x.first()) >= from && epoch.addDays(x.first()) <= from.addDays(6) && epoch.addDays(x.last()) <= to && epoch.addDays(x.last()) >= to.addDays(-7),
                      x.isEmpty() ? "nothing" : epoch.addDays(x.first()).toString(Qt::ISODate) + " to " + epoch.addDays(x.last()).toString(Qt::ISODate));

        // the activities of a point, for a best and another curve
        const auto both = window({ ltmMetric("total_distance", "Distance", "km", lines), ltmBest("Best", RideFile::watts) }, { { "bin", "int", "2" } });
        UserChart *shown = both->findChild<UserChart*>();
        const GenericSeriesInfo peak = (shown->*get(UserChartSeries())).value(1);
        const int highest = std::max_element(peak.yseries.constBegin(), peak.yseries.constEnd()) - peak.yseries.constBegin();
        QStringList cells;
        double most = 0;
        if (highest < peak.xseries.count()) {
            shown->showActivities("Best", highest, peak.xseries[highest]);
            for (QTableWidget *t : (shown->*get(UserChartPopup())).popup(context)->findChildren<QTableWidget*>()) if (t->columnCount() == 3) for (int i=0; i<t->rowCount(); i++) { cells << t->item(i, 2)->text(); most = std::max(most, cells.last().toDouble()); }
            (shown->*get(UserChartPopup())).widget()->hide();
        }
        results.check("the activities of a point have their bests", cells.count() > 1 && most > 0 && std::abs(most - peak.yseries[highest]) <= 1, cells.join(" ") + QString(", the point is %1").arg(peak.yseries.value(highest)));

        // the names of a layout that we ship, in the language of the user
        {
            const RideMetric *metric = RideMetricFactory::instance().rideMetric("total_distance");
            MetricDetail m = ltmMetric("total_distance", metric->internalName(), "km", lines);
            m.units = "km";
            const auto named = window({ m }, {});
            RetiredLTM *retired = dynamic_cast<RetiredLTM*>(named.get());
            QString is;
            if (retired) {
                const QString name = metric->name();
                const_cast<RideMetric*>(metric)->setName("Strecke");
                LTMSettings settings = retired->curves();
                settings.translateMetrics(true);
                retired->setCurves(settings);
                const_cast<RideMetric*>(metric)->setName(name);
                is = (named->findChild<UserChart*>()->*get(UserChartSeries())).value(0).name;
            }
            results.check("a chart of a layout has the names of the user's language", is == "Strecke", is);
        }

        // and what is exported is written
        {
            const QString file = QDir::tempPath() + QString("/chart-export-%1.csv").arg(QCoreApplication::applicationPid());
            const QList<QStringList> rows = shown->rows();
            QTimer::singleShot(200, context->mainWindow, [&]() {
                for (QWidget *w : QApplication::topLevelWidgets()) if (QFileDialog *dialog = qobject_cast<QFileDialog*>(w)) { dialog->findChild<QLineEdit*>()->setText(file); QMetaObject::invokeMethod(dialog, "accept"); }
            });
            Utils::saveCSV(both.get(), "Export", "Chart", rows);
            const QString text = textOf(file);
            QFile::remove(file);
            results.check("the numbers of a chart are written to a file", rows.count() > 3 && text == Utils::csv(rows), QString("%1 characters").arg(text.count()));
        }
    }

    // One that was changed in the sidebar is a User Chart, and those that were not are as LTM saved them
    {
        LTMSidebar *sidebar = context->mainWindow->findChild<LTMSidebar*>();
        QList<LTMSettings> &list = context->athlete->presets;
        const QByteArray before = encode(list[1]);
        QString seen;
        const auto answer = [&](const std::function<void(GcWindowDialog *)> &change, bool ok) {
            QTimer::singleShot(200, context->mainWindow, [&seen, change, ok]() {
                GcWindowDialog *dialog = qobject_cast<GcWindowDialog*>(QApplication::activeModalWidget());
                if (!dialog) { seen += "no dialog;"; return; }
                if (change) change(dialog);
                ok ? dialog->okClicked() : dialog->cancelClicked();
            });
        };
        const auto window = [](GcWindowDialog *dialog) { return dialog->findChild<UserChartWindow*>(); };
        answer([&](GcWindowDialog *d) { window(d)->setProperty("settings", QString()); }, false);
        const bool cancelled = !sidebar->setupPreset(list[1]);
        answer({}, true);
        const bool looked = sidebar->setupPreset(list[1]);
        results.check("a chart in the sidebar is as it was if it is only looked at", cancelled && looked && list[1].chart.isEmpty() && encode(list[1]) == before && seen.isEmpty(), seen + QString("%1 %2 ").arg(cancelled).arg(looked) + list[1].chart.left(200));

        // take a curve out, and make another
        QString left;
        answer([&](GcWindowDialog *d) {
            QJsonObject a = QJsonDocument::fromJson(window(d)->settings().toUtf8()).object();
            QJsonArray series = a["SERIES"].toArray();
            series.removeLast();
            left = series.last().toObject()["name"].toString().trimmed();
            a["SERIES"] = series;
            window(d)->applySettings(QString::fromUtf8(QJsonDocument(a).toJson()));
            for (QLineEdit *title : d->findChildren<QLineEdit*>(Qt::FindDirectChildrenOnly)) title->setText("Changed <here> & \"there\"");
        }, true);
        sidebar->setupPreset(list[1]);
        LTMSettings fresh;
        answer([&](GcWindowDialog *d) { window(d)->applySettings(list[1].chart); }, true);
        sidebar->setupPreset(fresh);
        list << fresh;

        QString xml;
        LTMChartParser::serializeToQString(&xml, list);
        QXmlInputSource source;
        source.setData(xml);
        QXmlSimpleReader reader;
        LTMChartParser parser;
        reader.setContentHandler(&parser);
        reader.parse(source);
        const QList<LTMSettings> read = parser.getSettings();
        bool same = read.count() == 4 && xml.count("userchart=") == 2;
        for (int i=0; same && i<4; i++) same = read[i].chart == list[i].chart && read[i].name == list[i].name && encode(read[i]) == encode(list[i]);
        results.check("one that is changed is saved beside what it was, and so is a new one", same && read[1].name == "Changed <here> & \"there\"" && read[1].metrics.count() == decode(before).metrics.count() && !read[0].chart.size() && read[3].chart.size(),
                      seen + QString("%1 read, %2").arg(read.count()).arg(xml.count("userchart=")));

        const auto library = openSaved(context, GcWindowTypes::LTM, { { "bin", "int", "2" }, { "preset", "bool", "1" }, { "settings", "LTMSettings", QString(encode(list[0]).toBase64()) } });
        context->notifyPresetSelected(1);
        const QStringList shown = curvesOf(library.get());
        const QString group = object(library.get())["values"].toObject()["$group"].toString().trimmed();
        results.check("and is what is shown when it is selected, grouped as the chart is", shown.count() == decode(before).metrics.count() - 1 && shown.last() == left && group == "month" && library->property("subtitle").toString() == read[1].name, shown.join(",") + " by " + group);
    }
    context->athlete->presets = presets;
    results.check("one that follows the sidebar shows what is selected there, grouped as it was", followed.isEmpty(), followed.join("; "));

    // seasons, events and today
    Seasons *seasons = context->athlete->seasons;
    const QList<Season> had = seasons->seasons;
    const QDate today = QDate::currentDate(), starts = today.addDays(-60), race = today.addDays(20);
    const DateRange year(today.addDays(-100), today.addDays(40), "This");
    Season build, other;
    build.setName("Build");
    build.setAbsoluteStart(starts);
    build.setAbsoluteEnd(today.addDays(60));
    build.events << SeasonEvent("Race", race) << SeasonEvent("Long ago", today.addDays(-300)) << SeasonEvent("Same day", race);
    other = build;
    other.events.clear();
    other.setName("This"); // what is shown is not a line on it
    seasons->seasons = { build, other };
    const QDate epoch(1900, 1, 1);
    int pictures = 0;
    const auto lines = [&](const QString &chart, QPair<double, double> *axis = nullptr) {
        UserChart shown(NULL, context, true);
        shown.resize(700, 400);
        shown.show();
        shown.applySettings(chart);
        shown.setDateRange(year);
        settle(30);
        shown.grab().save(out.filePath(QString("ltm-lines-%1.png").arg(++pictures)));
        const ChartScene *scene = engines(&shown).value(0).scene();
        QMap<QString, double> at;
        for (const MarkerSpec &m : scene->spec().markers) if (m.kind == MarkerSpec::Level) at.insert(m.label, m.at);
        if (axis) *axis = { scene->range(scene->spec().series.value(0).xaxis).from, scene->range(scene->spec().series.value(0).xaxis).to };
        return at;
    };
    const auto chartOf = [&](int style, bool events, int group) { return converted(context, group, { ltmMetric("total_distance", "Distance", "km", style) }, {}, events); };
    QPair<double, double> axis;
    const auto on = lines(chartOf(QwtPlotCurve::Lines, true, LTM_DAY), &axis), off = lines(chartOf(QwtPlotCurve::Lines, false, LTM_DAY)), bars = lines(chartOf(QwtPlotCurve::Steps, true, LTM_DAY));
    const auto is = [&](const QMap<QString, double> &at, double from) { return at.count() == 4 && at["Build"] == epoch.daysTo(starts) - from && at["Race"] == epoch.daysTo(race) - from && at["Same day"] == at["Race"] && at["Today"] == epoch.daysTo(today) - from; };
    results.check("there are lines for seasons, events and today", is(on, 0) && off.keys() == QStringList("Today"), QStringList(on.keys()).join(",") + " | " + QStringList(off.keys()).join(","));
    results.check("and on bars, where their period is", is(bars, epoch.daysTo(year.from)), QStringList(bars.keys()).join(",") + QString(" %1").arg(bars.value("Race")));

    // bars are as dark as those of LTM, at whatever height
    {
        UserChart shown(NULL, context, true);
        shown.resize(700, 400);
        shown.show();
        shown.applySettings(chartOf(QwtPlotCurve::Steps, false, LTM_WEEK));
        shown.setDateRange(year);
        settle(30);
        const ChartScene *scene = engines(&shown).value(0).scene();
        const SeriesSpec &s = scene->spec().series[0];
        const QRectF plot = scene->plot();
        QColor full = s.color, dark = s.color.darker();
        int bars = 0, wrong = 0;
        const auto asLTM = [&](const QColor &c, double y) {
            const double p = (y - plot.top()) / plot.height();
            return std::abs(c.redF() - (dark.redF() + (full.redF() - dark.redF()) * p)) < 0.01 && std::abs(c.blueF() - (dark.blueF() + (full.blueF() - dark.blueF()) * p)) < 0.01 && std::abs(c.alpha() - (255 - 55 * p)) < 2;
        };
        DrawList list;
        scene->draw(list);
        for (const auto &item : list) if (auto r = std::get_if<Shape>(&item)) {
            if (r->kind != Shape::Rect || !r->bottom.isValid() || r->a.x() < plot.left()) continue;
            bars++;
            wrong += !asLTM(r->color, r->a.y()) || !asLTM(r->bottom, r->b.y()) || r->color == r->bottom;
        }
        results.check("bars are darker towards the top, as those of LTM were", s.shaded && bars > 10 && !wrong, QString("%1 bars, %2 wrong").arg(bars).arg(wrong));
    }
    results.check("all the dates are there, with or without anything on them", axis.first == epoch.daysTo(year.from) && axis.second == epoch.daysTo(year.to), QString("%1 to %2").arg(axis.first).arg(axis.second));
    seasons->seasons = had;
}

// what a chart was saved with that is not as those of the athlete here are: in another language, or from another version
struct Translated : public QTranslator
{
    QHash<QString, QString> words;
    Translated(const QHash<QString, QString> &words) : words(words) { qApp->installTranslator(this); }
    ~Translated() { qApp->removeTranslator(this); }
    bool isEmpty() const override { return false; }
    QString translate(const char *, const char *text, const char *, int) const override { return words.value(text); }
};

void testAsSaved(Context *context, const DateRange &range, Results &results)
{
    using namespace ChartEngine;
    const auto convert = [&](const QList<MetricDetail> &metrics, int group = LTM_WEEK) { return convertedWhole(context, ltmSettings(group, metrics)); };
    std::unique_ptr<UserChart> chart;
    const auto open = [&](const QString &saved, const DateRange &dates) {
        chart.reset(new UserChart(NULL, context, true));
        chart->resize(700, 400);
        chart->show();
        chart->applySettings(saved);
        chart->setDateRange(dates);
        settle(30);
    };
    const auto seriesOf = [&](int i) { return (chart.get()->*get(UserChartSeries())).value(i); };

    // fields of the user, one with a space and one that a formula can't have
    QList<FieldDefinition> &fields = GlobalContext::context()->rideMetadata->*get(MetadataFields());
    const QList<FieldDefinition> had = fields;
    fields << FieldDefinition("Workout", "Recovery Hours", GcFieldType::FIELD_DOUBLE, false, false, QStringList(), "") << FieldDefinition("Workout", "5 min W/kg", GcFieldType::FIELD_DOUBLE, false, false, QStringList(), "");
    {
        RideItem *ride = NULL;
        for (RideItem *item : context->athlete->rideCache->rides()) if (!item->planned && range.pass(item->dateTime.date())) ride = item;
        const QString before = ride->getText("Recovery Hours", "");
        ride->metadata().insert("Recovery Hours", "36");
        MetricDetail m = ltmMetric("Recovery_Hours", "Recovery Hours", "");
        m.type = METRIC_META;
        const Whole w = convert({ m });
        open(w.saved, range);
        const QVector<double> y = seriesOf(0).yseries;
        results.check("a field with a space in its name is converted", w.without.isEmpty() && y.count(36) == 1, w.without.join("; ") + QString(" %1 values").arg(y.count()));
        ride->metadata().remove("Recovery Hours");
        m.symbol = "5_min_W/kg";
        m.name = m.uname = "5 min W/kg";
        const Whole none = convert({ m });
        results.check("one with a name that a formula can't have is said to be left out", none.without.count() == 1 && none.all.isEmpty() && none.info.description.contains(none.without.value(0)), none.without.join("; "));
    }
    fields = had;

    // as it was saved in German
    MetricDetail ramp = ltmMetric("coggan_tss", "RR", "Anstieg"), secs = ltmMetric("", "Time", "Sekunden"), best = ltmBest("Speed", RideFile::kph);
    best.uunits = "kph";
    ramp.type = METRIC_STRESS;
    ramp.stressType = STRESS_RR;
    secs.type = METRIC_FORMULA;
    secs.formula = "Duration";
    secs.formulaType = RideMetric::Total;
    QString german;
    {
        Translated words({ { "Ramp", "Anstieg" }, { "seconds", "Sekunden" }, { "hours", "Stunden" }, { "Data", "Daten" }, { "Metric", "Metrik" }, { "kph", "km/h" }, { "Speed", "Tempo" } });
        const Whole w = convert({ ramp, secs, best, ltmMetric("total_distance", "Strecke", "km") });
        results.check("a ramp is a sum in another language", w.all.value(0).values.value("$rule").toString() == "sum", w.all.value(0).values.value("$rule").toString());
        results.check("and a formula in seconds is in hours", w.all.value(1).string1.contains("/3600") && w.all.value(1).yname == "Stunden", w.all.value(1).yname);
        german = w.saved;
        ChartCurve::all(context, "$group");
    }
    open(german, range);
    {
        const QList<ChartCurve> kinds = ChartCurve::all(context, "$group");
        QStringList is;
        for (int i : { 0, 2, 3 }) is << QString::number(ChartCurve::find(kinds, seriesOf(i).string1));
        results.check("a curve is known for what it is when the language has changed", is == QStringList({ "2", "1", "0" }) && !chart->settings().contains("Daten") && seriesOf(2).yname == "kph", is.join(" ") + ", in " + seriesOf(2).yname);
    }

    // a measure, when the units have changed, and when there is another field in place of one there was
    {
        const auto of = [&]() { return ChartCurve::make(ChartCurve::Measure, context, "$group").string1; };
        GlobalContext::context()->useMetricUnits = false;
        const QString pounds = of();
        GlobalContext::context()->useMetricUnits = true;
        const QString now = of(), code = "\"" + context->athlete->measures->getFieldSymbols(0).value(1) + "\"";
        QString replaced = now;
        replaced.replace(code, "\"GONE\"");
        const QList<ChartCurve> kinds = ChartCurve::all(context, "$group");
        const int same = ChartCurve::find(kinds, pounds), other = ChartCurve::find(kinds, replaced);
        results.check("a measure is known in other units, and not when it had other fields", pounds != now && replaced != now && same == ChartCurve::Measure && other == -1, QString("%1 and %2").arg(same).arg(other));
        QList<GenericSeriesInfo> series(2);
        series[0].string1 = pounds;
        series[1].string1 = replaced;
        ChartCurve::relabel(series, context, "$group");
        results.check("so it is not made one of another field", series[0].string1 == now && series[1].string1 == replaced);
    }

    // an axis keeps its settings when it is called something else in other units
    {
        Whole w = convert({ ltmMetric("total_distance", "Distance", "km"), ltmMetric("average_hr", "Heart", "bpm") });
        for (GenericAxisInfo &axis : w.axes) if (axis.name == "km") {
            axis.zero = axis.fixed = true;
            axis.miny = 7;
            axis.maxy = 77;
        }
        open(UserChart::write(w.info, w.all, w.axes), range);
        const auto says = [&]() {
            Whole now;
            UserChart::read(chart->settings(), now.info, now.all, now.axes);
            QStringList axes;
            for (const GenericAxisInfo &axis : now.axes) if (axis.orientation == Qt::Vertical) axes << QString("%1 %2 %3 %4 %5").arg(axis.name.trimmed()).arg(axis.zero).arg(axis.fixed).arg(axis.miny).arg(axis.maxy);
            return axes;
        };
        QStringList are { says().value(0) };
        for (bool metric : { false, true }) {
            GlobalContext::context()->useMetricUnits = metric;
            chart->configChanged(CONFIG_UNITS);
            are << says().value(0);
        }
        results.check("an axis keeps its settings when the units change", are == QStringList({ "km 1 1 7 77", "miles 1 1 7 77", "km 1 1 7 77" }) && says().count() == 2, are.join(", "));
        (chart.get()->*get(UserChartSeries()))[0].string1.replace("Distance", "Duration");
        chart->settingsTool()->refreshSeriesTab(); // as its dialog does
        results.check("but another one doesn't have them", !says().value(0).contains("77"), says().join(", "));
    }

    // and so do both when curves that shared one don't any more
    {
        const auto of = [&](const char *symbol) { const RideMetric *m = RideMetricFactory::instance().rideMetric(symbol); return ltmMetric(symbol, m->name(), m->units(true)); };
        Whole w = convert({ of("distance_swim"), of("average_stride_length"), of("total_distance") });
        for (GenericAxisInfo &axis : w.axes) if (axis.orientation == Qt::Vertical) {
            axis.zero = axis.fixed = true;
            axis.maxy = 77;
        }
        const int before = w.axes.count();
        open(UserChart::write(w.info, w.all, w.axes), range);
        GlobalContext::context()->useMetricUnits = false;
        chart->configChanged(CONFIG_UNITS);
        Whole now;
        UserChart::read(chart->settings(), now.info, now.all, now.axes);
        GlobalContext::context()->useMetricUnits = true;
        QStringList axes;
        bool kept = true;
        for (const GenericAxisInfo &axis : now.axes) if (axis.orientation == Qt::Vertical) {
            axes << axis.name.trimmed();
            kept &= axis.zero && axis.fixed && axis.maxy == 77;
        }
        results.check("and so do two that were one", kept && before == 3 && now.axes.count() == 4, QString("%1 axes, then ").arg(before) + axes.join(", "));
    }

    // each x axis has rows of its own in a table, but dates go together
    {
        const auto rows = [&](const QString &type) {
            open(QString("{\"title\":\"T\",\"type\":1,\"SERIES\":[{\"name\":\"A\",\"xname\":\"a\",\"yname\":\"y\",\"program\":\"{ x { c(1,2); } y { c(10,20); } }\"},"
                         "{\"name\":\"B\",\"xname\":\"b\",\"yname\":\"y\",\"program\":\"{ x { c(2,3); } y { c(30,40); } }\"}],"
                         "\"AXES\":[{\"name\":\"a\",\"type\":%1,\"orientation\":1},{\"name\":\"b\",\"type\":%1,\"orientation\":1}]}").arg(type), range);
            QStringList all;
            for (const QStringList &row : chart->rows()) all << row.join(",");
            return all;
        };
        const QStringList numbers = rows(QString::number(GenericAxisInfo::CONTINUOUS)), dates = rows(QString::number(GenericAxisInfo::DATERANGE));
        results.check("a table has the values of curves with another x axis", numbers == QStringList({ "a / b,A (y),B (y)", "1,10.0,", "2,20.0,", "2,,30.0", "3,,40.0" }), numbers.join(" | "));
        // beside one that is grouped, whose hours and empty days are not those of the other
        const auto beside = [&](int group) {
            Whole w = convert({ ltmMetric("total_distance", "Distance", "km") }, group);
            GenericSeriesInfo other;
            other.name = "Other";
            other.xname = "watts";
            other.yname = "count";
            other.string1 = "{ x { c(100,200,250); } y { c(5,0,7); } }";
            open(UserChart::write(w.info, w.all << other, w.axes), range);
            QStringList all;
            const QList<QStringList> rows = chart->rows();
            for (const QStringList &row : rows.mid(rows.count() - 3)) all << row.join(",");
            return QStringList(rows.value(0).value(0)) + all;
        };
        const QStringList hours = beside(LTM_TOD), days = beside(LTM_DAY), three { "100,,5.0", "200,,0.0", "250,,7.0" };
        results.check("nor are they hours, or left out, beside one that is grouped", hours.mid(1) == three && days.mid(1) == three && hours[0].endsWith(" / watts") && hours[0] != days[0], hours.join(" | ") + " and " + days.join(" | "));
        results.check("and those of the same day in one row", dates.mid(1) == QStringList({ "1900-01-02,10.0,", "1900-01-03,20.0,30.0", "1900-01-04,,40.0" }), dates.join(" | "));
    }

    // what can't be chosen any more, and the others that were taken for something else
    MetricDetail gone = ltmMetric("", "Old model", "watts");
    gone.type = METRIC_ESTIMATE;
    gone.model = "velo";
    gone.estimate = ESTIMATE_CP;
    const Whole model = convert({ gone, ltmMetric("total_distance", "Distance", "km") });
    results.check("a model there is no more is said to be left out, and is not another", model.without.count() == 1 && model.all.count() == 1 && model.without[0].contains("velo"), model.without.join("; "));

    MetricDetail line = ltmMetric("total_distance", "Line", "km"), sticks = ltmMetric("total_distance", "Sticks", "km", QwtPlotCurve::Sticks);
    line.stack = sticks.stack = true;
    line.topN = 3;
    line.baseline = 2;
    const Whole stack = convert({ line, sticks });
    results.check("only bars were stacked", stack.info.type == GC_CHART_LINE && stack.all.value(0).highest == 3 && stack.all.value(0).base == 2, QString("type %1, highest %2").arg(stack.info.type).arg(stack.all.value(0).highest));

    MetricDetail pace = ltmMetric("", "Pace", "min/km");
    pace.type = METRIC_FORMULA;
    pace.formula = "4.75 # of nothing;";
    pace.formulaType = RideMetric::Average;
    const Whole paces = convert({ pace });
    int type = -1;
    for (const GenericAxisInfo &axis : paces.axes) if (axis.orientation == Qt::Vertical) type = axis.type;
    results.check("a formula of a pace has minutes and seconds", type == GenericAxisInfo::MINUTES, QString::number(type));
    open(paces.saved, range);
    results.check("and one that ends in a comment is read", seriesOf(0).yseries.count(4.75) > 3, QString::number(seriesOf(0).yseries.count()));

    const Whole blank = convert({ ltmMetric("coggan_tss", "One", ""), ltmMetric("average_power", "Two", "watts"), ltmMetric("total_distance", "Three", "km") });
    MetricDetail f1 = secs, f2 = secs;
    f1.uunits = f2.uunits = "";
    f1.uname = "F1";
    f2.uname = "F2";
    const Whole same = convert({ f1, f2 });
    results.check("curves without units have the same axis", same.all.value(0).yname == same.all.value(1).yname && same.axes.count() == 2, same.all.value(0).yname + ", " + same.all.value(1).yname);
    const RideMetric *none = RideMetricFactory::instance().rideMetric("coggan_tss");
    const Whole itself = convert({ ltmMetric("coggan_tss", "Stress", none->name()) });
    results.check("a metric without units can be chosen", none->units(true).isEmpty() && itself.all.value(0).string1.contains("$metric"), itself.all.value(0).string1);

    // the third and fourth axes were not made to have zero, whatever they are called now
    const Whole axes = convert({ ltmMetric("average_power", "P", "watts"), ltmMetric("average_hr", "H", "bpm"), ltmMetric("workout_time", "T", "seconds"), ltmMetric("average_cad", "C", "rpm") });
    QStringList zero;
    for (const GenericAxisInfo &axis : axes.axes) if (axis.orientation == Qt::Vertical) zero << QString::number(axis.zero);
    results.check("the third and fourth axes fit what they show", zero == QStringList({ "1", "1", "0", "0" }), zero.join(" "));

    // by time of day, what is only known by day is of no hour
    MetricDetail lts = ramp;
    lts.stressType = STRESS_LTS;
    lts.uunits = "Stress";
    open(convert({ lts }, LTM_DAY).saved, range);
    const double byday = (chart.get()->*get(UserChartSeries())).value(0).yseries.value(100);
    open(convert({ lts, ltmMetric("total_distance", "Distance", "km") }, LTM_TOD).saved, range);
    const int days = (chart.get()->*get(UserChartSeries())).value(0).yseries.count();
    const auto any = [&](int i) { double most = 0; for (double v : seriesOf(i).yseries) most = std::max(most, std::abs(v)); return most; };
    results.check("what has a day and no time is not all at midnight", days > 0 && any(0) == 0 && any(1) > 0 && byday > 0, QString("%1 hours, %2 and %3, by day %4").arg(days).arg(any(0)).arg(any(1)).arg(byday));

    // all dates, as Seasons has them
    const QDate today = QDate::currentDate(), epoch(1900, 1, 1), first = context->athlete->rideCache->rides().first()->dateTime.date(), last = context->athlete->rideCache->rides().last()->dateTime.date();
    const DateRange every(today.addYears(-50), today.addYears(100), "All Dates");
    open(convert({ ltmMetric("total_distance", "Distance", "km") }, LTM_MONTH).saved, every);
    const QVector<double> x = seriesOf(0).xseries;
    results.check("all dates are those there is something for", x.count() > 3 && x.first() > epoch.daysTo(first.addDays(-32)) && x.last() <= epoch.daysTo(last), QString("%1 months").arg(x.count()));

    // one that is hidden, and then a chart with another of the same name
    MetricDetail hidden = ltmMetric("total_distance", "Distance", "km");
    hidden.hidden = true;
    open(convert({ hidden }).saved, range);
    const bool was = engines(chart.get()).value(0).scene()->hidden("Distance");
    chart->applySettings(convert({ ltmMetric("total_distance", "Distance", "km") }).saved);
    chart->setDateRange(range);
    settle(30);
    results.check("a curve that is hidden in one chart is not in the next", was && !engines(chart.get()).value(0).scene()->hidden("Distance"), QString::number(was));

    // the activities of a cell of a TreeMap, also when their window was closed the last time
    {
        TreeMapWindow map(context);
        TMSettings &settings = map.*get(TreeMapSettings());
        settings.symbol = "total_distance";
        settings.field1 = settings.field2 = "Nobody has this";
        settings.specification.setDateRange(range);
        int want = 0;
        for (RideItem *item : context->athlete->rideCache->rides()) want += settings.specification.pass(item);
        QStringList is;
        LTMPopupWindow &popup = map.*get(TreeMapPopup());
        for (int i : { 0, 1 }) {
            map.cellClicked(TreeMapWindow::tr("(unknown)"), TreeMapWindow::tr("(unknown)"));
            QTableWidget *list = NULL;
            for (QTableWidget *t : popup.popup(context)->findChildren<QTableWidget*>()) if (!list || t->rowCount() > list->rowCount()) list = t;
            is << QString("%1 %2 %3").arg(i).arg(popup.widget() && popup.widget()->isVisible()).arg(list ? list->rowCount() : 0);
            popup.widget()->close();
            settle(20);
        }
        results.check("a cell of a TreeMap has its activities, again after they were closed", want > 0 && is == QStringList({ QString("0 1 %1").arg(want), QString("1 1 %1").arg(want) }), is.join(", "));
    }

    // the best of two lists are the same, and none is read twice
    {
        const MetricDetail m = ltmBest("Best", RideFile::watts);
        Specification spec;
        spec.setDateRange(range);
        QVector<double> one = RideFileCache::getAllBestsFor(context, RideFile::watts, 300, spec), other;
        for (const RideBest &best : RideFileCache::getAllBestsFor(context, { m }, spec)) other << best.getForSymbol("Best");
        results.check("the bests of a list are those of one", one.count() > 10 && one == other, QString("%1 and %2").arg(one.count()).arg(other.count()));

        // what is kept is changed, which nobody would see who read the files
        QHash<QString, double> &kept = context->athlete->bests[qMakePair(int(RideFile::watts), 300)];
        const QHash<QString, double> were = kept;
        for (double &value : kept) value += 1000;
        const QVector<double> again = RideFileCache::getAllBestsFor(context, RideFile::watts, 300, spec);
        kept = were;
        results.check("and are not read from the files again", again.count() == one.count() && !one.isEmpty() && *std::min_element(again.constBegin(), again.constEnd()) >= 1000, QString("%1, the first is %2 and was %3").arg(again.count()).arg(again.value(0)).arg(one.value(0)));
    }

    // how often a chart is worked out when settings change
    {
        const LTMSettings some = ltmSettings(LTM_DAY, { ltmMetric("total_distance", "Distance", "km") });
        const auto window = openSaved(context, GcWindowTypes::LTM, { { "bin", "int", "1" }, { "settings", "LTMSettings", QString(encode(some).toBase64()) } });
        window->resize(700, 400);
        window->show();
        window->setProperty("dateRange", QVariant::fromValue<DateRange>(range));
        settle(100);
        UserChart *shown = window->findChild<UserChart*>();
        const auto count = [&](std::function<void()> does) { const int before = Column::created(); does(); settle(50); return Column::created() - before; };
        const int once = count([&]() { shown->setStale(); shown->refresh(); });
        QStringList times;
        for (int why : { CONFIG_APPEARANCE, CONFIG_UNITS }) {
            window->hide(); // what all others do
            const int others = count([&]() { context->notifyConfigChanged(why); });
            window->show();
            settle(100);
            times << QString::number(once ? (count([&]() { context->notifyConfigChanged(why); }) - others) / double(once) : -1);
        }
        results.check("a chart is worked out once when settings change", times == QStringList({ "1", "1" }), times.join(", ") + " times");
    }

    // the one that has a trademark
    const Whole bike = convert({ ltmMetric("skiba_bike_score", "BikeScore", "") });
    open(bike.saved, range);
    results.check("BikeScore is called as it is anywhere else", ChartNames::title(FormulaParameter::Metric, "BikeScore") == Utils::unprotect(RideMetricFactory::instance().rideMetric("skiba_bike_score")->name()) && any(0) > 0,
                  ChartNames::title(FormulaParameter::Metric, "BikeScore"));
    const QList<QStringList> rows = chart->rows();
    results.check("and has its decimals in a table", rows.count() > 3 && !rows[1].value(1).contains("."), rows.value(1).join(" "));

    // a window that was left with no curves at all
    LTMSettings nothing;
    const auto window = openSaved(context, GcWindowTypes::LTM, { { "bin", "int", "2" }, { "events", "bool", "1" }, { "settings", "LTMSettings", QString(encode(nothing).toBase64()) } });
    const QJsonObject a = QJsonDocument::fromJson(static_cast<UserChartWindow*>(window.get())->settings().toUtf8()).object();
    results.check("a window without curves has none, and keeps its settings", a["SERIES"].toArray().isEmpty() && a["values"].toObject()["$group"].toString().trimmed() == "month" && a["events"].toBool(),
                  QString("%1 curves by %2").arg(a["SERIES"].toArray().count()).arg(a["values"].toObject()["$group"].toString()));
}

// a chart that can be seen has the new values once they have been worked out, those of a PMC too
void testValues(Context *context, Results &results)
{
    RideItem *ride = NULL;
    for (RideItem *item : context->athlete->rideCache->rides()) if (item->getForSymbol("coggan_tss") > 0 && item->getForSymbol("total_distance") > 0) ride = item;
    const QDate day = ride->dateTime.date();
    MetricDetail stress = ltmMetric("coggan_tss", "LTS", "");
    stress.type = METRIC_STRESS;
    stress.stressType = STRESS_LTS;
    const LTMSettings settings = ltmSettings(LTM_DAY, { ltmMetric("total_distance", "Distance", "km"), stress }, true);
    UserChartWindow window(context, true);
    window.resize(600, 400);
    window.show();
    window.applySettings(LTMConvert::settings(context, settings));
    window.setProperty("dateRange", QVariant::fromValue<DateRange>(DateRange(day.addDays(-30), day.addDays(3), "Values")));
    window.host()->setPause(100);
    UserChart *chart = window.findChild<UserChart*>();
    settle(50);
    const auto most = [&](int i) { const QVector<double> y = (chart->*get(UserChartSeries())).value(i).yseries; return y.isEmpty() ? 0 : *std::max_element(y.constBegin(), y.constEnd()); };
    const auto more = [&](double by) {
        for (const char *symbol : { "total_distance", "coggan_tss" }) ride->metrics()[RideMetricFactory::instance().rideMetric(symbol)->index()] += by;
    };
    const double distance = most(0), lts = most(1);
    const auto said = [&]() { return QString("%1 km was %2, LTS %3 was %4").arg(most(0)).arg(distance).arg(most(1)).arg(lts); };
    more(1000);
    context->notifyRefreshUpdate(day);
    context->notifyRefreshEnd();
    settle(200);
    results.check("a chart has the new values when metrics have been worked out", most(0) > distance + 500 && most(1) > lts + 5, said());

    // while comparing the dates that are selected don't count
    const QList<CompareDateRange> compared = context->compareDateRanges;
    CompareDateRange one;
    one.sourceContext = context;
    one.name = "One";
    one.start = day.addDays(-30);
    one.end = day.addDays(3);
    one.color = Qt::red;
    one.setChecked(true);
    context->compareDateRanges = { one };
    window.setProperty("type", QVariant::fromValue<GcWinID>(GcWindowTypes::UserTrends));
    context->notifyCompareDateRanges(true);
    settle(100);
    const bool comparing = chart->comparing();
    more(-1000);
    context->notifyRefreshUpdate(day);
    context->notifyRefreshEnd();
    settle(200);
    results.check("and while comparing", comparing && std::abs(most(0) - distance) < 0.01 && std::abs(most(1) - lts) < 0.01, QString("comparing %1, ").arg(comparing) + said());
    // two of them, the second of other dates
    CompareDateRange two = one;
    two.name = "Two";
    two.start = one.start.addDays(-40);
    two.end = one.end.addDays(-40);
    two.setChecked(true);
    context->compareDateRanges << two;
    context->notifyCompareDateRangesChanged();
    settle(100);
    const QList<QStringList> rows = chart->rows();
    const auto sum = [&](int column) { double all = 0; for (const QStringList &row : rows.mid(1)) all += row.value(column).toDouble(); return all; };
    const auto want = [&](const CompareDateRange &range) {
        double all = 0;
        for (RideItem *item : context->athlete->rideCache->rides()) if (!item->planned && item->dateTime.date() >= range.start && item->dateTime.date() <= range.end) all += item->getForSymbol("total_distance", true);
        return all;
    };
    const QStringList names = rows.value(0);
    results.check("what is exported while comparing is all that is compared, by date", names.count() == 5 && names[1].startsWith("Distance, One") && names[3].startsWith("Distance, Two") && want(two) > 0 && std::abs(sum(1) - want(one)) < 0.1*rows.count() && std::abs(sum(3) - want(two)) < 0.1*rows.count(),
                  names.join(" | ") + QString(", %1 not %2, %3 not %4").arg(sum(1)).arg(want(one)).arg(sum(3)).arg(want(two)));
    // one alone, and what is shown stays as it is when it is exported
    context->compareDateRanges[1].setChecked(false);
    context->notifyCompareDateRangesChanged();
    settle(100);
    const double shown = most(0);
    const QList<QStringList> alone = chart->rows();
    results.check("or of one alone, and the chart stays as it is", alone.count() > 3 && alone[0].count() == 3 && alone[0][1].startsWith("Distance, One") && shown > 0 && most(0) == shown, alone.value(0).join(" | ") + QString(", %1 and %2").arg(shown).arg(most(0)));
    for (CompareDateRange &range : context->compareDateRanges) range.setChecked(false);
    context->notifyCompareDateRangesChanged();
    settle(100);
    const QList<QStringList> none = chart->rows();
    results.check("and nothing when none of it is ticked", chart->comparing() && none.count() == 1 && none[0].count() == 1, QString("%1 rows, ").arg(none.count()) + none.value(0).join(" | "));
    context->notifyCompareDateRanges(false);
    context->compareDateRanges = compared;
    settle(100);

    Seasons *seasons = context->athlete->seasons;
    const QList<Season> had = seasons->seasons;
    Season season;
    season.setName("Build");
    season.setAbsoluteStart(day.addDays(-10));
    season.setAbsoluteEnd(day);
    season.events << SeasonEvent("Race", day);
    seasons->seasons = { season };
    emit seasons->seasonsChanged();
    settle(200);
    QStringList lines;
    for (const ChartEngine::MarkerSpec &marker : engines(&window).value(0).scene()->spec().markers) if (marker.kind == ChartEngine::MarkerSpec::Level) lines << marker.label;
    results.check("and an event when it is added", lines.contains("Build") && lines.contains("Race"), lines.join(", "));
    seasons->seasons = had;
    emit seasons->seasonsChanged();
}

// whole charts, saved and loaded again as a layout does, and drawn
void testConverted(MainWindow *, Context *context, const DateRange &range, const QStringList &some, Results &results)
{
    const auto open = [&](UserChart &chart, const QString &settings) {
        chart.resize(900, 500);
        chart.show();
        chart.applySettings(settings);
        chart.setDateRange(range);
        settle(50);
    };
    int charts = 0, curves = 0, drawn = 0, compared = 0;
    QStringList without, lost, undated, otherwise;
    QSet<QString> done;
    // no chart in the repository has a trend line of each kind
    auto every = ltmCharts();
    {
        QList<MetricDetail> kinds { ltmMetric("total_distance", "Linear", "km"), ltmMetric("average_power", "Quadratic", "watts"), ltmMetric("average_hr", "Moving", "bpm"), ltmMetric("average_cad", "Mean", "rpm") };
        for (int i=0; i<kinds.count(); i++) kinds[i].trendtype = i + 1;
        LTMSettings trends = ltmSettings(LTM_WEEK, kinds);
        trends.name = "Trend lines";
        every << qMakePair(QString("made here"), trends);
    }
    for (auto one : every) {
        // it was saved with any number at all when it was not known, and the window says what it is
        if (one.second.groupBy < LTM_DAY || one.second.groupBy > LTM_ALL) one.second.groupBy = LTM_DAY;
        GenericChartInfo info, info2;
        QList<GenericSeriesInfo> all, all2;
        QList<GenericAxisInfo> axes;
        without << LTMConvert::chart(context, one.second, info, all, axes);
        const QString saved = UserChart::write(info, all, axes);
        UserChart::read(saved, info2, all2, axes);
        if (UserChart::write(info2, all2, axes) != saved || all.count() != all2.count()) lost << one.second.name;
        charts++;
        curves += all.count();
        if (done.contains(saved)) continue;
        done << saved;
        const bool shipped = one.first == "home-perspectives.xml";

        UserChart chart(NULL, context, true);
        open(chart, saved);
        for (const ChartEngine::AxisSpec &a : engines(&chart).value(0).scene()->spec().axes) if (!a.vertical && a.kind != ChartEngine::AxisSpec::Date && (a.kind != ChartEngine::AxisSpec::Category || a.categories.value(0).toInt() > 40000)) undated << one.second.name;
        if (shipped) for (const GenericSeriesInfo &series : (chart.*get(UserChartSeries()))) drawn += series.yseries.count() > 0;
        const QString name = QString("ltm-%1-").arg(charts, 2, 10, QChar('0'));
        if (shipped) chart.grab().save(out.filePath(name + "now.png"));

        LTMWindow was(context);
        was.resize(900, 500);
        was.show();
        was.applySettings(one.second);
        was.setProperty("bin", one.second.groupBy - 1);
        was.setProperty("legend", one.second.legend);
        was.setProperty("dateRange", QVariant::fromValue<DateRange>(range));
        was.refreshPlot();
        settle(50);
        otherwise << drawnOtherwise(was, chart, one.second, compared);
        if (!shipped) continue;
        was.grab().save(out.filePath(name + "was.png"));
        fprintf(stderr, "CONVERTED %s %s\n", name.toUtf8().constData(), one.second.name.toUtf8().constData());
    }
    results.check("every LTM chart is converted, saved and loaded again", charts > 50 && lost.isEmpty(), QString("%1 charts, %2 curves, lost: %3").arg(charts).arg(curves).arg(lost.join(", ")));
    results.check("and none of their curves is left out", without.isEmpty(), without.join("; "));
    results.check("they have dates along them", undated.isEmpty(), undated.join("; "));
    for (const QString &what : otherwise) fprintf(stderr, "OTHERWISE %s\n", what.toUtf8().constData());
    results.check("each curve is drawn as LTM draws it, and what is on top of it", compared > 100 && otherwise.isEmpty(), QString("%1 curves, %2 differ").arg(compared).arg(otherwise.count()));
    results.check("they have something to show", drawn > 20, QString::number(drawn));

    // the filter that a curve has of its own, with that of the sidebar and without
    const QStringList filters { "", "filter:Distance > 40", "search:Swim" };
    QList<MetricDetail> each;
    for (const QString &filter : filters) {
        each << ltmMetric("total_distance", "Distance", "km");
        each.last().datafilter = filter;
    }
    const Whole whole = convertedWhole(context, ltmSettings(LTM_WEEK, each));
    const QList<GenericSeriesInfo> &all = whole.all;
    const QList<GenericAxisInfo> &axes = whole.axes;
    // which the dialog of a curve keeps, and can take away
    {
        GenericSeriesInfo series = all[2];
        const auto edit = [&](const QString &filter) {
            EditUserSeriesDialog dialog(context, true, series, FormulaParameters());
            SearchFilterBox *box = dialog.findChild<SearchFilterBox*>();
            if (!box) return QString("no box");
            if (!filter.isNull()) box->setFilter(filter);
            dialog.okClicked();
            return series.filter;
        };
        series.gaps = series.shaded = series.hidden = series.peaks = true;
        series.trendline = GenericSeriesInfo::Moving;
        series.highest = 4;
        series.lowest = 2;
        series.outliers = 7;
        const QString kept = edit(QString()), changed = edit("filter:Distance > 10"), none = edit("filter:");
        results.check("the filter of a curve is in its dialog", kept == filters[2] && changed == "filter:Distance > 10" && none == "", QStringList({ kept, changed, none }).join(" | "));
        const auto all = [](const GenericSeriesInfo &s) { return s.gaps && s.shaded && s.hidden && s.peaks && s.trendline == GenericSeriesInfo::Moving && s.highest == 4 && s.lowest == 2 && s.outliers == 7; };
        GenericChartInfo info2;
        QList<GenericSeriesInfo> all2;
        QList<GenericAxisInfo> axes2;
        UserChart::read(UserChart::write(whole.info, { series }, axes), info2, all2, axes2);
        results.check("and so is what is on top of it, and it is saved", all(series) && all2.count() == 1 && all(all2[0]));
    }
    testOnTop(context, results);
    testExtras(context, results);
    testRetiredLTM(context, results);
    testValues(context, results);
    testAsSaved(context, range, results);
    const RideMetric *distance = RideMetricFactory::instance().rideMetric("total_distance");
    for (bool sidebar : { false, true }) {
        const Filtered guard(context, some, sidebar);
        UserChart chart(NULL, context, true);
        open(chart, whole.saved);
        QStringList wrong;
        for (int i=0; i<filters.count(); i++) {
            const QStringList pass = SearchFilterBox::matches(context, filters[i]);
            double want = 0, got = 0;
            for (RideItem *item : context->athlete->rideCache->rides())
                if (range.pass(item->dateTime.date()) && pass.contains(item->fileName) && (!sidebar || some.contains(item->fileName))) want += item->getForSymbol(distance->symbol(), true);
            for (double v : (chart.*get(UserChartSeries())).value(i).yseries) got += v;
            if (!want || std::abs(want - got) > 0.01) wrong << QString("%1: %2 not %3").arg(filters[i]).arg(got).arg(want);
        }
        results.check(QString("a curve has a filter of its own, or a search%1").arg(sidebar ? ", with that of the sidebar" : ""), wrong.isEmpty(), wrong.join("; "));
    }
}

void testLTM(MainWindow *window, Context *context, RideItem *ride, Results &results)
{
    // ChartTest has rides only. Some become runs and swims, and there are measures, or there is nothing to compare
    QList<RideItem*> rides;
    for (RideItem *item : context->athlete->rideCache->rides()) if (item != ride) rides << item;
    for (MeasuresGroup *group : context->athlete->measures->getGroups()) {
        QList<Measure> all;
        for (int i=0; i<60; i++) {
            Measure m;
            m.when = QDateTime(QDate(2026,6,20).addDays(i*3), QTime(7,0,0));
            for (int k=0; k<group->getFieldSymbols().count() && k<MAX_MEASURES; k++) m.values[k] = 40 + k + (i*7) % 11;
            all << m;
        }
        group->setMeasures(all);
    }
    for (bool swim : { false, true }) if (auto zones = const_cast<PaceZones*>(context->athlete->paceZones(swim))) zones->setZonesFromCV(zones->addZoneRange(QDate(2000,1,1), swim ? 4 : 15, swim ? 3.5 : 14));
    for (int i=0; i<rides.count(); i++) {
        if (i % 4 == 1 || i % 7 == 3) rides[i]->ride()->setTag("Sport", i % 4 == 1 ? "Run" : "Swim");
        rides[i]->ride()->setTag("RPE", QString::number(3 + i % 5));
        rides[i]->isstale = true;
        rides[i]->refresh();
    }
    // tests, that get better. Those of runs are what the Banister chart is about
    for (int i=0; i<rides.count(); i+=5) if (RideItem *item = rides[i]) if (item->ride()->dataPoints().count() > 900)
        item->newInterval("Test", 100 + i, 700 + i*3, 0, 1, Qt::red, true);
    context->notifyRefreshUpdate(QDate()); // what is worked out from them, again

    LTMPlot *plot = ltmPlot(window, context);
    if (!plot) { results.check("there is an LTM chart to compare with", false); return; }
    const DateRange whole(QDate(2026,6,22), QDate(2026,12,21), "Baseline"), midweek(QDate(2026,7,1), QDate(2026,11,18), "Midweek");
    DateRange range = whole;
    LTMSettings settings, *was = plot->*get(LTMPlotSettings());
    plot->*get(LTMPlotSettings()) = &settings;
    UserChart chart(NULL, context, true);

    static const QHash<int, QString> types { { 1, "metric" }, { 2, "PMC" }, { 5, "best" }, { 6, "estimate" }, { 7, "stress" }, { 8, "formula" }, { 9, "measure" }, { 10, "performance" }, { 11, "banister" } };
    const struct { int ltm; const char *name; } periods[] = { { LTM_DAY, "day" }, { LTM_WEEK, "week" }, { LTM_MONTH, "month" }, { LTM_YEAR, "year" }, { LTM_ALL, "all" } };
    QMap<QString, QPair<double, double>> took;
    // where no chart in the repository tells one function from another: a filter that leaves out some of what counts
    QList<LtmCurve> curves = ltmCurves();
    QSet<int> filtered;
    for (const LtmCurve &curve : QList<LtmCurve>(curves)) {
        if (filtered.contains(curve.detail.type) || (curve.detail.type == METRIC_BANISTER) || curve.detail.symbol.contains("rpe") || curve.detail.datafilter.startsWith("filter:")) continue;
        filtered << curve.detail.type;
        LtmCurve another = curve;
        another.chart = "FILTERED " + curve.chart;
        another.detail.datafilter = "filter:Distance > 40"; // some of them, see below
        curves << another;
        if (curve.detail.type != METRIC_PERFORMANCE) continue;
        another = curve;
        another.detail.submax = true;
        another.detail.tests = false;
        curves << another;
    }
    // and bests of everything that LTM has them of, for which the charts have few
    for (RideFile::SeriesType series : { RideFile::wattsKg, RideFile::xPower, RideFile::aPower, RideFile::IsoPower, RideFile::hr, RideFile::kph, RideFile::cad, RideFile::nm, RideFile::vam }) {
        LtmCurve another;
        another.chart = "EVERY BEST";
        another.detail = ltmBest("Peak 5 minute " + RideFile::seriesName(series), series);
        curves << another;
    }
    // the lowest and the highest of a formula, where some activities have 0
    for (bool low : { true, false }) for (bool bars : { true, false }) {
        LtmCurve another;
        another.chart = QString("ZEROS %1 %2").arg(low).arg(bars);
        another.detail.type = METRIC_FORMULA;
        another.detail.formula = low ? "Distance > 40 ? Distance : 0" : "Distance > 40 ? 0-Distance : 0";
        another.detail.formulaType = low ? RideMetric::Low : RideMetric::Peak;
        another.detail.uname = "Zeros";
        another.detail.curveStyle = bars ? QwtPlotCurve::Steps : QwtPlotCurve::Lines;
        curves << another;
    }
    struct Tally { int same = 0, empty = 0, neither = 0; QStringList wrong; };
    QMap<QString, Tally> tallies;
    QStringList some;
    for (int i=0; i<rides.count(); i++) if (i % 3) some << rides[i]->fileName;
    enum Variant { Plain, Sidebar, Midweek };
    int split = 0; // curves that a filter of their own changes
    for (Variant variant : { Plain, Sidebar, Midweek }) {
    const bool sidebar = variant == Sidebar;
    range = variant == Midweek ? midweek : whole;
    settings.start = QDateTime(range.from.addDays(1 - range.from.dayOfWeek()), QTime(0,0)); // as LTMWindow has it for weeks
    settings.end = QDateTime(range.to, QTime(23,59,59));
    settings.specification.setDateRange(range);
    // and one for all of them, as from the sidebar
    const Filtered guard(context, some, sidebar);
    settings.specification.setFilterSet(sidebar ? FilterSet(true, some) : FilterSet());
    for (const LtmCurve &curve : curves) {
        MetricDetail m = curve.detail;
        const QString type = types.value(m.type) + (curve.chart.startsWith("FILTERED") ? "+filter" : "") + QStringList({ "", "+sidebar", "+midweek" }).value(variant);
        for (const auto &period : periods) {
            if (variant != Plain && period.ltm != LTM_WEEK) continue;
            settings.groupBy = period.ltm;
            settings.metrics = { m };
            settings.bests = NULL;
            QList<RideBest> bests;
            QVector<double> x, y;
            int n = -1;
            (plot->*get(LTMCurveData()))(context, &settings, m, x, y, n, false);
            QElapsedTimer timer;
            timer.start();
            if (m.type == METRIC_BEST) bests = RideFileCache::getAllBestsFor(context, settings.metrics, settings.specification);
            settings.bests = &bests;
            if (m.type == METRIC_BEST) m.bestSymbol = settings.metrics[0].bestSymbol;
            x.clear();
            y.clear();
            (plot->*get(LTMCurveData()))(context, &settings, m, x, y, n, false);
            const double old = timer.nsecsElapsed() / 1e6;
            if (type.endsWith("+filter")) { // or nothing is said by it
                LTMSettings all = settings;
                MetricDetail every = m;
                every.datafilter = "";
                all.metrics = { every };
                QList<RideBest> allBests;
                if (m.type == METRIC_BEST) allBests = RideFileCache::getAllBestsFor(context, all.metrics, all.specification);
                all.bests = &allBests;
                if (m.type == METRIC_BEST) every.bestSymbol = all.metrics[0].bestSymbol;
                QVector<double> ax, ay;
                int an = -1;
                plot->*get(LTMPlotSettings()) = &all;
                (plot->*get(LTMCurveData()))(context, &all, every, ax, ay, an, false);
                plot->*get(LTMPlotSettings()) = &settings;
                if (ay != y) split++;
                else fprintf(stderr, "NOSPLIT %s %s\n", type.toUtf8().constData(), period.name);
            }

            Tally &tally = tallies[type];
            QString line = QString("%1\t%2\t%3\t%4\t").arg(type, period.name, m.uname.isEmpty() ? m.symbol : m.uname, curve.chart);
            const std::optional<FilterSet> only = sidebar ? std::optional<FilterSet>(FilterSet(true, some)) : std::nullopt;
            Converted data(context, &chart, m, period.name, only);
            QString why = data.why;
            QMap<int, double> want;
            for (int i=0; i<=n && i<x.count(); i++) if (y[i]) want[int(x[i])] = y[i];
            if (m.type == METRIC_D_MEASURE) {
                // on purpose not what LTM has: the average of the readings there are, and not of every day
                want.clear();
                QMap<int, QVector<double>> all;
                const QDate start = settings.start.date();
                for (const Measure &one : context->athlete->measures->getGroup(m.measureGroup)->measures()) {
                    const QDate day = one.when.date();
                    if (day < range.from || day > range.to) continue;
                    all[period.ltm == LTM_DAY ? range.from.daysTo(day) : period.ltm == LTM_WEEK ? start.daysTo(day)/7 : period.ltm == LTM_YEAR ? day.year()-start.year() : period.ltm == LTM_ALL ? 0 : (day.year()-start.year())*12 + day.month()-start.month()] << one.values[m.measureField];
                }
                for (auto i = all.constBegin(); i != all.constEnd(); ++i) want[i.key()] = std::accumulate(i->begin(), i->end(), 0.0) / i->count();
            }
            if (data.can) {
                if (data.errors().count()) {
                    // some in test/charts are of a language long gone
                    if (m.type == METRIC_FORMULA && want.isEmpty() && DataFilter(NULL, context, m.formula).getErrors().count()) tally.neither++;
                    else tally.wrong << line.simplified() + " can't be read";
                    why = "ERROR\t" + QString("LTM %1 points, %2: ").arg(want.count()).arg(m.type == METRIC_FORMULA && DataFilter(NULL, context, m.formula).getErrors().count() ? "nor can LTM" : "but LTM can") + data.errors().join("; ").simplified() + " IN " + data.series.string1.simplified();
                } else {
                    // the first may work out something that is kept
                    data.run(ride, range);
                    // but the program is a new one each time that a chart is drawn, so nothing that is in it counts
                    timer.restart();
                    Converted again(context, &chart, m, period.name, only);
                    again.run(ride, range);
                    const double now = timer.nsecsElapsed() / 1e6;
                    took[type].first += old;
                    took[type].second += now;
                    const QVector<double> got = data.run(ride, range);
                    int differ = 0, some = 0, inside = 0;
                    double worst = 0;
                    QString first;
                    for (int i=0; i<qMax(got.count(), want.isEmpty() ? 0 : want.lastKey()+1); i++) {
                        const double a = want.value(i), b = got.value(i), off = qAbs(a-b) / qMax(1e-9, qMax(qAbs(a), qAbs(b)));
                        if (b) some++;
                        if (off <= 1e-9 || (!a && !b)) continue;
                        if (!a && m.type == METRIC_FORMULA && m.formulaType == RideMetric::RunningTotal) continue; // it stays where it was
                        if (!differ++) first = QString("[%1] LTM %2 formula %3").arg(i).arg(a).arg(b);
                        worst = qMax(worst, off);
                        // LTM counts the days before the first ride as zero in the average of a period that is only partly
                        // before, a formula has no value for them
                        const bool edge = m.type == METRIC_BANISTER && i == want.firstKey();
                        // and the first week has all of its days for what there is for every day, whichever the range starts on
                        const bool before = variant == Midweek && i == 0 && (m.type == METRIC_PM || m.type == METRIC_STRESS || m.type == METRIC_ESTIMATE || m.type == METRIC_BANISTER);
                        if (!edge && !before) inside++;
                    }
                    if (inside) tally.wrong << line.simplified() + " " + first;
                    else if (want.isEmpty()) tally.empty++;
                    else tally.same++;
                    why = QString("%1\tLTM %2 points, formula %3, %4 differ, worst %5 %6").arg(want.isEmpty() && !some ? "EMPTY" : !differ ? "SAME" : worst < 0.02 ? "NEAR" : "DIFFERENT").arg(want.count()).arg(some).arg(differ).arg(worst).arg(first);
                }
            } else {
                tally.wrong << line.simplified() + " " + why;
                why = "NONE\t" + why + QString(", LTM %1 points").arg(want.count());
            }
            fprintf(stderr, "LTM\t%s\n", (line + why).toUtf8().constData());
        }
    }
    }
    range = whole;
    // a measure is in the units of the user, as in LTM. By day, where there is a reading, both have the same
    {
        GlobalContext::context()->useMetricUnits = false;
        MetricDetail m;
        m.type = METRIC_D_MEASURE;
        m.measureGroup = context->athlete->measures->getGroupSymbols().indexOf("Body");
        m.measureField = 0;
        settings.groupBy = LTM_DAY;
        settings.start = QDateTime(range.from, QTime(0,0));
        settings.end = QDateTime(range.to, QTime(23,59,59));
        settings.metrics = { m };
        QVector<double> x, y;
        int n = -1;
        (plot->*get(LTMCurveData()))(context, &settings, m, x, y, n, false);
        const QVector<double> got = Converted(context, &chart, m, "day").run(ride, range);
        GlobalContext::context()->useMetricUnits = true;
        int same = 0, other = 0;
        for (int i=0; i<=n && i<x.count(); i++) if (const double v = got.value(int(x[i]))) (std::abs(v - y[i]) < 1e-6 && v > 80 ? same : other)++;
        results.check("a measure is in the units of the user, as in LTM", same > 50 && !other, QString("%1 same, %2 not").arg(same).arg(other));
    }
    // a formula of the user may use any name, those of the program around it too
    {
        QString errors;
        const auto weekly = [&](const QString &formula) {
            MetricDetail m;
            m.type = METRIC_FORMULA;
            m.formula = formula;
            m.formulaType = RideMetric::Total;
            Converted data(context, &chart, m, "week");
            errors = data.errors().join("; ");
            return data.run(ride, range);
        };
        const QVector<double> plain = weekly("Distance * 2"), clash = weekly("{ n <- 2; v <- Distance; xx <- 5; ltm_n <- 7; v * n; }");
        results.check("a formula can use the names of the program around it", plain.count() > 20 && plain == clash, QString("%1 and %2, %3").arg(plain.count()).arg(clash.count()).arg(errors));
    }
    testConverted(window, context, range, some, results);
    // but one that was saved before has the numbers it had
    const auto pmcOf = [&](bool says) {
        UserChartData data(context, &chart, "{ y { pmc(TriScore, lts); } }", true);
        if (says) data.rt->only = FilterSet(true, some);
        data.compute(ride, Specification(), range);
        return data.y.asNumeric();
    };
    const QVector<double> saved = pmcOf(false), says = pmcOf(true);
    // and through a chart, that is what is on it
    const auto drawn = [&](const QString &extra) {
        UserChart shown(NULL, context, true);
        shown.resize(400, 300);
        shown.show();
        shown.applySettings("{\"title\":\"T\",\"type\":1," + extra + "\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { pmc(TriScore, date); } y { pmc(TriScore, lts); } }\"}]}");
        shown.setDateRange(range);
        return (shown.*get(UserChartSeries())).value(0).yseries;
    };
    QVector<double> before, after;
    {
        const Filtered guard(context, some);
        before = drawn("");
        after = drawn("\"pagefilter\":true,");
    }
    results.check("a chart that says it follows the sidebar does, and one that doesn't is as it was", before.count() && before == saved && after == says && before != after, QString("%1 and %2 days, last %3 and %4, wanted %5 and %6").arg(before.count()).arg(after.count()).arg(before.value(before.count()-1)).arg(after.value(after.count()-1)).arg(saved.value(saved.count()-1)).arg(says.value(says.count()-1)));
    results.check("pmc() follows the sidebar only where the chart says so", saved.count() && saved == pmcOf(false) && says.count() == saved.count() && says != saved);
    // what is worked out for the activities of a range is kept, but never for others than it is of
    const auto range2 = [&](const QString &y) { return valueOf(context, ride, y, range, true).asNumeric(); };
    for (const QString &y : { QString("meanmax(POWER)"), QString("dist(POWER, data)"), QString("bests(POWER, 60)") }) {
        const QVector<double> all = range2(y), few = range2("activities(\"Distance > 40\", " + y + ")");
        results.check(y + " is of the activities that activities() leaves", all.count() && few.count() && all != few && all == range2(y), QString("%1 and %2").arg(all.count()).arg(few.count()));
    }
    const int kept = context->athlete->cpxCache.count();
    const QVector<double> once = range2("activities(\"Distance > 40\", meanmax(POWER))");
    results.check("the bests of a filter are not worked out again", once.count() && kept > 0 && context->athlete->cpxCache.count() == kept, QString::number(kept));
    for (auto i = tallies.constBegin(); i != tallies.constEnd(); ++i)
        results.check(QString("a formula gives what LTM does for every %1").arg(i.key()), i->same > 4*i->empty && i->wrong.isEmpty(),
                      QString("%1 same, %2 with nothing to compare, %3 neither can read, wrong: %4").arg(i->same).arg(i->empty).arg(i->neither).arg(i->wrong.join("; ")));
    results.check("a filter of its own changes what LTM has", split >= 12, QString::number(split));
    // so that none of them goes without being noticed
    int same = 0;
    for (const Tally &tally : tallies) same += tally.same;
    results.check("there are as many curves as there were", same >= 1050, QString::number(same));
    int plain = 0;
    for (const QString &type : tallies.keys()) if (!type.contains("+")) plain++;
    results.check("there are curves of every type", plain == types.count(), QStringList(tallies.keys()).join(" "));
    for (auto i = took.constBegin(); i != took.constEnd(); ++i) fprintf(stderr, "TIME LTM %s: %.1f ms, formulas %.1f ms\n", i.key().toUtf8().constData(), i.value().first, i.value().second);
    // a long history: what it takes for each may not grow with how many there are
    double each[2];
    for (int i=0; i<2; i++) {
        const int n = i ? 40000 : 4000;
        UserChartData data(context, &chart, QString("{ finalise { a <- 0; all <- sapply(seq(0, %1, 1), { a[x] <- x; x; }); } y { a; } }").arg(n-1), true);
        QElapsedTimer timer;
        timer.start();
        data.compute(ride, Specification(), range);
        each[i] = timer.nsecsElapsed() / 1e3 / n;
        const QVector<double> got = data.y.asNumeric();
        fprintf(stderr, "TIME assign %d values: %.2f us each %s\n", n, each[i], data.program->getErrors().join(" ").toUtf8().constData());
        results.check(QString("%1 values are put in one by one").arg(n), got.count() == n && got.value(n-1) == n-1, QString::number(got.count()));
    }
    results.check("a longer vector takes no longer for each value", each[1] < 3*each[0], QString("%1 and %2 us").arg(each[0]).arg(each[1]));
    settings.bests = NULL;
    plot->*get(LTMPlotSettings()) = was;
}


// How long whole charts take with the activities that there are, which may be the thousands of a long history: LTM, and
// User Charts that show the same. Everything a chart does to have its values is in it, each time as if it were drawn again
void timeHistory(MainWindow *window, Context *context, RideItem *ride, Results &results)
{
    LTMPlot *plot = ltmPlot(window, context);
    if (!plot) { results.check("there is an LTM chart to compare with", false); return; }
    const QList<RideItem*> &rides = context->athlete->rideCache->rides();
    const DateRange range(rides.first()->dateTime.date(), rides.last()->dateTime.date(), "History");
    LTMSettings settings, *was = plot->*get(LTMPlotSettings());
    settings.start = QDateTime(range.from.addDays(1 - range.from.dayOfWeek()), QTime(0,0));
    settings.end = QDateTime(range.to, QTime(23,59,59));
    settings.specification.setDateRange(range);
    settings.groupBy = LTM_WEEK;
    plot->*get(LTMPlotSettings()) = &settings;
    UserChart chart(NULL, context, true);

    QMap<QString, QList<MetricDetail>> charts;
    for (int secs : { 5, 60, 300, 600 }) {
        MetricDetail m;
        m.type = METRIC_BEST;
        m.series = RideFile::watts;
        m.duration = secs;
        m.duration_units = 1;
        m.name = m.uname = m.symbol = m.bestSymbol = QString("best_%1").arg(secs);
        charts["bests"] << m;
    }
    for (int type : { STRESS_STS, STRESS_LTS, STRESS_SB }) {
        MetricDetail m;
        m.type = METRIC_STRESS;
        m.stressType = type;
        m.symbol = "coggan_tss";
        m.metric = RideMetricFactory::instance().rideMetric(m.symbol);
        charts["PMC"] << m;
    }
    for (const char *symbol : { "total_distance", "workout_time", "average_power", "coggan_np", "max_heartrate" }) {
        MetricDetail m;
        m.type = METRIC_DB;
        m.symbol = symbol;
        m.metric = RideMetricFactory::instance().rideMetric(symbol);
        charts["metrics"] << m;
    }
    for (const char *of : { "Average_Power * 2", "Distance / 3" }) {
        MetricDetail m;
        m.type = METRIC_FORMULA;
        m.formula = of;
        m.formulaType = RideMetric::Average;
        charts["formulas"] << m;
    }
    // a weight and an HRV every day of it
    for (MeasuresGroup *group : context->athlete->measures->getGroups()) {
        QList<Measure> all;
        for (QDate day = range.from; day <= range.to; day = day.addDays(1)) {
            Measure one;
            one.when = QDateTime(day, QTime(7,0,0));
            one.values[0] = 60 + day.dayOfYear() % 20;
            all << one;
        }
        group->setMeasures(all);
        MetricDetail m;
        m.type = METRIC_D_MEASURE;
        m.measureGroup = context->athlete->measures->getGroupSymbols().indexOf(group->getSymbol());
        m.measureField = 0;
        charts["measures"] << m;
    }
    for (int of : { ESTIMATE_CP, ESTIMATE_WPRIME }) {
        MetricDetail m;
        m.type = METRIC_ESTIMATE;
        m.model = "cp3";
        m.estimate = of;
        charts["estimates"] << m;
    }
    MetricDetail p;
    p.type = METRIC_PERFORMANCE;
    p.tests = p.perfs = true;
    charts["performances"] << p;
    MetricDetail b;
    b.type = METRIC_BANISTER;
    b.symbol = "coggan_tss";
    b.perfSymbol = "power_index";
    b.stressType = 2;
    charts["Banister"] << b;
    QStringList some;
    for (int i=0; i<rides.count(); i++) if (i % 3) some << rides[i]->fileName;
    for (const bool sidebar : { false, true }) {
        settings.specification.setFilterSet(sidebar ? FilterSet(true, some) : FilterSet());
        for (auto c = charts.constBegin(); c != charts.constEnd(); ++c) {
            QVector<double> old, now;
            double first = 0;
            for (int again=0; again<7; again++) {
                QElapsedTimer timer;
                timer.start();
                QList<RideBest> bests;
                settings.metrics = c.value();
                if (c.key() == "bests") bests = RideFileCache::getAllBestsFor(context, settings.metrics, settings.specification);
                settings.bests = &bests;
                for (const MetricDetail &m : settings.metrics) {
                    QVector<double> x, y;
                    int n = -1;
                    (plot->*get(LTMCurveData()))(context, &settings, m, x, y, n, false);
                    if (std::none_of(y.constBegin(), y.constEnd(), [](double v) { return v != 0; })) results.check("LTM has values for " + c.key(), false);
                }
                old << timer.nsecsElapsed() / 1e6;

                timer.restart();
                for (const MetricDetail &m : settings.metrics) {
                    Converted data(context, &chart, m, "week", sidebar ? std::optional<FilterSet>(FilterSet(true, some)) : std::nullopt);
                    if (!data.can || data.errors().count() || !data.run(ride, range).count()) results.check(c.key() + " " + m.symbol + " has values", false, data.why + (data.can ? data.errors().join(" ") : ""));
                }
                now << timer.nsecsElapsed() / 1e6;
                if (!again) first = now[0];
            }
            const double wasfirst = old[0];
            std::sort(old.begin(), old.end());
            std::sort(now.begin(), now.end());
            const QString what = c.key() + (sidebar ? " of a filter" : "");
            fprintf(stderr, "HISTORY %d activities, %s: LTM %.1f ms (first %.1f), User Chart %.1f ms (first %.1f)\n", int(rides.count()), what.toUtf8().constData(), old[3], wasfirst, now[3], first);
            // but a formula is more to run than what LTM has around one, about 2 us for each activity. It is still less than a frame
            const double most = c.key() == "formulas" ? qMin(5*old[3] + 1, 16.0) : 1.5*old[3] + 1;
            results.check(QString("a chart of %1 takes %2 LTM does").arg(what, c.key() == "formulas" ? "at most a few times what" : "at most half as long again and 1 ms as"), now[3] < most, QString("%1 and %2 ms").arg(now[3]).arg(old[3]));
        }
    }
    // Selecting one chart after another in the sidebar: everything that a window does, and drawing it
    {
        const QList<LTMSettings> presets = context->athlete->presets;
        context->athlete->presets.clear();
        for (const auto &one : ltmCharts()) if (one.first == "charts.xml") context->athlete->presets << one.second;
        const int count = context->athlete->presets.count();
        LTMWindow before(context);
        before.setProperty("bin", 1);
        before.setProperty("preset", true);
        const auto after = openSaved(context, GcWindowTypes::LTM, { { "bin", "int", "1" }, { "preset", "bool", "1" }, { "settings", "LTMSettings", QString(encode(context->athlete->presets.value(0)).toBase64()) } });
        for (GcChartWindow *w : { static_cast<GcChartWindow*>(&before), after.get() }) {
            w->resize(900, 500);
            w->show();
            w->setProperty("dateRange", QVariant::fromValue<DateRange>(range));
        }
        context->notifyDateRangeChanged(range);
        settle(100);
        // or they are not of the same
        const QVector<double> x = (static_cast<UserChartWindow*>(after.get())->findChild<UserChart*>()->*get(UserChartSeries())).value(0).xseries;
        results.check("the chart in the sidebar has all of the history", x.count() > 1 && x.last() - x.first() > range.from.daysTo(range.to) - 400, QString("%1 of %2 days").arg(x.isEmpty() ? 0 : x.last() - x.first()).arg(range.from.daysTo(range.to)));
        double sums[2] = { 0, 0 }, most[2] = { 0, 0 };
        QString slowest;
        int slower = 0;
        for (int i=0; i<count; i++) {
            double took[2];
            for (int k : { 0, 1 }) {
                QVector<double> times;
                for (int again=0; again<3; again++) {
                    const auto select = [&](int n) { k ? static_cast<UserChartWindow*>(after.get())->presetSelected(n) : before.presetSelected(n); };
                    select((i+1) % count); // which it is not already
                    QElapsedTimer timer;
                    timer.start();
                    select(i);
                    times << timer.nsecsElapsed() / 1e6;
                }
                std::sort(times.begin(), times.end());
                took[k] = times[1];
                sums[k] += took[k];
                most[k] = std::max(most[k], took[k]);
            }
            if (took[1] == most[1]) slowest = context->athlete->presets[i].name;
            if (took[1] > 1.5*took[0] + 1) { slower++; fprintf(stderr, "HISTORY slower: %s, LTM %.1f ms, User Chart %.1f ms\n", context->athlete->presets[i].name.toUtf8().constData(), took[0], took[1]); }
        }
        context->athlete->presets = presets;
        fprintf(stderr, "HISTORY %d activities, %d charts in the sidebar: LTM %.1f ms each and %.1f at most, User Chart %.1f and %.1f (%s), %d slower\n",
                int(rides.count()), count, sums[0]/count, most[0], sums[1]/count, most[1], slowest.toUtf8().constData(), slower);
        results.check("selecting a chart in the sidebar takes at most half as long again and 1 ms as in LTM, and two frames", count > 10 && !slower && most[1] < 33.4, QString("%1 and %2 ms for %3, %4 at most (%5), %6 slower").arg(sums[1]).arg(sums[0]).arg(count).arg(most[1]).arg(slowest).arg(slower));
    }
    // the filter of a page is asked of every activity each time that a chart on it is drawn, as a PMC needs those before the range
    {
        DataFilter filter(NULL, context, "Distance > 40 && isRide");
        QVector<double> times;
        int pass = 0;
        for (int again=0; again<7; again++) {
            QElapsedTimer timer;
            timer.start();
            pass = 0;
            for (RideItem *item : rides) pass += filter.evaluate(item, NULL).number() != 0;
            times << timer.nsecsElapsed() / 1e6;
        }
        std::sort(times.begin(), times.end());
        fprintf(stderr, "HISTORY %d activities, a page filter: %.1f ms, %d pass\n", int(rides.count()), times[3], pass);
        results.check("the filter of a page takes less than a frame", pass > 0 && pass < rides.count() && times[3] < 16.7, QString("%1 ms for %2 activities, %3 pass").arg(times[3]).arg(rides.count()).arg(pass));
    }
    // a page works its tiles out when it is told its dates, and not as each is added
    {
        OverviewWindow *shipped = NULL;
        for (OverviewWindow *w : window->findChildren<OverviewWindow*>()) if (w->type() == GcWindowTypes::OverviewTrends && w->findChild<ChartSpace*>()->allItems().count() > 3) shipped = w;
        if (!shipped) results.check("there is an Overview of dates", false);
        else {
            const QString saved = shipped->getConfiguration();
            OverviewWindow page(context, OverviewScope::TRENDS);
            page.resize(1200, 900);
            page.show();
            ChartSpace *space = page.findChild<ChartSpace*>();
            QElapsedTimer timer;
            timer.start();
            page.setConfiguration(saved);
            const double made = timer.nsecsElapsed() / 1e6;
            QStringList early;
            for (ChartSpaceItem *item : space->allItems()) if (!saysAlone(item).join("").isEmpty()) early << item->name;
            timer.restart();
            space->dateRangeChanged(range);
            const double told = timer.nsecsElapsed() / 1e6;
            QStringList after;
            for (ChartSpaceItem *item : space->allItems()) if (!saysAlone(item).join("").isEmpty()) after << item->name;
            fprintf(stderr, "HISTORY %d activities, a page of %d tiles: %.1f ms to make, %.1f ms for its dates\n", int(rides.count()), int(space->allItems().count()), made, told);
            results.check("tiles are worked out when the page has its dates, and not before", early.isEmpty() && after.count() > 3, QString("%1 ms and %2 ms. Before: %3. After: %4").arg(made).arg(told).arg(early.join(", "), after.join(", ")));
        }
    }
    settings.bests = NULL;
    plot->*get(LTMPlotSettings()) = was;
}

}
#endif
