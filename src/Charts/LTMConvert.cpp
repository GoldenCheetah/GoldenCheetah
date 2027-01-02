// SPDX-License-Identifier: GPL-2.0-or-later

#include "LTMConvert.h"

#include "Athlete.h"
#include "ChartCurves.h"
#include "ChartKinds.h"
#include "ChartOptions.h"
#include "Context.h"
#include "DataFilter.h"
#include "Measures.h"
#include "SearchFilterBox.h"
#include "Settings.h"
#include "SpecialFields.h"
#include "Trend.h"
#include "UserChart.h"
#include "Utils.h"

#include "ChartEngine/ChartSpec.h"

#include <QCoreApplication>

static QString tr(const char *text) { return QCoreApplication::translate("LTMConvert", text); }

static const QHash<int, QString> &
periods()
{
    static const QHash<int, QString> periods { { LTM_DAY, "day" }, { LTM_WEEK, "week" }, { LTM_MONTH, "month" }, { LTM_YEAR, "year" }, { LTM_TOD, "timeofday" }, { LTM_ALL, "all" } };
    return periods;
}

QString LTMConvert::period(int groupBy) { return periods().value(groupBy, "day"); }
int LTMConvert::groupBy(const QString &period) { return periods().key(period, LTM_DAY); }

// what a formula calls a metric or a field, or nothing if it can't: it is not there, or the parser does not read it as one name
static QString
called(Context *context, const MetricDetail &m, const QString &symbol)
{
    const DataFilter known(NULL, context);
    QString name;
    if (const RideMetric *metric = RideMetricFactory::instance().rideMetric(symbol)) {
        name = DataFilter::nameOf(metric);
        if (known.rt.lookupMap.value(DataFilter::parsedName(name)) != symbol) return QString();
    } else if (m.type == METRIC_META) { // which LTM found by its name
        name = SpecialFields::getInstance().internalName(m.name.isEmpty() ? symbol : m.name).replace(" ", "_");
        if (!known.rt.lookupMap.contains(name)) return QString();
    } else return QString();
    DataFilter alone(NULL, context, name);
    return alone.getErrors().isEmpty() && alone.root() && alone.root()->type == Leaf::Symbol ? name : QString();
}

// a time was in hours
static QString axisOf(const QString &units) { return ChartNames::isUnit(units, "seconds") ? RideMetric::tr("hours") : units; }

// only bars were ever stacked
static bool isStacked(const MetricDetail &m) { return m.stack && m.curveStyle == QwtPlotCurve::Steps; }

// the metric, and which of its series, that the curves had before they said so themselves
static void
oldPMC(QString &symbol, QString &of, QString &kind)
{
    for (const char *which : { "planned_", "expected_" }) {
        if (!symbol.startsWith(which)) continue;
        kind = QString(which).chopped(1);
        symbol = symbol.mid(qstrlen(which));
    }
    of = symbol.endsWith("sts") || symbol.endsWith("atl") ? "sts" : symbol.endsWith("sb") ? "sb" : symbol.endsWith("lr") ? "rr" : "lts";
    static const QList<QPair<QString, QString>> scores {
        { "skiba", "skiba_bike_score" }, { "antiss", "antiss_score" }, { "atiss", "atiss_score" }, { "coggan", "coggan_tss" }, { "daniels", "daniels_points" },
        { "trimp", "trimp_points" }, { "work", "total_work" }, { "cp_", "skiba_cp_exp" }, { "wprime", "skiba_wprime_exp" }, { "distance", "total_distance" },
        { "triscore", "triscore" }
    };
    for (const auto &score : scores) {
        if (!symbol.startsWith(score.first)) continue;
        symbol = score.second;
        break;
    }
}

static QString
formula(Context *context, const MetricDetail &m)
{
    // it may be without an end, and that can't be told from how it looks as there may be a comment after it
    QString own = "{ " + m.formula.trimmed() + "\n}";
    QStringList wrong;
    FormulaParameters::in(own, &wrong);
    if (wrong.count()) own = "{ " + m.formula.trimmed() + "\n;}";

    // one that is a block already can't be in another
    DataFilter parsed(NULL, context, m.formula);
    if (parsed.root() && parsed.root()->type == Leaf::Compound) own = m.formula.trimmed() + "\n";

    // names of our own, that the formula does not use
    QString our = "ltm_";
    while (own.contains(our, Qt::CaseInsensitive)) our += "_";
    const QString xx = our + "x", yy = our + "y", ww = our + "w", n = our + "n", v = our + "v";

    // An average leaves out zeros, so they have no weight. Bars count them for the rest, and others don't: they are of no day
    const QString rule = Trend::rules().value(m.formulaType, "average"), seconds = ChartNames::isUnit(m.uunits, "seconds") ? "/3600" : "";
    const bool zeros = m.curveStyle == QwtPlotCurve::Steps || (rule != "low" && rule != "peak");
    const QString values = rule == "runningtotal" ? QString("cumsum(trend(%1, %2, $group, sum))").arg(yy, xx)
                                                  : QString("trend(%1, %2, $group, %3, %4)").arg(yy, xx, rule, ww);
    return ChartCurve::program("$group", QString(), QString("%1 > 0 ? %2 : 0").arg(n, values),
                   QString("    init { %1 <- 0; %2 <- 0; %3 <- 0; %4 <- 0; }\n").arg(xx, yy, ww, n) +
                   "    value " + own + "\n" +
                   "    activity {\n" +
                   QString("        %1 <- value();\n").arg(v) +
                   QString("        %1[%2] <- %3;\n").arg(xx, n, zeros ? QString("Date") : QString("(Date+1)*bool(%1<>0)-1").arg(v)) +
                   QString("        %1[%2] <- %3%4;\n").arg(yy, n, v, seconds) +
                   QString("        %1[%2] <- Duration*bool(%3<>0);\n").arg(ww, n, v) +
                   QString("        %1 <- %1+1;\n").arg(n) +
                   "    }\n");
}

bool
LTMConvert::curve(Context *context, const MetricDetail &m, GenericSeriesInfo &series, QString &why)
{
    const QString unnamed = tr("it is not a metric that a formula can use");
    series = GenericSeriesInfo();
    bool filtered = true;
    QStringList usual; // the units that it has by itself, if any
    const auto make = [&](ChartCurve::Kind kind, const QHash<QString, QVariant> &values, int group = 0) {
        series = ChartCurve::make(kind, context, "$group", QStringList(), group);
        for (const FormulaParameter &p : FormulaParameters::in(series.string1)) {
            if (!values.contains(p.name) || values.value(p.name) == p.value) continue;
            const QVariant value = values.value(p.name);
            if (p.allowed(value) != value) { why = tr("%1 can't be %2").arg(p.label, value.toString()); return false; }
            series.values.insert(p.name, value);
        }
        return true;
    };

    switch (m.type) {
    case METRIC_DB:
    case METRIC_META: {
        const QString name = called(context, m, m.symbol);
        if (name.isEmpty()) { why = unnamed; return false; }
        const RideMetric *metric = RideMetricFactory::instance().rideMetric(m.symbol);
        const bool seconds = metric && metric->isTime();

        // one with the units of its metric is as a new curve is, and a time has an axis of times
        // and one that has none had its name as its units
        const auto itself = [&]() { return m.uunits.isEmpty() || m.uunits == metric->units(true) || m.uunits == metric->units(false) || (metric->units(true).isEmpty() && m.uunits == Utils::unprotect(metric->name())); };
        const bool same = metric && (itself() || (seconds && (ChartNames::isUnit(m.uunits, "seconds") || ChartNames::isUnit(m.uunits, "hours"))));
        if (same) series = ChartKind::curve(true, name, "$group", QStringList());
        else series.string1 = ChartCurve::program("$group", QString(), QString("trend(%1, $group)%2").arg(name, seconds ? "/3600" : ""));
        break;
    }

    case METRIC_PM:
    case METRIC_STRESS: {
        QString symbol = m.symbol, of = QStringList({ "sts", "lts", "sb", "rr" }).value(m.stressType % 4), kind = QStringList({ "actual", "planned", "expected" }).value(m.stressType / 4, "actual");
        if (m.type == METRIC_PM) oldPMC(symbol, of, kind);
        const QString name = called(context, m, symbol);
        if (name.isEmpty()) { why = unnamed; return false; }
        if (!make(ChartCurve::Stress, { { "$metric", name }, { "$show", of }, { "$from", kind }, { "$rule", ChartNames::isUnit(m.uunits, "Ramp") ? "sum" : "average" } })) return false;
        break;
    }

    case METRIC_ESTIMATE: {
        static const QHash<int, QString> which { { ESTIMATE_WPRIME, "w'" }, { ESTIMATE_CP, "cp" }, { ESTIMATE_FTP, "ftp" }, { ESTIMATE_PMAX, "pmax" }, { ESTIMATE_EI, "ei" }, { ESTIMATE_VO2MAX, "vo2max" } };
        const QString kg = m.wpk ? "perkg" : "total";
        if (m.estimate == ESTIMATE_BEST ? !make(ChartCurve::Power, { { "$model", m.model }, { "$duration", double(m.estimateDuration) }, { "$per", double(m.estimateDuration_units) }, { "$kg", kg } })
                                        : !make(ChartCurve::Estimate, { { "$model", m.model }, { "$what", which.value(m.estimate, "cp") }, { "$kg", kg } })) return false;
        break;
    }

    case METRIC_BEST:
        if (m.series == RideFile::kph) usual << "kph" << "mph" << RideFile::tr("kph") << RideFile::tr("mph");
        else usual << RideFile::unitName(m.series, NULL);
        if (m.series == RideFile::nm) usual << RideFile::tr("N"); // as it was called
        if (!make(ChartCurve::Best, { { "$series", DataFilter::bestName(m.series) }, { "$duration", double(m.duration) }, { "$per", double(m.duration_units) } })) return false;
        break;

    case METRIC_FORMULA:
        series.string1 = formula(context, m);
        break;

    case METRIC_D_MEASURE: {
        // by its place in the list, as it is saved
        const Measures *measures = context->athlete->measures;
        const QString group = measures->getGroupSymbols().value(m.measureGroup), field = group.isEmpty() ? QString() : measures->getFieldSymbols(m.measureGroup).value(m.measureField);
        if (field.isEmpty()) { why = tr("there is no such measure"); return false; }
        if (!make(ChartCurve::Measure, { { "$field", field } }, m.measureGroup)) return false;
        for (bool metric : { true, false }) usual << measures->getFieldUnits(m.measureGroup, m.measureField, metric);
        usual.removeAll(QString());
        series.yis = "$field.unit";
        filtered = false;
        break;
    }

    case METRIC_BANISTER: {
        const QString load = called(context, m, m.symbol), perf = called(context, m, m.perfSymbol.isEmpty() ? "power_index" : m.perfSymbol);
        if (load.isEmpty() || perf.isEmpty()) { why = unnamed; return false; }
        if (!make(ChartCurve::Banister, { { "$metric", load }, { "$performance", perf }, { "$show", QStringList({ "shortload", "longload", "perf", "cp" }).value(m.stressType, "perf") } })) return false;
        filtered = false;
        break;
    }

    case METRIC_PERFORMANCE: {
        if (!make(ChartCurve::Performance, { { "$tests", m.tests ? "tests" : "none" }, { "$weekly", m.perfs ? "weekly" : "none" }, { "$submax", m.submax ? "submaximal" : "none" } })) return false;
        break;
    }

    default:
        why = tr("it is of a kind there is no more");
        return false;
    }

    // They say so themselves. But units that it has by itself are those of the user now, as its values are
    if (m.type != METRIC_DB && m.type != METRIC_META) {
        series.nameis = "";
        if (usual.contains(m.uunits)) series.yname = ChartNames::resolve(series.yis, FormulaParameters { FormulaParameters::in(series.string1), series.values }, FormulaParameters());
        else series.yis = "";
    }

    // it never applied to what is not of activities
    if (filtered && !SearchFilterBox::isNull(m.datafilter)) series.filter = m.datafilter;

    // what it is called, unless that is as a new one would be
    series.xname = tr("Date");
    const QString name = m.uname.isEmpty() ? m.name : m.uname;
    if (!name.isEmpty() && name != series.name) {
        series.name = name;
        series.nameis = "";
    }
    if (series.yis.isEmpty()) series.yname = m.uunits.isEmpty() ? series.name : axisOf(m.uunits);

    // and how it is drawn. A line never had the periods with nothing in them
    series.colorfollows = series.drawfollows = false;
    series.color = m.penColor.name();
    series.draw = m.curveStyle == QwtPlotCurve::Steps || m.curveStyle == QwtPlotCurve::Sticks ? GC_CHART_BAR : m.curveStyle == QwtPlotCurve::Dots ? GC_CHART_SCATTER : GC_CHART_LINE;
    series.symbol = m.symbolStyle == QwtSymbol::NoSymbol ? 0 : m.symbolStyle == QwtSymbol::Rect ? 2 : 1;
    series.size = qMax(1.0, round(appsettings->value(NULL, GC_LINEWIDTH, 0.5*dpiXFactor).toDouble()));
    series.fill = m.fillCurve && series.draw == GC_CHART_LINE;
    series.datalabels = series.barlabels = m.labels;
    series.shaded = m.curveStyle == QwtPlotCurve::Steps && !isStacked(m);
    series.smooth = m.smooth && series.draw == GC_CHART_LINE && !isStacked(m);
    series.base = isStacked(m) ? 0 : m.baseline;
    series.skipzeros = true;
    series.gaps = m.ignoreZeros || m.type == METRIC_ESTIMATE || m.type == METRIC_BANISTER || m.type == METRIC_D_MEASURE;
    if (m.curveStyle == QwtPlotCurve::Dots && m.symbolStyle == QwtSymbol::NoSymbol) { // there is only what is on top of it
        series.draw = GC_CHART_LINE;
        series.line = Qt::NoPen;
    }

    // and what is on top of it
    static const QHash<int, int> trends { { 1, GenericSeriesInfo::Linear }, { 2, GenericSeriesInfo::Quadratic }, { 3, GenericSeriesInfo::Moving }, { 4, GenericSeriesInfo::Mean } };
    if (!isStacked(m)) { // there never was anything on those
        series.trendline = trends.value(m.trendtype, GenericSeriesInfo::NoTrend);
        series.highest = qMax(0, m.topN);
        series.lowest = qMax(0, m.lowestN);
        series.outliers = qMax(0, m.topOut);
    }
    series.peaks = m.type == METRIC_STRESS || m.type == METRIC_PM;
    series.hidden = m.hidden;
    return true;
}

QStringList
LTMConvert::chart(Context *context, const LTMSettings &from, GenericChartInfo &chart, QList<GenericSeriesInfo> &all, QList<GenericAxisInfo> &axes)
{
    QStringList without;
    QString blank;                  // the axis of those without units, which is the same for all of them
    QHash<QString, QString> called; // the axis of each of the units
    chart = GenericChartInfo();
    chart.kind = "trend";
    chart.title = from.name;
    chart.pagefilter = true;
    chart.events = from.events;
    chart.today = true;
    chart.orientation = Qt::Vertical;
    chart.bgcolor = StandardColor(CTRENDPLOTBACKGROUND).name();
    chart.legendpos = from.legend ? ChartEngine::ChartSpec::Bottom : ChartEngine::ChartSpec::Nowhere;
    chart.parameters = ChartKind::find("trend", true).make().parameters;
    if (from.groupBy != LTM_WEEK) chart.values.insert("$group", period(from.groupBy));

    bool stacked = false;
    all.clear();
    for (const MetricDetail &m : from.metrics) {
        GenericSeriesInfo series;
        QString why;
        if (!curve(context, m, series, why)) {
            without << QString("%1: %2").arg(m.uname.isEmpty() ? m.symbol : m.uname, why);
            continue;
        }
        if (m.uunits.isEmpty() && series.yis.isEmpty()) {
            if (blank.isEmpty()) blank = series.yname;
            series.yname = blank;
        }
        called.insert(m.uunits, series.yname);

        // curves are told apart by name
        const QString name = series.name;
        series.name = Utils::nameApart(name, [&](const QString &is) { return std::any_of(all.constBegin(), all.constEnd(), [&](const GenericSeriesInfo &other) { return other.name == is; }); });
        if (series.name != name) series.nameis = "";
        stacked |= isStacked(m);
        all << series;
    }
    chart.type = stacked ? GC_CHART_STACK : GC_CHART_LINE;

    // Every y axis had zero on it, but for the third and the fourth. There was one for each of the units,
    // in the order they were drawn, which is those that are stacked from the last to the first and then the others
    QStringList units;
    const auto met = [&](const MetricDetail &m) { if (!units.contains(m.uunits)) units << m.uunits; };
    for (int i=from.metrics.count()-1; i>=0; i--) if (isStacked(from.metrics[i])) met(from.metrics[i]);
    for (const MetricDetail &m : from.metrics) if (!isStacked(m)) met(m);
    QStringList fitted;
    for (const QString &unit : units.mid(2, 2)) fitted << called.value(unit);
    axes = UserChart::axesOf(all, {}, true);
    for (GenericAxisInfo &axis : axes) {
        if (axis.orientation == Qt::Vertical) {
            axis.zero = !fitted.contains(axis.name);
            axis.plain = true;
            if (axis.type == GenericAxisInfo::CONTINUOUS && ChartNames::isMinutes(axis.name)) axis.type = GenericAxisInfo::MINUTES;
        }
        else axis.type = from.groupBy == LTM_TOD ? GenericAxisInfo::CONTINUOUS : GenericAxisInfo::DATERANGE;
    }
    if (!without.isEmpty()) chart.description = QCoreApplication::translate("RetiredLTM", "These could not be converted:") + "\n" + without.join("\n");
    return without;
}

QString
LTMConvert::settings(Context *context, const LTMSettings &from)
{
    if (!from.chart.isEmpty()) return from.chart;
    GenericChartInfo info;
    QList<GenericSeriesInfo> series;
    QList<GenericAxisInfo> axes;
    chart(context, from, info, series, axes);
    return UserChart::write(info, series, axes);
}
