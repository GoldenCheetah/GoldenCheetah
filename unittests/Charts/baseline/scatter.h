// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_scatter_h
#define GC_baseline_scatter_h

// Scatter, as a kind of User Chart: its points and intervals are what they are when worked out from the
// ride itself, and one that was saved by the old chart becomes one. Included by baseline.cpp, after pfpv.h.

#include "Units.h"

namespace {

void testScatter(Context *context, RideItem *ride, Results &results)
{
    // opened as from a layout, and shown
    const auto open = [&](const QList<QStringList> &saved) { return openSaved(context, 15, saved); };
    const auto old = [](int x, int y, bool ignore, bool frame = true, int trend = 0, int smoothing = 1) {
        const auto n = [](int v) { return QString::number(v); };
        return QList<QStringList> { { "title", "QString", "Old" }, { "xseries", "int", n(x) }, { "yseries", "int", n(y) }, { "ignore", "bool", n(ignore) }, { "grid", "bool", "1" },
                                    { "frame", "bool", n(frame) }, { "compareMode", "int", "0" }, { "trendLine", "int", n(trend) }, { "smoothing", "int", n(smoothing) } };
    };
    const auto is = [](GcChartWindow *chart) {
        const QJsonObject all = QJsonDocument::fromJson(chart->property("settings").toString().toUtf8()).object(), v = all["values"].toObject();
        return QString("%1 %2 v %3 ignore %4 smooth %5 trend %6 others %7").arg(all["kind"].toString().trimmed(), v["$y"].toString("POWER").trimmed(), v["$x"].toString("CADENCE").trimmed())
               .arg(v["$ignore"].toDouble(1)).arg(v["$smooth"].toDouble(1)).arg(v["$trend"].toDouble(0)).arg(v["$others"].toDouble(1));
    };
    const struct { const char *what; QList<QStringList> saved; QString want; } conversions[] = {
        { "as from the menu", {}, "scatter HEARTRATE v POWER ignore 1 smooth 1 trend 0 others 1" },
        { "as we ship it", old(19, 11, false, false), "scatter SLOPE v GEARRATIO ignore 0 smooth 1 trend 0 others 0" },
        { "with a trend, and smooth", old(0, 2, true, true, 2, 30), "scatter HEARTRATE v POWER ignore 1 smooth 30 trend 1 others 1" },
        { "of pedal force v velocity", old(7, 6, true, false), "pfpv POWER v CADENCE ignore 1 smooth 1 trend 0 others 0" },
        { "of pedal velocity v power", old(0, 7, true), "scatter POWER v POWER ignore 1 smooth 1 trend 0 others 1" }, // its y is a formula, and is checked below
        { "of left and right", old(14, 15, true), "scatter LEFTSMOOTHNESS v LEFTEFFECTIVENESS ignore 1 smooth 1 trend 0 others 1" },
        { "of the last there was", old(23, 22, true), "scatter HHB v O2HB ignore 1 smooth 1 trend 0 others 1" } };
    for (const auto &one : conversions) {
        const auto chart = open(one.saved);
        results.check(qPrintable(QString("the old chart, %1").arg(one.what)), chart->type() == GcWindowTypes::UserAnalysis && is(chart.get()) == one.want && (one.saved.isEmpty() || chart->title() == "Old"), is(chart.get()));
        QStringList names;
        for (const ChartProperty &p : ChartProperty::read(chart.get())) names << p.name;
        results.check("is saved as any User Chart", names.contains("settings") && !names.contains("xseries"), names.join(" "));
    }
    // it is not slow to open for having been converted
    const auto took = [&](std::function<void()> what) {
        QVector<double> times;
        for (int i=0; i<7; i++) {
            QElapsedTimer timer;
            timer.start();
            what();
            times << timer.nsecsElapsed() / 1e6;
        }
        std::sort(times.begin(), times.end());
        return times[3];
    };
    const double converted = took([&]() { open(old(0, 2, true)); }), user = took([&]() { std::unique_ptr<GcChartWindow>(GcWindowRegistry::newGcWindow(GcWindowTypes::UserAnalysis, context)); });
    {
        // the settings are made when they are seen
        const auto chart = open(old(3, 4, false, false));
        UserChartSettings *settings = chart->findChild<UserChart*>()->settingsTool();
        settings->resize(560, 700);
        settings->show();
        settle(50);
        settings->findChild<QTabWidget*>()->setCurrentIndex(1);
        QStringList on;
        for (QCheckBox *box : settings->findChild<ChartOptions*>()->findChildren<QCheckBox*>()) if (box->isChecked()) on << box->text();
        results.check("its settings show what it has", settings->findChild<ChartOptions*>()->isVisible() && on.isEmpty(), on.join(", "));
        settings->grab().save(out.filePath("scatter-data.png"));
    }
    results.check("converting one takes a few times what opening one does, not 50", converted < 10 * user, QString("%1 ms, and %2 for a User Chart with nothing in it").arg(converted, 0, 'f', 1).arg(user, 0, 'f', 1));

    // what it draws, against the ride
    GcChartWindow *shown = NULL;
    UserChart *chart = NULL;
    std::unique_ptr<GcChartWindow> holds;
    const auto draw = [&](const QList<QStringList> &saved) {
        holds = open(saved);
        shown = holds.get();
        shown->resize(700, 450);
        shown->show();
        chart = shown->findChild<UserChart*>();
        chart->setRide(ride);
        settle(50);
    };
    const auto series = [&](int i) { return (chart->*get(UserChartSeries())).value(i); };
    const auto worst = [](const QVector<double> &a, const QVector<double> &b) {
        if (a.count() != b.count() || a.isEmpty()) return 1e99;
        double most = 0;
        for (int i=0; i<a.count(); i++) most = qMax(most, std::abs(a[i]-b[i]) / qMax(1.0, std::abs(b[i])));
        return most;
    };
    typedef std::function<double(const RideFilePoint *)> Value;
    const auto points = [&](const Value &fx, const Value &fy, bool ignore, QVector<double> &x, QVector<double> &y, const IntervalItem *in = NULL, bool last = false) {
        for (const RideFilePoint *p : ride->ride()->dataPoints()) {
            const double a = fx(p), b = fy(p);
            if (a == RideFile::NA || b == RideFile::NA || (ignore && (a == 0 || b == 0))) continue;
            if (in && (p->secs < in->start || (last ? p->secs > in->stop : p->secs >= in->stop))) continue;
            x << a;
            y << b;
        }
    };
    const auto check = [&](const char *what, int i, const QVector<double> &x, const QVector<double> &y) {
        const GenericSeriesInfo s = series(i);
        results.check(what, worst(s.xseries, x) < 1e-6 && worst(s.yseries, y) < 1e-6, QString("%1 and %2, off by %3 and %4").arg(s.xseries.count()).arg(x.count()).arg(worst(s.xseries, x)).arg(worst(s.yseries, y)));
    };
    const Value gear = [](const RideFilePoint *p) { return p->gear; }, slope = [](const RideFilePoint *p) { return p->slope; }, watts = [](const RideFilePoint *p) { return p->watts; },
                hr = [](const RideFilePoint *p) { return p->hr; }, mph = [](const RideFilePoint *p) { return p->kph * MILES_PER_KM; }, feet = [](const RideFilePoint *p) { return p->alt * FEET_PER_METER; };
    const auto averages = [&](const Value &fx, const Value &fy, bool ignore, QVector<double> &x, QVector<double> &y) {
        for (const IntervalItem *i : ride->intervals()) {
            QVector<double> a, b;
            points(fx, fy, ignore, a, b, i, true);
            if (a.isEmpty()) continue;
            x << std::accumulate(a.begin(), a.end(), 0.0) / a.count();
            y << std::accumulate(b.begin(), b.end(), 0.0) / b.count();
        }
    };

    QVector<double> x, y;
    draw(old(19, 11, false));
    points(gear, slope, false, x, y);
    check("gear ratio and slope, with zeros", 0, x, y);
    {
        // and as the old chart drew them
        const QVector<double> sums = wasNumbers(was("scatter points")), some = wasNumbers(was("scatter every 100th")), marks = wasNumbers(was("scatter averages"));
        const GenericSeriesInfo all = series(0), of = series(2);
        QVector<double> is, middles;
        for (int i=0; i<all.xseries.count(); i+=100) is << all.xseries[i] << all.yseries[i];
        for (int i=0; i<of.xseries.count(); i++) middles << of.xseries[i] << of.yseries[i];
        results.check("old and new, the points", sums.count() == 3 && all.xseries.count() == sums[0] && std::abs(std::accumulate(all.xseries.begin(), all.xseries.end(), 0.0) - sums[1]) < 0.01
                                                 && std::abs(std::accumulate(all.yseries.begin(), all.yseries.end(), 0.0) - sums[2]) < 0.01 && worst(is, some) < 1e-5, QString("%1, off by %2").arg(all.xseries.count()).arg(worst(is, some)));
        results.check("old and new, the average of each interval", worst(middles, marks) < 1e-4, QString("%1 and %2, off by %3").arg(middles.count()/2).arg(marks.count()/2).arg(worst(middles, marks)));
    }
    x.clear(); y.clear();
    averages(gear, slope, false, x, y);
    check("the average of each interval", 2, x, y);
    results.check("each has a color", series(2).pointcolors.count() == x.count());
    results.check("it says what it is", series(0).name == "Slope v Gear Ratio" && series(0).xname == "Gear Ratio" && series(0).yname == "Slope (%)", series(0).name + ", " + series(0).xname + ", " + series(0).yname);
    chart->grab().save(out.filePath("scatter-shipped.png"));
    QFile made(out.filePath("scatter.json")); // to be timed
    if (made.open(QFile::WriteOnly)) made.write(chart->settings().toUtf8());

    draw(old(0, 2, true));
    x.clear(); y.clear();
    points(watts, hr, true, x, y);
    check("power and heart rate, without zeros", 0, x, y);
    const QVector<double> px = x, py = y;
    x.clear(); y.clear();
    averages(watts, hr, false, x, y);
    check("averages are of every sample, zeros too", 2, x, y);

    QVector<IntervalItem*> two;
    for (IntervalItem *i : ride->intervals()) if (i->stop - i->start > 60 && two.count() < 2 && i->stop - i->start < 1800) two << i;
    x.clear(); y.clear();
    for (IntervalItem *i : two) { i->selected = true; points(watts, hr, true, x, y, i); }
    context->notifyIntervalSelected();
    settle(50);
    check("the points of two that are selected", 1, x, y);
    results.check("with the rest", series(0).xseries.count() == px.count());
    chart->grab().save(out.filePath("scatter-selected.png"));
    draw(old(0, 2, true, false));
    results.check("or without", series(0).xseries.isEmpty() && series(1).xseries.count() == x.count());
    for (IntervalItem *i : two) i->selected = false;
    context->notifyIntervalSelected();
    settle(50);
    {
        // one with nothing to draw
        IntervalItem *none = two.value(0);
        QVector<double> kept;
        for (RideFilePoint *p : ride->ride()->dataPoints()) { kept << p->watts; if (none && p->secs >= none->start && p->secs < none->stop) p->watts = 0; }
        if (none) none->selected = true;
        context->notifyIntervalSelected();
        settle(50);
        results.check("one that has no points adds none", none && series(1).xseries.isEmpty(), QString::number(series(1).xseries.count()));
        if (none) none->selected = false;
        for (int i=0; i<kept.count(); i++) ride->ride()->dataPoints()[i]->watts = kept[i];
        context->notifyIntervalSelected();
        settle(50);
    }
    results.check("until none are", series(0).xseries.count() == px.count() && series(1).xseries.isEmpty());

    draw(old(0, 2, true, true, 1, 30));
    x.clear(); y.clear();
    for (int i=0; i<px.count(); i++) {
        double a = 0, b = 0;
        const int from = qMax(0, i-29);
        for (int j=from; j<=i; j++) { a += px[j]; b += py[j]; }
        x << a / (i-from+1);
        y << b / (i-from+1);
    }
    check("smooth, by 30 samples", 0, x, y);
    results.check("with a trend line", series(0).annotations.count() == 1 && series(0).annotations[0].type == GenericAnnotationInfo::LR);
    chart->grab().save(out.filePath("scatter-trend.png"));

    // in miles and feet
    GlobalContext::context()->useMetricUnits = false;
    draw(old(3, 4, true));
    x.clear(); y.clear();
    points(mph, feet, true, x, y);
    check("speed and altitude in miles and feet", 0, x, y);
    results.check("as the axes say", series(0).xname == "Speed (mph)" && series(0).yname == "Altitude (feet)", series(0).xname + " " + series(0).yname);
    GlobalContext::context()->useMetricUnits = true;
    draw(old(3, 4, true));
    results.check("and in metric", series(0).xname == "Speed (kph)" && std::abs(series(0).xseries.value(9) * MILES_PER_KM - x.value(9)) < 1e-6, series(0).xname);

    // the same on both axes
    draw(old(0, 0, true));
    results.check("the same data on both axes has two axes", series(0).xname != series(0).yname && series(0).xname == series(0).yname.trimmed());
    chart->grab().save(out.filePath("scatter-same.png"));

    // force and velocity of the pedals, which are worked out
    const double around = appsettings->cvalue(context->athlete->cyclist, GC_CRANKLENGTH, 175.0).toDouble() / 1000 * 2 * std::acos(-1.0) / 60;
    const Value velocity = [&](const RideFilePoint *p) { return p->cad * around; }, force = [&](const RideFilePoint *p) { return p->cad > 0 ? p->watts / (p->cad * around) : 0; };
    const struct { const char *what; int x, y; Value fx, fy; bool ignore; } more[] = {
        { "power and heart rate, with zeros", 0, 2, watts, hr, false }, { "heart rate and pedal force", 2, 6, hr, force, true }, { "pedal velocity and power", 7, 0, velocity, watts, true } };
    for (const auto &one : more) {
        draw(old(one.x, one.y, one.ignore));
        x.clear(); y.clear();
        points(one.fx, one.fy, one.ignore, x, y);
        check(one.what, 0, x, y);
    }

    // data the ride has not got
    draw(old(20, 21, true));
    results.check("nothing without the data", series(0).xseries.isEmpty() && series(1).xseries.isEmpty() && series(2).xseries.isEmpty(), QString::number(series(0).xseries.count()));
}

} // namespace

#endif
