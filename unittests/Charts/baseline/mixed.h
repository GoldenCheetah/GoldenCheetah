// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_mixed_h
#define GC_baseline_mixed_h

// What is worked out for a range of dates, with the athlete of mixed.py: over New Year, two activities on some days, three
// sports, other sample rates, and some that are only planned. Each value is worked out here from the activities, with the
// rules written again: Trend and Periods are not used, or they would be compared with themselves. Included by baseline.cpp.

namespace {

// the values of a metric that count, put together at the end and not one by one
double together(const RideMetric *metric, const QList<RideItem*> &items, bool metricUnits)
{
    QVector<double> v, w;
    for (RideItem *item : items) {
        if (item->getForSymbol(metric->symbol(), true) == RideFile::NA) continue;
        double value = item->getForSymbol(metric->symbol(), metricUnits), weight = item->getCountForSymbol(metric->symbol());
        if (!std::isfinite(value)) value = 0;
        if (!value && !metric->aggregateZero()) continue;
        v << value;
        w << (weight > 0 ? weight : 1);
    }
    if (v.isEmpty()) return 0;
    const double all = std::accumulate(w.begin(), w.end(), 0.0);
    switch (metric->type()) {
    case RideMetric::Peak: return *std::max_element(v.begin(), v.end());
    case RideMetric::Low: return *std::min_element(v.begin(), v.end());
    case RideMetric::Average: return std::inner_product(v.begin(), v.end(), w.begin(), 0.0) / all;
    case RideMetric::MeanSquareRoot: { double sum = 0; for (int i=0; i<v.count(); i++) sum += v[i]*v[i]*w[i]; return std::sqrt(sum / all); }
    default: return std::accumulate(v.begin(), v.end(), 0.0);
    }
}

void testMixed(Context *context, RideItem *ride, Results &results)
{
    const DateRange winter(QDate(2025,12,3), QDate(2026,2,10), "Winter"); // from a Wednesday to a Tuesday
    const RideMetricFactory &factory = RideMetricFactory::instance();
    QList<RideItem*> done, planned; // only those that are done count, unless a filter says which are planned
    int twice = 0;
    QDate last;
    for (RideItem *item : context->athlete->rideCache->rides()) {
        if (!winter.pass(item->dateTime.date())) continue;
        (item->planned ? planned : done) << item;
        if (item->planned) continue;
        twice += item->dateTime.date() == last;
        last = item->dateTime.date();
    }
    const auto of = [&](std::function<bool(RideItem*)> which) { return std::count_if(done.begin(), done.end(), which); };
    results.check("there is a mix of activities", twice > 5 && planned.count() == 4 && of([](RideItem *i) { return i->isRun; }) > 5 && of([](RideItem *i) { return i->isSwim; }) > 5 && of([](RideItem *i) { return i->isBike; }) > 5,
                  QString("%1 done, %2 days with two, %3 planned").arg(done.count()).arg(twice).arg(planned.count()));

    const auto run = [&](const QString &y, RideItem *item = NULL) { return valueOf(context, item ? item : ride, y, winter, item == NULL).asNumeric(); };

    // the first day of each period there is, found by going through the days
    const auto starts = [&](const QString &period) {
        QList<QDate> all;
        for (QDate d = winter.from; d <= winter.to; d = d.addDays(1)) {
            const QDate start = period == "day" ? d : period == "week" ? d.addDays(1 - d.dayOfWeek()) : period == "month" ? QDate(d.year(), d.month(), 1) : period == "year" ? QDate(d.year(), 1, 1) : winter.from;
            if (all.isEmpty() || all.last() != start) all << start;
        }
        return all;
    };
    const auto in = [&](const QList<QDate> &periods, int i, const QList<RideItem*> &from) {
        QList<RideItem*> some;
        for (RideItem *item : from) if (item->dateTime.date() >= periods[i] && (i+1 == periods.count() || item->dateTime.date() < periods[i+1])) some << item;
        return some;
    };

    // every metric, by every period, and as one value where that is asked for elsewhere
    for (const bool metricUnits : { true, false }) {
        GlobalContext::context()->useMetricUnits = metricUnits;
        const QString units = metricUnits ? "" : ", in miles";
        for (const QString &period : { QString("day"), QString("week"), QString("month"), QString("year"), QString("all") }) {
            if (!metricUnits && period != "month") continue;
            const QList<QDate> periods = starts(period);
            int compared = 0, values = 0;
            QStringList differ, others;
            for (const QString &symbol : factory.allMetrics()) {
                const RideMetric *metric = factory.rideMetric(symbol);
                const QString name = inFormula(context, metric);
                if (metric->type() == RideMetric::StdDev || name.isEmpty()) continue;
                const QVector<double> got = run("trend(" + name + ", " + period + ")");
                compared++;
                if (got.count() != periods.count()) { differ << QString("%1 has %2 and not %3").arg(name).arg(got.count()).arg(periods.count()); continue; }
                for (int i=0; i<got.count(); i++) {
                    const double want = together(metric, in(periods, i, done), metricUnits);
                    if (want) values++;
                    if (!closeTo(got[i], want)) { differ << QString("%1 [%2] %3 not %4").arg(name).arg(periods[i].toString(Qt::ISODate)).arg(got[i]).arg(want); break; }
                }
                if (period != "all") continue;
                Specification spec;
                spec.setDateRange(winter);
                spec.setPlanFilter(PlanFilterType::IncludeIfChosen); // as TileSubject has it
                const double one = context->athlete->rideCache->aggregate(metric, spec, true), want = together(metric, done, true);
                if (!closeTo(one, want)) others << QString("%1 %2 not %3").arg(name).arg(one).arg(want);
            }
            results.check("every metric by " + period + " over New Year, as from the activities" + units, differ.isEmpty() && compared > 200 && values > 200, QString("%1 metrics, %2 values. ").arg(compared).arg(values) + differ.join(", ").left(900));
            if (period == "all") results.check("and what tiles and summaries have", others.isEmpty(), others.join(", ").left(900));
        }
    }
    GlobalContext::context()->useMetricUnits = true;

    // an activity belongs to the day that it began on, by the clock
    {
        const QVector<double> hours = run("trend(Activities, timeofday)"), days = run("trend(Activities, day)"), years = run("trend(Activities, year)");
        QVector<double> wanted(24, 0);
        double before = 0;
        for (RideItem *item : done) { wanted[item->dateTime.time().hour()]++; before += item->dateTime.date().year() == 2025; }
        results.check("by time of day", hours == wanted && hours[23] == 1 && hours[0] == 1 && hours[18] > 1);
        const int eve = winter.from.daysTo(QDate(2025,12,31));
        results.check("one that goes past midnight is of the day before", days.value(eve) == of([](RideItem *i) { return i->dateTime.date() == QDate(2025,12,31); }) && days.value(eve+1) == of([](RideItem *i) { return i->dateTime.date() == QDate(2026,1,1); }) && days.value(eve+1) > 0);
        results.check("and of the year before", years == QVector<double>({ before, done.count() - before }) && before > 0);
        results.check("a week with nothing in it is 0", run("trend(Activities, week)").value(6, -1) == 0);
    }

    // with a filter on the page, by a chart that follows it and one that doesn't
    {
        QStringList some;
        QList<RideItem*> kept;
        for (int i=0; i<done.count(); i++) if (i % 3) { some << done[i]->fileName; kept << done[i]; }
        const Filtered guard(context, some);
        for (const char *symbol : { "total_distance", "average_hr", "max_power" }) {
            const RideMetric *metric = factory.rideMetric(symbol);
            const QString name = DataFilter::nameOf(metric);
            UserChart chart(NULL, context, true);
            chart.resize(400, 300);
            chart.show();
            chart.applySettings(QString("{\"title\":\"T\",\"type\":1,\"pagefilter\":true,\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { trend(date, month); } y { trend(%1, month); } }\"}]}").arg(name));
            chart.setDateRange(winter);
            const QVector<double> got = (chart.*get(UserChartSeries())).value(0).yseries;
            const QList<QDate> months = starts("month");
            bool same = got.count() == months.count(), differs = false;
            for (int i=0; same && i<months.count(); i++) {
                same = closeTo(got[i], together(metric, in(months, i, kept), true));
                differs |= !closeTo(got[i], together(metric, in(months, i, done), true));
            }
            results.check("trend() of " + name + " is of the activities that the page is filtered to", same && differs, QString::number(got.count()));
        }
    }

    // time in zone, of a sport each, against what is known of each activity
    for (const auto &one : { std::make_tuple("power", "L", 7), std::make_tuple("hr", "H", 5), std::make_tuple("pace", "P", 6) }) {
        const QString series = std::get<0>(one);
        const QVector<double> got = run("zones(" + series + ", seconds)");
        QVector<double> want(std::get<2>(one), 0);
        for (int z=0; z<want.count(); z++) for (RideItem *item : done) want[z] += item->getForSymbol(QString("time_in_zone_%1%2").arg(std::get<1>(one)).arg(z+1));
        QStringList said;
        bool same = got.count() == want.count();
        int some = 0;
        for (int z=0; z<want.count(); z++) { same &= closeTo(got.value(z), want[z]); some += want[z] > 0; said << QString("%1 and %2").arg(got.value(z)).arg(want[z]); }
        results.check("zones() of " + series + " are those of the activities", same && some > 2, said.join(", "));
    }

    // a formula that is kept, as the filter of a page is, does not keep what the activities were the last time
    {
        DataFilter kept(NULL, context, "daterange(0, 100000, sum(zones(power, seconds)))");
        const int index = factory.rideMetric("time_in_zone_L2")->index();
        RideItem *item = done.first();
        const double before = kept.evaluate(item, NULL).number(), was = item->metrics()[index];
        item->metrics()[index] = was + 1000;
        const double after = kept.evaluate(item, NULL).number();
        item->metrics()[index] = was;
        results.check("a formula that is kept sees that an activity has changed", before > 0 && closeTo(after, before + 1000), QString("%1 then %2").arg(before).arg(after));
    }

    // nor does one in the search box, whichever way it is run again
    {
        const int index = factory.rideMetric("time_in_zone_L2")->index();
        const QString all = "daterange(0, 100000, sum(zones(power, seconds)))";
        RideItem *item = done.first();
        const double was = item->metrics()[index], sum = DataFilter(NULL, context, all).evaluate(item, NULL).number();
        const QString query = QString("%1 > %2").arg(all).arg(qint64(sum) + 500);
        DataFilter kept(NULL, context);
        QList<int> passed;
        const auto then = [&](double value, bool again) {
            item->metrics()[index] = value;
            if (again) { kept.rt.isdynamic = true; kept.dynamicParse(); } else kept.parseFilter(context, query);
            passed << kept.files().count();
        };
        then(was, false); then(was + 1000, false); then(was, true); then(was + 1000, true); then(was, false);
        const int every = context->athlete->rideCache->rides().count();
        results.check("a search that is kept sees that an activity has changed", passed == QList<int>({ 0, every, 0, every, 0 }) && kept.getErrors().isEmpty(), QDebug::toString(passed) + kept.getErrors().join("; "));
    }

    // the PMC of an expression is kept when its program is gone, so what its parameters are goes with it
    {
        QStringList errors;
        const auto sum = [&](const QString &program, double k = 0) {
            UserChartData data(context, NULL, program, true, FormulaParameters(), k ? QHash<QString, QVariant> { { "$k", k } } : QHash<QString, QVariant>());
            errors = data.program->getErrors();
            if (errors.count()) return 0.0;
            data.compute(ride, Specification(), winter);
            return data.y.number();
        };
        const QString k = "{ parameters { $k <- number(\"K\", 1, 0, 9000000); } y { ";
        for (const QString &form : { QString("sum(pmc(%1, stress));"), QString("sum(pmc(%1, lts));"), QString("lts(%1);"), QString("sum(activities(\"Distance > 10\", pmc(%1, stress)));") }) {
            const double one = sum("{ y { " + form.arg("Distance*1") + " } }"), two = sum(k + form.arg("Distance*$k") + " } }", 2), again = sum(k + form.arg("Distance*$k") + " } }"), more = sum(k + form.arg("Distance*$k") + " } }", 8000001), most = sum(k + form.arg("Distance*$k") + " } }", 8000002);
            results.check("a parameter counts in " + form.arg("Distance*$k"), one > 0 && std::abs(two / one - 2) < 1e-9 && std::abs(again / one - 1) < 1e-9 && most > more, QString("%1, %2, %3").arg(one).arg(two).arg(again));
        }
        for (const QString &program : { QString("{ init { a <- 2; } y { pmc(Distance*a, lts); } }"), QString("{ init { a <- 2; } y { sts(Distance*a); } }"), QString("{ two { 2; } y { pmc(Distance*two(), lts); } }") }) {
            sum(program);
            results.check("one can't use what belongs to its program: " + program, errors.join("; ").contains("can't use"), errors.join("; "));
        }
        sum("{ init { a <- 2; } y { a * sum(pmc(Distance, lts)); } }");
        results.check("but the program can beside it", errors.isEmpty(), errors.join("; "));
    }

    // zones with their limits, which changed on New Year's Day. Those that are compared share the names of the first, or
    // each would have a place of its own
    {
        QHash<QString, DataFilterRuntime::ZoneLabels> shared;
        const auto labels = [&](QDate from, QDate to, bool comparing) {
            UserChartData data(context, NULL, "{ y { 1; } x { zones(power, label); } }", true);
            if (comparing) data.rt->zoneLabels = &shared;
            data.compute(ride, Specification(), DateRange(from, to));
            return data.x.asString();
        };
        const QVector<QString> before = labels(QDate(2025,11,3), QDate(2025,12,30), false), after = labels(QDate(2026,1,2), QDate(2026,2,16), false);
        const QVector<QString> first = labels(QDate(2025,11,3), QDate(2025,12,30), true), second = labels(QDate(2026,1,2), QDate(2026,2,16), true);
        // through a chart, where only one is left that is ticked
        UserChartWindow window(context, true);
        window.setType(GcWindowTypes::UserTrends);
        UserChart chart(NULL, context, true);
        chart.setHost(window.host());
        chart.resize(400, 300);
        chart.show();
        for (const DateRange &range : { DateRange(QDate(2025,11,3), QDate(2025,12,30), "before"), DateRange(QDate(2026,1,2), QDate(2026,2,16), "after") }) {
            CompareDateRange add;
            add.checked = true;
            add.name = range.name;
            add.start = range.from;
            add.end = range.to;
            add.color = Qt::red;
            add.sourceContext = context;
            context->compareDateRanges << add;
        }
        context->isCompareDateRanges = true;
        chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { zones(power, label); } y { zones(power, seconds); } }\"}]}").arg(GC_CHART_BAR));
        const auto drawn = [&]() {
            chart.setStale();
            chart.refresh();
            const UserChartData *data = static_cast<UserChartData*>((chart.*get(UserChartSeries())).value(0).user1);
            return data ? Result(data->x).asString() : QVector<QString>();
        };
        // what is written along the axis, which is only known when all of them are
        const auto written = [&]() {
            settle(50);
            for (const ChartEngine::AxisSpec &a : engines(&chart).value(0).scene()->spec().axes) if (!a.vertical) return a.categories;
            return QStringList();
        };
        const QVector<QString> both = drawn();
        const QStringList differ = written();
        const QDate newYear = context->compareDateRanges[1].start, end = context->compareDateRanges[1].end;
        context->compareDateRanges[1].start = QDate(2025,11,10);
        context->compareDateRanges[1].end = QDate(2025,12,28);
        drawn();
        const QStringList agree = written();
        context->compareDateRanges[1].start = newYear;
        context->compareDateRanges[1].end = end;
        context->compareDateRanges[0].checked = false;
        const QVector<QString> alone = drawn();
        context->isCompareDateRanges = false;
        context->compareDateRanges.clear();
        results.check("one that is compared by itself has limits of its own", both == before && alone == after, both.value(1) + " then " + alone.value(1));
        QStringList names, limits;
        for (const QString &label : before) { names << label.section(' ', 0, 0); limits << label; }
        results.check("zones that are compared have no limits when those differ", differ == names, differ.join(", ") + " not " + names.join(", "));
        results.check("and have them when they don't", agree == limits, agree.join(", ") + " not " + limits.join(", "));
        results.check("zones that are compared are beside each other", before.count() == 7 && before != after && first == before && second == before, before.value(1) + ", " + after.value(1) + " and " + second.value(1));
    }

    // two things of the zones in one program, when there were more zones earlier than there are now
    {
        const int index = factory.rideMetric("time_in_zone_L9")->index();
        RideItem *item = done.first();
        const double was = item->metrics()[index];
        item->metrics()[index] = 500;
        UserChartData data(context, NULL, "{ x { zones(power, label); } y { zones(power, seconds); } }", true);
        data.compute(ride, Specification(), winter);
        const QVector<QString> labels = data.x.asString();
        const QVector<double> seconds = data.y.asNumeric(), alone = run("zones(power, seconds)");
        item->metrics()[index] = was;
        results.check("zones there are no more have their time, and a number", labels.count() == 9 && seconds.count() == 9 && labels.value(8) == "9" && seconds.value(8) == 500 && seconds == alone && labels.value(0).contains("-"),
                      QString("%1 and %2, %3").arg(labels.count()).arg(seconds.count()).arg(labels.value(8)));
    }

    // Measures: there is one every third day from 1 November. A weight is carried forward to the next, and others are not
    {
        QList<double> weights;
        const QList<Measure> &all = context->athlete->measures->getGroup(Measures::BodySymbol)->measures();
        for (const Measure &m : all) if (winter.pass(m.when.date())) weights << m.values[0];
        const int days = winter.from.daysTo(winter.to) + 1;
        const QVector<double> every = run("measures(\"Body\", \"WEIGHTKG\")"), some = run("measures(\"Body\", \"WEIGHTKG\", readings)"), dates = run("measures(\"Body\", \"date\", readings)");
        results.check("a weight is carried forward", every.count() == days && !every.contains(0), QString::number(every.count()));
        results.check("but not when readings are asked for", weights.count() > 20 && QList<double>(some.begin(), some.end()) == weights && dates.count() == weights.count(), QString("%1 and %2 of %3").arg(some.count()).arg(dates.count()).arg(weights.count()));
        const QVector<double> hrv = run("measures(\"Hrv\", \"RMSSD\")");
        results.check("and others have none for the days between", hrv.count() == days && hrv.count(0) == days - run("measures(\"Hrv\", \"RMSSD\", readings)").count(), QString::number(hrv.count(0)));

        GlobalContext::context()->useMetricUnits = false;
        const QVector<double> pounds = run("measures(\"Body\", \"WEIGHTKG\", readings, units)"), kilos = run("measures(\"Body\", \"WEIGHTKG\", readings)");
        GlobalContext::context()->useMetricUnits = true;
        results.check("in the units of the user if they are asked for", kilos == some && pounds.count() == some.count() && std::abs(pounds.value(0) / some.value(0, 1) - 2.2046) < 0.001 && run("measures(\"Body\", \"WEIGHTKG\", readings, units)") == some, QString("%1 and %2").arg(pounds.value(0)).arg(some.value(0)));
        results.check("nothing else can be asked for", DataFilter(NULL, context, "measures(\"Body\", \"WEIGHTKG\", reading)").getErrors().count() > 0);

        // the last of a day that has two, and none before the first
        MeasuresGroup *group = context->athlete->measures->getGroup(Measures::BodySymbol);
        QList<Measure> kept = group->measures(), more = kept;
        Measure late = kept[5];
        late.when = QDateTime(kept[5].when.date(), QTime(23,59,59));
        late.values[0] = 99;
        more << late;
        group->setMeasures(more);
        const double last = group->getFieldValue(late.when.date()), next = group->getFieldValue(late.when.date().addDays(1)), first = group->getFieldValue(kept[0].when.date().addDays(-1));
        group->setMeasures(kept);
        results.check("the last reading of a day counts", last == 99 && next == 99 && first == 0, QString("%1, %2, %3").arg(last).arg(next).arg(first));
    }

    // bars of a time, beside those of a distance, have an axis of times
    {
        UserChart chart(NULL, context, true);
        chart.resize(400, 300);
        chart.show();
        const auto kinds = [&](const char *type) {
            chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { c(1,2); } y { c(3600,7200); } }\"}],\"AXES\":[{\"name\":\"y\",\"type\":2,\"orientation\":2,\"align\":1,\"visible\":true}]}").arg(type));
            chart.setDateRange(winter);
            settle(50);
            for (const ChartEngine::AxisSpec &a : engines(&chart).value(0).scene()->spec().axes) if (a.vertical) return int(a.kind);
            return -1;
        };
        results.check("bars of a time have an axis of times", kinds(QByteArray::number(GC_CHART_BAR)) == ChartEngine::AxisSpec::Time);
        results.check("but not when they are percentages", kinds(QByteArray::number(GC_CHART_PERCENT)) == ChartEngine::AxisSpec::Linear);
    }

    // tiles with bars that move are painted again for each frame of it, which must leave most of the frame
    {
        OverviewWindow page(context, OverviewScope::TRENDS);
        page.resize(1200, 900);
        page.show();
        ChartSpace *space = page.findChild<ChartSpace*>();
        page.setConfiguration("{ \"version\":\"2.0\",\"CHARTS\":[{ \"type\":108,\"span\":2,\"deep\":40,\"column\":0,\"order\":0,\"symbol\":\"total_distance\",\"name\":\"Bests\" },"
                              "{ \"type\":107,\"span\":1,\"deep\":12,\"column\":2,\"order\":0,\"name\":\"KPI\",\"program\":\"{ 50; }\",\"units\":\"\",\"istime\":0,\"start\":0,\"stop\":100 }] }");
        space->dateRangeChanged(winter);
        settle(1500);
        TopNOverviewItem *bests = NULL;
        KPIOverviewItem *kpi = NULL;
        for (ChartSpaceItem *item : space->allItems()) { if (item->type == OverviewItemType::TOPN) bests = static_cast<TopNOverviewItem*>(item); if (item->type == OverviewItemType::KPI) kpi = static_cast<KPIOverviewItem*>(item); }
        if (bests) bests->setTransition(60);
        settle(50);
        page.grab().save(out.filePath("growing.png"));
        // most of a frame here is the canvas of the tests, which reads it back, so only what a tile adds to it
        const double none = bests && kpi ? median(&page, [&](int) { bests->moved(); }).toDouble() : 0;
        const double first = bests ? median(&page, [&](int i) { bests->setTransition(20 + i % 2); }).toDouble() - none : 1000;
        const double second = kpi ? median(&page, [&](int i) { kpi->progressbar->setCurrentValue(20 + i % 2); }).toDouble() - none : 1000;
        // Where each is in the picture, by its color
        const auto bars = [&](const QVector<double> &values) {
            const QVector<QColor> colors { QColor(255,0,0), QColor(0,255,0), QColor(0,0,255) };
            bests->ranked.clear();
            for (int i=0; i<values.count(); i++) bests->ranked << topnentry(winter.from, values[i], QString::number(values[i]), colors[i], NULL);
            bests->setTransition(100);
            bests->update();
            settle(50);
            const QImage image = page.grab().toImage();
            image.save(out.filePath(QString("bests-%1.png").arg(values[0])));
            QVector<QPoint> at(values.count(), QPoint(-1, -1));
            for (int y=0; y<image.height(); y++) for (int x=0; x<image.width(); x++) for (int i=0; i<at.count(); i++) {
                if (image.pixelColor(x, y) != colors[i]) continue;
                at[i] = at[i].x() < 0 ? QPoint(x, x) : QPoint(qMin(at[i].x(), x), qMax(at[i].y(), x));
            }
            return at; // the first and last column of each
        };
        const auto wide = [](QPoint p) { return p.x() < 0 ? 0 : p.y() - p.x() + 1; };
        const QVector<QPoint> mixed = bests ? bars({ 100, -50, 0 }) : QVector<QPoint>(3), none_ = bests ? bars({ 0, 0, 0 }) : QVector<QPoint>(3);
        results.check("a negative one of the bests has a bar, to the other side", wide(mixed[1]) > 20 && std::abs(wide(mixed[0]) - 2 * wide(mixed[1])) <= 4 && std::abs(mixed[1].y() - mixed[0].x()) <= 2 && wide(mixed[2]) > 0 && std::abs(mixed[2].x() - mixed[0].x()) <= 2,
                      QDebug::toString(mixed));
        results.check("and there is one for each when all are 0", wide(none_[0]) > 0 && wide(none_[0]) < 20 && none_[1] == none_[0] && none_[2] == none_[0], QDebug::toString(none_));
        results.check("a frame of the bars of the bests takes little time", none > 0 && first < 1, QString("%1 ms, of a page that takes %2").arg(first).arg(none));
        results.check("a frame of a progress bar takes little time", none > 0 && second < 4, QString("%1 ms, of a page that takes %2").arg(second).arg(none));
    }

    // samples that are not a second apart are of more than a second
    {
        QMap<double, RideItem*> by;
        for (RideItem *item : done) if (item->isBike && item->ride()) by[item->ride()->recIntSecs()] = item;
        results.check("there are rides of 1, 2 and 5 seconds", by.contains(1) && by.contains(2) && by.contains(5), QString::number(by.count()));
        for (auto i = by.constBegin(); i != by.constEnd(); ++i) {
            UserChart chart(NULL, context, false);
            chart.resize(400, 300);
            chart.show();
            chart.setRide(i.value());
            chart.applySettings("{\"title\":\"\",\"type\":1}");
            chart.setKind("histogram");
            settle(50);
            const QVector<double> minutes = (chart.*get(UserChartSeries())).value(0).yseries;
            const double sum = std::accumulate(minutes.begin(), minutes.end(), 0.0), whole = i.value()->ride()->dataPoints().count() * i.key() / 60;
            results.check(QString("the times in a histogram are all of a ride with a sample each %1 s").arg(i.key()), std::abs(sum - whole) < 0.02 * whole && whole > 10, QString("%1 and %2 minutes").arg(sum).arg(whole));
        }
    }
}

}
#endif
