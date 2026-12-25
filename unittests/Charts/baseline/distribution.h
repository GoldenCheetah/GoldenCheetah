// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_distribution_h
#define GC_baseline_distribution_h

// Distribution in Trends, as a User Chart of data or of a metric, against the old chart for as long as there is one.
// Included by baseline.cpp, after histogram.h.

#include "RideFileCache.h"

namespace {

void testDistribution(Context *context, RideItem *ride, Results &results)
{
    typedef QMap<int, double> Bins;
    typedef QList<QStringList> Saved;
    const DateRange all(QDate(2000,1,1), QDate(2100,1,1), "All");
    const auto open = [&](const Saved &saved) {
        std::unique_ptr<GcChartWindow> chart(GcWindowRegistry::newGcWindow(static_cast<GcWinID>(34), context));
        for (const QStringList &p : saved) ChartProperty::write(chart.get(), p[0], p[1], p[2]);
        return chart;
    };
    const auto n = [](double v) { return QString::number(v); };
    const auto data = [&](int series, double bin, bool percent = false, bool zeros = false, bool zoned = false, bool log = false) {
        return Saved { { "title", "QString", "Old" }, { "series", "int", n(series) }, { "percent", "int", n(percent) }, { "logY", "bool", n(log) }, { "zeroes", "bool", n(zeros) }, { "shade", "bool", "1" },
                       { "zoned", "bool", n(zoned) }, { "filter", "QString", "search:" }, { "dataMode", "bool", "1" }, { "bin", "double", n(bin) }, { "useSelected", "int", "0" } };
    };
    const auto metric = [&](QString x, QString y, double bin) {
        return Saved { { "title", "QString", "Old" }, { "series", "int", "0" }, { "percent", "int", "1" }, { "logY", "bool", "1" }, { "plotColor", "QString", "#123456" }, { "distmetric", "QString", x },
                       { "totalmetric", "QString", y }, { "dataMode", "bool", "0" }, { "bin", "double", n(bin) }, { "useSelected", "int", "0" } };
    };
    const auto json = [](GcChartWindow *chart) { return QJsonDocument::fromJson(chart->property("settings").toString().toUtf8()).object(); };

    // what the settings become
    const auto is = [&](GcChartWindow *chart) {
        const QJsonObject a = json(chart), v = a["values"].toObject();
        const auto text = [&](const char *name) { return v[name].isString() ? v[name].toString().trimmed() : v.contains(name) ? QString::number(v[name].toDouble()) : QString("-"); };
        return QString("%1 %2 %3 by %4 shade %5").arg(a["kind"].toString().trimmed(), text("$series") + text("$of") + text("$x"), text("$y"), text("$bin"), text("$shade"));
    };
    const struct { const char *what; Saved saved; QString want; } conversions[] = {
        { "as from the menu", {}, "histogram POWER-- - by 5 shade 0" },
        { "power as we ship it", data(1, 0.05, true), "histogram WATTSKG-- - by 0.05 shade 0" },
        { "in zones", data(2, 1, false, true, true), "zones -1- - by - shade -" },
        { "of a metric", metric("average_power", "workout_time", 10), "distribution --Average_Power Duration by 10 shade -" },
        { "of a metric that is no more", metric("nothing", "workout_time", 10), "histogram POWER-- - by 10 shade 0" } };
    for (const auto &one : conversions) {
        const auto chart = open(one.saved);
        results.check(qPrintable(QString("the old chart, %1").arg(one.what)), chart->type() == GcWindowTypes::UserTrends && is(chart.get()) == one.want && (one.saved.isEmpty() || chart->title() == "Old"), is(chart.get()));
        QStringList names;
        for (const ChartProperty &p : ChartProperty::read(chart.get())) names << p.name;
        results.check("is saved as any User Chart", names.contains("settings") && !names.contains("bin") && !names.contains("filter"), names.join(" "));
    }
    {
        Saved saved = data(0, 5);
        saved[7][2] = "filter:Distance > 20";
        for (const auto &p : { std::make_pair("fromDate", "Sat Aug 1 2026"), std::make_pair("toDate", "Mon Aug 31 2026"), std::make_pair("startDate", "Fri Apr 17 2015") }) saved << QStringList { p.first, "QDate", p.second };
        saved << QStringList { "lastN", "int", "3" } << QStringList { "lastNX", "int", "2" } << QStringList { "prevN", "int", "1" };
        const char *want[] = { "", "2015-04-17", "2026-08-01 2026-08-31", "3 2", "", "1" };
        for (int mode=0; mode<6; mode++) {
            const auto chart = open(saved + Saved { { "useSelected", "int", n(mode) } });
            const QJsonObject a = json(chart.get()), d = a["dates"].toObject();
            QStringList has;
            for (const char *x : { "start", "from", "to" }) if (d.contains(x)) has << d[x].toString();
            for (const char *x : { "last", "unit", "prior" }) if (d.contains(x)) has << n(d[x].toInt());
            results.check("its dates and filter", d["mode"].toInt() == mode && has.join(" ") == want[mode] && a["filter"].toString().trimmed() == "filter:Distance > 20" && a["pagefilter"].toBool(), QString("%1: %2").arg(mode).arg(has.join(" ")));
        }
    }

    std::unique_ptr<GcChartWindow> holds;
    UserChart *chart = NULL;
    const auto draw = [&](const Saved &saved, DateRange dates) {
        holds = open(saved);
        holds->resize(700, 450);
        holds->show();
        chart = holds->findChild<UserChart*>();
        chart->setDateRange(dates);
        settle(50);
    };
    const auto series = [&]() { return (chart->*get(UserChartSeries())).value(0); };
    const auto binsOf = [&](double width) {
        Bins bins;
        const GenericSeriesInfo s = series();
        for (int j=0; j<s.xseries.count(); j++) if (std::abs(s.yseries.value(j)) > 1e-6) bins.insert(qRound(s.xseries[j]/width), s.yseries.value(j));
        return bins;
    };
    const auto total = [](const Bins &bins) { double sum = 0; for (double v : bins) sum += v; return sum; };
    // the most any bin is apart
    const auto apart = [](const Bins &a, const Bins &b) {
        double most = a.isEmpty() ? 1e99 : 0;
        for (auto i = a.begin(); i != a.end(); ++i) most = qMax(most, std::abs(i.value() - b.value(i.key())));
        for (auto i = b.begin(); i != b.end(); ++i) if (!a.contains(i.key())) most = qMax(most, i.value());
        return most;
    };

    struct Plot : public PowerHist {
        Plot(Context *context) : PowerHist(context, true) {}
        using PowerHist::standard;
        using PowerHist::validatePrecision;
        QwtPlotCurve *all() { for (QwtPlotItem *i : itemList(QwtPlotItem::Rtti_PlotCurve)) if (i->z() == 20) return static_cast<QwtPlotCurve*>(i); return NULL; }
        Bins bins(double width, bool zoned) {
            recalc(true);
            Bins bins;
            const QwtPlotCurve *curve = all();
            for (size_t i=1; i<curve->dataSize(); i++) {
                const QPointF p = curve->sample(int(i));
                if (p.y() < 1e-6) continue;
                if (zoned) bins.insert(int(i)/4, p.y());
                else bins.insert(qRound(p.x()/width)-1, p.y());
            }
            return bins;
        }
    };

    // of data
    const QHash<int, QPair<RideFile::SeriesType, double>> types { { 0, { RideFile::watts, 1 } }, { 1, { RideFile::wattsKg, 0.01 } }, { 2, { RideFile::hr, 1 } }, { 3, { RideFile::kph, 0.1 } }, { 4, { RideFile::cad, 1 } },
                                                                  { 5, { RideFile::nm, 0.1 } }, { 6, { RideFile::aPower, 1 } }, { 7, { RideFile::gear, 0.01 } }, { 9, { RideFile::wbal, 1 } } };
    const auto wasData = [&](int which, double bin, bool percent, bool zeros, bool zoned, DateRange dates, bool filtered = false, QStringList files = QStringList()) {
        RideFileCache cache(context, dates.from, dates.to, filtered, files, true);
        Plot plot(context);
        plot.setDelta(types[which].second);
        plot.setSeries(types[which].first);
        plot.setBinWidth(bin);
        plot.setWithZeros(zeros);
        plot.setSumY(!percent);
        plot.setZoned(zoned);
        plot.setData(&cache);
        return plot.bins(bin, zoned);
    };
    const struct { const char *what; int which; double bin; bool percent, zeros; } both[] = {
        { "power by 5", 0, 5, false, false }, { "power by 1, with zeros", 0, 1, false, true }, { "watts per kg by 0.05, in percent", 1, 0.05, true, false }, { "heart rate by 1", 2, 1, false, false },
        { "speed by 0.5", 3, 0.5, false, false }, { "speed by 0.1, with zeros and in percent", 3, 0.1, true, true }, { "cadence by 2", 4, 2, false, false }, { "torque by 1", 5, 1, false, false },
        { "gear ratio by 0.05", 7, 0.05, false, false }, { "W'bal by 1", 9, 1, false, true } };
    for (const auto &one : both) {
        const Bins before = wasData(one.which, one.bin, one.percent, one.zeros, false, all);
        draw(data(one.which, one.bin, one.percent, one.zeros), all);
        const Bins now = binsOf(one.bin);
        // each is cut to a second there, and it may not have the last
        Bins shown = now;
        if (now.count() > 1 && now.lastKey() > (before.isEmpty() ? 0 : before.lastKey())) shown.remove(now.lastKey());
        const double steps = one.bin / types[one.which].second;
        results.check(qPrintable(QString("old and new, %1").arg(one.what)), before.count() > 3 ? apart(before, shown) < (one.percent ? 0.02 : steps/60 + 1e-3) : now.count() == before.count(),
                      QString("%1 and %2 bins, off by %3 of %4").arg(before.count()).arg(now.count()).arg(apart(before, shown)).arg(total(now)));
        chart->grab().save(out.filePath(QString("distribution-%1.png").arg(RideFile::symbolForSeries(types[one.which].first))));
    }
    const struct { const char *what; int which; bool percent; } zoned[] = { { "power", 0, false }, { "power, in percent", 0, true }, { "heart rate", 2, false } };
    for (const auto &one : zoned) {
        const Bins before = wasData(one.which, 1, one.percent, true, true, all);
        draw(data(one.which, 1, one.percent, true, true), all);
        Bins now;
        QStringList show;
        for (int i=0; i<series().yseries.count(); i++) if (series().yseries[i] > 0) now.insert(i, series().yseries[i]);
        for (double v : before) show << n(v);
        for (double v : now) show << "now " + n(v);
        results.check(qPrintable(QString("the time in zones of %1").arg(one.what)), before.count() > 1 && apart(before, now) < qMax(0.06, 0.002*total(now)), show.join(" "));
    }

    {
        // of W'bal it cut the percentage that is used to a whole number, so 25.9 was in the first of 0-25%. Now it is what the metrics have
        RideItem *item = ride;
        const DateRange day(item->dateTime.date(), item->dateTime.date());
        int thatDay = 0;
        for (RideItem *other : context->athlete->rideCache->rides()) thatDay += other->dateTime.date() == day.from;
        const Zones *zones = context->athlete->zones(item->sport);
        const double most = zones->getWprime(zones->whichRange(day.from));
        QVector<double> exact(4), cut(4);
        for (int value : item->ride()->wprimeData()->ydata()) {
            const double used = std::clamp(100 - 100.0*value/most, 0.0, 100.0);
            exact[used <= 25 ? 0 : used <= 50 ? 1 : used <= 75 ? 2 : 3] += 1/60.0;
            cut[int(used) <= 25 ? 0 : int(used) <= 50 ? 1 : int(used) <= 75 ? 2 : 3] += 1/60.0;
        }
        const Bins before = wasData(9, 1, false, true, true, day);
        draw(data(9, 1, false, true, true), day);
        double newer = 0, older = 0;
        for (int i=0; i<4; i++) {
            newer = qMax(newer, std::abs(series().yseries.value(i) - exact[i]));
            older = qMax(older, std::abs(before.value(i) - cut[i]));
        }
        results.check("the time in zones of W'bal, not cut to a whole percentage", thatDay == 1 && exact != cut && newer < 0.06 && older < 0.06, QString("%1 and %2 on that day, off by %3, and the old one by %4").arg(thatDay).arg(exact[0]).arg(newer).arg(older));
    }

    // of a metric
    const auto wasMetric = [&](QString x, QString y, double bin, DateRange dates, FilterSet fs = FilterSet()) {
        const RideMetric *m = RideMetricFactory::instance().rideMetric(x);
        const int digits = Plot::validatePrecision(m->precision());
        Plot plot(context);
        plot.setSeries(RideFile::none);
        plot.setDelta(1.0 / pow(10, digits));
        plot.setDigits(digits);
        plot.setBinWidth(bin);
        plot.setData(Specification(dates, fs), y, x, &plot.standard);
        return plot.bins(bin, false);
    };
    const int rides = context->athlete->rideCache->rides().count();
    const struct { const char *what, *x, *y; double bin; } metrics[] = {
        { "activities by average power", "average_power", "ride_count", 10 }, { "duration by average power", "average_power", "workout_time", 5 }, { "activities by duration", "workout_time", "ride_count", 15 },
        { "distance by average speed", "average_speed", "total_distance", 0.5 }, { "work by heart rate", "average_hr", "total_work", 2 }, { "activities by temperature", "average_temp", "ride_count", 1 } };
    for (bool metricUnits : { true, false }) {
        GlobalContext::context()->useMetricUnits = metricUnits;
        for (const auto &one : metrics) {
            if (!metricUnits && QString(one.x) == "average_temp") continue; // it had those without one at -427
            const Bins before = wasMetric(one.x, one.y, one.bin, all);
            draw(metric(one.x, one.y, one.bin), all);
            const Bins now = binsOf(one.bin);
            Bins shown = now;
            if (now.count() > 1 && now.lastKey() > (before.isEmpty() ? 0 : before.lastKey())) shown.remove(now.lastKey());
            // that of each activity was cut to a whole number
            results.check(qPrintable(QString("old and new, %1%2").arg(one.what, metricUnits ? "" : " in imperial units")), before.count() > 0 && apart(before, shown) <= rides, QString("%1 and %2 bins, off by %3 of %4").arg(before.count()).arg(now.count()).arg(apart(before, shown)).arg(total(now)));
            // counted from each activity
            Bins right;
            for (RideItem *item : context->athlete->rideCache->rides()) {
                const auto of = [&](const char *name) { return item->getForSymbol(name, metricUnits) / (QString(name) == "workout_time" ? 60 : 1); };
                if (of(one.x) != 0 && of(one.x) != RideFile::NA) right[int(std::floor(of(one.x)/one.bin + 1e-6))] += of(one.y);
            }
            results.check("and as counted by hand", apart(right, now) < 1e-3, QString("off by %1").arg(apart(right, now)));
        }
    }
    GlobalContext::context()->useMetricUnits = true;
    draw(metric("workout_time", "total_distance", 15), all);
    results.check("it says what it is, in minutes", series().name == "Distance" && series().xname == "Duration (minutes)" && series().yname == "Distance (km)", series().name + ", " + series().xname + ", " + series().yname);
    results.check("in the color it had", QColor(series().color) == QColor("#123456") && series().draw == GC_CHART_STEPS, series().color);
    chart->grab().save(out.filePath("distribution-metric.png"));

    // its dates and filter, with those of the page
    QVector<double> far;
    for (RideItem *item : context->athlete->rideCache->rides()) far << item->getForSymbol("total_distance", true);
    std::sort(far.begin(), far.end());
    const QString filter = QString("filter:Distance > %1").arg(std::floor(far[far.count()/2]));
    const QStringList files = SearchFilterBox::matches(context, filter);
    Saved limited = data(0, 5);
    limited[7][2] = filter;
    const QDate from = context->athlete->rideCache->rides()[rides/4]->dateTime.date(), to = context->athlete->rideCache->rides()[rides*3/4]->dateTime.date();
    const DateRange some(from, to);
    limited << QStringList { "fromDate", "QDate", from.toString() } << QStringList { "toDate", "QDate", to.toString() } << QStringList { "useSelected", "int", "2" };
    const Bins before = wasData(0, 5, false, false, false, some, true, files), open_ = wasData(0, 5, false, false, false, all);
    draw(limited, all);
    Bins now = binsOf(5);
    if (now.count() > 1 && !before.isEmpty() && now.lastKey() > before.lastKey()) now.remove(now.lastKey());
    results.check("with dates and a filter of its own, as it was", before.count() > 3 && total(before) < total(open_) && apart(before, now) < 0.09, QString("%1 of %2 minutes, off by %3").arg(total(before)).arg(total(open_)).arg(apart(before, now)));
    Saved both_ = metric("average_power", "ride_count", 10);
    both_ << QStringList { "filter", "QString", filter };
    const double count = total(wasMetric("average_power", "ride_count", 10, all, FilterSet(true, files)));
    draw(both_, all);
    results.check("and of a metric", count > 0 && std::abs(total(binsOf(10)) - files.count()) <= 1 && files.count() < rides, QString("%1, %2 of %3").arg(total(binsOf(10))).arg(files.count()).arg(rides));

    // one activity is enough, and none is not
    const QDate day = context->athlete->rideCache->rides().last()->dateTime.date();
    draw(metric("workout_time", "ride_count", 15), DateRange(day, day));
    results.check("one activity", total(binsOf(15)) >= 1, n(total(binsOf(15))));
    draw(metric("workout_time", "ride_count", 15), DateRange(QDate(1990,1,1), QDate(1990,1,2)));
    results.check("none", series().yseries.isEmpty());

    // and the time it takes, which was 2.4 ms and 2.5 for six months
    for (const Saved &saved : { data(1, 0.05, true), data(3, 0.5), metric("average_power", "workout_time", 10), limited }) {
        draw(saved, all);
        QElapsedTimer timer;
        timer.start();
        for (int i=0; i<20; i++) { chart->setStale(); chart->refresh(); }
        const double took = timer.nsecsElapsed() / 2e7;
        results.check("it is quick", took < 50, QString("%1 ms, of %2 activities").arg(took).arg(rides));
    }
}

}
#endif
