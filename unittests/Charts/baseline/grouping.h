// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_grouping_h
#define GC_baseline_grouping_h

// The checks of trend(), see 4.5 of CHARTING.md: that every metric is grouped as LTM does it, in a range
// that starts on the first day of a week, and what LTM does not do. Included by baseline.cpp.

#include "LTMSettings.h"
#include "Trend.h"
#include "UserChartData.h"
#include "was.h"

#include <numeric>

namespace {

void testTrend(Context *context, RideItem *ride, Results &results)
{
    const DateRange range(QDate(2026,6,22), QDate(2026,12,21), "Baseline");
    const auto run = [&](const QString &y, const DateRange &over) { return valueOf(context, ride, y, over, true).asNumeric(); };
    const QDate epoch(1900,1,1);
    const auto text = [](const QVector<double> &v) { QStringList s; for (double x : v) s << QString::number(x); return s.join(" "); };
    const auto is = [&](const char *what, const QVector<double> &got, const QVector<double> &want) {
        results.check(what, got == want, text(got).left(200) + ", not " + text(want).left(200));
    };

    {
        const RideMetricFactory &factory = RideMetricFactory::instance();
        const struct { int ltm; const char *name; } periods[] = { { LTM_DAY, "day" }, { LTM_WEEK, "week" }, { LTM_MONTH, "month" }, { LTM_YEAR, "year" }, { LTM_ALL, "all" } };
        for (const auto &period : periods) {
            int compared = 0, values = 0, tiles = 0;
            QStringList differ, others, added;
            foreach (const QString &symbol, factory.allMetrics()) {
                const RideMetric *metric = factory.rideMetric(symbol);
                const QString name = inFormula(context, metric);
                if (name.isEmpty()) continue;

                // one that was added since has nothing to compare with. Those that were there are counted below
                const QString was = QString("trend %1 %2").arg(period.name, symbol);
                if (!ltmHad().contains(was)) { added << name; continue; }
                const QMap<int, double> had = wasBins(ltmWas(was));

                // LTM takes the weight as a whole number, which is far out for one that is in hours
                double sum = 0, weights = 0;
                bool whole = true;
                foreach (RideItem *item, context->athlete->rideCache->rides()) {
                    if (!range.pass(item->dateTime.date())) continue;
                    const double weight = item->getCountForSymbol(symbol), value = item->getForSymbol(symbol);
                    if (weight < 1000 && weight != floor(weight)) whole = false;
                    if (value) { sum += value * weight; weights += weight; }
                }
                if (!whole && metric->type() == RideMetric::Average) {
                    if (period.ltm != LTM_ALL) continue;
                    const double got = run("trend(" + name + ", all);", range).value(0);
                    results.check("weighted by all of the time: " + name, qAbs(got - sum/weights) < 1e-9, QString("%1 not %2").arg(got).arg(sum/weights));
                    continue;
                }

                QVector<double> got = run("trend(" + name + ", " + period.name + ");", range);
                const double hours = metric->units(true) == "seconds" ? 3600 : 1;
                QVector<double> want(got.count(), 0);
                for (auto i = had.constBegin(); i != had.constEnd(); ++i) {
                    if (i.key() >= 0 && i.key() < want.count()) want[i.key()] = *i * hours;
                    else differ << QString("%1 has no period %2, which is %3").arg(name).arg(i.key()).arg(*i * hours);
                }
                compared++;
                // a tile, a summary and zones() have what a chart does for the same activities
                if (period.ltm == LTM_ALL) {
                    Specification spec;
                    spec.setDateRange(range);
                    const double one = context->athlete->rideCache->aggregate(metric, spec, GlobalContext::context()->useMetricUnits);
                    if (one) tiles++;
                    if (got.count() != 1 || qAbs(one - got[0]) > 1e-9 * qMax(1.0, qAbs(one)))
                        others << QString("%1 trend %2 aggregate %3 (rule %4)").arg(name).arg(got.value(0)).arg(one).arg(metric->type());
                }
                for (int i=0; i<got.count(); i++) {
                    if (want[i]) values++;
                    if (qAbs(got[i] - want[i]) > 1e-7 * qMax(1.0, qAbs(want[i]))) {
                        differ << QString("%1 [%2] %3 not %4 (rule %5 zero %6)").arg(name).arg(i).arg(got[i]).arg(want[i]).arg(metric->type()).arg(metric->aggregateZero());
                        break;
                    }
                }
            }
            if (period.ltm == LTM_ALL) results.check("one value for all of the activities is the same wherever it is asked for", others.isEmpty() && tiles > 100, QString("%1 values. ").arg(tiles) + others.join(", ").left(900));
            results.check(QString("every metric by %1 is as in LTM").arg(period.name), differ.isEmpty() && compared >= 379 && values > 0, QString("%1 metrics, %2 values, added since: %3. ").arg(compared).arg(values).arg(added.join(" ")) + differ.join(", ").left(900));
        }
    }

    const QVector<double> weeks = run("trend(date, week);", range);
    results.check("weeks without a gap", weeks.count() == 27 && weeks[1] - weeks[0] == 7 && weeks[0] == QDate(1900,1,1).daysTo(range.from), text(weeks).left(100));
    results.check("as many values as dates", run("trend(Distance, month);", range).count() == run("trend(date, month);", range).count());

    const Qt::DayOfWeek first = GlobalContext::context()->firstDayOfWeek;
    results.check("a week starts on Monday unless it is changed", first == Qt::Monday);
    GlobalContext::context()->firstDayOfWeek = Qt::Sunday;
    const QVector<double> sundays = run("trend(date, week);", range), distance = run("trend(Distance, week);", range), days = run("trend(Distance, day);", range);
    results.check("weeks from Sunday", sundays.count() == 27 && QDate(1900,1,1).addDays(sundays[0]) == QDate(2026,6,21), text(sundays).left(60));
    double week = 0;
    for (int i=6; i<13; i++) week += days[i]; // the second, from 28 June
    results.check("and what is in them", qAbs(distance[1] - week) < 1e-9 && week > 0, QString("%1 not %2").arg(distance[1]).arg(week));
    UserChart chart(NULL, context, true);
    results.check("an axis grouped by week starts them there too", chart.dateForGroup(GenericAxisInfo::WEEK, chart.groupForDate(GenericAxisInfo::WEEK, QDate(2026,6,24))) == QDate(2026,6,21));
    {
        QVector<double> on = { double(epoch.daysTo(QDate(2026,6,27))), double(epoch.daysTo(QDate(2026,6,28))) }, of = { 1, 2 };
        Trend::byDate(Periods::Week, RideMetric::Total, on, of, false);
        results.check("and so do the values that are grouped by it", on == QVector<double>({ double(epoch.daysTo(QDate(2026,6,21))), double(epoch.daysTo(QDate(2026,6,28))) }) && of == QVector<double>({ 1, 2 }), text(on));
    }
    GlobalContext::context()->firstDayOfWeek = first;

    // the date axis of a User Chart, which combines whatever a program gives it
    {
        const auto grouped = [&](const QString &name, Periods::Kind kind, RideMetric::MetricType rule, bool fill, const QStringList &dates, QVector<double> values, const QStringList &days, const QVector<double> &want) {
            QVector<double> x;
            for (const QString &date : dates) x << epoch.daysTo(QDate::fromString(date, Qt::ISODate));
            Trend::byDate(kind, rule, x, values, fill);
            QStringList got;
            for (double day : x) got << epoch.addDays(day).toString(Qt::ISODate);
            bool same = got == days && values.count() == want.count();
            for (int i=0; same && i<want.count(); i++) same = qAbs(values[i] - want[i]) < 1e-9;
            results.check("an axis grouped by date: " + name, same, got.join(" ") + " " + text(values));
        };
        const QStringList dates { "2026-01-05", "2026-01-20", "2026-02-03", "2026-02-28" }, months { "2026-01-01", "2026-02-01" };
        const QVector<double> values { 100, 300, 200, 400 }, below { -100, -300, -200, -400 };
        grouped("total", Periods::Month, RideMetric::Total, false, dates, values, months, { 400, 600 });
        grouped("average", Periods::Month, RideMetric::Average, false, dates, values, months, { 200, 300 });
        grouped("peak", Periods::Month, RideMetric::Peak, false, dates, values, months, { 300, 400 });
        grouped("low", Periods::Month, RideMetric::Low, false, dates, values, months, { 100, 200 });
        grouped("running total", Periods::Month, RideMetric::RunningTotal, false, dates, values, months, { 400, 1000 });
        grouped("mean square root", Periods::Month, RideMetric::MeanSquareRoot, false, dates, values, months, { std::sqrt(50000), std::sqrt(100000) });
        grouped("standard deviation", Periods::Month, RideMetric::StdDev, false, dates, values, months, { 100, 100 });
        grouped("standard deviation of four", Periods::Year, RideMetric::StdDev, false, dates, values, { "2026-01-01" }, { std::sqrt(12500) });
        grouped("peak of what is below zero", Periods::Month, RideMetric::Peak, false, dates, below, months, { -100, -200 });
        grouped("low of what is below zero", Periods::Month, RideMetric::Low, false, dates, below, months, { -300, -400 });
        grouped("a zero counts in mean square root", Periods::Year, RideMetric::MeanSquareRoot, false, dates, { 0, 0, 0, 100 }, { "2026-01-01" }, { 50 });
        grouped("not in date order", Periods::Month, RideMetric::Low, false, { "2026-02-28", "2026-01-20", "2026-02-03", "2026-01-05" }, { 400, 300, 200, 100 }, months, { 100, 200 });
        const QStringList gap { "2025-11-30", "2026-02-01" }, filled { "2025-11-01", "2025-12-01", "2026-01-01", "2026-02-01" };
        grouped("months without values", Periods::Month, RideMetric::Total, true, gap, { 5, 7 }, filled, { 5, 0, 0, 7 });
        grouped("those of a running total", Periods::Month, RideMetric::RunningTotal, true, gap, { 5, 7 }, filled, { 5, 5, 5, 12 });
        grouped("those are left out of a line", Periods::Month, RideMetric::Total, false, gap, { 5, 7 }, { "2025-11-01", "2026-02-01" }, { 5, 7 });
        grouped("weeks", Periods::Week, RideMetric::Total, false, { "2026-01-05", "2026-01-11", "2026-01-12" }, { 1, 2, 4 }, { "2026-01-05", "2026-01-12" }, { 3, 4 });
        grouped("nothing", Periods::Month, RideMetric::Low, true, {}, {}, {}, {});
        QVector<double> wrong { std::nan(""), -5, 1e12, 46000 }, of { 1, 2, 3, 4 };
        Trend::byDate(Periods::Day, RideMetric::Total, wrong, of, true);
        results.check("an axis grouped by date: what is not a date is left out", wrong == QVector<double>({ 46000 }) && of == QVector<double>({ 4 }), text(wrong));
    }

    // the parts of it, by themselves
    {
        const QDate from(2025,12,31), to(2027,1,1); // a Wednesday, to a Friday
        const auto of = [&](Periods::Kind kind) { return Periods(kind, from, to); };
        results.check("how many periods there are", of(Periods::Day).count() == 367 && of(Periods::Week).count() == 53 && of(Periods::Month).count() == 14 && of(Periods::Year).count() == 3 && of(Periods::All).count() == 1 && of(Periods::TimeOfDay).count() == 24);
        results.check("none before the first or after the last", of(Periods::Week).index(from.addDays(-1)) == -1 && of(Periods::Week).index(to.addDays(1)) == -1 && of(Periods::Week).index(to) == 52);
        results.check("a week and a month may start before the range", of(Periods::Week).start(0) == QDate(2025,12,29) && of(Periods::Month).start(0) == QDate(2025,12,1) && of(Periods::Year).start(2) == QDate(2027,1,1));
        results.check("New Year is not the start of a week", of(Periods::Week).index(QDate(2026,1,4)) == 0 && of(Periods::Week).index(QDate(2026,1,5)) == 1);
        results.check("dates the wrong way round have none", Periods(Periods::Day, to, from).count() == 0 && Periods(Periods::Day, QDate(), to).count() == 0 && Periods(Periods::Day, to, from).index(from) == -1);

        const double nan = std::nan("");
        const auto put = [&](RideMetric::MetricType rule, bool zeros, const QList<QPair<double, double>> &all) {
            Trend trend(2, rule, zeros);
            for (const auto &one : all) trend.add(1, one.first, one.second);
            trend.add(-1, 100);
            trend.add(2, 100);
            return trend.values();
        };
        const QList<QPair<double, double>> some { { 100, 3600 }, { 0, 1800 }, { 200, 7200 }, { RideFile::NA, 3600 } };
        const auto close = [](double a, double b) { return std::abs(a-b) < 1e-9; };
        results.check("an average is by time, with zeros or without", close(put(RideMetric::Average, false, some)[1], (100*3600 + 200*7200) / 10800.0) && close(put(RideMetric::Average, true, some)[1], (100*3600 + 200*7200) / 12600.0));
        results.check("the lowest is not the zero it starts with", put(RideMetric::Low, false, some)[1] == 100 && put(RideMetric::Low, true, some)[1] == 0 && put(RideMetric::Peak, false, { { -5, 1 }, { -9, 1 } })[1] == -5);
        results.check("a sum, and a mean square root", put(RideMetric::Total, false, some)[1] == 300 && close(put(RideMetric::MeanSquareRoot, false, { { 30, 1 }, { 40, 1 } })[1], std::sqrt(1250.0)));
        results.check("one that is not a number is nothing", put(RideMetric::Total, false, { { nan, 1 }, { 5, 1 } })[1] == 5 && put(RideMetric::Total, false, some)[0] == 0);
    }

    const QString own = "trend(c(10,20,30), daterange(start)+c(0,1,15), week, %1);";
    const DateRange four(QDate(2026,6,22), QDate(2026,7,19));
    is("your own values, summed, with the empty weeks", run(own.arg("sum"), four), { 30, 0, 30, 0 });
    is("averaged", run(own.arg("average"), four), { 15, 0, 30, 0 });
    is("averaged by weight", run(own.arg("average, c(1,3,1)"), four), { 17.5, 0, 30, 0 });
    is("the highest", run(own.arg("peak"), four), { 20, 0, 30, 0 });
    is("the lowest", run(own.arg("low"), four), { 10, 0, 30, 0 });
    is("a zero counts in those", run("trend(c(0,20), daterange(start)+c(0,1), all, average);", four), { 10 });

    const QVector<double> hours = run("trend(Distance, timeofday);", range);
    double all = 0;
    for (double x : hours) all += x;
    results.check("by time of day", hours.count() == 24 && qAbs(all - run("trend(Distance, all);", range)[0]) < 1e-6);
    results.check("a range with no end stops at the last activity", run("trend(date, month);", DateRange()).count() > 0);

    for (const char *wrong : { "trend(Distance);", "trend(Distance, fortnight);", "trend(No_Such, week);", "trend(c(1), c(1), week, middle);" }) {
        DataFilter df(NULL, context);
        results.check(QString("a mistake is reported: %1").arg(wrong), df.check(QString("{ y { %1 } }").arg(wrong)).count() > 0, df.getErrors().join("; "));
    }

    QElapsedTimer timer;
    timer.start();
    for (int i=0; i<20; i++) run("trend(Average_Power, week);", range);
    fprintf(stderr, "TIME trend %.3f ms\n", timer.nsecsElapsed() / 20e6);
}

// the dates a User Chart may have of its own
void testDates(Context *context, Results &results)
{
    const DateRange selected(QDate(2026,6,22), QDate(2026,12,31), "Season");
    const QDate today(2026,3,31); // a Tuesday
    const auto is = [&](const char *what, const DateSetting &x, QDate from, QDate to, QDate day, Qt::DayOfWeek first = Qt::Monday) {
        const DateRange got = x.range(selected, day, first);
        results.check(what, got.from == from && got.to == to, got.from.toString(Qt::ISODate) + " to " + got.to.toString(Qt::ISODate));
    };
    DateSetting x;
    is("those selected", x, selected.from, selected.to, today);
    x.mode = DateSetting::ThroughToday;
    is("those selected, until today", x, selected.from, QDate(2026,12,24), QDate(2026,12,24));
    is("unless they end before", x, selected.from, selected.to, QDate(2027,1,5));
    x.mode = DateSetting::From; x.start = QDate(2026,1,10);
    is("from a date", x, x.start, today, today);
    x.mode = DateSetting::Between; x.from = QDate(2025,1,1); x.to = QDate(2025,2,1);
    is("between dates", x, x.from, x.to, today);
    x.mode = DateSetting::Last; x.lastN = 6;
    const QDate back[] = { QDate(2026,3,25), QDate(2026,2,17), QDate(2025,9,30), QDate(2020,3,31) };
    for (x.lastNX=0; x.lastNX<4; x.lastNX++) is("the last so many", x, back[x.lastNX], today, today);
    x.mode = DateSetting::This; x.thisN = 0; x.prevN = 0;
    is("this week", x, QDate(2026,3,30), QDate(2026,4,5), today);
    is("this week, from Sunday", x, QDate(2026,3,29), QDate(2026,4,4), today, Qt::Sunday);
    x.prevN = 2;
    is("two weeks before", x, QDate(2026,3,16), QDate(2026,3,22), today);
    x.thisN = 1; x.prevN = 1;
    is("the month before, all of it", x, QDate(2026,1,1), QDate(2026,1,31), QDate(2026,2,10));
    x.thisN = 2;
    is("the year before", x, QDate(2025,1,1), QDate(2025,12,31), today);

    // a chart of when its dates start and stop
    UserChart chart(NULL, context, true);
    chart.resize(400, 300);
    chart.show();
    const QString settings = "{\"title\":\"T\",\"type\":1,%1\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { 0; } y { c(daterange(start),daterange(stop)); } }\"}]}";
    const auto shows = [&]() {
        const QVector<double> y = (chart.*get(UserChartSeries()))[0].yseries;
        return y.count() == 2 ? DateRange(QDate(1900,1,1).addDays(y[0]), QDate(1900,1,1).addDays(y[1])) : DateRange();
    };
    chart.applySettings(settings.arg(""));
    chart.setDateRange(selected);
    results.check("a chart follows what is selected", shows() == DateRange(selected.from, selected.to), shows().from.toString(Qt::ISODate));
    results.check("and does not save that", !chart.settings().contains("\"dates\""));

    chart.applySettings(settings.arg("\"dates\":{\"mode\":2,\"from\":\"2026-08-01\",\"to\":\"2026-08-31\"},"));
    results.check("or has its own", shows() == DateRange(QDate(2026,8,1), QDate(2026,8,31)), shows().from.toString(Qt::ISODate));
    chart.setDateRange(DateRange(QDate(2026,7,1), QDate(2026,7,31)));
    results.check("whatever is selected", shows() == DateRange(QDate(2026,8,1), QDate(2026,8,31)));

    DateSettingsEdit *edit = chart.settingsTool()->findChild<DateSettingsEdit*>();
    results.check("the settings show them", edit && edit->mode() == DateSetting::Between && edit->fromDate() == QDate(2026,8,1));
    if (edit) {
        int told = 0;
        QObject::connect(chart.settingsTool(), &UserChartSettings::chartConfigChanged, &chart, [&]() { told++; });
        const auto radios = edit->findChildren<QRadioButton*>();
        for (QRadioButton *radio : radios) if (radio->text() == QObject::tr("Last")) radio->click();
        results.check("a change is drawn, once", told == 1 && shows().to == QDate::currentDate() && shows().from == QDate::currentDate().addDays(-7), QString::number(told));
        const QString saved = chart.settings();
        chart.applySettings(saved);
        results.check("and saved", chart.settings() == saved && edit->mode() == DateSetting::Last && saved.contains("\"dates\""));
        chart.settingsTool()->resize(560, 760);
        chart.settingsTool()->findChild<QTabWidget*>()->setCurrentIndex(2);
        chart.settingsTool()->grab().save(out.filePath("settings.png"));
    }
    UserChart ride(NULL, context, false);
    results.check("a chart of an activity has no dates to set", ride.settingsTool()->findChild<DateSettingsEdit*>() == NULL);
}

// the activities a User Chart is limited to, by its own filter and that of the page it is on
void testFilter(Context *context, Results &results)
{
    const DateRange all(QDate(1900,1,1), QDate(2100,1,1));
    QVector<double> far, took;
    for (RideItem *item : context->athlete->rideCache->rides()) {
        far << item->getForSymbol("total_distance", GlobalContext::context()->useMetricUnits);
        took << item->getForSymbol("workout_time", GlobalContext::context()->useMetricUnits);
    }
    const auto middleOf = [](QVector<double> v) { std::sort(v.begin(), v.end()); return std::floor(v[v.count()/2]); };
    const double middle = middleOf(far), hour = middleOf(took);
    const auto isLong = [&](int i) { return took[i] > hour; };
    QStringList files;
    for (int i=0; i<took.count(); i++) if (isLong(i)) files << context->athlete->rideCache->rides()[i]->fileName;
    const int longOnes = files.count();
    int count = 0, longToo = 0;
    double sum = 0;
    for (int i=0; i<far.count(); i++) if (far[i] > middle) { count++; sum += far[i]; longToo += isLong(i); }

    UserChart chart(NULL, context, true);
    chart.resize(400, 300);
    chart.show();
    const QString settings = "{\"title\":\"T\",\"type\":1,%1\"SERIES\":["
        "{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { metrics(date); } y { metrics(Distance); } }\"},"
        "{\"name\":\"B\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { 0; } y { c(sum(trend(Distance, all))); } }\"},"
        "{\"name\":\"C\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ init { n <- 0; } activity { n <- n + 1; } x { c(0); } y { c(n); } }\"},"
        "{\"name\":\"D\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { 0; } y { c(sum(dist(POWER,data)),sum(dist(POWER,data))); } }\"}]}";
    const auto y = [&](int i) { return (chart.*get(UserChartSeries())).value(i).yseries; };
    const auto one = [&](int i) { return y(i).value(0); };
    const auto shown = [&]() { return QString("%1 activities, %2 km in all, %3 read, %4 of power").arg(y(0).count()).arg(one(1)).arg(one(2)).arg(one(3)); };

    chart.applySettings(settings.arg(""));
    chart.setDateRange(all);
    const double all_km = std::accumulate(far.constBegin(), far.constEnd(), 0.0);
    const double power = one(3);
    results.check("without a filter it has them all", y(0).count() == far.count() && one(2) == far.count() && power > 0, shown());
    results.check("and saves none", !chart.settings().contains("filter\""));

    const QString filter = QString("filter:Distance > %1").arg(middle);
    const auto filtered = [&](QString text) { return settings.arg("\"filter\":\"" + text + "\","); };
    chart.applySettings(filtered(filter));
    results.check("a filter leaves some out, whatever the formula asks for", count > 0 && count < far.count() && y(0).count() == count && one(2) == count && std::abs(one(1) - sum) < 0.01, shown() + QString(", %1 wanted").arg(count));
    results.check("of the data too", one(3) > 0 && one(3) < power);
    const QString saved = chart.settings();
    chart.applySettings(saved);
    results.check("and is saved", chart.settings() == saved && saved.contains(filter));

    // with those of the window
    context->isfiltered = true;
    context->filters = files;
    chart.setStale();
    chart.refresh();
    results.check("those of the window count as well", longToo > 0 && longToo < count && y(0).count() == longToo && one(2) == longToo, shown() + QString(", %1 wanted").arg(longToo));
    context->isfiltered = false;
    context->filters.clear();

    // and of the page, which charts from before did not all follow
    Perspective page(context, "Filtered", VIEW_TRENDS);
    page.setExpression(QString("Duration > %1").arg(hour));
    chart.setPerspective(&page);
    chart.applySettings(settings.arg("\"pagefilter\":true,"));
    results.check("that of the page does", longOnes > 0 && longOnes < far.count() && y(0).count() == longOnes && one(2) == longOnes, shown() + QString(", %1 wanted").arg(longOnes));
    results.check("which is saved", chart.settings().contains("pagefilter"));
    chart.applySettings(settings.arg(""));
    results.check("but not for a chart saved without it", y(0).count() == far.count(), shown());
    results.check("where only activity {} does, as it always did", one(2) == longOnes && std::abs(one(1) - all_km) < 0.01, shown() + QString(", %1 wanted").arg(longOnes));
    UserChart made(NULL, context, true);
    made.become("trend", {});
    results.check("a new one has it", made.settings().contains("pagefilter"));
    chart.setPerspective(NULL);

    // the control
    SearchFilterBox *box = chart.settingsTool()->findChild<SearchFilterBox*>();
    results.check("the settings have it", box && box->filter() == "search:" );
    if (box) {
        int told = 0;
        QObject::connect(chart.settingsTool(), &UserChartSettings::chartConfigChanged, &chart, [&]() { told++; });
        box->setFilter(filter);
        results.check("a change is drawn, once", told == 1 && y(0).count() == count, QString("%1, %2").arg(told).arg(shown()));
        box->setFilter("filter:Distance >");
        results.check("one that is not finished changes nothing", told == 1 && y(0).count() == count, QString("%1, %2").arg(told).arg(shown()));
        box->searchbox->setText("");
        emit box->searchbox->clearFilter();
        results.check("and it can be taken away", told == 2 && y(0).count() == far.count() && !chart.settings().contains("filter\""), QString("%1, %2").arg(told).arg(shown()));
        chart.applySettings(filtered(filter));
        results.check("it shows that of the chart, without telling", box->filter() == filter && told == 2, QString::number(told));
        // that of reading the files for data is of the function
        const QString light = QString(settings).remove(QRegularExpression(",\\{\"name\":\"D\".*(?=\\]\\})"));
        chart.applySettings(QString(light).arg("\"filter\":\"" + filter + "\","));
        QElapsedTimer timer;
        timer.start();
        for (int i=0; i<20; i++) { chart.setStale(); chart.refresh(); }
        const double with = timer.nsecsElapsed() / 2e7;
        chart.applySettings(QString(light).arg(""));
        timer.restart();
        for (int i=0; i<20; i++) { chart.setStale(); chart.refresh(); }
        results.check("and takes little time", with < 5 + 2 * timer.nsecsElapsed() / 2e7, QString("%1 ms, and %2 without, of %3 activities").arg(with).arg(timer.nsecsElapsed() / 2e7).arg(far.count()));
    }
    // which is why it is parsed each time that it is run
    {
        QElapsedTimer timer;
        const QString some = "{ finalise { a <- metrics(Distance); b <- a*2; any <- length(a) > 0; if (any) { c1 <- cumsum(b); } } x { metrics(date); } y { any ? c1 : c(); } }";
        timer.start();
        for (int i=0; i<100; i++) DataFilter parsed(NULL, context, some);
        results.check("parsing one takes little time", timer.nsecsElapsed() < 2e8, QString("%1 ms").arg(timer.nsecsElapsed() / 1e8));
    }
    // The PMC of an expression outlives the program that asked for it, and brackets make it another one
    {
        const auto form = [&](const QString &of) {
            chart.applySettings(QString("{\"title\":\"T\",\"type\":1,\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { pmc(%1,date); } y { pmc(%1,stress); } }\"}]}").arg(of));
            chart.setDateRange(all); // which adding an activity changes to those selected
            const QVector<double> v = y(0);
            return std::accumulate(v.constBegin(), v.constEnd(), 0.0);
        };
        const double apart = form("Distance+Distance*2"), together = form("(Distance+Distance)*2");
        results.check("a PMC of an expression is of that one", apart > 0 && std::abs(together / apart - 4.0/3) < 0.001, QString("%1 and %2").arg(apart).arg(together));
        form("Distance"); // the programs of those are gone
        emit context->rideAdded(context->athlete->rideCache->rides()[0]);
        const double again = form("Distance+Distance*2");
        results.check("and is worked out again when its program is gone", std::abs(again - apart) < 0.001 * apart, QString("%1 and %2").arg(apart, 0, 'f', 6).arg(again, 0, 'f', 6));
    }

    // what was read from the files of activities is forgotten when one of them changes, and nothing else is
    {
        Athlete *athlete = context->athlete;
        const RideItem *item = athlete->rideCache->rides()[0];
        const QDate day = item->dateTime.date(), other = day.addDays(-4000);
        const auto kept = [&](QDate date) { int n = 0; for (const RideFileCache *c : athlete->cpxCache) n += c->start == date && c->end == date; return n; };
        RideFileCache one(context, day, day), another(context, other, other);
        athlete->bests[{ -1, -1 }] = { { item->fileName, 1 }, { "another", 2 } };
        const bool before = kept(day) == 1 && kept(other) == 1;
        athlete->forgetBests(day, item->fileName);
        results.check("bests are forgotten when an activity changes", before && kept(day) == 0 && kept(other) == 1 && athlete->bests[{ -1, -1 }].keys() == QStringList("another"), QString("%1 and %2").arg(kept(day)).arg(kept(other)));
        athlete->bests.remove({ -1, -1 });

        // and moving one forgets those of the day it was, and of the day it is
        RideItem *moves = athlete->rideCache->rides()[1];
        const QDateTime from = moves->dateTime, to = from.addDays(-2000);
        const QString was = moves->fileName;
        RideFileCache here(context, from.date(), from.date()), there(context, to.date(), to.date()), third(context, other, other);
        athlete->bests[{ -1, -1 }] = { { was, 1 }, { "another", 2 } };
        const bool ready = kept(from.date()) == 1 && kept(to.date()) == 1;
        const auto moved = athlete->rideCache->moveActivity(moves, to);
        results.check("and those of both dates when it is moved", moved.success && ready && moves->fileName != was && kept(from.date()) == 0 && kept(to.date()) == 0 && kept(other) == 1 && !athlete->bests[{ -1, -1 }].contains(was) && athlete->bests[{ -1, -1 }].contains("another"),
                      moved.error + QString(" %1, %2 and %3").arg(kept(from.date())).arg(kept(to.date())).arg(kept(other)));
        athlete->bests.remove({ -1, -1 });
        athlete->rideCache->cancel(); // what the first began, or it reads the activity as this one closes it
        athlete->rideCache->moveActivity(moves, from);
        athlete->rideCache->cancel();
    }

    UserChart ride(NULL, context, false);
    results.check("a chart of an activity has none", ride.settingsTool()->findChild<SearchFilterBox*>() == NULL);
}

}
#endif
