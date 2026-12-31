// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_shipped_h
#define GC_baseline_shipped_h

// The User Charts in our layouts that were web charts in Python: what they show is worked out again here, as those scripts did it.
// With the athlete of mixed.py, which has swims and measures. Included by baseline.cpp, after mixed.h

#include <QXmlStreamReader>

namespace {

// a chart of a layout we ship, as it is saved there
std::unique_ptr<GcChartWindow> openShipped(Context *context, const QString &view, const QString &title)
{
    QXmlStreamReader xml(textOf(qEnvironmentVariable("GC_BASELINE_REPO") + "/src/Resources/xml/" + view + "-perspectives.xml"));
    int id = 0;
    QList<QStringList> saved;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QLatin1String("chart")) { id = xml.attributes().value("title") == title ? xml.attributes().value("id").toInt() : 0; }
        if (xml.isStartElement() && xml.name() == QLatin1String("property") && id) saved << QStringList { xml.attributes().value("name").toString(), xml.attributes().value("type").toString(), xml.attributes().value("value").toString() };
        if (xml.isEndElement() && xml.name() == QLatin1String("chart") && id) return openSaved(context, id, saved);
    }
    return nullptr;
}

void testShipped(Context *context, RideItem *)
{
    const auto check = [](const QString &what, bool ok, const QString &got = QString()) { results.check(qPrintable(what), ok, got); };
    const auto near_ = [](double a, double b) { return std::abs(a - b) <= 1e-6 * qMax(1.0, std::abs(b)); };
    struct Points { QVector<double> x, y; bool found = false; };
    const auto open = [&](const QString &view, const QString &title, std::function<void(GcChartWindow*)> give) {
        std::unique_ptr<GcChartWindow> w = openShipped(context, view, title);
        if (!w) return w;
        w->resize(900, 600);
        w->show();
        give(w.get());
        settle(400);
        const QString file = out.filePath("shipped-" + QString(title).replace(" ", "-") + ".png");
        if (!QFile::exists(file)) w->grab().save(file); // not of what has nothing to show
        if (UserChart *chart = w->findChild<UserChart*>())
            for (const GenericSeriesInfo &s : chart->*get(UserChartSeries())) if (s.user1) {
                const QStringList errors = static_cast<UserChartData*>(s.user1)->program->getErrors();
                check(title + ", " + s.name + " has no errors", errors.isEmpty(), errors.join("; "));
            }
        return w;
    };
    const auto of = [&](const std::unique_ptr<GcChartWindow> &w, const QString &name) {
        Points p;
        if (UserChart *chart = w ? w->findChild<UserChart*>() : NULL) for (const GenericSeriesInfo &s : chart->*get(UserChartSeries())) if (s.name.trimmed() == name) { p.x = s.xseries; p.y = s.yseries; p.found = true; }
        return p;
    };
    const auto differ = [&](const Points &got, const QVector<double> &x, const QVector<double> &y) {
        if (!got.found) return QString("there is no such series");
        if (got.x.count() != x.count() || got.y.count() != y.count()) return QString("%1 and %2 points, and not %3").arg(got.x.count()).arg(got.y.count()).arg(x.count());
        for (int i=0; i<x.count(); i++) if (!near_(got.x[i], x[i]) || !near_(got.y[i], y[i])) return QString("at %1: %2 %3, and not %4 %5").arg(i).arg(got.x[i]).arg(got.y[i]).arg(x[i]).arg(y[i]);
        return QString();
    };
    const DateRange winter(QDate(2025,12,3), QDate(2026,2,10), "Winter");
    const auto dates = [&](GcChartWindow *w) { w->setProperty("dateRange", QVariant::fromValue<DateRange>(winter)); };

    // Tri Mix
    {
        results.chart = "shipped Tri Mix";
        // one of the runs has the file name of a bike ride that was planned, and is not to be counted as both
        const auto w = open("home", "Tri Mix", dates);
        check("it is there, and is a User Chart", w && w->findChild<UserChart*>());
        for (const char *sport : { "Swim", "Bike", "Run" }) {
            double count = 0, time = 0, distance = 0;
            for (RideItem *item : context->athlete->rideCache->rides()) if (!item->planned && winter.pass(item->dateTime.date()) && (*sport == 'S' ? item->isSwim : *sport == 'R' ? item->isRun : item->isBike)) { count++; time += item->getForSymbol("workout_time") / 3600; distance += item->getForSymbol("total_distance"); }
            const Points p = of(w, sport);
            check(QString("%1 has its activities, time and distance").arg(sport), count > 5 && p.y.count() == 3 && near_(p.y[0], count) && near_(p.y[1], time) && near_(p.y[2], distance),
                  QString("%1 %2 %3, and not %4 %5 %6").arg(p.y.value(0)).arg(p.y.value(1)).arg(p.y.value(2)).arg(count).arg(time).arg(distance));
        }
    }

    // HRV Trends
    {
        results.chart = "shipped HRV Trends";
        const QDate earliest(1900,1,1);
        const Measures *measures = context->athlete->measures;
        const int group = measures->getGroupSymbols().indexOf("Hrv"), field = measures->getFieldSymbols(group).indexOf("RECOVERY_POINTS");
        QVector<double> day, value;
        for (const QDate &d : context->athlete->measures->getGroup(group)->getReadingDates(measures->getStartDate(group), qMin(measures->getEndDate(group), winter.to))) {
            const double v = measures->getFieldValue(group, d, field, true);
            if (v != 0) { day << earliest.daysTo(d); value << v; }
        }
        // over the last readings, as pandas does it
        const auto rolling = [&](int days, int least, double spreads, QVector<double> &x, QVector<double> &y) {
            for (int i=least-1; i<value.count(); i++) {
                if (day[i] < earliest.daysTo(winter.from)) continue;
                const QVector<double> part = value.mid(qMax(0, i+1-days), qMin(days, i+1));
                const double mean = std::accumulate(part.begin(), part.end(), 0.0) / part.count();
                double squares = 0;
                for (double v : part) squares += (v - mean) * (v - mean);
                x << day[i];
                y << mean + spreads * std::sqrt(squares / (part.count() - 1));
            }
        };
        const auto w = open("home", "HRV Trends", dates);
        check("it is there, and is a User Chart", w && w->findChild<UserChart*>());
        const struct { const char *name; int days, least; double spreads; } lines[] = { { "Highest normal", 60, 20, 0.75 }, { "Lowest normal", 60, 20, -0.75 }, { "Last 7", 7, 4, 0 }, { "Reading", 1, 1, 0 } };
        for (const auto &l : lines) {
            QVector<double> x, y;
            if (l.days > 1) rolling(l.days, l.least, l.spreads, x, y);
            else for (int i=0; i<value.count(); i++) if (day[i] >= earliest.daysTo(winter.from)) { x << day[i]; y << value[i]; }
            const QString wrong = differ(of(w, l.name), x, y);
            check(QString("%1 is as the script had it").arg(l.name), x.count() > 5 && wrong.isEmpty(), wrong.isEmpty() ? QString("%1 points").arg(x.count()) : wrong);
        }
        double load = 0, drawn = 0;
        QSet<QDate> days;
        for (RideItem *item : context->athlete->rideCache->rides()) if (!item->planned && winter.pass(item->dateTime.date())) { load += item->getForSymbol("triscore"); days << item->dateTime.date(); }
        for (double v : of(w, "TriScore").y) drawn += v;
        check("and so is the load of each day", load > 0 && near_(drawn, load), QString("%1, and not %2").arg(drawn).arg(load));
        check("with a place for those with activities only", days.count() > 5 && of(w, "TriScore").x.count() == days.count(), QString("%1 for %2").arg(of(w, "TriScore").x.count()).arg(days.count()));

        const auto none = open("home", "HRV Trends", [&](GcChartWindow *w) { w->setProperty("dateRange", QVariant::fromValue<DateRange>(DateRange(QDate(2001,1,1), QDate(2001,2,1), "Before"))); });
        check("nor is there anything before the first reading", none && of(none, "Highest normal").y.isEmpty() && of(none, "Reading").y.isEmpty());
    }

    // SS-SR
    {
        results.chart = "shipped SS-SR";
        RideItem *swim = NULL;
        for (RideItem *item : context->athlete->rideCache->rides()) if (item->isSwim && !item->planned) swim = item;
        check("there is a swim", swim);
        if (!swim) return;
        XDataSeries *lengths = new XDataSeries();
        lengths->name = "SWIM";
        lengths->valuename << "TYPE" << "DURATION" << "STROKES";
        lengths->unitname << "stroketype" << "secs" << "";
        QVector<double> pace, rate;
        QMap<int, QVector<double>> at;
        for (int i=0; i<60; i++) {
            XDataPoint *p = new XDataPoint();
            p->secs = i * 30;
            p->number[0] = i % 10 == 9 ? 0 : i % 7 == 6 ? 2 : 1; // rests, and another stroke
            p->number[1] = 22 + (i * 5) % 9;
            p->number[2] = i % 10 == 9 ? 0 : 9 + i % 4;
            lengths->datapoints << p;
            if (p->number[0] != 1) continue;
            pace << p->number[1] * 100 / 25;
            rate << (60 * 2 * p->number[2] / p->number[1]) / (1 - 3.0 / 25);
            at[int(std::round(pace.last()))] << rate.last();
        }
        swim->ride()->addXData("SWIM", lengths);
        swim->ride()->setTag("Pool Length", "25");
        swim->metadata().insert("Pool Length", "25");
        context->ride = swim;
        const auto give = [&](GcChartWindow *w) { w->setProperty("ride", QVariant::fromValue<RideItem*>(swim)); };
        const auto w = open("analysis", "SS-SR", give);
        check("it is there, and is a User Chart", w && w->findChild<UserChart*>());
        QString wrong = differ(of(w, "Length"), pace, rate);
        check("each length of freestyle is as the script had it", wrong.isEmpty(), wrong.isEmpty() ? QString("%1 lengths").arg(pace.count()) : wrong);
        QVector<double> x, y;
        for (auto i = at.begin(); i != at.end(); ++i) { x << i.key(); y << std::accumulate(i->begin(), i->end(), 0.0) / i->count(); }
        wrong = differ(of(w, "Average"), x, y);
        check("with their average at each pace", wrong.isEmpty(), wrong);

        // 25 yards
        swim->ride()->setTag("Pool Length", "22.86");
        swim->metadata().insert("Pool Length", "22.86");
        const auto yards = open("analysis", "SS-SR", give);
        const Points l = of(yards, "Length");
        check("a pool in yards isn't rounded to a metre", !pace.isEmpty() && l.x.count() == pace.count() && near_(l.x[0], pace[0] * 25 / 22.86), QString("%1 of %2").arg(l.x.value(0)).arg(pace.value(0)));

        swim->ride()->setTag("Pool Length", "");
        swim->metadata().insert("Pool Length", "");
        const auto without = open("analysis", "SS-SR", give);
        check("and there is none without the length of the pool", without && of(without, "Length").y.isEmpty() && of(without, "Too low below").y.count() == 8);
    }

    // no other is left
    results.chart = "shipped";
    QStringList web;
    for (const char *view : { "home", "analysis", "plan", "train" }) {
        const QString file = qEnvironmentVariable("GC_BASELINE_REPO") + "/src/Resources/xml/" + view + "-perspectives.xml";
        if (!QFile::exists(file)) continue;
        auto i = QRegularExpression("<chart id=\"4[34]\" name=\"[^\"]*\" title=\"([^\"]*)\"").globalMatch(textOf(file));
        while (i.hasNext()) web << i.next().captured(1);
    }
    check("no layout has a web chart, but for Images and Segments", web == QStringList({ "Images", "Segments" }), web.join(","));
}

}
#endif
