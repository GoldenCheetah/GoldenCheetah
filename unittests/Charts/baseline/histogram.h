// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_histogram_h
#define GC_baseline_histogram_h

// Histogram, as a kind of User Chart: every bin is what the old chart had (see was.h), and what it did not do right is
// worked out from the ride itself. Included by baseline.cpp, after hrpw.h.

namespace {

void testHistogram(Context *context, RideItem *ride, Results &results)
{
    const auto open = [&](const QList<QStringList> &saved) {
        std::unique_ptr<GcChartWindow> chart(GcWindowRegistry::newGcWindow(static_cast<GcWinID>(6), context));
        for (const QStringList &p : saved) ChartProperty::write(chart.get(), p[0], p[1], p[2]);
        return chart;
    };
    struct Old { int series; double bin; bool percent = false, zeros = false, zoned = false, log = false, shade = true, limits = true, three = false; };
    const auto old = [](const Old &o) {
        const auto n = [](double v) { return QString::number(v); };
        return QList<QStringList> { { "title", "QString", "Old" }, { "series", "int", n(o.series) }, { "percent", "int", n(o.percent) }, { "logY", "bool", n(o.log) }, { "zeroes", "bool", n(o.zeros) },
                                    { "shade", "bool", n(o.shade) }, { "zoned", "bool", n(o.zoned) }, { "cpZoned", "bool", n(o.three) }, { "zoneLimited", "bool", n(o.limits) }, { "bin", "double", n(o.bin) } };
    };
    const auto is = [](GcChartWindow *chart) {
        const QJsonObject all = QJsonDocument::fromJson(chart->property("settings").toString().toUtf8()).object(), v = all["values"].toObject();
        bool log = false;
        for (const QJsonValue &axis : all["AXES"].toArray()) log |= axis.toObject()["log"].toBool();
        const QString kind = all["kind"].toString().trimmed();
        return QString("%1 %2 of %3 by %4 show %5 zeros %6 shade %7%8").arg(kind).arg(all["type"].toInt()).arg(kind == "zones" ? QString::number(v["$of"].toDouble()) : v["$series"].toString().trimmed()).arg(v["$bin"].toDouble())
               .arg(v["$show"].toDouble()).arg(v["$zeros"].toDouble()).arg(v["$shade"].toDouble()).arg(log ? " log" : "");
    };
    const struct { const char *what; QList<QStringList> saved; QString want; } conversions[] = {
        { "as from the menu", {}, "histogram 1 of POWER by 5 show 0 zeros 1 shade 1" },
        { "speed as we ship it", old({ 3, 0.1 }), "histogram 1 of SPEED by 0.1 show 0 zeros 0 shade 1" },
        { "watts per kg, in percent", old({ 1, 0.05, true, true }), "histogram 1 of WATTSKG by 0.05 show 1 zeros 1 shade 1" },
        { "on a log scale", old({ 2, 1, false, false, false, true }), "histogram 1 of HEARTRATE by 1 show 0 zeros 0 shade 1 log" },
        { "in zones", old({ 2, 1, true, true, true }), "zones 3 of 1 by 0 show 1 zeros 1 shade 0" },
        { "of W'bal, in zones", old({ 9, 1, false, true, true }), "zones 3 of 3 by 0 show 0 zeros 1 shade 0" },
        { "in zones, with a log scale for when it is not", old({ 0, 1, false, true, true, true }), "zones 3 of 0 by 0 show 0 zeros 1 shade 0" },
        { "of cadence, which has no zones", old({ 4, 1, false, true, true }), "histogram 1 of CADENCE by 1 show 0 zeros 1 shade 1" } };
    for (const auto &one : conversions) {
        const auto chart = open(one.saved);
        results.check(qPrintable(QString("the old chart, %1").arg(one.what)), chart->type() == GcWindowTypes::UserAnalysis && is(chart.get()) == one.want && (one.saved.isEmpty() || chart->title() == "Old"), is(chart.get()));
        QStringList names;
        for (const ChartProperty &p : ChartProperty::read(chart.get())) names << p.name;
        results.check("is saved as any User Chart", names.contains("settings") && !names.contains("bin"), names.join(" "));
    }

    std::unique_ptr<GcChartWindow> holds;
    UserChart *chart = NULL;
    const auto draw = [&](const Old &o) {
        holds = open(old(o));
        holds->resize(700, 450);
        holds->show();
        chart = holds->findChild<UserChart*>();
        chart->setRide(ride);
        settle(50);
    };
    const auto series = [&](int i) { return (chart->*get(UserChartSeries())).value(i); };

    typedef QMap<int, double> Bins;
    const auto apart = [](const Bins &a, const Bins &b) {
        double most = a.isEmpty() ? 1e99 : 0;
        for (auto i = a.begin(); i != a.end(); ++i) most = qMax(most, std::abs(i.value() - b.value(i.key())));
        for (auto i = b.begin(); i != b.end(); ++i) if (!a.contains(i.key())) most = qMax(most, i.value());
        return most;
    };
    const auto binsOf = [&](int i, double width) {
        Bins bins;
        const GenericSeriesInfo s = series(i);
        for (int j=0; j<s.xseries.count(); j++) if (s.yseries.value(j) > 1e-6) bins.insert(qRound(s.xseries[j]/width), s.yseries.value(j));
        return bins;
    };
    const auto kept = [](const Old &o) {
        return wasBins(QString("histogram %1 %2 %3 %4 %5%6").arg(o.series).arg(o.bin).arg(o.percent).arg(o.zeros).arg(o.zoned).arg(GlobalContext::context()->useMetricUnits ? "" : " imperial"));
    };
    const struct { const char *what; Old chart; RideFile::SeriesType type; } both[] = {
        { "power by 3", { 0, 3 }, RideFile::watts }, { "power by 1, with zeros", { 0, 1, false, true }, RideFile::watts },
        { "watts per kg by 0.05, in percent", { 1, 0.05, true }, RideFile::wattsKg }, { "heart rate by 1", { 2, 1 }, RideFile::hr },
        { "speed by 0.1", { 3, 0.1 }, RideFile::kph }, { "speed by 0.5, with zeros and in percent", { 3, 0.5, true, true }, RideFile::kph },
        { "cadence by 1", { 4, 1 }, RideFile::cad }, { "gear ratio by 0.05", { 7, 0.05 }, RideFile::gear }, { "W'bal by 1", { 9, 1, false, true }, RideFile::wbal } };
    for (const auto &one : both) {
        const Bins before = kept(one.chart);
        draw(one.chart);
        const Bins now = binsOf(0, one.chart.bin);
        results.check(qPrintable(QString("old and new, %1").arg(one.what)), before.count() > 3 && apart(before, now) < 1e-4, QString("%1 and %2 bins, off by %3").arg(before.count()).arg(now.count()).arg(apart(before, now)));
        chart->grab().save(out.filePath(QString("histogram-%1.png").arg(RideFile::symbolForSeries(one.type))));
    }
    QFile made(out.filePath("histogram.json")); // to be timed
    draw({ 0, 3 });
    if (made.open(QFile::WriteOnly)) made.write(chart->settings().toUtf8());

    // it says what it is, and is drawn in steps over the zones
    results.check("it says what it is", series(0).name == "Power" && series(0).xname == "Power (watts)" && series(0).yname == "Minutes" && series(0).draw == GC_CHART_STEPS, series(0).name + ", " + series(0).xname + ", " + series(0).yname);
    const Zones *zones = context->athlete->zones(ride->sport);
    const int range = zones ? zones->whichRange(ride->dateTime.date()) : -1;
    const auto starts = [&]() { for (const GenericAnnotationInfo &a : series(0).annotations) if (a.type == GenericAnnotationInfo::VBands) return a.starts; return QVector<double>(); };
    const auto shaded = [&]() { return engines(holds.get()).value(0).scene()->spec().bands.count(); };
    QVector<double> lows;
    if (range >= 0) for (int low : zones->getZoneLows(range)) lows << low;
    results.check("the zones are shaded where they are", lows.count() > 3 && starts() == lows && shaded() == lows.count(), QString("%1 of %2, %3 drawn").arg(starts().count()).arg(lows.count()).arg(shaded()));
    draw({ 1, 0.05 });
    results.check("and for watts per kg", starts().count() == lows.count() && std::abs(starts().value(2) - lows.value(2)/ride->ride()->getWeight()) < 1e-6, QString::number(starts().value(2)));
    draw({ 4, 1 });
    results.check("but not for what has none", starts().isEmpty() && shaded() == 0);
    draw({ 3, 0.1 });
    results.check("or speed, unless there is a pace", ride->isRun || ride->isSwim ? starts().count() > 3 : starts().isEmpty());
    draw({ 0, 3, false, false, false, false, false });
    results.check("or when it is not to be", starts().isEmpty());

    // the time under the mouse is that of the bin it is in, to its end
    draw({ 0, 10 });
    {
        const Engine engine = engines(holds.get()).value(0);
        const ChartEngine::ChartScene &s = *engine.scene();
        const QString id = s.spec().series.value(0).id;
        EngineMouse mouse(engine);
        const int at = series(0).xseries.count() / 3;
        const QPointF a = s.position(id, at), b = s.position(id, at+1);
        mouse.move(QPointF(a.x() + (b.x()-a.x())*0.9, s.plot().center().y()));
        results.check("pointing near the end of a bin says what is in it", std::abs(s.readout(id).toDouble() - series(0).yseries.value(at)) < 0.01, s.readout(id) + " and " + QString::number(series(0).yseries.value(at)));
        settle(50);
        chart->grab().save(out.filePath("histogram-hover.png"));
    }

    // intervals, which the old chart meant to draw
    QVector<IntervalItem*> two;
    for (IntervalItem *i : ride->intervals()) if (i->stop - i->start > 60 && two.count() < 2 && i->stop - i->start < 1800) two << i;
    const Bins whole = binsOf(0, 10);
    results.check("nothing for intervals when none are selected", series(1).xseries.isEmpty());
    for (IntervalItem *i : two) i->selected = true;
    context->notifyIntervalSelected();
    settle(50);
    Bins mine;
    for (const RideFilePoint *p : ride->ride()->dataPoints()) {
        bool in = false;
        for (IntervalItem *i : two) in |= p->secs >= i->start && p->secs < i->stop;
        if (in && int(p->watts)) mine[int(p->watts)/10] += ride->ride()->recIntSecs()/60;
    }
    results.check("the time in two that are selected", two.count() == 2 && apart(mine, binsOf(1, 10)) < 1e-6, QString("%1 and %2 bins, off by %3").arg(mine.count()).arg(binsOf(1, 10).count()).arg(apart(mine, binsOf(1, 10))));
    results.check("over that of the whole ride", apart(whole, binsOf(0, 10)) < 1e-9);
    chart->grab().save(out.filePath("histogram-selected.png"));
    for (IntervalItem *i : two) i->selected = false;
    context->notifyIntervalSelected();

    // in miles, each sample is converted before it is counted
    GlobalContext::context()->useMetricUnits = false;
    const Bins miles = kept({ 3, 1 });
    draw({ 3, 1 });
    results.check("speed in miles per hour", apart(miles, binsOf(0, 1)) < 1e-4 && series(0).xname == "Speed (mph)", QString("off by %1, %2").arg(apart(miles, binsOf(0, 1))).arg(series(0).xname));
    GlobalContext::context()->useMetricUnits = true;

    // time in zones
    const auto places = [&]() { return engines(holds.get()).value(0).scene()->spec().axes.value(0).categories; };
    const struct { const char *what; Old chart; RideFile::SeriesType type; } zoned[] = {
        { "power", { 0, 1, false, true, true }, RideFile::watts }, { "power, without zeros", { 0, 1, false, false, true }, RideFile::watts }, { "power, in percent", { 0, 1, true, true, true }, RideFile::watts },
        { "heart rate", { 2, 1, false, true, true }, RideFile::hr }, { "W'bal", { 9, 1, false, true, true }, RideFile::wbal } };
    for (const auto &one : zoned) {
        const Bins before = kept(one.chart);
        draw(one.chart);
        Bins now;
        QStringList show;
        for (int i=0; i<series(0).yseries.count(); i++) if (series(0).yseries[i] > 0) now.insert(i, series(0).yseries[i]);
        for (double v : before) show << QString::number(v);
        for (double v : now) show << "now " + QString::number(v);
        // the old one had 4 columns for W'bal, in seconds times minutes
        results.check(qPrintable(QString("the time in zones of %1").arg(one.what)), before.count() > 1 && apart(before, now) < 0.06, show.join(" "));
        chart->grab().save(out.filePath(QString("histogram-zones-%1.png").arg(RideFile::symbolForSeries(one.type))));
    }
    results.check("with their names and limits", places().value(0) == "W1 0-25%" && places().count() == 4, places().join(", "));
    results.check("and the time over each", engines(holds.get()).value(0).scene()->spec().series.value(0).values);
    {
        Old names { 9, 1, false, true, true };
        names.limits = false;
        draw(names);
        Old polarized { 0, 1, true, true, true };
        polarized.three = true;
        draw(polarized);
        double sum = 0;
        for (double y : series(0).yseries) sum += y;
        results.check("polarized, in three", places() == QStringList({ "I", "II", "III" }) && std::abs(sum - 100) < 0.2, places().join(", ") + QString(", %1 in all").arg(sum));
        draw(names);
        results.check("or only their names", places().value(0) == "W1" && places().count() == 4, places().join(", "));
    }
    {
        // it is not a run or a swim, so there is no pace and it is the time at each speed
        draw({ 3, 1, false, true, true });
        double all = 0, least = 0, first = 0;
        for (const RideFilePoint *p : ride->ride()->dataPoints()) if (p->kph >= 0) { all += 1/60.0; least += p->kph == 0 ? 1/60.0 : 0; first += p->kph < 5 ? 1/60.0 : 0; }
        const QVector<double> now = series(0).yseries;
        results.check("speed in zones, of a ride, is the time at each speed", now.count() > 3 && places().value(1) == "5" && std::abs(std::accumulate(now.begin(), now.end(), 0.0) - all) < 0.06*now.count() && std::abs(now.value(0) - first) < 0.06,
                      QString("%1 and %2 minutes, %3").arg(std::accumulate(now.begin(), now.end(), 0.0)).arg(all).arg(places().join(" ")));
        draw({ 3, 1, false, false, true });
        results.check("without zeros too", std::abs(series(0).yseries.value(0) - (first - least)) < 0.06, QString("%1 of %2").arg(series(0).yseries.value(0)).arg(first - least));

        // what it was converted with stays when something else about how it looks is changed
        draw({ 0, 1, false, true, true });
        const auto saved = [&](const char *name) { return QJsonDocument::fromJson(chart->settings().toUtf8()).object()[name].toVariant().toString(); };
        const QString before = saved("type"), moves = saved("animate");
        for (QCheckBox *box : chart->settingsTool()->findChildren<QCheckBox*>()) if (box->text() == UserChartSettings::tr("Animate")) box->toggle();
        results.check("a change of its layout leaves the type as it is", before.toInt() == GC_CHART_BAR && saved("type") == before && saved("animate") != moves, before + " and " + saved("type"));
    }
    draw({ 0, 3, false, false, false, true });
    chart->grab().save(out.filePath("histogram-log.png"));
    results.check("a log scale", engines(holds.get()).value(0).scene()->spec().axes.value(1).log);

    // data the ride has not got
    draw({ 8, 1 });
    results.check("nothing without the data", series(0).xseries.isEmpty() && series(1).xseries.isEmpty(), QString::number(series(0).xseries.count()));
}

}
#endif
