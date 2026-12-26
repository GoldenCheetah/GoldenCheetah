// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_ltm_h
#define GC_baseline_ltm_h

// The proof for M8, see 11.4 of CHARTING.md: every curve of every LTM chart in the repository as a formula, beside what
// LTM works out for it. Included by baseline.cpp.

#include "LTMPlot.h"
#include "Measures.h"
#include "RideFileCache.h"
#include "UserChartData.h"

READER(LTMCurveData, LTMData, &LTMPlot::createCurveData)

namespace {

struct LtmCurve { QString chart; MetricDetail detail; };

// what a formula calls a metric, or nothing if it can't
QString formulaName(const DataFilter &known, const QString &symbol)
{
    const RideMetric *metric = RideMetricFactory::instance().rideMetric(symbol);
    const QString name = metric ? metric->internalName().replace(" ", "_") : QString();
    return known.rt.lookupMap.value(name) == symbol ? QString(name).remove("&#8482;") : QString(); // the parser knows BikeScore without its sign
}

// the program that gives what a curve does, one value for each period, or why there is none
QString ltmProgram(const DataFilter &known, const MetricDetail &m, const QString &period, QString &why)
{
    const bool ramp = m.uunits == "Ramp";
    const QString filter = m.datafilter.startsWith("filter:") ? m.datafilter.mid(7).trimmed() : QString();
    if (m.datafilter.startsWith("search:") && !m.datafilter.mid(7).trimmed().isEmpty()) { why = "a search"; return ""; }
    const auto filtered = [&](const QString &y) { return filter.isEmpty() ? y : QString("activities(\"%1\", %2)").arg(QString(filter).replace("\"", "\\\""), y); };
    const auto simple = [&](const QString &y) { return "{ y { " + filtered(y) + "; } }"; };

    switch (m.type) {
    case METRIC_DB: {
        const QString name = formulaName(known, m.symbol);
        if (name.isEmpty()) { why = "no name in formulas"; return ""; }
        const bool seconds = m.metric && m.metric->units(true) == "seconds";
        return simple(QString("trend(%1, %2)%3").arg(name, period, seconds ? "/3600" : ""));
    }
    case METRIC_PM:
    case METRIC_STRESS: {
        static const QStringList series { "sts", "lts", "sb", "rr" };
        QString symbol = m.symbol, of = series.value(m.stressType % 4), kind = QStringList({ "", ", planned", ", expected" }).value(m.stressType / 4);
        if (m.type == METRIC_PM) {
            for (const char *which : { "planned_", "expected_" }) if (symbol.startsWith(which)) { kind = QString(", ") + QString(which).chopped(1); symbol = symbol.mid(qstrlen(which)); }
            of = symbol.endsWith("sts") || symbol.endsWith("atl") ? "sts" : symbol.endsWith("sb") ? "sb" : symbol.endsWith("lr") ? "rr" : "lts";
            static const QList<QPair<QString, QString>> scores { { "skiba", "skiba_bike_score" }, { "antiss", "antiss_score" }, { "atiss", "atiss_score" }, { "coggan", "coggan_tss" }, { "daniels", "daniels_points" },
                { "trimp", "trimp_points" }, { "work", "total_work" }, { "cp_", "skiba_cp_exp" }, { "wprime", "skiba_wprime_exp" }, { "distance", "total_distance" }, { "triscore", "triscore" } };
            for (const auto &score : scores) if (symbol.startsWith(score.first)) { symbol = score.second; break; }
        }
        const QString name = formulaName(known, symbol);
        if (name.isEmpty()) { why = "no name in formulas"; return ""; }
        return simple(QString("trend(pmc(%1, %2%3), pmc(%1, date), %4, %5)").arg(name, of, kind, period, ramp ? "sum" : "average"));
    }
    case METRIC_ESTIMATE: {
        static const QHash<int, QString> which { { ESTIMATE_WPRIME, "w'" }, { ESTIMATE_CP, "cp" }, { ESTIMATE_FTP, "ftp" }, { ESTIMATE_PMAX, "pmax" }, { ESTIMATE_EI, "ei" }, { ESTIMATE_VO2MAX, "vo2max" } };
        const QString of = m.estimate == ESTIMATE_BEST ? QString::number(m.estimateDuration * m.estimateDuration_units) : which.value(m.estimate);
        const QString kg = m.wpk ? ", perkg" : "";
        const QString get = QString("v <- %1; d <- %2; n <- length(v);").arg(filtered("estimates(" + m.model + ", " + of + kg + ")"), filtered("estimates(" + m.model + ", date" + kg + ")"));
        // it has the first and the last day of each
        if (period == "day") return "{ finalise { " + get + " days <- trend(date, day); at <- sapply(days, lowerbound(d, x)); at <- at + bool(at<0)*(n+1); v <- c(v, 0); d <- c(d, 0); "
                                    "is <- bool(d[at]=days) + bool(at-2*floor(at/2)=1); } y { v[at]*bool(is>0); } }";
        return "{ finalise { " + get + " first <- seq(0, n-2, 2); } y { trend(v[first], d[first], " + period + ", average); } }";
    }
    case METRIC_BEST: {
        const QString series = RideFile::symbolForSeries(m.series);
        const int secs = m.duration * m.duration_units;
        return simple(QString("trend(bests(%1, %2), bests(date), %3, peak)").arg(series).arg(secs).arg(period));
    }
    case METRIC_FORMULA: {
        QString own = m.formula.trimmed();
        if (!own.endsWith(";") && !own.endsWith("}")) own += "\n;";
        const QString rule = Trend::rules().value(m.formulaType);
        const QString seconds = m.uunits == "seconds" ? "/3600" : "";
        // the rule for an average leaves out zeros, as LTM does
        return "{ init { xx <- 0; yy <- 0; ww <- 0; n <- 0; } value { " + own + " } "
               "activity { " + "if (" + (filter.isEmpty() ? "1" : filter) + ") { xx[n] <- Date; v <- value(); yy[n] <- v" + seconds + "; ww[n] <- Duration*bool(v<>0); n <- n+1; } } "
               "y { n > 0 ? " + (rule == "runningtotal" ? "cumsum(trend(yy, xx, " + period + ", sum))" : "trend(yy, xx, " + period + ", " + rule + ", ww)") + " : 0; } }";
    }
    case METRIC_D_MEASURE: {
        // by its place in the list, as it is saved
        QString group, field;
        if (Context *context = known.context) {
            group = context->athlete->measures->getGroupSymbols().value(m.measureGroup);
            field = context->athlete->measures->getFieldSymbols(m.measureGroup).value(m.measureField);
        }
        return QString("{ y { trend(measures(\"%1\", \"%2\"), measures(\"%1\", \"date\"), %3, average); } }").arg(group, field, period);
    }
    case METRIC_BANISTER: {
        const QString load = formulaName(known, m.symbol), perf = formulaName(known, m.perfSymbol.isEmpty() ? "power_index" : m.perfSymbol);
        if (load.isEmpty() || perf.isEmpty()) { why = "no name in formulas"; return ""; }
        return QString("{ y { trend(banister(%1, %2, %3), banister(%1, %2, date), %4, average); } }").arg(load, perf, QStringList({ "shortload", "longload", "perf", "cp" }).value(m.stressType), period);
    }
    case METRIC_PERFORMANCE: {
        const QString kinds = QString(m.tests ? ", tests" : "") + (m.perfs ? ", weekly" : "") + (m.submax ? ", submaximal" : "");
        return simple(QString("trend(performances(index%1), performances(date%1), %2, average)").arg(kinds, period));
    }
    default: why = "type " + QString::number(m.type); return "";
    }
}

QList<LtmCurve> ltmCurves()
{
    QList<LtmCurve> curves;
    QSet<QString> seen;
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
            const LTMSettings settings = decode(bytes);
            for (const MetricDetail &m : settings.metrics) {
                const bool pd = m.type == METRIC_ESTIMATE;
                const QString key = QStringList({ QString::number(m.type), m.symbol, m.uunits == "Ramp" ? "Ramp" : "", m.type == METRIC_FORMULA ? m.formula + QString::number(m.formulaType) : "", m.datafilter,
                    m.type == METRIC_BEST ? QString("%1 %2 %3").arg(m.duration).arg(m.duration_units).arg(m.series) : "", pd ? m.model + QString(" %1 %2 %3").arg(m.estimate).arg(m.wpk).arg(m.estimateDuration) : "",
                    m.type == METRIC_STRESS || m.type == METRIC_BANISTER ? QString::number(m.stressType) : "", m.type == METRIC_D_MEASURE ? QString("%1/%2").arg(m.measureGroup).arg(m.measureField) : "",
                    m.curveStyle == QwtPlotCurve::Steps ? "bars" : "" }).join("|");
                if (seen.contains(key)) continue;
                seen << key;
                curves << LtmCurve { QFileInfo(f).fileName() + " " + settings.name, m };
            }
        }
    }
    return curves;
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

    LTMPlot *plot = window->findChild<LTMPlot*>();
    if (!plot) { results.check("there is an LTM chart to compare with", false); return; }
    const DateRange range(QDate(2026,6,22), QDate(2026,12,21), "Baseline");
    LTMSettings settings, *was = plot->*get(LTMPlotSettings());
    settings.start = QDateTime(range.from, QTime(0,0));
    settings.end = QDateTime(range.to, QTime(23,59,59));
    settings.specification.setDateRange(range);
    plot->*get(LTMPlotSettings()) = &settings;
    DataFilter known(NULL, context);
    UserChart chart(NULL, context, true);

    static const QHash<int, QString> types { { 1, "metric" }, { 2, "PMC" }, { 5, "best" }, { 6, "estimate" }, { 7, "stress" }, { 8, "formula" }, { 9, "measure" }, { 10, "performance" }, { 11, "banister" } };
    const struct { int ltm; const char *name; } periods[] = { { LTM_DAY, "day" }, { LTM_WEEK, "week" }, { LTM_MONTH, "month" } };
    QMap<QString, QPair<double, double>> took;
    // where no chart in the repository tells one function from another: a filter that leaves out some of what counts
    QList<LtmCurve> curves = ltmCurves();
    QSet<int> filtered;
    for (const LtmCurve &curve : QList<LtmCurve>(curves)) {
        if (filtered.contains(curve.detail.type) || (curve.detail.type == METRIC_BANISTER) || curve.detail.symbol.contains("rpe") || curve.detail.datafilter.startsWith("filter:")) continue;
        filtered << curve.detail.type;
        LtmCurve another = curve;
        another.chart = "FILTERED " + curve.chart;
        another.detail.datafilter = "filter:Average_Heart_Rate > 130 || Duration > 7000";
        curves << another;
        if (curve.detail.type != METRIC_PERFORMANCE) continue;
        another = curve;
        another.detail.submax = true;
        another.detail.tests = false;
        curves << another;
    }
    struct Tally { int same = 0, empty = 0, neither = 0; QStringList wrong; };
    QMap<QString, Tally> tallies;
    QStringList some;
    for (int i=0; i<rides.count(); i++) if (i % 3) some << rides[i]->fileName;
    for (bool sidebar : { false, true }) {
    // and one for all of them, as from the sidebar
    context->ishomefiltered = sidebar;
    context->homeFilters = sidebar ? some : QStringList();
    settings.specification.setFilterSet(sidebar ? FilterSet(true, some) : FilterSet());
    for (const LtmCurve &curve : curves) {
        MetricDetail m = curve.detail;
        const QString type = types.value(m.type);
        for (const auto &period : periods) {
            if (sidebar && period.ltm != LTM_WEEK) continue;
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

            Tally &tally = tallies[type];
            QString why, line = QString("%1\t%2\t%3\t%4\t").arg(type + (sidebar ? "+sidebar" : ""), period.name, m.uname.isEmpty() ? m.symbol : m.uname, curve.chart);
            const QString program = ltmProgram(known, m, period.name, why);
            QMap<int, double> want;
            for (int i=0; i<=n && i<x.count(); i++) if (y[i]) want[int(x[i])] = y[i];
            if (!program.isEmpty()) {
                UserChartData data(context, &chart, program, true);
                if (data.program->getErrors().count()) {
                    // some in test/charts are of a language long gone
                    if (m.type == METRIC_FORMULA && want.isEmpty() && DataFilter(NULL, context, m.formula).getErrors().count()) tally.neither++;
                    else tally.wrong << line.simplified() + " can't be read";
                    why = "ERROR\t" + QString("LTM %1 points, %2: ").arg(want.count()).arg(m.type == METRIC_FORMULA && DataFilter(NULL, context, m.formula).getErrors().count() ? "nor can LTM" : "but LTM can") + data.program->getErrors().join("; ").simplified() + " IN " + program.simplified();
                } else {
                    // as a chart that is new or converted has it, see UserChart::refresh()
                    if (sidebar) data.rt->only = FilterSet(true, some);
                    // the first may work out something that is kept
                    data.compute(ride, Specification(), range);
                    timer.restart();
                    data.compute(ride, Specification(), range);
                    const double now = timer.nsecsElapsed() / 1e6;
                    took[type + (sidebar ? "+sidebar" : "")].first += old;
                    took[type + (sidebar ? "+sidebar" : "")].second += now;
                    const QVector<double> got = data.y.asNumeric();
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
                        // LTM counts the days before the first ride and after the last measure as zero in the average of a
                        // period that is only partly before or after, a formula has no value for them
                        const bool edge = (m.type == METRIC_D_MEASURE && i == want.lastKey()) || (m.type == METRIC_BANISTER && i == want.firstKey());
                        if (!edge) inside++;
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
    // but one that was saved before has the numbers it had
    const auto pmcOf = [&](bool says) {
        UserChartData data(context, &chart, "{ y { pmc(TriScore, lts); } }", true);
        if (says) data.rt->only = FilterSet(true, some);
        data.compute(ride, Specification(), range);
        return data.y.asNumeric();
    };
    const QVector<double> saved = pmcOf(false), says = pmcOf(true);
    context->ishomefiltered = false;
    results.check("pmc() follows the sidebar only where the chart says so", saved.count() && saved == pmcOf(false) && says.count() == saved.count() && says != saved);
    context->homeFilters.clear();
    for (auto i = tallies.constBegin(); i != tallies.constEnd(); ++i)
        results.check(QString("a formula gives what LTM does for every %1").arg(i.key()), i->same && i->wrong.isEmpty(),
                      QString("%1 same, %2 with nothing to compare, %3 neither can read, wrong: %4").arg(i->same).arg(i->empty).arg(i->neither).arg(i->wrong.join("; ")));
    results.check("there are curves of every type", tallies.count() == types.count(), QStringList(tallies.keys()).join(" "));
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

}
#endif
