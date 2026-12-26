// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_pfpv_h
#define GC_baseline_pfpv_h

// Pedal force v velocity, as a kind of User Chart: its points, colors, quadrants and intervals are
// what they are when worked out from the ride itself. Included by baseline.cpp, after settings.h.

#include "ChartProperties.h"
#include "GcWindowRegistry.h"
#include "Zones.h"

namespace {

// the chart it was, as it was saved, becomes a User Chart
void testRetiredPfPv(Context *context, Results &results)
{
    const auto open = [&](int id, const QList<QStringList> &saved) {
        GcChartWindow *chart = GcWindowRegistry::newGcWindow(static_cast<GcWinID>(id), context);
        for (const QStringList &p : saved) ChartProperty::write(chart, p[0], p[1], p[2]);
        return std::unique_ptr<GcChartWindow>(chart);
    };
    const auto values = [](GcChartWindow *chart) {
        const QJsonObject all = QJsonDocument::fromJson(chart->property("settings").toString().toUtf8()).object(), v = all["values"].toObject();
        return QString("%1 by %2 others %3").arg(all["kind"].toString().trimmed()).arg(v["$by"].toDouble(1)).arg(v["$others"].toDouble(1));
    };
    const auto old = [](const char *shade, const char *frame, const char *gears) {
        return QList<QStringList> { { "title", "QString", "QA" }, { "watts", "QString", "238" }, { "rpm", "QString", "68" }, { "crank", "QString", "0.1725" },
                                    { "shade", "bool", shade }, { "merge", "bool", "0" }, { "frame", "bool", frame }, { "gearRatio", "bool", gears } };
    };
    const struct { const char *what; QList<QStringList> saved; QString want; } all[] = {
        { "as from the menu", {}, "pfpv by 1 others 1" }, { "as we ship it", old("0", "0", "1"), "pfpv by 1 others 0" }, { "with zones", old("1", "1", "1"), "pfpv by 2 others 1" },
        { "with neither", old("0", "1", "0"), "pfpv by 0 others 1" } };
    for (const auto &one : all) {
        auto chart = open(10, one.saved);
        results.check(qPrintable(QString("the old chart, %1").arg(one.what)), chart && chart->type() == GcWindowTypes::UserAnalysis && values(chart.get()) == one.want, values(chart.get()));
        if (!one.saved.isEmpty()) results.check("keeps its title", chart->title() == "QA", chart->title());
        QStringList names;
        QList<QStringList> again;
        for (const ChartProperty &p : ChartProperty::read(chart.get())) { names << p.name; if (p.known) again << QStringList { p.name, p.type, p.value }; }
        results.check("is saved as any User Chart", names.contains("settings") && !names.contains("shade") && !names.contains("watts"), names.join(" "));
        auto back = open(46, again);
        results.check("and is the same when read back", back->property("settings") == chart->property("settings") && back->title() == chart->title());
    }
}

void testPfPv(Context *context, RideItem *ride, Results &results)
{
    testRetiredPfPv(context, results);

    UserChart chart(NULL, context, false);
    chart.resize(700, 450);
    chart.show();
    chart.setRide(ride);
    chart.applySettings("{\"title\":\"\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1}");
    chart.setKind("pfpv");
    settle(50);
    const auto series = [&](int i) { return (chart.*get(UserChartSeries())).value(i); };
    const auto with = [&](const QString &name, double value) {
        // as the controls do, but for any chart
        QJsonObject all = QJsonDocument::fromJson(chart.settings().toUtf8()).object();
        QJsonObject values = all["values"].toObject();
        values[name] = value;
        all["values"] = values;
        chart.applySettings(QJsonDocument(all).toJson());
        settle(50);
    };
    const auto close = [](double a, double b) { return std::abs(a-b) <= 1e-6 * qMax(1.0, std::abs(b)); };
    const auto alike = [&](const QVector<double> &a, const QVector<double> &b) {
        if (a.count() != b.count()) return false;
        for (int i=0; i<a.count(); i++) if (!close(a[i], b[i]) && !(std::isnan(a[i]) && std::isnan(b[i]))) return false;
        return true;
    };
    const auto check = [&](const QString &what, const QVector<double> &got, const QVector<double> &want) {
        int off = -1;
        for (int i=0; i<qMin(got.count(), want.count()) && off < 0; i++) if (!close(got[i], want[i]) && !(std::isnan(got[i]) && std::isnan(want[i]))) off = i;
        results.check(qPrintable(what), want.count() && alike(got, want), QString("%1 and %2, first at %3: %4 and %5").arg(got.count()).arg(want.count()).arg(off).arg(got.value(off)).arg(want.value(off)));
    };
    const auto rgb = [](const QColor &c) { return double(c.rgb() & 0xffffff); };

    // from the ride
    const double crank = appsettings->cvalue(context->athlete->cyclist, GC_CRANKLENGTH, 175.00f).toDouble() / 1000.0, round = crank * 2.0 * M_PI / 60.0;
    const double none = std::nan("");
    const Zones *zones = context->athlete->zones(ride->sport);
    const int range = zones->whichRange(ride->dateTime.date());
    const double cp = zones->getCP(range);
    QVector<double> x, y, gears, watts, secs;
    double cads = 0;
    for (const RideFilePoint *p : ride->ride()->dataPoints()) {
        if (p->watts == 0 || p->cad == 0) continue;
        const double v = p->cad * round, f = p->watts / v;
        if (f > 2500) continue;
        x << v; y << f; secs << p->secs; watts << p->watts; cads += p->cad;
        gears << (p->gear <= 0 ? none : rgb(p->gear <= 1 ? Qt::red : p->gear <= 2.5f ? Qt::yellow : p->gear <= 4 ? Qt::green : Qt::blue));
    }
    QVector<double> zoned;
    for (double w : watts) zoned << rgb(zoneColor(zones->whichZone(range, w), zones->numZones(range)));
    int quadrant[4] = { 0, 0, 0, 0 };
    const double at = int(cads / x.count()) * round;
    for (int i=0; i<x.count(); i++) quadrant[(y[i] > cp/at ? 0 : 2) + (x[i] > at ? 1 : 0)]++;
    QStringList corners;
    for (int q : quadrant) corners << QString("%1%").arg(std::round(1000.0*q/x.count())/10);

    const auto said = [&]() {
        QStringList got;
        for (const GenericAnnotationInfo &a : series(3).annotations) if (a.type == GenericAnnotationInfo::Corner) got << a.labels.join("");
        if (got.count() == 4) got = QStringList { got[1], got[0], got[2], got[3] };
        return got;
    };
    check("velocity", series(0).xseries, x);
    check("force", series(0).yseries, y);
    check("colors by gear ratio", series(0).pointcolors, gears);
    results.check("the time in each quadrant", said() == corners, said().join(" ") + " and " + corners.join(" "));
    results.check("nothing is selected", series(1).xseries.isEmpty());
    double most = 0, right = 0;
    for (int i=3; i<5; i++) for (int j=0; j<series(i).xseries.count(); j++) { most = qMax(most, series(i).yseries[j]); right = qMax(right, series(i).xseries[j]); }
    results.check("the curves go to the edges, and no further", close(most, qMax(600.0, *std::max_element(y.begin(), y.end()))) && close(right, 3), QString("%1 %2").arg(most).arg(right));

    const auto averages = [&](bool first) {
        QVector<double> list;
        for (const IntervalItem *i : ride->intervals()) {
            double total = 0;
            int n = 0;
            for (int j=0; j<x.count(); j++) if (secs[j] >= i->start && secs[j] <= i->stop) { total += first ? x[j] : y[j]; n++; }
            if (n) list << total / n;
        }
        return list;
    };
    check("velocity of each interval", series(2).xseries, averages(true));
    check("force of each interval", series(2).yseries, averages(false));
    results.check("each has a color", series(2).pointcolors.count() == series(2).xseries.count());
    chart.grab().save(out.filePath("pfpv-gear.png"));
    QFile made(out.filePath("pfpv.json")); // to be timed
    if (made.open(QFile::WriteOnly)) made.write(chart.settings().toUtf8());

    {
        // pointing at one says what both are, and that is all there is in the legend
        const Engine engine = engines(&chart).value(0);
        const ChartEngine::ChartScene &s = *engine.scene();
        QString id;
        int named = 0;
        for (const ChartEngine::SeriesSpec &one : s.spec().series) if (one.legend) { id = one.id; named++; }
        EngineMouse mouse(engine);
        mouse.move(s.position(id, x.count() / 2));
        const auto pick = s.picked();
        results.check("the legend has the force of a point", named == 1 && series(0).name == "Pedal Force" && pick.series == id && std::abs(s.readout(id).toDouble() - y.value(pick.sample)) < 1,
                      QString("%1 named, %2 for %3").arg(named).arg(s.readout(id)).arg(y.value(pick.sample)));
        settle(50);
        chart.grab().save(out.filePath("pfpv-hover.png"));
    }

    with("$by", 2);
    check("colors by power zone", series(0).pointcolors, zoned);
    chart.grab().save(out.filePath("pfpv-zone.png"));
    with("$by", 0);
    results.check("no colors", series(0).pointcolors.isEmpty() && series(0).xseries.count() == x.count());

    // called something else, which curve() must not mind
    QJsonObject all = QJsonDocument::fromJson(chart.settings().toUtf8()).object();
    QJsonArray curves = all["SERIES"].toArray();
    QJsonObject first = curves[0].toObject();
    first["name"] = QString::fromUtf8("Points d\u2019appui");
    curves[0] = first;
    all["SERIES"] = curves;
    chart.applySettings(QJsonDocument(all).toJson());
    settle(50);
    results.check("the points may be renamed", series(0).name != "Pedal Force" && said() == corners, series(0).name + ": " + said().join(" "));

    // two selected, with the others and without
    QVector<IntervalItem*> two;
    for (IntervalItem *i : ride->intervals()) if (i->stop - i->start > 60 && two.count() < 2 && i->stop - i->start < 1800) two << i;
    QVector<double> sx, sy;
    for (IntervalItem *i : two) {
        i->selected = true;
        for (int j=0; j<x.count(); j++) if (secs[j] >= i->start && secs[j] < i->stop) { sx << x[j]; sy << y[j]; }
    }
    context->notifyIntervalSelected();
    settle(50);
    check("velocity of those selected", series(1).xseries, sx);
    check("force of those selected", series(1).yseries, sy);
    results.check("each point has a color", series(1).pointcolors.count() == sx.count());
    results.check("the rest are there too", series(0).xseries.count() == x.count());
    chart.grab().save(out.filePath("pfpv-selected.png"));
    with("$others", 0);
    results.check("or not", series(0).xseries.isEmpty() && series(1).xseries.count() == sx.count() && series(2).xseries.count() == averages(true).count());
    results.check("which does not change the quadrants", said() == corners, said().join(" "));
    chart.grab().save(out.filePath("pfpv-only.png"));
    for (IntervalItem *i : two) i->selected = false;
    context->notifyIntervalSelected();
    settle(50);
    results.check("nothing is left of those selected", series(1).pointcolors.isEmpty());
    results.check("and all come back", series(0).xseries.count() == x.count() && series(1).xseries.isEmpty());

    // one without power has nothing to draw. They all have it, so this is only for now and not saved
    for (RideItem *other : context->athlete->rideCache->rides()) {
        if (other == ride || !other->ride()) continue;
        for (RideFilePoint *p : other->ride()->dataPoints()) p->watts = 0;
        chart.setRide(other);
        settle(50);
        results.check("nothing without power", series(0).xseries.isEmpty() && series(1).xseries.isEmpty() && series(2).xseries.isEmpty() && said().isEmpty(),
                      QString("%1: %2 %3 %4 %5").arg(other->fileName).arg(series(0).xseries.count()).arg(series(1).xseries.count()).arg(series(2).xseries.count()).arg(said().join(" ")));
        chart.setRide(ride);
        other->close();
        break;
    }
}

} // namespace

#endif
