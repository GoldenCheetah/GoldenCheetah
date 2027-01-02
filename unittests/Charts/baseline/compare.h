// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_compare_h
#define GC_baseline_compare_h

// Checks a User Chart when things are being compared, against what it shows when each
// of them is selected. Uses the perspective called Compared. Included by baseline.cpp.

#include "ChartHost.h"
#include "UserChartWindow.h"

namespace {

struct Drawn { ChartEngine::SeriesSpec::Type type; std::vector<double> x, y; QStringList origins, bars; };

std::vector<double> valuesOf(const ChartEngine::Dataset::Handle &data, int column)
{
    const auto v = data->column(column)->values();
    return std::vector<double>(v.begin(), v.end());
}

// the bars or slices there are, each by what is written at its place. They are moved when compared, so in no order
QStringList barsOf(const ChartEngine::ChartSpec &spec, const ChartEngine::SeriesSpec &s)
{
    const std::vector<double> y = valuesOf(s.data, s.y);
    const ChartEngine::AxisSpec *axis = spec.axis(s.xaxis);
    QStringList list;
    for (int i=0; i<int(y.size()); i++) {
        if (!std::isfinite(y[i]) || y[i] == 0) continue;
        list << QString("%1 is %2").arg(i < s.data->keys().count() ? s.data->keys()[i] : axis ? axis->categories.value(i) : QString()).arg(y[i], 0, 'g', 10);
    }
    list.sort();
    return list;
}

// what each series has, by its name
QMap<QString, Drawn> seriesOf(GcChartWindow *chart)
{
    using namespace ChartEngine;
    QMap<QString, Drawn> all;
    foreach (const Engine &e, engines(chart)) for (int i=0; i<e.count(); i++) for (const SeriesSpec &s : e.scene(i)->spec().series)
        all[s.name] = Drawn { s.type, valuesOf(s.data, s.x), valuesOf(s.data, s.y), s.data->origins(), s.type == SeriesSpec::Bar || s.type == SeriesSpec::Pie ? barsOf(e.scene(i)->spec(), s) : QStringList() };
    return all;
}

QString textOf(GcChartWindow *chart)
{
    QString text;
    QTextStream s(&text);
    foreach (const Engine &e, engines(chart)) dump(s, e);
    return text;
}

bool same(const std::vector<double> &a, const std::vector<double> &b, double by)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [&](double p, double q) { return (std::isnan(p) && std::isnan(q)) || qAbs(p - q) <= by; });
}

struct Compared { QString name; QVariant select; QDate start; }; // how to select it when not comparing

void testCompared(const QRegularExpression &only, Perspective *page, Context *context, bool dates, const QList<Compared> &subjects, std::function<void(int)> tickOnly, std::function<void(bool)> compare)
{
    using namespace ChartEngine;
    const char *property = dates ? "dateRange" : "ride";
    const QList<GcChartWindow*> charts = page->*get(PageCharts());
    for (int c=0; c<charts.count(); c++) {
        if (!only.match(QString("%1-compared-%2").arg(dates ? "trends" : "activities", charts[c]->title())).hasMatch()) continue;
        page->tabSelected(c);
        settle(300);
        UserChartWindow *chart = qobject_cast<UserChartWindow*>(page->currentChart());
        if (!chart) continue;
        results.chart = QString("%1 compared %2").arg(dates ? "trends" : "activities", chart->title());
        auto pick = [&](const Compared &s) { choose(context, chart, { property, s.select }); settle(100); };
        auto views = [&]() { return engines(chart)[0]; };

        QVector<QMap<QString, Drawn>> alone;
        QStringList texts;
        QVector<QImage> images;
        // what is said in the corners of the plot, and of whom
        auto corners = [&](const QString &who) {
            QStringList said;
            for (int p=0; p<views().count(); p++) {
                const ChartSpec &spec = views().scene(p)->spec();
                for (const MarkerSpec &m : spec.markers) if (m.kind == MarkerSpec::Corner && (who == "" || spec.find(m.series)->who.startsWith(who))) said << m.label;
            }
            return said.join(" ");
        };
        QStringList said;
        bool steady;
        foreach (const Compared &s, subjects) {
            pick(s);
            alone << seriesOf(chart);
            texts << textOf(chart);
            said << corners("");
            images << picture(chart, steady);
        }

        if (alone[0].contains("Kept")) {
            const std::vector<double> a = alone[0]["Kept"].y, b = alone[1]["Kept"].y;
            results.check("each keeps something of its own", a.size() == 2 && b.size() == 2 && a[0] > 0 && b[0] > 0 && a[0] != b[0], a.empty() || b.empty() ? "" : QString("%1 and %2").arg(a[0]).arg(b[0]));
        }

        // one: exactly what it is when selected
        pick(subjects[1]);
        tickOnly(0);
        compare(true);
        settle(300);
        // the averages of the intervals of a ride are not there when it is itself an interval
        const bool averages = alone[0].contains("Interval averages");
        if (!averages) {
            results.check("a comparison of one is what it is when selected, to the byte", textOf(chart) == texts[0]);
            results.check("and to the pixel", picture(chart, steady) == images[0]);
        } else {
            const QMap<QString, Drawn> is = seriesOf(chart);
            QStringList differ;
            for (auto i = alone[0].constBegin(); i != alone[0].constEnd(); ++i)
                if (i.key() != "Interval averages" && !(same(is[i.key()].y, i->y, 0) && same(is[i.key()].x, i->x, 0) && is[i.key()].bars == i->bars)) differ << i.key();
            results.check("a comparison of one is what it is when selected, but for the averages", differ.isEmpty() && alone[0].count() > 1, differ.join(", "));
        }

        compare(false);
        settle(300);
        results.check("and it goes when comparing ends", textOf(chart) == texts[1] && picture(chart, steady) == images[1]);

        // several
        tickOnly(-1);
        compare(true);
        settle(300);
        picture(chart, steady).save(out.filePath(QString(results.chart).replace(' ', '_') + ".png"));
        if (said[0] != "") for (int i=0; i<subjects.count(); i++)
            results.check("what is said in the corners is of each", corners(subjects[i].name) == said[i] && said[0] != said[1], subjects[i].name + ": " + corners(subjects[i].name) + " and " + said[i]);
        int found = 0, wrong = 0;
        QStringList which;
        QSet<QString> colours;
        const bool pie = alone[0].first().type == SeriesSpec::Pie;
        for (int p=0; p<views().count(); p++) {
            const ChartSpec &spec = views().scene(p)->spec();
            for (const SeriesSpec &s : spec.series) {
                // whose it is, from the series, or from the heading when each has a chart
                int k = -1;
                for (int i=0; i<subjects.count(); i++) if ((s.subject.isEmpty() ? spec.panel : s.who).startsWith(subjects[i].name)) k = i;
                found++;
                if (k < 0) { wrong++; which << s.id + " is of nobody"; continue; }
                const Drawn &was = alone[k][s.name];
                const std::vector<double> x = valuesOf(s.data, s.x), y = valuesOf(s.data, s.y);
                bool ok;
                if (s.type == SeriesSpec::Bar || pie) {
                    const QStringList is = barsOf(spec, s);
                    ok = is == was.bars && !is.isEmpty();
                    if (!ok) which << QString("[%1] and not [%2]").arg(is.join(", "), was.bars.join(", ")).left(400);
                }
                else {
                    ok = same(y, was.y, 0) && s.data->origins() == was.origins;
                    if (s.dates < 0) ok = ok && same(x, was.x, 0);
                    else {
                        // counted from the start, and in order
                        ok = ok && same(valuesOf(s.data, s.dates), was.x, 0);
                        const double start = QDate(1900,1,1).daysTo(subjects[k].start), each = spec.axis(s.xaxis)->name == "Weeks" ? 7 : spec.axis(s.xaxis)->name == "Months" ? 30.4 : 1;
                        for (size_t i=0; i<x.size(); i++) if (qAbs(x[i] - (was.x[i] - start) / each) > (each > 1 ? 1 : 0)) ok = false;
                    }
                }
                if (!s.subject.isEmpty()) colours << s.color.name();
                if (averages && s.name == "Interval averages") ok = x.empty() && y.empty();
                if (!ok) { wrong++; which << s.id; }
            }
        }
        // one that has nothing for any of them is not there, and has no place in the legend
        QSet<QString> drawn;
        for (const auto &one : alone) for (auto i = one.constBegin(); i != one.constEnd(); ++i) if (!(averages && i.key() == "Interval averages") && (!i->y.empty() || !i->bars.isEmpty())) drawn << i.key();
        const int wanted = drawn.count() * subjects.count();
        results.check("each subject has the values it has when selected", !wrong && found >= wanted && found <= alone[0].count() * subjects.count() && wanted, QString("%1 of %2. %3").arg(found - wrong).arg(wanted).arg(which.join(", ")));
        const bool overlaid = !views().scene()->spec().series[0].subject.isEmpty();
        results.check(overlaid ? "with a color for each" : "with a chart for each", overlaid ? colours.count() == subjects.count() : !views().scene()->spec().panel.isEmpty() && views().count() >= subjects.count());

        // until when there can be something in it, in the units of the x axis that dates are counted along
        if (dates && !pie) {
            const QVector<RideItem*> &rides = context->athlete->rideCache->rides();
            int looked = 0, dated = 0;
            QStringList off;
            for (int p=0; p<views().count(); p++) for (const SeriesSpec &s : views().scene(p)->spec().series) {
                const AxisSpec *x = views().scene(p)->spec().axis(s.xaxis);
                const bool bar = s.type == SeriesSpec::Bar;
                const double from = bar ? x->categories.value(0).toDouble() : 0; // the first place there is, as days are counted from 1 in bars
                if (x->dated == AxisSpec::Undated) continue;
                dated++;
                if (!std::isfinite(s.until)) { off << s.id + " has none"; continue; }
                if (bar && x->categories.isEmpty()) { // what is stacked does not say where it starts
                    looked++;
                    if (s.until < -1 || s.until > s.data->column(s.y)->count()) off << QString("%1 is at %2").arg(s.id).arg(s.until);
                    continue;
                }
                for (const Compared &one : subjects) {
                    if (!(s.subject.isEmpty() ? views().scene(p)->spec().panel : s.who).startsWith(one.name)) continue;
                    QDate last;
                    for (const RideItem *item : rides) if (!item->planned && item->dateTime.date() <= one.select.value<DateRange>().to) last = item->dateTime.date();
                    const double want = one.start.daysTo(last) / (x->name == "Weeks" ? 7 : x->name == "Months" ? 30.4 : 1);
                    looked++;
                    if (qAbs(s.until + from - want) > 1.1) off << QString("%1 is %2, not %3").arg(s.id).arg(s.until + from).arg(want);
                }
            }
            results.check("what is after the last activity of each is still to come", off.isEmpty() && looked == dated, QString("%1 of %2: %3").arg(looked - off.count()).arg(dated).arg(off.join(", ")));
        }

        // told apart by more than color when they share a chart
        bool apart = true;
        for (int p=0; overlaid && p<views().count(); p++) {
            QMap<QString, QString> looks;
            for (const SeriesSpec &s : views().scene(p)->spec().series) {
                if (s.name == "Time at power" || s.name == "Time at heart rate" || s.name == "Joined") continue; // steps on two sides, and a line from point to point
                looks[s.name] = s.type == SeriesSpec::Scatter && s.symbol != Symbol::None ? "symbol " + QString::number(int(s.symbol)) : QString::number(int(s.line));
            }
            apart &= QSet<QString>(looks.begin(), looks.end()).count() == looks.count();
        }
        if (overlaid) results.check("series in one chart have lines or symbols of their own", apart);

        // the date, and a click that goes to the ride
        if (dates && overlaid) for (int p=0; p<1; p++) {
            ChartScene &s = *views().scene(p);
            const SeriesSpec last = s.spec().series.last();
            EngineMouse mouse(views());
            if (last.dates >= 0) {
                const int i = last.data->column(last.x)->count() / 2;
                mouse.move(s.position(last.id, i));
                const QString day = QDate(1900,1,1).addDays(qint64((*last.data->column(last.dates))[i])).toString("dd MMM yy");
                results.check("the legend has the real date", s.readout(last.id).endsWith("(" + day + ")"), s.readout(last.id));
                mouse.leave();
            }
        }

        // whatever is selected makes no difference
        const auto data = views().scene()->spec().series[0].data;
        pick(subjects[0]);
        pick(subjects[1]);
        results.check("selecting something else does not draw it again", views().scene()->spec().series[0].data == data);

        // the mouse does what it always does
        if (!dates && overlaid) {
            const QString chartName = results.chart;
            for (int p=0; p<qMin(2, views().count()); p++) testScene(chartName, views(), *views().scene(p), context, chart->window());
        }

        tickOnly(-2);
        compare(true);
        settle(200);
        results.check("nothing is drawn when nothing is ticked", seriesOf(chart).isEmpty());

        compare(false);
        settle(300);
        results.check("and it is as it was when comparing ends", textOf(chart) == texts[1] && picture(chart, steady) == images[1]);

        // last, as it goes to another view
        if (dates && overlaid && alone[0].first().type == SeriesSpec::Scatter) {
            tickOnly(-1);
            compare(true);
            settle(300);
            const SeriesSpec last = views().scene()->spec().series.last();
            const QString want = last.data->origins().value(3);
            context->ride = NULL;
            EngineMouse mouse(views());
            mouse.click(views().scene()->position(last.id, 3));
            settle(300);
            results.check("a click goes to the ride", !want.isEmpty() && context->ride && context->ride->fileName == want, context->ride ? context->ride->fileName : "none");
            compare(false);
            mainwindows.first()->selectTrends();
            settle(300);
        }

        if (!dates) {
            // no ride is needed for it
            tickOnly(-1);
            chart->setProperty("ride", QVariant::fromValue<RideItem*>(NULL));
            context->ride = NULL;
            compare(true);
            settle(200);
            results.check("it works with no ride selected", !seriesOf(chart).isEmpty());
            compare(false);
            settle(200);
            results.check("and leaves nothing behind", seriesOf(chart).isEmpty());
            pick(subjects[1]);
            results.check("until a ride is selected", textOf(chart) == texts[1]);
        }
    }
}

}

#endif
