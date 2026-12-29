// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_planned_h
#define GC_baseline_planned_h

// An activity that is planned counts only where a filter says which are, and one that was done as planned counts once.
// With the athlete of mixed.py, where one of each has the same file name. Included by baseline.cpp, after mixed.h.

#include "TreeMapPlot.h"

READER(TreeMapRoot, TreeMap *TreeMapPlot::*, &TreeMapPlot::root)

namespace {

void testPlanned(Context *context, RideItem *ride, Results &results)
{
    const DateRange winter(QDate(2025,12,3), QDate(2026,2,10), "Winter");
    const RideMetricFactory &factory = RideMetricFactory::instance();
    QList<RideItem*> done, planned;
    for (RideItem *item : context->athlete->rideCache->rides()) if (winter.pass(item->dateTime.date())) (item->planned ? planned : done) << item;

    RideItem *asPlanned = NULL, *asDone = NULL;
    for (RideItem *p : planned) for (RideItem *d : done) if (p->fileName == d->fileName) { asPlanned = p; asDone = d; }
    results.check("one was done as planned, by the same file name", asPlanned && asPlanned->hasLinkedActivity() && asDone->hasLinkedActivity());

    const RideMetric *metric = factory.rideMetric("total_distance");
    const auto sum = [&](const QList<RideItem*> &items) { return together(metric, items, true); };
    const double justDone = sum(done), justPlanned = sum(planned), all = justDone + justPlanned;
    const auto is = [&](const QString &what, double got, double want) { results.check(what, closeTo(got, want), QString("%1 not %2").arg(got).arg(want)); };
    const auto total = [&](const QString &y) { return valueOf(context, ride, y, winter, true).number(); };
    is("trend() is of those that are done", total("trend(Distance, week)"), justDone);
    is("and of those that are planned if a filter says so", total("activities(\"isPlanned = 1\", trend(Distance, week))"), justPlanned);
    is("or not planned", total("activities(\"isPlanned = 0\", trend(Distance, week))"), justDone);
    is("or both", total("activities(\"isPlanned = 1 || Distance > 0\", trend(Distance, week))"), all);
    is("but not if it says something else", total("activities(\"Distance > 0\", trend(Distance, week))"), justDone);
    is("nor if it is only the PMC that is planned", total("activities(\"Distance > 0 && lts(BikeStress, planned) >= 0\", trend(Distance, week))"), justDone);
    is("one filter in another", total("activities(\"isPlanned = 1\", activities(\"Distance > 0\", trend(Distance, week)))"), justPlanned);
    is("metrics()", total("metrics(Distance)"), justDone);
    is("metrics() of those planned", total("activities(\"isPlanned = 1\", metrics(Distance))"), justPlanned);
    is("aggmetrics()", total("aggmetrics(Distance)"), justDone);
    is("breakdown()", total("breakdown(Distance, \"Sport\", values)"), justDone);
    is("filename() has one for each", total("length(filename())"), done.count());
    is("metadata() has one for each", total("length(metadata(\"Sport\"))"), done.count());

    const auto activity = [&](const QString &body) {
        UserChartData data(context, NULL, "{ init { n <- 0; } activity { " + body + " } y { n; } }", true);
        data.compute(ride, Specification(), winter);
        return data.program->getErrors().count() ? -1 : data.y.number();
    };
    is("activity { } is run for those that are done", activity("n <- n + Distance;"), justDone);
    is("and for all if it asks which are planned", activity("n <- n + Distance * isPlanned;"), justPlanned);

    // from the sidebar, a chart and a tile, where only the names of the activities are left of a filter
    const auto filtered = [&](const QString &filter, const QString &y) {
        const Filtered guard(context, SearchFilterBox::matches(context, filter));
        return total(y);
    };
    is("a filter in the sidebar", filtered("filter:Distance > 0", "trend(Distance, week)"), justDone);
    is("one of those that are planned", filtered("filter:isPlanned = 1", "trend(Distance, week)"), justPlanned);
    is("one of those that are not", filtered("filter:isPlanned = 0", "trend(Distance, week)"), justDone);
    is("that and activities()", filtered("filter:isPlanned = 1", "activities(\"Distance > 0\", trend(Distance, week))"), justPlanned);
    // One that does not say goes by the name alone, so the one that was done passes with the one that was planned. It always did
    is("a search only has what was done, by its name", filtered("search:Planned", "trend(Distance, week)"), sum({ asDone }));

    const auto chart = [&](const QString &filter) {
        UserChart shown(NULL, context, true);
        shown.resize(400, 300);
        shown.show();
        shown.applySettings(QString("{\"title\":\"T\",\"type\":1,\"filter\":\"%1\",\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { trend(date, month); } y { trend(Distance, month); } }\"}]}").arg(filter));
        shown.setDateRange(winter);
        const QVector<double> v = (shown.*get(UserChartSeries())).value(0).yseries;
        return std::accumulate(v.begin(), v.end(), 0.0);
    };
    is("a chart", chart(""), justDone);
    is("a chart with a filter", chart("filter:Distance > 0"), justDone);
    is("a chart of those that are planned", chart("filter:isPlanned = 1"), justPlanned);

    const auto tiles = [&](const QString &filter, OverviewScope scope = OverviewScope::TRENDS) {
        OverviewWindow page(context, scope);
        page.resize(1200, 900);
        page.show();
        ChartSpace *space = page.findChild<ChartSpace*>();
        page.setConfiguration(QString("{ \"version\":\"2.0\",\"CHARTS\":[{ \"type\":101,\"span\":1,\"deep\":12,\"column\":0,\"order\":0,\"name\":\"Distance\",\"symbol\":\"total_distance\",\"datafilter\":\"%1\" },"
                                      "{ \"type\":107,\"span\":1,\"deep\":12,\"column\":1,\"order\":0,\"name\":\"KPI\",\"datafilter\":\"%1\",\"program\":\"{ round(sum(metrics(Distance))); }\",\"units\":\"\",\"istime\":0,\"start\":0,\"stop\":100 }] }").arg(filter));
        space->dateRangeChanged(winter);
        settle(50);
        QStringList values;
        for (ChartSpaceItem *item : space->allItems()) {
            if (item->type == OverviewItemType::METRIC) values << QString::number(std::round(static_cast<MetricOverviewItem*>(item)->value.toDouble()));
            if (item->type == OverviewItemType::KPI) values << static_cast<KPIOverviewItem*>(item)->value;
        }
        return values.join(" ");
    };
    const auto both = [](double v) { return QString("%1 %1").arg(std::round(v)); };
    const QString without = tiles(""), with = tiles("filter:isPlanned = 1");
    results.check("tiles are of those that are done", without == both(justDone), without + " not " + both(justDone));
    results.check("and of those that are planned if their filter says so", with == both(justPlanned), with + " not " + both(justPlanned));
    const QString plan = tiles("", OverviewScope::PLAN), planOnly = tiles("filter:isPlanned = 1", OverviewScope::PLAN);
    results.check("an Overview in Plan is the same", plan == both(justDone) && planOnly == both(justPlanned), plan + " and " + planOnly);

    // TreeMap has the filter of the sidebar
    const auto treemap = [&](const QString &filter) {
        const Filtered guard(context, filter.isEmpty() ? QStringList() : SearchFilterBox::matches(context, filter), !filter.isEmpty());
        TreeMapWindow map(context);
        map.resize(600, 400);
        map.show();
        map.setProperty("metric", "total_distance");
        map.setProperty("dateRange", QVariant::fromValue<DateRange>(winter));
        settle(50);
        map.refresh();
        TreeMapPlot *plot = map.findChild<TreeMapPlot*>();
        return plot ? (plot->*get(TreeMapRoot()))->value : -1;
    };
    is("TreeMap", treemap(""), justDone);
    is("TreeMap of those that are planned", treemap("filter:isPlanned = 1"), justPlanned);

    // LTM, while it is there
    if (LTMPlot *plot = ltmPlot(context->mainWindow, context)) {
        LTMSettings settings, *was = plot->*get(LTMPlotSettings());
        plot->*get(LTMPlotSettings()) = &settings;
        settings.start = QDateTime(winter.from, QTime(0,0));
        settings.end = QDateTime(winter.to, QTime(23,59,59));
        settings.groupBy = LTM_MONTH;
        settings.specification.setDateRange(winter);
        QList<RideBest> none;
        settings.bests = &none;
        const auto curve = [&](MetricDetail m, const QString &filter, const QString &sidebar = "") {
            m.datafilter = filter;
            m.curveStyle = QwtPlotCurve::Steps;
            settings.metrics = { m };
            settings.specification.setFilterSet(sidebar.isEmpty() ? FilterSet() : FilterSet(true, SearchFilterBox::matches(context, sidebar)));
            QVector<double> x, y;
            int n = -1;
            (plot->*get(LTMCurveData()))(context, &settings, m, x, y, n, false);
            double sum = 0;
            for (int i=0; i<=n && i<y.count(); i++) sum += y[i];
            return sum;
        };
        MetricDetail distance;
        distance.type = METRIC_DB;
        distance.symbol = "total_distance";
        distance.metric = metric;
        is("LTM: a metric", curve(distance, ""), justDone);
        is("LTM: with a filter", curve(distance, "filter:Distance > 0"), justDone);
        is("LTM: of those that are planned", curve(distance, "filter:isPlanned = 1"), justPlanned);
        is("LTM: from the sidebar", curve(distance, "", "filter:isPlanned = 1"), justPlanned);
        MetricDetail formula;
        formula.type = METRIC_FORMULA;
        formula.formulaType = RideMetric::Total;
        formula.formula = "Distance";
        is("LTM: a formula", curve(formula, ""), justDone);
        formula.formula = "Distance * isPlanned";
        is("LTM: one that asks which are planned", curve(formula, ""), justPlanned);

        // the PMC keeps those that are planned apart by itself, and a filter must not take them out of it
        MetricDetail stress;
        stress.type = METRIC_STRESS;
        stress.symbol = "coggan_tss";
        stress.stressType = STRESS_PLANNED_STS;
        const double unfiltered = curve(stress, ""), some = curve(stress, "filter:BikeStress >= 0");
        results.check("LTM: what is planned in a PMC is there with a filter", unfiltered > 0 && closeTo(some, unfiltered), QString("%1 and %2").arg(some).arg(unfiltered));
        plot->*get(LTMPlotSettings()) = was;
    } else results.check("there is an LTM chart for what is planned", false);
    results.check("what is planned is in the PMC", total("pmc(BikeStress, stress, planned)") > 0 && closeTo(total("activities(\"BikeStress >= 0\", pmc(BikeStress, stress, planned))"), total("pmc(BikeStress, stress, planned)")));

    // what is in two filters, by the names that are left of them
    {
        const QStringList is = SearchFilterBox::matches(context, "filter:isPlanned = 1"), isNot = SearchFilterBox::matches(context, "filter:isPlanned = 0"), distant = SearchFilterBox::matches(context, "filter:Distance > 21");
        const auto passed = [&](const QStringList &names) { int n = 0; const FilterSet fs(true, names); for (RideItem *item : context->athlete->rideCache->rides()) n += PlanFilter(PlanFilterType::IncludeIfChosen).pass(item, fs.choosesPlanned()) && fs.pass(item); return n; };
        int farPlanned = 0, farDone = 0;
        for (RideItem *item : context->athlete->rideCache->rides()) if (item->getForSymbol("total_distance") > 21) (item->planned ? farPlanned : farDone)++;
        const int byName = asPlanned->getForSymbol("total_distance") > 21 && asDone->getForSymbol("total_distance") <= 21; // the other passes by its name, see above
        results.check("planned, and another filter", farPlanned > 0 && passed(FilterSet::both(is, distant)) == farPlanned && passed(FilterSet::both(distant, is)) == farPlanned);
        results.check("not planned, and another filter", farDone > 0 && passed(FilterSet::both(isNot, distant)) == farDone + byName && passed(FilterSet::both(distant, isNot)) == farDone + byName);
        results.check("planned and not planned is none", passed(FilterSet::both(is, isNot)) == 0);
        results.check("two that don't say", passed(FilterSet::both(distant, distant)) == farDone + byName);
    }

    // the load of a Banister model
    Banister *banister = context->athlete->getBanisterFor("total_distance", "power_index", 50, 11);
    banister->refresh();
    double load = 0;
    for (int i=0; i<banister->data.count(); i++) if (winter.pass(banister->start.addDays(i))) load += banister->data[i].score;
    is("the load of a Banister model", load, justDone);
}

}
#endif
