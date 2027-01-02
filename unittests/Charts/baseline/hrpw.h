// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_hrpw_h
#define GC_baseline_hrpw_h

// Heart rate v power, as a kind of User Chart: it says and draws what the old chart did (see was.h), and what is worked
// out from the ride itself. Included by baseline.cpp, after scatter.h.

namespace {

void testHrPw(Context *context, RideItem *ride, Results &results)
{
    const auto open = [&](const QList<QStringList> &saved) { return openSaved(context, 20, saved); };
    const auto old = [](const char *shade, const char *join) {
        return QList<QStringList> { { "title", "QString", "Old" }, { "shadeZones", "bool", shade }, { "joinLine", "int", join }, { "fullplot", "int", "0" } };
    };
    const auto is = [](GcChartWindow *chart) {
        const QJsonObject all = QJsonDocument::fromJson(chart->property("settings").toString().toUtf8()).object(), v = all["values"].toObject();
        return QString("%1 by %2 join %3").arg(all["kind"].toString().trimmed()).arg(v["$by"].toDouble(1)).arg(v["$join"].toDouble(0));
    };
    const struct { const char *what; QList<QStringList> saved; QString want; } conversions[] = {
        { "as from the menu", {}, "hrpw by 2 join 0" }, { "as we ship it", old("0", "0"), "hrpw by 1 join 0" }, { "with zones, and joined", old("1", "2"), "hrpw by 2 join 1" } };
    for (const auto &one : conversions) {
        const auto chart = open(one.saved);
        results.check(qPrintable(QString("the old chart, %1").arg(one.what)), chart->type() == GcWindowTypes::UserAnalysis && is(chart.get()) == one.want && (one.saved.isEmpty() || chart->title() == "Old"), is(chart.get()));
        QStringList names;
        for (const ChartProperty &p : ChartProperty::read(chart.get())) names << p.name;
        results.check("is saved as any User Chart", names.contains("settings") && !names.contains("joinLine"), names.join(" "));
    }

    std::unique_ptr<GcChartWindow> holds;
    UserChart *chart = NULL;
    const auto draw = [&](const QList<QStringList> &saved, const QHash<QString, double> &values = {}) {
        holds = open(saved);
        holds->resize(700, 450);
        if (!values.isEmpty()) {
            QJsonObject all = QJsonDocument::fromJson(holds->property("settings").toString().toUtf8()).object(), v = all["values"].toObject();
            for (auto i = values.begin(); i != values.end(); ++i) v[i.key()] = i.value();
            all["values"] = v;
            holds->setProperty("settings", QString::fromUtf8(QJsonDocument(all).toJson()));
        }
        holds->show();
        chart = holds->findChild<UserChart*>();
        chart->setRide(ride);
        settle(50);
    };
    const auto series = [&](int i) { return (chart->*get(UserChartSeries())).value(i); };
    const auto said = [&]() {
        QStringList all;
        for (const GenericAnnotationInfo &a : series(2).annotations) if (a.type == GenericAnnotationInfo::Label) all << a.labels.join(" ").simplified();
        return all.join(" | ");
    };
    const auto lines = [&](GenericAnnotationInfo::AnnotationType type) { for (const GenericAnnotationInfo &a : series(2).annotations) if (a.type == type) return a.value; return -1.0; };

    draw(old("0", "0"));
    chart->grab().save(out.filePath("hrpw-shipped.png"));
    const QVector<double> text = wasNumbers(was("hrpw fit")), averages = wasNumbers(was("hrpw averages")), line = wasNumbers(was("hrpw line")); // slope, intercept, R, delay, power at 150 bpm
    const QString want = QString("%1 x + %2 R %3").arg(text.value(0)).arg(text.value(1)).arg(text.value(2));
    results.check("the best fit is the same", said().startsWith(want), said() + ", and it was " + was("hrpw text").toString());
    results.check("with the same delay, and power at 150 bpm", said().contains(QString(" %1 s ").arg(text.value(3))) && said().contains(QString(" %1 W").arg(text.value(4))), said());
    results.check("the averages are the same", std::abs(lines(GenericAnnotationInfo::VLine) - averages.value(0)) < 0.05 && std::abs(lines(GenericAnnotationInfo::HLine) - averages.value(1)) < 0.05,
                  QString("%1 and %2, %3 and %4").arg(lines(GenericAnnotationInfo::VLine)).arg(averages.value(0)).arg(lines(GenericAnnotationInfo::HLine)).arg(averages.value(1)));
    {
        const GenericSeriesInfo fit = series(2);
        const double a = line.value(1), b = (line.value(3) - a) / 500;
        double off = fit.xseries.count() == 2 ? 0 : 1e99;
        for (int i=0; i<fit.xseries.count(); i++) off = qMax(off, std::abs(a + b*fit.xseries[i] - fit.yseries[i]));
        results.check("and its line", off < 0.05, QString::number(off));

        const GenericSeriesInfo dots = series(3);
        // each point that the old one drew is there, in the same order. It drew the last of each color again with the next
        const QVector<double> points = wasNumbers(was("hrpw points"));
        int found = 0, wanted = 0, at = 0;
        for (int i=0; i+1<points.count(); i+=2) {
            if (i && points[i] == points[i-2] && points[i+1] == points[i-1]) continue;
            wanted++;
            int next = at;
            while (next < dots.xseries.count() && (std::abs(dots.xseries[next] - points[i]) > 1e-5 || std::abs(dots.yseries[next] - points[i+1]) > 1e-5)) next++;
            if (next == dots.xseries.count()) continue;
            found++;
            at = next + 1;
        }
        results.check("the points are the same", wanted > 600 && found == wanted && dots.xseries.count() < wanted + 40, QString("%1 of %2, and now %3").arg(found).arg(wanted).arg(dots.xseries.count()));
        results.check("in as many colors", QSet<double>(dots.pointcolors.begin(), dots.pointcolors.end()).count() == 36, QString::number(QSet<double>(dots.pointcolors.begin(), dots.pointcolors.end()).count()));
    }
    {
        // pointing at one says what both are, and that is all there is in the legend
        const Engine engine = engines(holds.get()).value(0);
        const ChartEngine::ChartScene &s = *engine.scene();
        QString id;
        int named = 0;
        for (const ChartEngine::SeriesSpec &one : s.spec().series) if (one.legend) { id = one.id; named++; }
        EngineMouse mouse(engine);
        const int at = series(3).xseries.count() / 2;
        mouse.move(s.position(id, at));
        const auto pick = s.picked();
        results.check("the legend has the heart rate and power of a point", named == 1 && series(3).name == "Heart Rate" && pick.series == id && std::abs(s.readout(id).toDouble() - series(3).yseries.value(pick.sample)) < 1,
                      QString("%1 named, %2 for %3").arg(named).arg(s.readout(id)).arg(series(3).yseries.value(pick.sample)));
        settle(50);
        chart->grab().save(out.filePath("hrpw-hover.png"));
    }
    // each bin, at the middle of its step
    const auto height = [](const QVector<double> &along, const QVector<double> &up, double at, double none) {
        for (int i=1; i<along.count(); i++) if (along[i-1] < at && along[i] > at) return up[i];
        return none;
    };
    double off = 0;
    int bins = 0;
    const QVector<double> watts = wasNumbers(was("hrpw power")), beats = wasNumbers(was("hrpw heart rate")); // x and y in turn
    for (int i=1; i+1<watts.count()/2; i++) {
        const QPointF p(watts[i*2], watts[i*2+1]);
        off = qMax(off, std::abs(height(series(1).xseries, series(1).yseries, p.x()+5, 50) - p.y()));
        bins += p.y() > 50;
    }
    results.check("the time at each power is the same", bins > 5 && off < 0.5, QString("%1 bins, off by %2").arg(bins).arg(off));
    off = bins = 0;
    for (int i=25; i+1<beats.count()/2; i++) {
        const QPointF p(beats[i*2], beats[i*2+1]);
        off = qMax(off, std::abs(height(series(0).yseries, series(0).xseries, p.y()+1, 0) - p.x()));
        bins += p.x() > 0;
    }
    results.check("the time at each heart rate is the same", bins > 5 && off < 0.5, QString("%1 bins, off by %2").arg(bins).arg(off));

    // options
    draw(old("1", "2"));
    chart->grab().save(out.filePath("hrpw-zones.png"));
    const Zones *zones = context->athlete->zones(ride->sport);
    const int range = zones ? zones->whichRange(ride->dateTime.date()) : -1;
    QMap<double, QSet<int>> shades;
    for (int i=0; range >= 0 && i<series(3).xseries.count(); i++) shades[series(3).pointcolors.value(i)] << zones->whichZone(range, series(3).xseries[i]);
    bool one = shades.count() > 1;
    for (const QSet<int> &in : shades) one &= in.count() == 1;
    results.check("by power zone, each has a color", one, QString::number(shades.count()));
    results.check("the points are joined", series(4).xseries == series(3).xseries && series(4).yseries == series(3).yseries && !series(4).xseries.isEmpty());
    draw(old("0", "0"), { { "$delay", 30 }, { "$smooth", 60 }, { "$by", 0 } });
    results.check("or not, with no colors, and a delay of its own", series(4).xseries.isEmpty() && series(3).pointcolors.isEmpty() && said().contains(" 30 s"), said());
    // of the ride itself
    {
        const QVector<RideFilePoint*> &p = ride->ride()->dataPoints();
        QVector<double> x, y;
        for (int i=60; i<p.count(); i++) {
            double w = 0, h = 0;
            for (int j=i-60; j<=i; j++) { w += p[j]->watts; h += p[j]->hr; }
            if (h/61 >= 50 && w/61 >= 50 && w/61 < 500) { x << w/61; y << h/61; }
        }
        double most = 0;
        const GenericSeriesInfo dots = series(3);
        // the last ends where the original did, so allow for one
        for (int i=0; i<dots.xseries.count(); i++) most = qMax(most, qMax(std::abs(dots.xseries[i] - x.value(i*10)), std::abs(dots.yseries[i] - y.value(i*10))));
        results.check("smooth by a minute, as from the ride", dots.xseries.count() > 100 && std::abs(dots.xseries.count() - x.count()/10) <= 1 && most < 1e-6, QString("%1 of %2, off by %3").arg(dots.xseries.count()).arg(x.count()/10).arg(most));
    }

    {
        QElapsedTimer timer;
        timer.start();
        for (int i=0; i<10; i++) { chart->setStale(); chart->refresh(); }
        const double each = timer.nsecsElapsed() / 1e7;
        results.check("it is drawn in little time", each < 20, QString("%1 ms, of %2 samples").arg(each).arg(ride->ride()->dataPoints().count()));
    }

    // with a time of no power, and a stop that was not recorded
    {
        const QVector<RideFilePoint*> &p = ride->ride()->dataPoints();
        QVector<double> watts, secs, hr;
        for (const RideFilePoint *one : p) { watts << one->watts; secs << one->secs; hr << one->hr; }
        for (int i=0; i<p.count(); i++) {
            if (i >= 600 && i < 1200) p[i]->watts = 0;
            if (i >= 2000) p[i]->secs += 1200;
        }
        draw(old("0", "0"), { { "$delay", 30 }, { "$smooth", 60 }, { "$by", 0 } });
        QVector<double> x, y;
        int coasting = 0;
        for (int i=0; i<p.count(); i++) {
            if (p[i]->secs < 60) continue;
            double w = 0, h = 0;
            int n = 0;
            for (int j=i; j>=0 && p[j]->secs >= p[i]->secs - 60; j--) { w += p[j]->watts; h += p[j]->hr; n++; }
            if (h/n >= 50 && w/n < 50) coasting++;
            if (h/n >= 50 && w/n >= 50 && w/n < 500) { x << w/n; y << h/n; }
        }
        double most = 0;
        const GenericSeriesInfo dots = series(3);
        for (int i=0; i<dots.xseries.count(); i++) most = qMax(most, qMax(std::abs(dots.xseries[i] - x.value(i*10)), std::abs(dots.yseries[i] - y.value(i*10))));
        results.check("nothing under 50 watts, and nothing from before a gap", coasting > 400 && dots.xseries.count() > 100 && std::abs(dots.xseries.count() - x.count()/10) <= 1 && most < 1e-6,
                      QString("%1 of %2, %3 left out, off by %4").arg(dots.xseries.count()).arg(x.count()/10).arg(coasting).arg(most));

        // heart rate that goes down as power goes up has no delay, and its R is below zero
        for (int i=0; i<p.count(); i++) { p[i]->secs = secs[i]; p[i]->watts = 200 + 100*std::sin(i/200.0); p[i]->hr = 200 - p[i]->watts/4; }
        draw(old("0", "0"), { { "$by", 0 } });
        results.check("a line that goes down", said().contains("R -1 ") && said().contains(" 0 s"), said());
        for (int i=0; i<p.count(); i++) { p[i]->watts = watts[i]; p[i]->secs = secs[i]; p[i]->hr = hr[i]; }
    }

    // a ride without heart rate has nothing, and no errors
    QVector<double> kept;
    for (RideFilePoint *p : ride->ride()->dataPoints()) { kept << p->hr; p->hr = 0; }
    draw(old("0", "2"));
    int drawn = 0;
    for (int i=0; i<5; i++) drawn += series(i).xseries.count() + series(i).annotations.count();
    results.check("nothing without heart rate", drawn == 0, QString::number(drawn));
    for (int i=0; i<kept.count(); i++) ride->ride()->dataPoints()[i]->hr = kept[i];
}

} // namespace

#endif
