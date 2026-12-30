// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_durations_h
#define GC_baseline_durations_h

// The bests of an athlete over some dates, and the Power Duration charts, with the athlete of durations.py. Included by baseline.cpp

#include "CompareDateRange.h"
#include "ChartOptions.h"
#include "CPPlot.h"
#include "CriticalPowerWindow.h"
#include "DataProcessor.h"
#include "Measures.h"
#include "RideFileCommand.h"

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
    for (const QPointF &p : old) if (const auto i = at.constFind(qRound(p.x())); i != at.constEnd()) most = std::max(most, std::abs(*i - p.y()));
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
        if (std::abs(*i - p.y()) > most) { most = std::abs(*i - p.y()); where = p.x(); }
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
            << prop("ani1", "int", model == 2 ? "180" : "120") << prop("ani2", "int", model == 3 ? "300" : model == 2 ? "240" : "200") << prop("aei1", "int", speed && model == 3 ? "420" : model == 1 ? "720" : "600") << prop("aei2", "int", speed && model == 3 ? "1800" : model == 3 ? "3000" : "1200")
            << prop("sani1", "int", "20") << prop("sani2", "int", "90") << prop("laei1", "int", "4000") << prop("laei2", "int", "30000")
            << prop("shading", "int", shade ? "1" : "0") << prop("showCSLinear", "bool", "1") << prop("useSelected", "int", "0");
        return all;
    };
    const auto say = [](const QString &what, const Durations &a, const Durations &b, const QString &want, double by = 0.01, int late = 0) {
        const auto check = [&](const char *is, bool ok, const QString &detail) { results.check(qPrintable(what + ": " + is), ok, detail); };
        check("the same bests", missing(a.bests, b.bests) == 0 && off(a.bests, b.bests) == 0 && a.bests.isEmpty() == b.bests.isEmpty(), apart(a.bests, b.bests));
        // the 2 and 3 parameter models were drawn a second early. Where by is 0 the old one had what it now says is no fit
        QVector<QPointF> later = a.model;
        for (QPointF &p : later) p.rx() += late;
        if (by > 0) check("the same model", b.model.count() > 1000 && off(later, b.model) < by, apart(later, b.model));
        else check("the old model was another, as that was no fit", b.model.isEmpty() || off(later, b.model) > 1, apart(later, b.model));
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
        { "CP 295 W | W' 6.1 kJ | Pmax 360 W", "CP 270 W | W' 8.4 kJ | Z3Z4Z5Z6", "CV 12.8 kph | 04:42 min/km | D' 47 m | Z3Z4" },
        { "", "", "CV 3.3 kph | 01:48 min/100m | D' 12 m | Z1Z2Z3Z4Z5Z6" } };
    int k = 0;
    results.check("there is an activity of each sport", some.count() == 3, QString::number(some.count()));
    for (RideItem *r : some) {
        const QString on = r->sport + " " + r->dateTime.date().toString(Qt::ISODate) + ", ";
        say(on + "2 months, efforts, CP3 to tests", oldDurations(context, r, DateRange(), old(false, false, "Last 2 months", 2, true, true, true, false)),
            newDurations(context, r, DateRange(), "\"$months\":2,\"$model\":\"cp3\",\"$fit\":\"leastsquares\",\"$to\":1,\"$shade\":0,\"$efforts\":1", "", "durations-efforts-" + r->sport), want[k][0], k == 1 ? 0.5 : 0, 1);
        say(on + "3 months, shaded, CP2 to tests", oldDurations(context, r, DateRange(), old(false, false, "Last 3 months", 1, true, true, false, true)),
            newDurations(context, r, DateRange(), "\"$months\":3,\"$model\":\"cp2\",\"$fit\":\"leastsquares\",\"$to\":1", "", "durations-shaded-" + r->sport), want[k][1], k == 2 ? 0 : 0.5, 1);
        say(on + "3 months, speed, CP2 to tests", oldDurations(context, r, DateRange(), old(false, true, "Last 3 months", 1, true, true, false, true)),
            newDurations(context, r, DateRange(), "\"$series\":\"SPEED\",\"$months\":3,\"$model\":\"cp2\",\"$fit\":\"leastsquares\",\"$to\":1", "", "durations-speed-" + r->sport), want[k][2], some.first() == r ? 0 : 0.05, 1);
        k++;
    }
    say("a year, Extended", oldDurations(context, NULL, all, old(true, false, "", 3, false, false, false, true)), newDurations(context, NULL, all, "", "", "durations-year"), all5 + " | CP 249 W | W' 30.7 kJ | Pmax 412 W | Z2Z3Z4Z5Z6Z7");
    say("a year, CP2 envelope, unshaded", oldDurations(context, NULL, all, old(true, false, "", 1, false, false, false, false)), newDurations(context, NULL, all, "\"$model\":\"cp2\",\"$shade\":0", "", "durations-cp2"), all5 + " | CP 262 W | W' 19.4 kJ", 0.01, 1);
    say("a year, CP3 envelope", oldDurations(context, NULL, all, old(true, false, "", 2, false, false, false, false)), newDurations(context, NULL, all, "\"$model\":\"cp3\",\"$shade\":0", "", "durations-cp3"), all5 + " | CP 273 W | W' 9.5 kJ | Pmax 469 W", 0.01, 1);
    for (const char *of : { "isRun", "isSwim" })
        say(QString("a year of speed, Extended, ") + of, oldDurations(context, NULL, all, QList<QStringList> { prop("filter", "QString", QString("filter:") + of) } + old(true, true, "", 3, false, false, false, true)),
            newDurations(context, NULL, all, "\"$series\":\"SPEED\"", QString(",\"filter\":\"filter:%1 \"").arg(of), QString("durations-") + of), QString(of) == "isRun" ? "CV 12.5 kph | 04:48 min/km | D' 109 m | Vmax 13.4 kph | Z3Z4" : "CV 3.3 kph | 01:51 min/100m | D' 28 m | Vmax 3.7 kph | Z1Z2Z3Z4Z5Z6");
}

// what is said with a best when it is pointed at: its day, and its pace
void testBestReadout(Context *context, RideItem *ride)
{
    using namespace ChartEngine;
    const QDate epoch(1900, 1, 1);
    const auto open = [&](bool trends, const QString &values, const QString &more) {
        std::unique_ptr<GcChartWindow> holds(GcWindowRegistry::newGcWindow(trends ? GcWindowTypes::UserTrends : GcWindowTypes::UserAnalysis, context));
        holds->resize(900, 500);
        holds->setProperty("settings", QString("{\"title\":\"T \",\"legendpos\":2,\"orientation\":2,\"kind\":\"durations\",\"values\":{%1}%2}").arg(values, more));
        holds->show();
        UserChart *chart = holds->findChild<UserChart*>();
        if (trends) chart->setDateRange(DateRange(QDate(2026, 1, 1), QDate(2026, 12, 31)));
        settle(50);
        return holds;
    };
    const auto on = [](GcChartWindow *holds, const QString &name, int secs) {
        ChartScene *s = engines(holds).value(0).scene();
        for (const SeriesSpec &one : s->spec().series) if (one.name == name) {
            const Column &xs = *one.data->column(one.x);
            int best = 0;
            for (int i=0; i<xs.count(); i++) if (std::abs(xs[i] - secs) < std::abs(xs[best] - secs)) best = i;
            s->move(QPointF(s->position(one.id, best).x(), s->plot().center().y()));
            return std::tuple(s->readout(one.id), int(xs[best]), (*one.data->column(one.y))[best]);
        }
        return std::tuple(QString(), 0, 0.0);
    };
    // the best of any activity is on the day of one that has it
    const auto dayOf = [&](RideFile::SeriesType series, const QString &said, int secs, double value, const std::function<bool(const RideItem *)> &counts) {
        const QRegularExpressionMatch m = QRegularExpression("([0-9]{2} [A-Za-z]{3} [0-9]{4})\\)$").match(said);
        const QDate day = QLocale::c().toDate(m.captured(1), "dd MMM yyyy");
        for (RideItem *r : context->athlete->rideCache->rides()) if (r->dateTime.date() == day && counts(r))
            if (const auto &own = r->fileCache()->meanMaxArray(series); own.count() > secs && std::abs(own[secs] - value) < 0.01) return true;
        return false;
    };
    const auto any = [](const RideItem *) { return true; };
    for (int secs : { 5, 60, 300, 1200 }) {
        std::unique_ptr<GcChartWindow> year = open(true, "", "");
        const auto [said, at, value] = on(year.get(), "Bests", secs);
        results.check(qPrintable(QString("a best of %1 s says which day it is from").arg(secs)), dayOf(RideFile::watts, said, at, value, any), said);
        if (secs == 300) {
            const ChartScene *s = engines(year.get()).value(0).scene();
            results.check("and has the colors of the zones still", std::any_of(s->spec().series.begin(), s->spec().series.end(), [](const SeriesSpec &one) { return one.name == "Bests" && one.tint >= 0; }));
            engines(year.get()).value(0).widget->view()->charts().move(QPointF(s->position("Bests", 300).x(), s->plot().center().y()));
            settle(20);
            year->grab().save(out.filePath("durations-readout.png"));
        }
    }
    {
        std::unique_ptr<GcChartWindow> year = open(true, "\"$efforts\":1,\"$shade\":0", "");
        const auto [said, at, value] = on(year.get(), "Best efforts", 600);
        results.check("a best effort says it too", dayOf(RideFile::watts, said, at, value, any), said);
        std::unique_ptr<GcChartWindow> own = open(false, "", "");
        own->findChild<UserChart*>()->setRide(ride);
        settle(50);
        const auto [mine, then, watts] = on(own.get(), "Bests", 300);
        results.check("so does one of the months before an activity", dayOf(RideFile::watts, mine, then, watts, any), mine);
        results.check("and the curve of the activity itself has no need to", !std::get<0>(on(own.get(), "Activity", 300)).isEmpty() && !std::get<0>(on(own.get(), "Activity", 300)).contains("("), std::get<0>(on(own.get(), "Activity", 300)));
    }
    for (const char *of : { "isRun", "isSwim" }) {
        const bool runs = !qstrcmp(of, "isRun");
        std::unique_ptr<GcChartWindow> year = open(true, "\"$series\":\"SPEED\"", QString(",\"filter\":\"filter:%1 \"").arg(of));
        const PaceZones *zones = context->athlete->paceZones(!runs);
        const double conversion = GlobalContext::context()->useMetricUnits ? 1 : MILES_PER_KM;
        for (const char *name : { "Bests", "Model" }) {
            const auto [said, at, value] = on(year.get(), name, 300);
            const QString pace = zones->kphToPaceString(value / conversion, zones->metricPace()) + " " + zones->paceUnits(zones->metricPace());
            const bool best = !qstrcmp(name, "Bests");
            results.check(qPrintable(QString("%1 of speed, %2, has a pace").arg(name, of)), said.contains("(" + pace) && (!best || dayOf(RideFile::kph, said, at, value / conversion, [&](const RideItem *r) { return runs ? r->isRun : r->isSwim; })), said);
        }
    }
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

// each of the functions these charts use, against what it has to give
void testDurationFormulas(Context *context, RideItem *ride)
{
    const auto number = [&](const QString &program) { return DataFilter(NULL, context, program).evaluate(ride, NULL).number(); };
    const auto is = [&](const char *what, const QString &program, double want, double by = 1e-6) { const double got = number(program); results.check(what, std::abs(got - want) <= by, QString("%1, for %2").arg(got).arg(want)); };
    const auto text = [&](const char *what, const QString &program, const QString &want) { const QString got = DataFilter(NULL, context, program).evaluate(ride, NULL).string(); results.check(what, got == want, got); };

    // 200 W and 12 kJ
    const QString line = "secs <- c(180, 300, 480, 720, 1200); fit <- pdfit(cp2, leastsquares, secs, sapply(secs, 200 + 12000/x));";
    is("pdfit() finds the CP it was made with", "{ " + line + " pdmodel(fit, cp); }", 200, 0.5);
    is("and the W'", "{ " + line + " pdmodel(fit, w'); }", 12000, 100);
    is("pdmodel() is of the second it is asked for", "{ " + line + " pdmodel(fit, 300); }", 240, 0.5);
    is("and of each of them", "{ " + line + " sum(pdmodel(fit, c(300, 1200))); }", 450, 1);
    is("there is no CP in sprints", "{ length(pdfit(cp2, leastsquares, c(10, 30, 60), c(900, 600, 400))); }", 0);
    is("nor with three parameters", "{ length(pdfit(cp3, leastsquares, c(5, 10, 30, 60), c(1000, 900, 600, 400))); }", 0);
    is("tests of 3, 12 and 20 minutes are enough, a second over as they are", "{ secs <- c(181, 721, 1201); pdmodel(pdfit(cp2, leastsquares, secs, sapply(secs, 200 + 12000/x)), cp); }", 200, 0.5);
    is("two of the same length are one, and a sprint does not help", "{ length(pdfit(cp2, leastsquares, c(5, 1200, 1200), c(800, 250, 251))); }", 0, 0.01);
    is("a variable may be called interval", "{ secs <- c(1, 2, 3, 4, 5); interval <- c(10, 10, 10, 10, 10); max(meanmax(secs, interval)); }", 10, 0.01);
    is("comparing() is 0 when nothing is", "{ comparing(); }", 0);
    is("a model may be asked for by another of the same kind", "{ " + line + " other <- pdfit(cp2, leastsquares, secs, sapply(secs, 100 + 12000/x)); sum(pdmodel(fit, c(pdmodel(other, 1200) + 190, 300))); }", 480, 1);
    is("no time is as a second", "{ estimate(cp2, 0) - estimate(cp2, 1); }", 0);
    {
        // two threads have a model each
        DataFilter owner(NULL, context, "{ 1; }");
        DataFilterRuntime one, two;
        one.owner = &owner;
        PDModel *first = one.model(0);
        two = one;
        const DataFilterRuntime three(one);
        results.check("a copy of a program has models of its own", first && one.model(0) == first && two.model(0) != first && three.models.made.empty());
    }

    // estimate() of a duration, by what it says CP and W' are
    is("there is an estimate", "{ estimate(cp2, cp) > 100; }", 1);
    is("estimate() is of the second it is asked for", "{ estimate(cp2, 60) - estimate(cp2, cp) - estimate(cp2, w')/60; }", 0, 0.05);
    is("which sport it is", QString("{ sport(run)*4 + sport(swim)*2 + sport(ride); }"), ride->isRun * 4 + ride->isSwim * 2 + ride->isBike);
    const auto overDates = [&](const QString &program, QDate from, QDate to) {
        DataFilter filter(NULL, context, program);
        return filter.evaluate(DateRange(from, to)).number();
    };
    QDate run;
    for (const RideItem *r : context->athlete->rideCache->rides()) if (r->isRun && !r->planned) {
        int others = 0;
        for (const RideItem *o : context->athlete->rideCache->rides()) others += o->dateTime.date() == r->dateTime.date() && !o->isRun;
        if (!others) run = r->dateTime.date();
    }
    results.check("for dates it is of all the activities", run.isValid() && overDates("{ sport(run); }", run, run) == 1 && overDates("{ sport(ride); }", run, run) == 0 && overDates("{ sport(run); }", QDate(2026, 1, 1), QDate(2026, 12, 31)) == 0
                  && overDates("{ sport(run) + sport(ride) + sport(swim); }", QDate(1990, 1, 1), QDate(1990, 1, 2)) == 0, run.toString());

    // both ways round
    for (const char *program : { "{ parameters { $s <- series(\"Data\", HEARTRATE); } $s = POWER; }", "{ parameters { $s <- series(\"Data\", HEARTRATE); } POWER = $s; }" })
        is("a series that is chosen is compared by which it is", program, 0);
    is("and is the one it is", "{ parameters { $s <- series(\"Data\", HEARTRATE); } HEARTRATE = $s; }", 1);
    text("string() of a number is that number", "{ string(12.5); }", "12.5");
    const QDate epoch(1900, 1, 1), on(2026, 3, 31);
    is("monthsbefore() is as the dates of a season", QString("{ monthsbefore(%1, 1); }").arg(epoch.daysTo(on)), epoch.daysTo(SeasonLength(0, 1, 0).substractFrom(on)));
    const bool metric = context->athlete->paceZones(false)->metricPace();
    for (bool km : { true, false }) {
        appsettings->setValue(GC_PACE, km);
        text(km ? "a pace is by its setting, per km" : "and per mile", "{ pacestring(12, run); }", km ? "05:00 min/km" : "08:03 min/mile");
        is("which config() has", "{ config(runpace); }", km);
    }
    appsettings->setValue(GC_PACE, metric);
    double references = 0;
    for (const RideFilePoint *p : ride->ride()->referencePoints()) if (p->watts > 0) references += p->watts;
    is("references() are those of the activity", "{ sum(references(POWER)); }", references, 0.01);

    // also of one that has not been opened, from the first thing the program of a chart does
    bool unopened = false;
    for (RideItem *r : context->athlete->rideCache->rides()) {
        if (r == ride || r == context->currentRideItem() || r->isOpen()) continue;
        double has = 0;
        for (const RideFilePoint *p : r->ride()->referencePoints()) if (p->watts > 0) has += p->watts;
        r->close();
        if (has <= 0) continue;
        unopened = true;
        const double filtered = DataFilter(NULL, context, "{ sum(references(POWER)); }").evaluate(r, NULL).number();
        results.check("a filter does not open it", filtered == 0 && !r->isOpen(), QString::number(filtered));
        UserChartData chart(context, NULL, "{ init { a <- sum(references(POWER)); } x { 1; } y { a; } }", false);
        chart.compute(r, Specification(), DateRange());
        results.check("and a chart of it does", std::abs(chart.y.number() - has) < 0.01, QString("%1, for %2").arg(chart.y.number()).arg(has));
        r->close();
        break;
    }
    results.check("there is one that is not open", unopened);

    // 1 second is always one, and else it is the furthest above the line of each day
    QVector<double> bests { 0 };
    QVector<QDate> dates { QDate() };
    for (int t=1; t<=1500; t++) {
        bests << 200 + 10000.0/t + (t == 50 ? 100 : t == 300 ? 20 : 0);
        dates << (t == 700 ? QDate() : t < 100 ? QDate(2026, 1, 1) : QDate(2026, 2, 1));
    }
    const QVector<int> kept = RideFileCache::bestEfforts(bests, dates);
    QStringList said;
    for (int t : kept) said << QString::number(t);
    results.check("the best efforts are one for each day", kept == QVector<int>({ 1, 50, 300 }), said.join(", "));

    // 30 seconds of 200 W, a minute without a sample, and 30 more
    RideFile stops(QDateTime(QDate(2026, 1, 1), QTime(9, 0)), 1);
    for (int t=0; t<120; t++) if (t < 30 || t >= 90) stops.appendPoint(t, 0, 0, 0, 0, 0, 200, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    stops.setDataPresent(RideFile::watts, true);
    stops.context = context;
    IntervalItem all;
    all.start = 0;
    all.stop = 119;
    const QVector<double> part = RideFileCache::meanMaxOf(&stops, Specification(&all, 1), RideFile::watts);
    results.check("a pause counts as nothing in the bests of an interval", part.count() > 100 && std::abs(part[30] - 200) < 1 && part[100] < 110, QString("%1, %2 and %3").arg(part.count()).arg(part.value(30)).arg(part.value(100)));
}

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

    // least squares may still be chosen when the model is changed to one that has none
    const auto modelOf = [&](const QString &values) { return newDurations(context, NULL, DateRange(QDate(2026, 1, 1), QDate(2026, 12, 31)), values, ""); };
    const Durations envelope = modelOf("\"$model\":\"ext\""), squares = modelOf("\"$model\":\"ext\",\"$fit\":\"leastsquares\"");
    results.check("Extended is the same whatever fit was chosen", envelope.model.count() > 1000 && envelope.model == squares.model && envelope.said == squares.said, squares.said);

    // only what has bests has any
    const Durations slope = modelOf("\"$series\":\"SLOPE\"");
    results.check("there are no bests of a series that has none", slope.bests.isEmpty() && slope.said.contains("ERROR"), slope.said.left(200));
    const QList<FormulaParameter> has = FormulaParameters::in("{ parameters { $s <- series(\"Data\", POWER, bests); } x { 1; } }");
    results.check("and they are not offered", has.count() == 1 && has[0].bests && RideFileCache::hasMeanMax(RideFile::watts) && !RideFileCache::hasMeanMax(RideFile::alt));

    if (has.count() == 1) {
        DataPicker picker(has[0], "POWER", true);
        const QTreeWidget *offered = picker.findChild<QTreeWidget*>();
        QStringList all;
        for (int i=0; offered && i<offered->topLevelItemCount(); i++) all << offered->topLevelItem(i)->data(0, Qt::UserRole).toString();
        results.check("the list has only those", all.contains("POWER") && all.contains("HEARTRATE") && !all.contains("SLOPE") && !all.contains("INDEX"), all.join(", "));
    }

    // a pace has a setting of its own, besides the units
    const QVariant pace = appsettings->value(NULL, GC_PACE, true);
    appsettings->setValue(GC_PACE, false);
    const Durations miles = newDurations(context, NULL, DateRange(QDate(2026, 1, 1), QDate(2026, 12, 31)), "\"$series\":\"SPEED\"", ",\"filter\":\"filter:isRun \"");
    appsettings->setValue(GC_PACE, pace);
    results.check("a run has its pace and D' by the setting for them", miles.said.contains("07:4") && miles.said.contains("min/mile | D' 119 yd") && miles.said.contains("CV 12.5 kph"), miles.said);

    testDurationFormulas(context, ride);
    testBestReadout(context, ride);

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
    results.check("a curve for each selected interval", two.count() == 2 && some.count() == none.count() + 2 && some.contains(two[0]->name) && some.contains(two[1]->name), some.join(", "));
    const QList<QStringList> rows = chart->findChild<UserChart*>()->rows();
    results.check("and a column of numbers for each", !rows.isEmpty() && two.count() == 2 && rows[0].filter(two[0]->name).count() && rows[0].filter(two[1]->name).count(), rows.value(0).join(", "));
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
    const QStringList left = chart->findChild<UserChart*>()->rows().value(0);
    results.check("nor any numbers", two.count() == 2 && left.filter(two[0]->name).isEmpty() && left.filter(two[1]->name).isEmpty(), left.join(", "));

    // many of them. testPause() has that they are kept
    QVector<IntervalItem*> many;
    for (int i=0; i<50; i++) many << ride->newInterval(QString("Part %1").arg(i+1), i*120, i*120+600, 0, 0, Qt::black, false);
    for (IntervalItem *i : many) i->selected = true;
    QElapsedTimer timer;
    timer.start();
    chart->findChild<UserChart*>()->refresh();
    const double first = timer.nsecsElapsed() / 1e6;
    timer.start();
    chart->findChild<UserChart*>()->refresh();
    const double again = timer.nsecsElapsed() / 1e6;
    results.check("a curve for each of 50 selected intervals", names(chart.get()).count() == none.count() + 50, QString("%1 ms, then %2").arg(first).arg(again));
    for (IntervalItem *i : many) { i->selected = false; ride->removeInterval(i); }
    chart->findChild<UserChart*>()->refresh();

    // more of them than there are hues
    many.clear();
    for (int i=0; i<300; i++) many << ride->newInterval(QString("Lap %1").arg(i+1), i*10, i*10+60, 0, 0, Qt::black, false);
    many[20]->selected = many[120]->selected = true;
    chart->findChild<UserChart*>()->refresh();
    QStringList colors;
    for (const ChartEngine::SeriesSpec &s : engines(chart.get()).value(0).scene()->spec().series) if (s.name.startsWith("Lap ")) colors << s.color.name();
    results.check("with 300 intervals two have a color each", colors.count() == 2 && colors[0] != colors[1], colors.join(", "));
    for (IntervalItem *i : many) { i->selected = false; ride->removeInterval(i); }
    chart->findChild<UserChart*>()->refresh();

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

// the curve of an interval with a minute that was not recorded, as the chart has it
void testPause(Context *context, RideItem *ride)
{
    IntervalItem *of = NULL;
    for (IntervalItem *i : ride->intervals()) if (!of && i->stop - i->start >= 180 && i->stop - i->start < 1800) of = i;
    results.check("there is an interval to pause in", of);
    if (!of) return;
    IntervalItem part; // an edit makes the intervals again
    part.start = of->start;
    part.stop = of->stop;
    const int from = ride->ride()->timeIndex(part.start + 60);
    const QVector<double> before = ride->bestsOf(Specification(&part, 1), RideFile::watts);
    results.check("the bests of an interval are kept", before.count() > 100 && ride->bestsOf(Specification(&part, 1), RideFile::watts).constData() == before.constData());
    // which need not work out other series to have those of what was recorded
    for (RideFile::SeriesType series : { RideFile::watts, RideFile::wattsKg, RideFile::IsoPower, RideFile::xPower, RideFile::cad, RideFile::hr, RideFile::kph, RideFile::nm, RideFile::vam }) {
        const Specification spec(&part, 1);
        RideFile whole(ride->ride());
        for (RideFileIterator it(ride->ride(), spec); it.hasNext(); ) whole.appendPoint(*it.next());
        whole.recalculateDerivedSeries();
        QVector<float> want;
        MeanMaxComputer(&whole, want, series).run();
        QVector<double> bests;
        if (want.count()) RideFileCache::doubleArray(bests, want, series);
        results.check(qPrintable(QString("the bests of an interval are the same without them, %1").arg(RideFile::seriesName(series))), bests == RideFileCache::meanMaxOf(ride->ride(), spec, series), QString::number(bests.count()));
    }
    // one that the Editor chart does not have, as that tells the activity of an edit too
    for (RideItem *other : context->athlete->rideCache->rides()) {
        if (other == ride || other == context->currentRideItem() || other->sport != ride->sport || !other->ride() || other->ride()->dataPoints().count() < 1000) continue;
        const Specification some(&part, 1);
        const QVector<double> whole = other->bestsOf(some, RideFile::watts);
        QVector<double> during; // what a chart that draws itself when it is told of an edit has
        const auto told = QObject::connect(other->ride()->command, &RideFileCommand::endCommand, other, [&]() { during = other->bestsOf(some, RideFile::watts); });
        other->ride()->command->deletePoints(other->ride()->timeIndex(part.start + 60), 60);
        results.check("until the activity is edited", !during.isEmpty() && during != whole);
        other->ride()->command->undoCommand();
        results.check("or that is undone", !whole.isEmpty() && during == whole);
        QObject::disconnect(told);
        break;
    }
    // nor when the time of a sample is said to be another
    const double every = ride->ride()->recIntSecs();
    ride->ride()->setRecIntSecs(2 * every);
    results.check("another recording interval is another curve", ride->bestsOf(Specification(&part, 1), RideFile::watts) == RideFileCache::meanMaxOf(ride->ride(), Specification(&part, 1), RideFile::watts)
                  && ride->bestsOf(Specification(&part, 1), RideFile::watts) != before);
    ride->ride()->setRecIntSecs(every);

    // a tool that changes the samples, which are rounded for the bests
    DataProcessor *halve = DataProcessorFactory::instance().getProcessors().value("::FixRunningCadence", NULL);
    const QVector<double> cadence = ride->bestsOf(Specification(&part, 1), RideFile::cad);
    const bool halved = halve && halve->postProcess(ride->ride(), NULL, "");
    const QVector<double> half = ride->bestsOf(Specification(&part, 1), RideFile::cad);
    results.check("nor when a tool halves the cadence", halved && cadence.value(10) > 0 && std::abs(half.value(10) - cadence.value(10) / 2) <= 0.5, QString("%1, of %2").arg(half.value(10)).arg(cadence.value(10)));
    ride->ride()->command->undoCommand();
    results.check("which can be undone", ride->bestsOf(Specification(&part, 1), RideFile::cad) == cadence);

    ride->ride()->command->deletePoints(from, 60);
    double sum = 0;
    for (const RideFilePoint *p : ride->ride()->dataPoints()) if (p->secs >= part.start && p->secs <= part.stop) sum += p->watts;
    const double want = sum / (part.stop - part.start + 1);
    of = NULL;
    for (IntervalItem *i : ride->intervals()) if (!of && i->start == part.start && i->stop == part.stop) of = i;
    results.check("the interval is still there", of);
    const auto perKg = [&]() { return ride->bestsOf(Specification(&part, 1), RideFile::wattsKg).value(10) * ride->ride()->getWeight(); };
    const double heavy = perKg();
    MeasuresGroup *body = context->athlete->measures->getGroup(Measures::BodySymbol);
    QList<Measure> measured = body->measures(), others = measured;
    for (Measure &one : others) one.values[0] = 50;
    const double old = ride->ride()->getWeight();
    body->setMeasures(others); // which does not tell the activity
    results.check("another weight is another curve", ride->ride()->getWeight() == 50 && old != 50 && std::abs(perKg() - heavy) < 0.5, QString("%1 and %2 W, for %3 kg").arg(heavy).arg(perKg()).arg(old));
    body->setMeasures(measured);
    if (!of) return;
    of->selected = true;
    const std::unique_ptr<GcChartWindow> holds = openSaved(context, 46, { { "settings", "QString", "{\"title\":\"T \",\"legendpos\":2,\"orientation\":2,\"kind\":\"durations\"}" } });
    holds->show();
    UserChart *chart = holds->findChild<UserChart*>();
    chart->setRide(ride);
    settle(20);
    QVector<double> y;
    for (const GenericSeriesInfo &s : chart->*get(UserChartSeries())) if (s.name == "Selected intervals") y = s.yseries;
    of->selected = false;
    results.check("a pause counts as nothing on the chart too", !y.isEmpty() && std::abs(y.last() - want) < 1.5, QString("%1 at %2 s, for %3").arg(y.isEmpty() ? 0 : y.last()).arg(y.count()).arg(want));
}

void testDurations(Context *context, RideItem *ride)
{
    testKeptBests(context, ride);
    testMoreDurations(context, ride);
    compareDurations(context, ride);
    testPause(context, ride); // last, as it changes the activity
}

}
#endif
