// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_bars_h
#define GC_baseline_bars_h

// The checks that a bar chart has room for every series on an axis. Included by baseline.cpp.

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
}

}
#endif
