// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_zonetiles_h
#define GC_baseline_zonetiles_h

// The Zones and Donut tiles as kinds of User Chart: the old tiles work out the same numbers beside
// them, for as long as they are there. Included by baseline.cpp.

#include "PaceZones.h"

READER(TileUserChart, UserChart *UserChartOverviewItem::*, &UserChartOverviewItem::chart)

namespace {

void testZoneTiles(MainWindow *window, Context *context, RideItem *ride, Results &results)
{
    // a run and a swim among the rides, which are all by bike, with a pace to have zones of
    QList<RideItem*> rides;
    for (RideItem *item : context->athlete->rideCache->rides()) if (item != ride) rides << item;
    const auto become = [&](RideItem *item, const QString &sport) {
        item->ride()->setTag("Sport", sport);
        item->isstale = true;
        item->refresh();
    };
    for (bool swim : { false, true }) if (auto zones = const_cast<PaceZones*>(context->athlete->paceZones(swim))) {
        const int range = zones->addZoneRange(QDate(2000,1,1), 30, 25);
        zones->setZonesFromCV(range);
    }
    RideItem *run = rides.value(3), *swim = rides.value(8);
    become(run, "Run");
    become(swim, "Swim");
    for (int i=0; i<rides.count(); i+=5) rides[i]->ride()->setTag("Workout Code", i % 2 ? " Odd " : QString("Code %1").arg(i));
    for (int i=0; i<rides.count(); i+=5) { rides[i]->isstale = true; rides[i]->refresh(); }
    rides[1]->ride()->setTag("Workout Code", "");
    rides[1]->isstale = true;
    rides[1]->refresh();
    results.check("there is a run and a swim", run->isRun && swim->isSwim && run->getForSymbol("time_in_zone_P1") + run->getForSymbol("time_in_zone_P6") >= 0);

    // a page made from what was saved of the old tiles
    const DateRange all(QDate(2000,1,1), QDate(2100,1,1), "All"), some(QDate(2026,8,1), QDate(2026,9,30), "Some");
    std::unique_ptr<OverviewWindow> page;
    ChartSpace *space = NULL;
    const auto open = [&](OverviewScope scope, const QStringList &tiles) {
        page.reset(new OverviewWindow(context, scope));
        page->setParent(window, Qt::Window);
        page->resize(1200, 900);
        space = page->findChild<ChartSpace*>();
        page->show();
        page->setConfiguration("{ \"version\":\"2.0\",\"CHARTS\":[" + tiles.join(",") + "] }");
        settle(100);
    };
    const auto saved = [](int type, const QString &name, const QString &filter, const QString &more) {
        return QString("{ \"type\":%1,\"span\":1,\"deep\":12,\"column\":0,\"order\":0,\"color\":\"#123456\",\"name\":\"%2\",\"datafilter\":\"%3\",%4 }").arg(type).arg(name, filter, more);
    };
    const auto chartOf = [&](int i) { return static_cast<UserChartOverviewItem*>(space->allItems()[i])->*get(TileUserChart()); };
    const auto seriesOf = [&](int i) { return (chartOf(i)->*get(UserChartSeries())).value(0); };
    const auto text = [](const QVector<double> &v) { QStringList s; for (double x : v) s << QString::number(x); return s.join(" "); };

    //
    // Zones
    //
    const QList<QPair<QString, RideFile::SeriesType>> series { { "power", RideFile::watts }, { "heart rate", RideFile::hr }, { "pace", RideFile::kph }, { "W'bal", RideFile::wbal } };
    const auto zoneTile = [&](RideFile::SeriesType type, bool polarized, const QString &filter) {
        return saved(OverviewItemType::ZONE, "Mine", filter, QString("\"series\":%1,\"polarized\":%2").arg(int(type)).arg(int(polarized)));
    };
    // the old ones are rounded, and give a percentage of nothing as 0
    const auto same = [&](const QVector<double> &was, const QVector<double> &is) {
        double sum = 0;
        for (double v : was) sum += v;
        if (sum == 0) { for (double v : is) if (v != 0) return false; return true; }
        if (is.count() > was.count()) return false;
        for (int i=0; i<was.count(); i++) if (std::abs(was[i] - is.value(i)) > 0.56) return false;
        return true;
    };
    const auto compare = [&](const QString &what, bool mustHave, bool polarized, RideFile::SeriesType type, const QVector<double> &was) {
        const GenericSeriesInfo s = seriesOf(0);
        double sum = 0;
        for (double v : was) sum += v;
        results.check(qPrintable("old and new, " + what + (polarized ? ", polarized" : "")), same(was, s.yseries) && (!mustHave || sum > 90), text(was) + ", now " + text(s.yseries));
        Q_UNUSED(type)
    };
    for (const auto &one : series) for (bool polarized : { false, true }) {
        if (polarized && one.second == RideFile::wbal) continue;
        for (const QString &filter : { QString(), QString("filter:isSwim "), QString("filter:isRun"), QString("filter:Distance > 40"), QString("search: "), QString(" ") }) {
            open(OverviewScope::TRENDS, { zoneTile(one.second, polarized, filter) });
            ZoneOverviewItem old(space, "Old", one.second, polarized);
            old.datafilter = filter.trimmed() == "search:" ? "" : filter.trimmed();
            for (const DateRange &range : { all, some }) {
                chartOf(0)->setDateRange(range);
                chartOf(0)->refresh();
                old.setDateRange(range);
                const bool pace = one.second == RideFile::kph;
                compare(QString("%1 over %2 with \"%3\"").arg(one.first, range.name, filter), range.name == "All" && (pace ? !filter.contains("Distance") : !filter.contains("is")), polarized, one.second, old.percents);
            }
        }
        open(OverviewScope::ANALYSIS, { zoneTile(one.second, polarized, "") });
        ZoneOverviewItem old(space, "Old", one.second, polarized);
        for (RideItem *item : { ride, run, swim }) {
            chartOf(0)->setRide(item);
            chartOf(0)->refresh();
            old.setData(item);
            compare(QString("%1 of a %2").arg(one.first, item->sport), one.second == RideFile::kph && item != ride, polarized, one.second, old.percents);
        }
    }

    //
    // Donuts. Of a total, an average, a peak, a lowest, and one with zeros
    //
    const auto donutTile = [&](const QString &symbol, const QString &field, const QString &filter) {
        return saved(OverviewItemType::DONUT, "Mine", filter, QString("\"symbol\":\"%1\",\"meta\":\"%2\"").arg(symbol, field));
    };
    for (const QString &symbol : { QString("ride_count"), QString("workout_time"), QString("total_distance"), QString("average_power"), QString("max_power"), QString("average_hr"), QString("skiba_relative_intensity"), QString("elevation_gain") })
        for (const QString &field : { QString("Sport"), QString("Workout Code") })
            for (const QString &filter : { QString(), QString("filter:Distance > 40"), QString("filter:isSwim ") }) {
                open(OverviewScope::TRENDS, { donutTile(symbol, field, filter) });
                DonutOverviewItem old(space, "Old", symbol, field);
                old.datafilter = filter.trimmed();
                chartOf(0)->setDateRange(all);
                chartOf(0)->refresh();
                old.setDateRange(all);
                const auto &was = old.shown[0];
                const GenericSeriesInfo s = seriesOf(0);
                double sum = 0, off = 0;
                for (double v : s.yseries) sum += v;
                bool ok = s.yseries.count() == was.percents.count() - (was.percents.count() == 9 && was.percents.last() == 0) && (s.yseries.count() > 0 || filter.contains("isSwim"));
                QStringList names;
                for (int i=0; ok && i<s.yseries.count(); i++) {
                    off = std::max(off, std::abs(s.yseries[i] / sum * 100 - was.percents[i]));
                    names << s.labels.value(i);
                }
                // equal ones may be in any order
                QStringList wanted;
                for (int i=0; i<names.count(); i++) wanted << (was.slices[i] == "blank" ? "" : was.slices[i].trimmed());
                QStringList a = names, b = wanted;
                a.sort();
                b.sort();
                results.check(qPrintable(QString("old and new, %1 by %2 with \"%3\"").arg(symbol, field, filter)), ok && off < 1e-6 && (a == b || names.count() > 7),
                              QString("%1 and not %2, off by %3, %4 and not %5").arg(s.yseries.count()).arg(was.percents.count()).arg(off).arg(names.join("|"), wanted.join("|")));
            }

    // a page may have many of them, and athletes have thousands of activities
    const auto took = [](std::function<void()> work) { QElapsedTimer timer; timer.start(); for (int i=0; i<20; i++) work(); return timer.nsecsElapsed() / 2e7; };
    for (bool donut : { false, true }) {
        open(OverviewScope::TRENDS, { donut ? donutTile("average_power", "Workout Code", "") : zoneTile(RideFile::watts, false, "") });
        std::unique_ptr<ChartSpaceItem> old(donut ? static_cast<ChartSpaceItem*>(new DonutOverviewItem(space, "Old", "average_power", "Workout Code")) : new ZoneOverviewItem(space, "Old", RideFile::watts, false));
        chartOf(0)->setDateRange(all);
        const double was = took([&]() { old->setDateRange(all); }), is = took([&]() { chartOf(0)->setStale(); chartOf(0)->refresh(); });
        results.check(donut ? "a donut is quick" : "zones are quick", is < 10, QString("%1 ms, and %2 before, of %3 activities").arg(is).arg(was).arg(rides.count() + 1));
    }

    //
    // What else they have
    //
    open(OverviewScope::TRENDS, { zoneTile(RideFile::hr, true, "filter:Distance > 40"), donutTile("average_power", "Sport", ""), donutTile("nothing", "Sport", "") });
    space->dateRangeChanged(all);
    settle(1500);
    page->grab().save(out.filePath("zones.png"));
    const auto items = space->allItems();
    const auto json = [&](int i) { return QJsonDocument::fromJson(chartOf(i)->settings().toUtf8()).object(); };
    results.check("each is a User Chart", items.count() == 3 && items[0]->type == OverviewItemType::USERCHART && items[1]->type == OverviewItemType::USERCHART && json(0)["kind"].toString().trimmed() == "zones" && json(1)["kind"].toString().trimmed() == "breakdown",
                  json(0)["kind"].toString() + json(1)["kind"].toString());
    results.check("with its name, size, color and filter", items[0]->name == "Mine" && items[0]->span == 1 && items[0]->deep == 12 && items[0]->color() == QColor("#123456") && json(0)["filter"].toString().trimmed() == "filter:Distance > 40",
                  QString("%1 %2 %3 %4 %5").arg(items[0]->name).arg(items[0]->span).arg(items[0]->deep).arg(items[0]->color().name(), json(0)["filter"].toString()));
    results.check("one of a metric that is no more has nothing in it", seriesOf(2).yseries.isEmpty());
    const QString before = page->getConfiguration();
    page->setConfiguration(before);
    settle(100);
    results.check("they are saved as User Charts, and read back", space->allItems().count() == 3 && page->getConfiguration() == before && !before.contains("\"type\":103") && !before.contains("\"type\":109"));

    // a field is chosen from those that there are
    {
        const QString made = chartOf(1)->settings();
        chartOf(1)->become("breakdown", { { "$metric", "Duration" }, { "$field", "Workout Code" } });
        chartOf(1)->setDateRange(all);
        chartOf(1)->refresh();
        results.check("the field can be changed", seriesOf(1).labels.count() > 3 && seriesOf(1).xname == "Workout Code", QString("%1 of %2").arg(seriesOf(1).labels.count()).arg(seriesOf(1).xname));
        chartOf(1)->applySettings(made);
    }

    // from the menu
    for (int type : { int(OverviewItemType::ZONE), int(OverviewItemType::DONUT) }) {
        ChartSpaceItemDetail detail = ChartSpaceItemRegistry::instance().detailForType(type);
        ChartSpaceItem *item = detail.create ? detail.create(space) : NULL;
        results.check("a new one is a User Chart too", item && item->type == OverviewItemType::USERCHART && !item->name.isEmpty(), item ? item->name : "none");
        delete item;
    }
    page.reset();
}

}
#endif
