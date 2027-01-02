// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_bars_h
#define GC_baseline_bars_h

// The checks that a bar chart has room for every series on an axis. Included by baseline.cpp.

#include "ChartOptions.h"
#include "Trend.h"
#include "UserChart.h"

namespace {

void testBars(RideItem *ride, Context *context, Results &results)
{
    // the highest and lowest of the axis, with these for the series
    const auto range = [&](int type, const QStringList &all, const QString &axis = QString()) {
        QStringList series;
        for (int i=0; i<all.count(); i++)
            series << QString("{\"name\":\"S%1\",\"xname\":\"X\",\"yname\":\"Y\",\"line\":1,\"size\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true,\"program\":\"{ x { c(1,2); } y { c(%2); } }\"}").arg(i).arg(all[i]);
        UserChart chart(NULL, context, false);
        chart.resize(500, 400);
        chart.show();
        chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"legendpos\":2,\"scale\":1,\"bgcolor\":\"#ffffff\",\"SERIES\":[%2],\"AXES\":[{\"name\":\"X\",\"type\":0,\"orientation\":1},{\"name\":\"Y\",\"type\":0,\"orientation\":2%3}]}")
                            .arg(type).arg(series.join(","), axis));
        chart.setRide(ride);
        settle(50);
        ChartEngine::ChartView *view = chart.findChild<ChartEngine::ChartView*>();
        if (!view) return QString("no chart");
        const ChartEngine::Range r = view->scene(0)->range("Y");
        return QString("%1 to %2").arg(r.from).arg(r.to);
    };
    const auto is = [&](const char *what, const QString &got, const QString &want) { results.check(what, got == want, got + ", not " + want); };

    is("bars fit the highest series, though it is not the first", range(GC_CHART_BAR, { "1,2", "30,40" }), "0 to 40");
    is("and when it is the first", range(GC_CHART_BAR, { "30,40", "1,2" }), "0 to 40");
    is("one below zero fits too", range(GC_CHART_BAR, { "1,2", "-5,4" }), "-5 to 4");
    is("all of them below zero go up to it", range(GC_CHART_BAR, { "-1,-2", "-5,-4" }), "-5 to 0");
    is("a stack fits what is on top of each other", range(GC_CHART_STACK, { "1,2", "30,40" }), "0 to 42");
    is("percent is of a hundred", range(GC_CHART_PERCENT, { "1,2", "30,40" }), "0 to 100");
    is("a fixed range is kept", range(GC_CHART_BAR, { "1,2", "30,40" }, ",\"fixed\":true,\"miny\":0,\"maxy\":10"), "0 to 10");

    is("one that ends where it starts fits the data there", range(GC_CHART_LINE, { "11,12", "30,40" }, ",\"fixed\":true,\"miny\":0,\"maxy\":0"), "0 to 40");

    // lines and bars on one chart
    struct One { const char *name; int draw; QString x, y, axis; };
    const auto look = [&](int type, const QList<One> &all, std::function<QString(UserChart &, ChartEngine::ChartScene *)> says, int xtype = 0) {
        QStringList series;
        for (const One &one : all)
            series << QString("{\"name\":\"%1\",\"xname\":\"X\",\"yname\":\"%2\",\"draw\":%3,\"line\":1,\"size\":2,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true,\"program\":\"{ x { c(%4); } y { c(%5); } }\"}")
                      .arg(one.name, one.axis).arg(one.draw).arg(QString(one.x).replace("'", ":qu:"), one.y);
        UserChart chart(NULL, context, false);
        chart.resize(500, 400);
        chart.show();
        chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"legendpos\":2,\"scale\":1,\"bgcolor\":\"#ffffff\",\"SERIES\":[%2],\"AXES\":[{\"name\":\"X\",\"type\":%3,\"orientation\":1},{\"name\":\"Y\",\"type\":0,\"orientation\":2},{\"name\":\"Z\",\"type\":0,\"orientation\":2}]}")
                            .arg(type).arg(series.join(",")).arg(xtype));
        chart.setRide(ride);
        settle(50);
        ChartEngine::ChartView *view = chart.findChild<ChartEngine::ChartView*>();
        return view ? says(chart, view->scene(0)) : QString("no chart");
    };
    // where each is, in places along x, and how high
    const auto places = [](UserChart &, ChartEngine::ChartScene *scene) {
        QStringList says;
        for (const ChartEngine::SeriesSpec &s : scene->spec().series) {
            const bool bar = s.type == ChartEngine::SeriesSpec::Bar;
            QStringList at;
            const ChartEngine::Column &y = *s.data->column(s.y);
            for (int i=0; i<y.count(); i++) if (std::isfinite(y[i])) at << QString("%1:%2").arg(bar ? i : (*s.data->column(s.x))[i]).arg(y[i]);
            says << s.name + (bar ? " bars " : s.line == Qt::NoPen ? " points " : " line ") + at.join(" ");
        }
        return says.join(", ");
    };
    const auto names = [](UserChart &, ChartEngine::ChartScene *scene) { return scene->spec().axis("X")->categories.join(" "); };
    const QList<One> gaps = { { "A", 1, "10,30,40", "1,2,3", "Z" }, { "B", 3, "20,30,50", "5,6,7", "Y" } };

    is("a line and bars go by the same places", look(GC_CHART_LINE, gaps, places), "A line 0:1 2:2 3:3, B bars 1:5 2:6 4:7");
    is("which have the names of all of them, in order", look(GC_CHART_LINE, gaps, names), "10 20 30 40 50");
    is("whatever the chart is", look(GC_CHART_BAR, gaps, places), "A line 0:1 2:2 3:3, B bars 1:5 2:6 4:7");
    is("points have no line", look(GC_CHART_BAR, { { "A", 2, "1,2", "3,4", "Y" }, { "B", 0, "1,2", "5,6", "Y" } }, places), "A points 0:3 1:4, B bars 0:5 1:6");
    is("names go in the order they come", look(GC_CHART_BAR, { { "A", 1, "'b','a'", "1,2", "Y" }, { "B", 0, "'a','c'", "5,6", "Y" } }, places), "A line 0:1 1:2, B bars 1:5 2:6");
    is("the same place twice", look(GC_CHART_BAR, { { "A", 1, "1,1,2", "1,2,3", "Y" }, { "B", 0, "1,1,2", "5,6,7", "Y" } }, places), "A line 0:1 1:2 2:3, B bars 0:5 1:6 2:7");
    is("all lines is a line chart", look(GC_CHART_BAR, { { "A", 1, "10,30", "1,2", "Y" } }, places), "A line 10:1 30:2");
    is("bars stay stacked", look(GC_CHART_STACK, { { "A", 1, "1,2", "1,2", "Z" }, { "B", 3, "1,2", "5,6", "Y" }, { "C", 0, "1,2", "7,8", "Y" } },
       [](UserChart &, ChartEngine::ChartScene *scene) { return QString("%1 %2 %3").arg(scene->spec().bars == ChartEngine::ChartSpec::Stacked).arg(scene->range("Y").to).arg(scene->range("Z").to); }), "1 14 2");
    is("percent is only for the axis of the bars", look(GC_CHART_PERCENT, { { "A", 1, "1,2", "150,200", "Z" }, { "B", 0, "1,2", "5,6", "Y" } },
       [](UserChart &, ChartEngine::ChartScene *scene) { return QString("%1 %2").arg(scene->range("Y").to).arg(scene->range("Z").to); }), "100 200");
    is("the mouse finds both", look(GC_CHART_LINE, gaps, [](UserChart &, ChartEngine::ChartScene *scene) {
        scene->move(QPointF(scene->position("B", 2).x(), scene->plot().center().y()));
        const QString both = scene->readout("") + " " + scene->readout("A") + " " + scene->readout("B");
        scene->move(QPointF(scene->position("A", 2).x(), scene->plot().center().y()));
        return both + ", " + scene->readout("") + " " + scene->readout("A") + " " + scene->readout("B");
    }), "30 2 6, 40 3 ");
    is("how it is drawn is saved, when it was said", look(GC_CHART_BAR, { { "A", 1, "1", "1", "Y" }, { "B", 0, "1", "1", "Y" } }, [](UserChart &chart, ChartEngine::ChartScene *) {
        const QJsonArray all = QJsonDocument::fromJson(chart.settings().toUtf8()).object()["SERIES"].toArray();
        return QString("%1 %2").arg(all[0].toObject()["draw"].toInt()).arg(all[1].toObject().contains("draw") ? "saved" : "not saved");
    }), "1 not saved");

    // what the legend says of a series, from what a chart says of its axes
    {
        QStringList wrong;
        for (const char *name : { "watts", "Watts", "bpm", "BPM", "kJ", "km", "min/km", "%", "seconds" }) if (!ChartNames::isUnits(name)) wrong << QString("%1 is not").arg(name);
        for (const char *name : { "", "Interval", "lat", "lon", "ratio", "R", "Stroke", "Power", "Y" }) if (ChartNames::isUnits(name)) wrong << QString("%1 is").arg(name);
        results.check("what is a unit, in English and however it is written", wrong.isEmpty(), wrong.join(", "));
    }
    const auto words = [](ChartEngine::ChartScene *scene) {
        ChartEngine::DrawList list;
        scene->drawWords(list);
        QStringList all;
        for (const auto &one : list) if (const auto *text = std::get_if<ChartEngine::Text>(&one); text && !text->text.isEmpty()) all << text->text;
        return all.join("|");
    };
    const auto along = [&](const char *name, int type, const char *more = "", const char *second = "") {
        UserChart chart(NULL, context, false);
        chart.resize(700, 500);
        chart.show();
        chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"legendpos\":2,\"scale\":1,\"bgcolor\":\"#ffffff\",\"SERIES\":[{\"name\":\"A\",\"xname\":\"%2\",\"yname\":\"watts\",\"line\":1,\"size\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true,\"program\":\"{ x { c(1,2,3); } y { c(100,200,600); } %4 }\"}%5],"
                                    "\"AXES\":[{\"name\":\"%2\",\"type\":%3,\"orientation\":1},{\"name\":\"watts\",\"type\":0,\"orientation\":2}]}").arg(GC_CHART_LINE).arg(name).arg(type).arg(more).arg(second));
        chart.setRide(ride);
        settle(50);
        ChartEngine::ChartView *view = chart.findChild<ChartEngine::ChartView*>();
        return view ? words(view->scene(0)) : QString("no chart");
    };
    results.check("along time there is an average", along("X", GenericAxisInfo::TIME).startsWith("300|watts|Average of"), along("X", GenericAxisInfo::TIME));
    results.check("and along a distance", along("km", GenericAxisInfo::CONTINUOUS).startsWith("300|watts|Average of"), along("km", GenericAxisInfo::CONTINUOUS));
    results.check("but not along plain numbers", !along("X", GenericAxisInfo::CONTINUOUS).contains("300") && !along("X", GenericAxisInfo::CONTINUOUS).contains("Average"), along("X", GenericAxisInfo::CONTINUOUS));
    const char *none = ",{\"name\":\"B\",\"xname\":\"X\",\"yname\":\"watts\",\"line\":1,\"size\":1,\"color\":\"#00ff00\",\"opacity\":100,\"legend\":true,\"program\":\"{ x { c(); } y { c(); } moments { c(); } }\"}";
    results.check("one with nothing in it does not take that from the others", along("X", GenericAxisInfo::TIME, "", none).contains("Average of"), along("X", GenericAxisInfo::TIME, "", none));
    results.check("nor along durations, which have no moments", !along("X", GenericAxisInfo::TIME, "moments { }").contains("Average"), along("X", GenericAxisInfo::TIME, "moments { }"));

    // in a range that goes on after the last activity
    const QVector<RideItem*> &rides = context->athlete->rideCache->rides();
    const auto done = std::find_if(rides.crbegin(), rides.crend(), [](const RideItem *item) { return !item->planned; });
    const QDate last = (*done)->dateTime.date();
    const DateRange season(last.addDays(-100), last.addDays(100), "Season");
    struct Grouped { const char *name; Periods::Kind period; int groupby; const char *by; }; // by the axis, or by the program
    for (const Grouped &one : { Grouped { "week", Periods::Week, GenericAxisInfo::NONE, "week" }, Grouped { "month", Periods::Month, GenericAxisInfo::MONTH, "day" }, Grouped { "month of the program", Periods::Month, GenericAxisInfo::NONE, "month" } })
    for (int draw : { int(GC_CHART_BAR), int(GC_CHART_LINE) }) {
        UserChart chart(NULL, context, true);
        chart.resize(700, 500);
        chart.show();
        const QString program = QString("{ x { trend(date, %1); } y { trend(Distance, %1); } }").arg(one.by);
        chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"legendpos\":2,\"scale\":1,\"bgcolor\":\"#ffffff\",\"SERIES\":[{\"name\":\"A\",\"xname\":\"X\",\"yname\":\"km\",\"line\":1,\"size\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true,\"aggregate\":0,\"program\":\"%2\"}],"
                                    "\"AXES\":[{\"name\":\"X\",\"type\":%3,\"orientation\":1,\"groupby\":%4},{\"name\":\"km\",\"type\":0,\"orientation\":2}]}").arg(draw).arg(program).arg(int(GenericAxisInfo::DATERANGE)).arg(one.groupby));
        chart.setDateRange(season);
        settle(50);
        ChartEngine::ChartView *view = chart.findChild<ChartEngine::ChartView*>();
        const QDate start = Periods::groupStart(one.period, Periods::group(one.period, last));
        double sum = 0;
        for (RideItem *item : rides) if (!item->planned && item->dateTime.date() >= start && item->dateTime.date() <= last) sum += item->getForSymbol("total_distance", GlobalContext::context()->useMetricUnits);
        const QStringList said = view ? words(view->scene(0)).split('|') : QStringList();
        const bool days = one.period == Periods::Week || draw == GC_CHART_LINE; // which are written as they are
        results.check(QString("the last %1 is that with the last activity in it, %2").arg(one.name, draw == GC_CHART_BAR ? "bars" : "a line"),
                      said.count() >= 4 && qAbs(said[0].toDouble() - sum) < 0.01 && said.contains(days ? "On" : "At") && (!days || said.last() == start.toString("dd MMM yy")),
                      QString("%1, not %2 from %3").arg(said.join("|")).arg(sum).arg(start.toString("dd MMM yy")));
    }
}

}
#endif
