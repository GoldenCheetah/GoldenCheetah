// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_durations_h
#define GC_baseline_durations_h

// The bests of an athlete over some dates, and the Power Duration charts, with the athlete of durations.py. Included by baseline.cpp

#include "CompareDateRange.h"
#include "CPPlot.h"
#include "CriticalPowerWindow.h"

READER(OldBests, QList<QwtPlotCurve*> CPPlot::*, &CPPlot::bestsCurves)
READER(OldUsed, QList<QwtPlotMarker*> CPPlot::*, &CPPlot::cherries)
READER(OldTests, QList<QwtPlotMarker*> CPPlot::*, &CPPlot::performanceTests)

namespace {

void testKeptBests(Context *context, RideItem *ride)
{
    Athlete *athlete = context->athlete;

    // a compared range gives the bests of its activities as they are now
    CompareDateRange range;
    range.context = range.sourceContext = context;
    range.start = range.end = ride->dateTime.date(); // which it is the only one of
    range.specification.setDateRange(DateRange(range.start, range.end));
    const QVector<double> before = range.rideFileCache()->meanMaxArray(RideFile::watts);
    const QString cpx = athlete->home->cache().canonicalPath() + "/" + QFileInfo(ride->fileName).baseName() + ".cpx";
    const bool moved = QFile::rename(cpx, cpx + ".was"); // as if it had been edited, and had no power now
    athlete->checkCPX(ride);
    CompareDateRange copy = range; // they are copied, when one is moved in the pane
    const QVector<double> after = copy.rideFileCache()->meanMaxArray(RideFile::watts);
    QFile::rename(cpx + ".was", cpx);
    athlete->checkCPX(ride);
    const QVector<double> again = range.rideFileCache()->meanMaxArray(RideFile::watts);
    results.check("a compared range has the bests of an activity as it is now", moved && before.count() > 1000 && after.isEmpty() && again == before,
                  QString("%1 of them, then %2, then %3").arg(before.count()).arg(after.count()).arg(again.count()));

    // a program with many durations has them all the second time
    const auto kept = [&](int from, int count) { int n = 0; for (int d=from; d<from+count; d++) n += athlete->bests.contains({ int(RideFile::watts), d }); return n; };
    const DateRange all(QDate(2026, 1, 1), QDate(2026, 12, 31));
    const auto run = [&](int from, int count) { valueOf(context, ride, QString("sapply(seq(%1, %2, 1), max(bests(POWER, x)))").arg(from).arg(from + count - 1), all, true); };
    athlete->bests.clear();
    run(100, 150);
    results.check("the bests of many durations are kept", kept(100, 150) == 150, QString("%1 of 150").arg(kept(100, 150)));

    // and when there are more than can be kept, most of them stay
    const int most = RideFileCache::maxbests;
    RideFileCache::maxbests = 1;
    run(1000, 150);
    const int stayed = kept(100, 150) + kept(1000, 150), last = kept(1149, 1);
    RideFileCache::maxbests = most;
    results.check("only some go when there are too many", stayed >= 98 && stayed <= 151 && last == 1 && kept(1000, 150) > 40 && athlete->bests.contains({ int(RideFile::none), 0 }),
                  QString("%1, %2 of them new").arg(stayed).arg(kept(1000, 150)));
    athlete->bests.clear();
}

// what the old window draws and what the new chart does, of the same activity or dates. Until M10a, when the old one goes
struct Durations
{
    QVector<QPointF> bests, model, used, tests, ride; // seconds, and the value
    QString said;
    double top = 0;
};

Durations oldDurations(Context *context, RideItem *ride, const DateRange &range, const QList<QStringList> &saved)
{
    std::unique_ptr<GcChartWindow> holds = openSaved(context, ride ? 3 : 33, saved);
    holds->resize(700, 450);
    holds->show();
    if (ride) holds->setProperty("ride", QVariant::fromValue<RideItem*>(ride));
    else { // it draws nothing without an activity
        holds->setProperty("dateRange", QVariant::fromValue<DateRange>(range));
        holds->setProperty("ride", QVariant::fromValue<RideItem*>(const_cast<RideItem*>(context->currentRideItem())));
        holds->setProperty("dateRange", QVariant::fromValue<DateRange>(DateRange(range.from, range.to.addDays(-1))));
        holds->setProperty("dateRange", QVariant::fromValue<DateRange>(range));
    }
    settle(50);
    Durations d;
    CPPlot *plot = holds->findChild<CPPlot*>();
    const auto points = [](const QwtPlotCurve *c) { QVector<QPointF> p; if (c) for (size_t i=0; i<c->dataSize(); i++) p << QPointF(c->sample(int(i)).x() * 60, c->sample(int(i)).y()); return p; };
    for (const QwtPlotCurve *c : plot->*get(OldBests())) d.bests += points(c);
    d.model = points(plot->getModelCurve());
    d.ride = points(plot->getThisCurve());
    const auto marks = [](const QList<QwtPlotMarker*> &all) { QVector<QPointF> p; for (const QwtPlotMarker *m : all) if (m->symbol() && m->symbol()->style() != QwtSymbol::NoSymbol) p << QPointF(m->xValue() * 60, m->yValue()); return p; };
    d.used = marks(plot->*get(OldUsed()));
    d.tests = marks(plot->*get(OldTests()));
    for (QVector<QPointF> *p : { &d.bests, &d.used, &d.tests }) std::sort(p->begin(), p->end(), [](const QPointF &a, const QPointF &b) { return a.x() < b.x(); });
    QStringList said;
    for (const QLabel *l : holds->findChildren<QLabel*>()) if (l->text().contains(QRegularExpression("[0-9]"))) said << l->text();
    d.said = said.join(" | ");
    d.top = plot->axisScaleDiv(QwtAxis::YLeft).upperBound();
    return d;
}

Durations newDurations(Context *context, RideItem *ride, const DateRange &range, const QString &values, const QString &more, const QString &picture = QString())
{
    std::unique_ptr<GcChartWindow> holds(GcWindowRegistry::newGcWindow(ride ? GcWindowTypes::UserAnalysis : GcWindowTypes::UserTrends, context));
    holds->resize(700, 450);
    holds->setProperty("settings", QString("{\"title\":\"T \",\"legendpos\":2,\"orientation\":2,\"kind\":\"durations\",\"values\":{%1}%2}").arg(values, more));
    holds->show();
    UserChart *chart = holds->findChild<UserChart*>();
    if (ride) chart->setRide(ride);
    else chart->setDateRange(range);
    settle(50);
    if (!picture.isEmpty()) chart->grab().save(out.filePath(picture + ".png"));
    Durations d;
    QStringList said;
    for (const GenericSeriesInfo &s : chart->*get(UserChartSeries())) {
        QVector<QPointF> p;
        for (int i=0; i<qMin(s.xseries.count(), s.yseries.count()); i++) p << QPointF(s.xseries[i], s.yseries[i]);
        if (s.name == "Bests" || (s.name == "Best efforts" && d.bests.isEmpty())) d.bests = p;
        if (s.name == "Model") d.model = p;
        if (s.name == "Fitted to") d.used = p;
        if (s.name.contains("ests ") || s.name.endsWith("ests")) if (s.name != "Bests") d.tests += p;
        if (s.name == "Activity") d.ride = p;
        for (const GenericAnnotationInfo &a : s.annotations) if (a.type == GenericAnnotationInfo::Corner || a.type == GenericAnnotationInfo::Points) said << a.labels.join("").simplified();
        if (s.user1) for (const QString &e : static_cast<UserChartData*>(s.user1)->program->getErrors()) said << "ERROR " + s.name + ": " + e;
    }
    d.said = said.join(" | ");
    const Engine engine = engines(chart).value(0);
    for (const auto &axis : engine.scene()->spec().axes) if (axis.vertical) d.top = engine.scene()->range(axis.id).to;
    return d;
}

double off(const QVector<QPointF> &old, const QVector<QPointF> &now)
{
    QHash<int, double> at;
    for (const QPointF &p : now) at.insert(qRound(p.x()), p.y());
    double most = 0;
    for (const QPointF &p : old) if (p.x() > 60) if (const auto i = at.constFind(qRound(p.x())); i != at.constEnd()) most = std::max(most, std::abs(*i - p.y()));
    return most;
}

int missing(const QVector<QPointF> &old, const QVector<QPointF> &now)
{
    QSet<int> at;
    for (const QPointF &p : now) at << qRound(p.x());
    return std::count_if(old.begin(), old.end(), [&](const QPointF &p) { return !at.contains(qRound(p.x())); });
}

// how far apart two curves are at most, where both have something
QString apart(const QVector<QPointF> &old, const QVector<QPointF> &now)
{
    QHash<int, double> at;
    for (const QPointF &p : now) at.insert(qRound(p.x()), p.y());
    double most = 0, where = 0;
    int missing = 0;
    for (const QPointF &p : old) {
        const auto i = at.constFind(qRound(p.x()));
        if (i == at.constEnd()) { missing++; continue; }
        if (p.x() > 60 && std::abs(*i - p.y()) > most) { most = std::abs(*i - p.y()); where = p.x(); }
    }
    return QString("%1 then, %2 now, %3 not there, off by %4 at %5 s").arg(old.count()).arg(now.count()).arg(missing).arg(most, 0, 'g', 3).arg(where);
}

void compareDurations(Context *context, RideItem *ride)
{
    const auto prop = [](const char *name, const char *type, const QString &value) { return QStringList { name, type, value }; };
    const auto old = [&](bool trends, bool speed, const char *season, int model, bool squares, bool tests, bool efforts, bool shade) {
        QList<QStringList> all { prop("mode", "int", speed ? "5" : "0"), prop("showBest", "bool", "1"), prop("showTest", "bool", "1"), prop("filterBest", "bool", efforts ? "1" : "0"), prop("showGrid", "bool", "1") };
        if (!trends) all << prop("season", "QString", season);
        all << prop("cpmodel", "int", QString::number(model)) << prop("fit", "int", squares ? "1" : "0") << prop("fitdata", "int", tests ? "1" : "0")
            << prop("ani1", "int", model == 3 ? "120" : "120") << prop("ani2", "int", model == 3 ? "300" : "200") << prop("aei1", "int", speed && model == 3 ? "420" : model == 3 ? "600" : "720") << prop("aei2", "int", speed && model == 3 ? "1800" : model == 3 ? "3000" : "1200")
            << prop("sani1", "int", "20") << prop("sani2", "int", "90") << prop("laei1", "int", "4000") << prop("laei2", "int", "30000")
            << prop("shading", "int", shade ? "1" : "0") << prop("showCSLinear", "bool", "1") << prop("useSelected", "int", "0");
        return all;
    };
    const auto say = [](const QString &what, const Durations &a, const Durations &b, const QString &want, double by = 0.01) {
        const auto check = [&](const char *is, bool ok, const QString &detail) { results.check(qPrintable(what + ": " + is), ok, detail); };
        check("the same bests", missing(a.bests, b.bests) == 0 && off(a.bests, b.bests) == 0 && a.bests.isEmpty() == b.bests.isEmpty(), apart(a.bests, b.bests));
        if (by > 0) {
            // the 2 and 3 parameter models were drawn a second early
            QVector<QPointF> later = a.model;
            for (QPointF &p : later) p.rx() += 1;
            QVector<QPointF> sooner = a.model;
            for (QPointF &p : sooner) p.rx() -= 1;
            const double least = std::min({ off(a.model, b.model), off(later, b.model), off(sooner, b.model) });
            check("the same model", b.model.count() > 1000 && least < by, QString("off by %1").arg(least));
        }
        check("the same efforts it rests on", missing(a.used, b.used) == 0 && off(a.used, b.used) < 0.01 && a.used.count() == b.used.count(), apart(a.used, b.used));
        check("the same tests", missing(a.tests, b.tests) == 0 && off(a.tests, b.tests) < 0.06, apart(a.tests, b.tests));
        check("the same of this activity", missing(a.ride, b.ride) == 0 && off(a.ride, b.ride) == 0 && a.ride.isEmpty() == b.ride.isEmpty(), apart(a.ride, b.ride));
        check("says what it found", b.said == want, b.said + ", and it was " + a.said);
    };
    const DateRange all(QDate(2026, 1, 1), QDate(2026, 12, 31));
    QList<RideItem*> some { ride };
    for (const char *sport : { "Run", "Swim" }) for (int i=context->athlete->rideCache->count()-1; i>=0; i--) if (RideItem *r = context->athlete->rideCache->rides()[i]; r->sport == sport && r->dateTime.date() <= ride->dateTime.date()) { some << r; break; }
    const QString all5 = "Test 8 min 300 watts 08:01Test 3 min 364 watts 03:01Test 12 min 281 watts 12:01Test 20 min 268 watts 20:01Test 5 min 317 watts 05:01";
    // the old one took any result, as a P-max of -467 watts or -1.9 km, and had D' 3.6 times too large
    const QString want[3][3] = {
        { "Test 3 min 364 watts 03:01Test 12 min 281 watts 12:01Test 20 min 268 watts 20:01Test 5 min 317 watts 05:01 | CP 225 W | W' 60.4 kJ | Pmax 469 W | Fitted to bests, not tests", all5 + " | CP 255 W | W' 19.5 kJ | Z3Z4Z5Z6Z7",
          "Test 8 min 32.4 kph 08:01Test 3 min 27.7 kph 03:01Test 12 min 36.5 kph 12:01Test 20 min 32.2 kph 20:01Test 5 min 30.5 kph 05:01 | CV 36.4 kph | D' 260 m | Fitted to bests, not tests" },
        { "CP 295 W | W' 6.1 kJ | Pmax 360 W", "CP 270 W | W' 8.4 kJ | Z3Z4Z5Z6", "CV 12.8 kph | 04:42 /km | D' 47 m | Z3Z4" },
        { "", "", "CV 3.3 kph | 01:48 /100m | D' 12 m | Z1Z2Z3Z4Z5Z6" } };
    int k = 0;
    results.check("there is an activity of each sport", some.count() == 3, QString::number(some.count()));
    for (RideItem *r : some) {
        const QString on = r->sport + " " + r->dateTime.date().toString(Qt::ISODate) + ", ";
        say(on + "2 months, efforts, CP3 to tests", oldDurations(context, r, DateRange(), old(false, false, "Last 2 months", 2, true, true, true, false)),
            newDurations(context, r, DateRange(), "\"$months\":2,\"$model\":\"cp3\",\"$fit\":\"leastsquares\",\"$to\":1,\"$shade\":0,\"$efforts\":1", "", "durations-efforts-" + r->sport), want[k][0], k == 1 ? 0.5 : 0);
        say(on + "3 months, shaded, CP2 to tests", oldDurations(context, r, DateRange(), old(false, false, "Last 3 months", 1, true, true, false, true)),
            newDurations(context, r, DateRange(), "\"$months\":3,\"$model\":\"cp2\",\"$fit\":\"leastsquares\",\"$to\":1", "", "durations-shaded-" + r->sport), want[k][1], k == 2 ? 0 : 0.5);
        say(on + "3 months, speed, CP2 to tests", oldDurations(context, r, DateRange(), old(false, true, "Last 3 months", 1, true, true, false, true)),
            newDurations(context, r, DateRange(), "\"$series\":\"SPEED\",\"$months\":3,\"$model\":\"cp2\",\"$fit\":\"leastsquares\",\"$to\":1", "", "durations-speed-" + r->sport), want[k][2], some.first() == r ? 0 : 0.05);
        k++;
    }
    say("a year, Extended", oldDurations(context, NULL, all, old(true, false, "", 3, false, false, false, true)), newDurations(context, NULL, all, "", "", "durations-year"), all5 + " | CP 249 W | W' 30.7 kJ | Pmax 412 W | Z2Z3Z4Z5Z6Z7");
    say("a year, CP2 envelope, unshaded", oldDurations(context, NULL, all, old(true, false, "", 1, false, false, false, false)), newDurations(context, NULL, all, "\"$model\":\"cp2\",\"$shade\":0", "", "durations-cp2"), all5 + " | CP 262 W | W' 19.4 kJ");
    for (const char *of : { "isRun", "isSwim" })
        say(QString("a year of speed, Extended, ") + of, oldDurations(context, NULL, all, QList<QStringList> { prop("filter", "QString", QString("filter:") + of) } + old(true, true, "", 3, false, false, false, true)),
            newDurations(context, NULL, all, "\"$series\":\"SPEED\"", QString(",\"filter\":\"filter:%1 \"").arg(of), QString("durations-") + of), QString(of) == "isRun" ? "CV 12.5 kph | 04:48 /km | D' 109 m | Vmax 13.4 kph | Z3Z4" : "CV 3.3 kph | 01:51 /100m | D' 28 m | Vmax 3.7 kph | Z1Z2Z3Z4Z5Z6");
}

// each that is compared, by its name
QMap<QString, QMap<QString, QVector<QPointF>>> comparedDurations(GcChartWindow *holds)
{
    QMap<QString, QMap<QString, QVector<QPointF>>> all;
    const Engine engine = engines(holds).value(0);
    for (const ChartEngine::SeriesSpec &s : engine.scene()->spec().series) {
        const std::vector<double> x = valuesOf(s.data, s.x), y = valuesOf(s.data, s.y);
        QVector<QPointF> p;
        for (size_t i=0; i<x.size(); i++) p << QPointF(x[i], y[i]);
        all[s.who][s.name] = p;
    }
    return all;
}

QList<Compared> compareWhole(AbstractView *view, Context *context, bool dates, RideItem *ride, RideItem *stress);

void testMoreDurations(Context *context, RideItem *ride)
{
    const auto open = [&](bool trends, const QString &values) {
        std::unique_ptr<GcChartWindow> holds(GcWindowRegistry::newGcWindow(trends ? GcWindowTypes::UserTrends : GcWindowTypes::UserAnalysis, context));
        holds->resize(700, 450);
        holds->setProperty("settings", QString("{\"title\":\"T \",\"legendpos\":2,\"orientation\":2,\"kind\":\"durations\",\"values\":{%1}}").arg(values));
        holds->show();
        if (!trends) holds->findChild<UserChart*>()->setRide(ride);
        else holds->findChild<UserChart*>()->setDateRange(DateRange(QDate(2026, 1, 1), QDate(2026, 12, 31)));
        settle(50);
        return holds;
    };
    const auto names = [](GcChartWindow *holds) { QStringList n; for (const ChartEngine::SeriesSpec &s : engines(holds).value(0).scene()->spec().series) n << s.name; return n; };

    // a curve for each interval that is selected, of the bests in it
    const auto chart = open(false, "");
    const QStringList none = names(chart.get());
    QVector<IntervalItem*> two;
    for (IntervalItem *i : ride->intervals()) if (i->stop - i->start > 60 && two.count() < 2 && i->stop - i->start < 1800) two << i;
    for (IntervalItem *i : two) i->selected = true;
    context->notifyIntervalSelected();
    settle(50);
    const QStringList some = names(chart.get());
    chart->findChild<UserChart*>()->grab().save(out.filePath("durations-selected.png"));
    results.check("a curve for each selected interval", two.count() == 2 && some.count() == none.count() + 2 && some.contains(two[0]->name), some.join(", "));
    for (const ChartEngine::SeriesSpec &s : engines(chart.get()).value(0).scene()->spec().series) for (IntervalItem *i : two) if (s.name == i->name) {
        double sum = 0; int n = 0;
        for (const RideFilePoint *p : ride->ride()->dataPoints()) if (p->secs >= i->start && p->secs < i->stop) { sum += p->watts; n++; }
        const std::vector<double> y = valuesOf(s.data, s.y);
        results.check("which ends at its average", !y.empty() && std::abs(int(y.size()) - n) <= 1 && std::abs(y.back() - sum/n) < 1.5, QString("%1 at %2 s, and it is %3 over %4 s").arg(y.empty() ? 0 : y.back()).arg(y.size()).arg(sum/n).arg(n));
    }
    for (IntervalItem *i : two) i->selected = false;
    context->notifyIntervalSelected();
    settle(50);
    results.check("and none when they are not", names(chart.get()) == none, names(chart.get()).join(", "));

    // comparing: as the old window has it, a curve of each, and with dates a model of each
    AbstractView *trends = context->tab->view(0), *activities = context->tab->view(1);
    const DateRange year(QDate(2026, 1, 1), QDate(2026, 12, 31));
    const QList<Compared> ranges = compareWhole(trends, context, true, NULL, NULL);
    context->notifyCompareDateRanges(true);
    const auto now = open(true, "");
    now->findChild<UserChart*>()->grab().save(out.filePath("durations-compared-dates.png"));
    const auto is = comparedDurations(now.get());
    std::unique_ptr<GcChartWindow> was = openSaved(context, 33, { { "mode", "int", "0" }, { "cpmodel", "int", "3" }, { "fit", "int", "0" }, { "ani1", "int", "120" }, { "ani2", "int", "300" }, { "aei1", "int", "600" }, { "aei2", "int", "3000" },
                                                                  { "sani1", "int", "20" }, { "sani2", "int", "90" }, { "laei1", "int", "4000" }, { "laei2", "int", "30000" }, { "useSelected", "int", "0" } });
    was->resize(700, 450);
    was->show();
    was->setProperty("ride", QVariant::fromValue<RideItem*>(const_cast<RideItem*>(context->currentRideItem())));
    was->setProperty("dateRange", QVariant::fromValue<DateRange>(year));
    settle(50);
    QList<QVector<QPointF>> curves;
    for (QwtPlotItem *item : was->findChild<CPPlot*>()->itemList(QwtPlotItem::Rtti_PlotCurve)) {
        const QwtPlotCurve *c = static_cast<QwtPlotCurve*>(item);
        QVector<QPointF> p;
        for (size_t i=0; i<c->dataSize(); i++) p << QPointF(c->sample(int(i)).x() * 60, c->sample(int(i)).y());
        if (p.count() > 100) curves << p;
    }
    const auto drawn = [&](const QVector<QPointF> &mine) { return std::any_of(curves.begin(), curves.end(), [&](const QVector<QPointF> &c) { return off(c, mine) < 0.01 && missing(mine.mid(1, 3000), c) == 0; }); };
    results.check("comparing dates has each of them", is.count() == ranges.count(), QStringList(is.keys()).join(", "));
    for (const QString &who : is.keys()) {
        results.check("the same bests when comparing dates", is[who]["Bests"].count() > 1000 && drawn(is[who]["Bests"]), QString("%1: %2 of %3 curves").arg(who).arg(is[who]["Bests"].count()).arg(curves.count()));
        results.check("the same model when comparing dates", is[who]["Model"].count() > 1000 && drawn(is[who]["Model"]), QString("%1: %2").arg(who).arg(is[who]["Model"].count()));
    }
    context->notifyCompareDateRanges(false);
    context->compareDateRanges.clear();
    context->notifyCompareDateRangesChanged();

    RideItem *other = NULL;
    for (RideItem *r : context->athlete->rideCache->rides()) if (r->sport == ride->sport && r != ride && r->dateTime < ride->dateTime) other = r;
    compareWhole(activities, context, false, ride, other);
    context->notifyCompareIntervals(true);
    const auto both = open(false, "");
    both->findChild<UserChart*>()->grab().save(out.filePath("durations-compared-activities.png"));
    const auto each = comparedDurations(both.get());
    results.check("comparing activities has each of them", each.count() == 2, QStringList(each.keys()).join(", "));
    for (const QString &who : each.keys()) {
        QStringList has;
        const auto own = each.value(who); // or begin() and end() are of two copies
        for (auto i = own.begin(); i != own.end(); ++i) if (!i->isEmpty()) has << i.key();
        RideItem *of = who.startsWith("Typical") ? ride : other;
        double best = 0, sum = 0; // the average of 5 minutes, a sample a second
        const QVector<RideFilePoint*> &points = of->ride()->dataPoints();
        for (int i=0; i<points.count(); i++) {
            sum += points[i]->watts - (i >= 300 ? points[i-300]->watts : 0);
            if (i >= 299) best = std::max(best, sum / 300);
        }
        const QVector<QPointF> p = has.isEmpty() ? QVector<QPointF>() : own[has.first()];
        results.check("only what is compared, and its bests are its own", has.count() == 1 && p.count() > 1000 && std::abs(p[299].y() - best) < 1,
                      QString("%1: %2, %3 and %4 for 5 minutes").arg(who, has.join(", ")).arg(p.value(299).y()).arg(best));
    }
    context->notifyCompareIntervals(false);
    context->compareIntervals.clear();
    context->notifyCompareIntervalsChanged();
}

void testDurations(Context *context, RideItem *ride)
{
    testKeptBests(context, ride);
    testMoreDurations(context, ride);
    compareDurations(context, ride);
}

}
#endif
