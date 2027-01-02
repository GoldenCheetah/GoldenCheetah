// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_linked_h
#define GC_baseline_linked_h

// The charts of an activity show what is pointed at and selected in each other, and an interval that is pointed
// at in a list. Included by baseline.cpp, after durations.h.

#include "IntervalTreeView.h"

namespace {

void testLinked(Context *context, RideItem *ride)
{
    using namespace ChartEngine;
    results.chart = "linked";
    const auto check = [](const QString &what, bool ok, const QString &got = QString()) { results.check(qPrintable(what), ok, got); };
    context->ride = ride;

    const QString line = "{\"title\":\"Line\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1,\"SERIES\":[{\"name\":\"Power\",\"program\":\"{ x { samples(SECS); } y { samples(POWER); } }\",\"xname\":\"Time\",\"yname\":\"Watts\",\"line\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true}],"
                         "\"AXES\":[{\"name\":\"Time\",\"type\":2,\"orientation\":1,\"visible\":true},{\"name\":\"Watts\",\"type\":0,\"orientation\":2,\"visible\":true}]}";
    const auto kind = [](const char *id) { return QString("{\"title\":\"%1\",\"legendpos\":2,\"orientation\":2,\"kind\":\"%1\"}").arg(id); };
    struct Open { QString name; std::unique_ptr<GcChartWindow> window; UserChart *chart; ChartScene *scene() const { return engines(chart).value(0).scene(); } };
    std::vector<Open> all;
    const auto open = [&](const QString &name, const QString &settings) {
        Open o { name, openSaved(context, 46, { { "settings", "QString", settings } }), NULL };
        o.window->resize(700, 450);
        o.window->show();
        o.chart = o.window->findChild<UserChart*>();
        o.window->setProperty("ride", QVariant::fromValue<RideItem*>(ride));
        o.chart->setRide(ride);
        all.push_back(std::move(o));
    };
    open("line", line);
    for (const char *id : { "scatter", "pfpv", "hrpw", "histogram", "durations" }) open(id, kind(id));
    settle(100);
    const auto by = [&](const char *name) -> Open& { return *std::find_if(all.begin(), all.end(), [&](const Open &o) { return o.name == name; }); };
    const auto dots = [](const ChartScene *s) { DrawList l; s->drawOverlay(l); int n = 0; for (const auto &d : l) if (const Shape *e = std::get_if<Shape>(&d)) n += e->kind == Shape::Ellipse; return n; };
    struct Shown { int grey = 0, chosen = 0, curves = 0; };
    const auto shown = [](const ChartScene *s) {
        DrawList l;
        s->draw(l);
        Shown n;
        for (const auto &d : l) {
            if (const Points *p = std::get_if<Points>(&d)) { if (p->selecting) n.grey += p->x->count(); else n.chosen += p->x->count(); }
            if (const Curve *c = std::get_if<Curve>(&d)) { n.curves++; if (c->selecting) n.grey++; }
        }
        return n;
    };
    const auto say = [](const Shown &s) { return QString("%1 grey, %2 not, %3 curves").arg(s.grey).arg(s.chosen).arg(s.curves); };
    for (const Open &o : all) for (const GenericSeriesInfo &s : o.chart->*get(UserChartSeries()))
        if (s.user1) for (const QString &e : static_cast<UserChartData*>(s.user1)->program->getErrors()) check(o.name + " has no errors", false, s.name + ": " + e);

    // which say when their samples were
    QStringList timed;
    for (const Open &o : all) for (const SeriesSpec &s : o.scene()->spec().series) if (s.moment >= 0) { timed << o.name + "/" + s.name; }
    check("scatters and lines say when each sample was", timed.contains("line/Power") && timed.filter("scatter/").count() >= 1 && timed.filter("pfpv/").count() >= 1 && timed.filter("hrpw/").count() == 1, timed.join(", "));
    check("and histograms and durations do not", timed.filter("histogram/").isEmpty() && timed.filter("durations/").isEmpty(), timed.join(", "));
    {
        // each dot is what was recorded then
        const auto &points = ride->ride()->dataPoints();
        QHash<double, const RideFilePoint*> at;
        for (const RideFilePoint *p : points) at.insert(p->secs, p);
        int wrong = 0, count = 0;
        const GenericSeriesInfo &s = (by("scatter").chart->*get(UserChartSeries()))[0];
        for (int i=0; i<s.moments.count(); i++, count++) if (const RideFilePoint *p = at.value(s.moments[i]); !p || std::abs(p->watts - s.yseries[i]) > 0.01) wrong++;
        check("which is right for every dot of a scatter", count > 1000 && !wrong && count == s.yseries.count(), QString("%1 wrong of %2").arg(wrong).arg(count));
    }

    // a moment, from the line and from a scatter
    const auto point = [&](Open &o, QPointF at) { engines(o.chart).value(0).widget->view()->charts().move(at); settle(5); };
    const auto away = [&](Open &o) { engines(o.chart).value(0).widget->view()->charts().leave(); settle(5); };
    const Column &watts = *by("line").scene()->spec().series[0].data->column(1);
    const auto &recorded = *by("scatter").scene()->spec().series[0].data->column(by("scatter").scene()->spec().series[0].moment);
    const double when = recorded[recorded.count() / 2];
    int sample = 0;
    const Column &secs = *by("line").scene()->spec().series[0].data->column(0);
    while (sample < secs.count() - 1 && secs[sample] < when) sample++;
    const QString id = by("line").scene()->spec().series[0].id;
    point(by("line"), QPointF(by("line").scene()->position(id, sample).x(), by("line").scene()->plot().center().y()));
    check("pointing at a line puts a dot on each scatter", dots(by("scatter").scene()) >= 2 && dots(by("pfpv").scene()) + dots(by("hrpw").scene()) >= 2, QString("%1 %2 %3").arg(dots(by("scatter").scene())).arg(dots(by("pfpv").scene())).arg(dots(by("hrpw").scene())));
    check("and none on what has no time in it", dots(by("histogram").scene()) == 0 && dots(by("durations").scene()) == 0);
    away(by("line"));
    check("which go with the pointer", dots(by("scatter").scene()) == 0 && dots(by("pfpv").scene()) == 0);
    point(by("scatter"), by("scatter").scene()->position(by("scatter").scene()->spec().series[0].id, recorded.count() / 2));
    const int picked = by("scatter").scene()->picked().sample;
    const double said = picked < 0 ? -1 : recorded[picked];
    int there = 0;
    while (there < secs.count() - 1 && secs[there] < said) there++;
    check("pointing at a dot shows the value then on a line", by("line").scene()->readout(id).toDouble() == std::round(watts[there]), by("line").scene()->readout(id) + QString(", and %1 then").arg(watts[there]));
    by("scatter").window->hide();
    settle(20);
    check("nothing is left of a chart that is hidden", by("line").scene()->readout(id).isEmpty());
    by("scatter").window->show();
    settle(20);
    away(by("scatter"));

    // a stretch
    const auto drag = [&](double from, double to) {
        ChartGroup &g = engines(by("line").chart).value(0).widget->view()->charts();
        const QRectF p = by("line").scene()->plot();
        g.press(QPointF(p.left() + p.width() * from, p.center().y()));
        g.move(QPointF(p.left() + p.width() * to, p.center().y()));
        g.release(QPointF(p.left() + p.width() * to, p.center().y()));
        settle(5);
    };
    drag(0.2, 0.4);
    const Shown some = shown(by("scatter").scene());
    check("a stretch that is selected on a line is all that has color on a scatter", some.grey > 0 && some.chosen > 0 && some.chosen < some.grey / 2, say(some));
    by("scatter").window->hide();
    by("line").window->hide();
    settle(20);
    check("a selection that can't be seen is not shown by others", shown(by("pfpv").scene()).grey == 0, say(shown(by("pfpv").scene())));
    by("line").window->show();
    by("scatter").window->show();
    settle(50);
    check("and is again when it can", shown(by("scatter").scene()).grey > 0 && shown(by("pfpv").scene()).grey > 0, say(shown(by("scatter").scene())));
    by("pfpv").chart->refresh();
    check("a chart that is drawn again has it still", shown(by("pfpv").scene()).grey > 0);

    // on what has no time in it, the curve that an interval of that time would have
    const auto lastCurve = [&](const char *name) {
        DrawList l;
        by(name).scene()->draw(l);
        Column::Handle y;
        for (const auto &d : l) if (const Curve *c = std::get_if<Curve>(&d)) if (!c->fill) y = c->y;
        return y ? std::vector<double>(y->values().begin(), y->values().end()) : std::vector<double>();
    };
    const auto clear = [&]() {
        ChartGroup &g = engines(by("line").chart).value(0).widget->view()->charts();
        g.key(Qt::Key_Escape, false);
        settle(5);
    };
    const qsizetype intervalsWere = ride->intervals().count();
    const bool dirtyWas = ride->isDirty();
    for (const char *name : { "histogram", "durations" }) {
        clear();
        const int without = shown(by(name).scene()).curves;
        drag(0.2, 0.4);
        check(QString("%1: a stretch that is selected has a curve").arg(name), shown(by(name).scene()).curves == without + 1, say(shown(by(name).scene())) + QString(", and %1 without").arg(without));
        const std::vector<double> one = lastCurve(name);
        drag(0.2, 0.6);
        check(QString("%1: which follows the drag").arg(name), !one.empty() && lastCurve(name) != one);
        by(name).chart->refresh();
        check(QString("%1: and is there when the chart is drawn again").arg(name), shown(by(name).scene()).curves == without + 1);
        clear();
        check(QString("%1: until nothing is selected").arg(name), shown(by(name).scene()).curves == without, say(shown(by(name).scene())));
    }
    {
        IntervalItem loose; // that the activity does not have
        loose.start = 101;
        loose.stop = 877;
        const QVector<double> one = ride->bestsOf(Specification(&loose, 1), RideFile::watts), two = ride->bestsOf(Specification(&loose, 1), RideFile::watts);
        check("the bests of a stretch are not kept, as there is one for each step of a drag", one.count() > 100 && one == two && one.constData() != two.constData());
    }
    check("a drag adds no interval, and does not change the activity", ride->intervals().count() == intervalsWere && ride->isDirty() == dirtyWas);
    drag(0.2, 0.4);

    // a program may ask for the metrics of it
    {
        const QString asks = "{\"title\":\"Asks\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1,\"SERIES\":[{\"name\":\"Mean\",\"program\":\"{ finalise { any <- sum(intervals(selected)) > 0; v <- intervals(Average_Power); } x { any ? c(1,2) : c(); } y { any ? c(v[0],v[0]) : c(); } }\",\"xname\":\"n\",\"yname\":\"Watts\",\"line\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true}],"
                             "\"AXES\":[{\"name\":\"n\",\"type\":0,\"orientation\":1,\"visible\":true},{\"name\":\"Watts\",\"type\":0,\"orientation\":2,\"visible\":true}]}";
        QList<bool> was;
        for (IntervalItem *i : ride->intervals()) { was << i->selected; i->selected = false; }
        open("asks", asks);
        settle(20);
        drag(0.2, 0.4);
        const auto s = by("asks").window->host()->linked(by("asks").chart).stretch;
        double sum = 0;
        int n = 0;
        for (const RideFilePoint *p : ride->ride()->dataPoints()) if (s && s->contains(p->secs)) { sum += p->watts; n++; }
        const std::vector<double> said = lastCurve("asks");
        check("a formula has the metrics of a stretch, and not 0", n > 100 && !said.empty() && std::abs(said[0] - sum / n) < 1, QString("%1, of %2").arg(said.empty() ? -1 : said[0]).arg(n ? sum / n : -1));
        all.pop_back();
        for (int i=0; i<was.count(); i++) ride->intervals()[i]->selected = was[i];
        settle(5);
    }

    // each of them when it is first asked for, and those of the samples there are now
    {
        const QString asks = "{\"title\":\"Two\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1,\"SERIES\":[{\"name\":\"Two\",\"program\":\"{ finalise { any <- sum(intervals(selected)) > 0; v <- c(intervals(Average_Power), intervals(Average_Heart_Rate), intervals(Average_Power)); } x { any ? c(1,2,3) : c(); } y { any ? v : c(); } }\",\"xname\":\"n\",\"yname\":\"Watts\",\"line\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true}],"
                             "\"AXES\":[{\"name\":\"n\",\"type\":0,\"orientation\":1,\"visible\":true},{\"name\":\"Watts\",\"type\":0,\"orientation\":2,\"visible\":true}]}";
        QList<bool> was;
        for (IntervalItem *i : ride->intervals()) { was << i->selected; i->selected = false; }
        open("two", asks);
        settle(20);
        clear();
        drag(0.2, 0.4);
        const auto s = by("two").window->host()->linked(by("two").chart).stretch;
        IntervalItem all1(ride, "all", s ? s->from : 0, s ? s->to : 0, 0, 0, 0, Qt::black, false, RideFileInterval::USER);
        QElapsedTimer t;
        t.start();
        all1.refresh();
        const double whole = t.nsecsElapsed() / 1e6;
        const std::vector<double> said = lastCurve("two");
        const double watts1 = all1.getForSymbol("average_power", true), beats = all1.getForSymbol("average_hr", true);
        check("a formula has each metric of a stretch that it asks for", said.size() == 3 && watts1 > 0 && beats > 0 && std::abs(said[0] - watts1) < 1e-6 && std::abs(said[1] - beats) < 1e-6 && said[2] == said[0], QString("%1 and %2").arg(watts1).arg(beats));
        {
            // a user metric asks for others, and does not say which
            const double want = all1.getForSymbol("coggan_tss", true), of = ride->getForSymbol("coggan_tss", true);
            RideMetricFactory &factory = RideMetricFactory::instance();
            UserMetricSettings settings;
            settings.symbol = "test_stress";
            settings.name = "Test Stress";
            settings.type = RideMetric::Total;
            settings.precision = 0;
            settings.aggzero = settings.istime = false;
            settings.conversion = 1;
            settings.conversionSum = 0;
            settings.program = "{ value { BikeStress; } count { Duration; } }";
            settings.fingerprint = settings.symbol + DataFilter::fingerprint(settings.program);
            factory.addMetric(UserMetric(context, settings));
            IntervalItem user(ride, "user", all1.start, all1.stop, 0, 0, 0, Qt::black, false, RideFileInterval::USER);
            user.metrics().clear();
            const RideMetric *m = factory.rideMetric("test_stress");
            const double tss = user.stretchMetric("test_stress", true);
            check("a user metric is of the stretch, and not of the whole ride", m && m->isUser() && want > 0 && std::abs(tss - want) < 0.01 && of > want * 1.5, QString("%1, for %2 of %3").arg(tss).arg(want).arg(of));
            factory.removeUserMetrics();
        }
        IntervalItem few(ride, "few", all1.start, all1.stop, 0, 0, 0, Qt::black, false, RideFileInterval::USER);
        few.metrics().clear();
        t.restart();
        few.stretchMetric("average_power", true);
        const double one = t.nsecsElapsed() / 1e6;
        check("and no others are worked out for it", one < whole / 3, QString("%1 ms, and %2 for them all").arg(one, 0, 'f', 2).arg(whole, 0, 'f', 1));
        for (RideFilePoint *p : ride->ride()->dataPoints()) p->watts += 50;
        by("two").chart->refresh();
        const std::vector<double> later = lastCurve("two");
        check("a stretch is of the samples there are, when they have changed", later.size() == 3 && !said.empty() && std::abs(later[0] - said[0] - 50) < 1, later.empty() ? QString() : QString::number(later[0]));
        for (RideFilePoint *p : ride->ride()->dataPoints()) p->watts -= 50;
        all.pop_back();
        for (int i=0; i<was.count(); i++) ride->intervals()[i]->selected = was[i];
        settle(5);
    }

    // an interval that is pointed at in the list
    IntervalItem *interval = NULL;
    for (IntervalItem *i : ride->intervals()) if (i->stop - i->start > 60 && i->stop - i->start < 0.8 * secs.highest() && (!interval || i->start > 0)) interval = i;
    check("there is an interval to point at", interval);
    if (!interval) return;
    clear();
    const int curves = shown(by("durations").scene()).curves, steps = shown(by("histogram").scene()).curves;
    drag(0.2, 0.4);
    const std::vector<double> ofStretch = lastCurve("durations");
    context->notifyIntervalHover(interval);
    settle(10);
    const Shown in = shown(by("scatter").scene());
    int count = 0;
    for (int i=0; i<recorded.count(); i++) count += recorded[i] >= interval->start && recorded[i] <= interval->stop;
    check("an interval that is pointed at comes before what is selected", in.chosen >= count && in.chosen != some.chosen && count > 0, QString("%1, %2 in it").arg(say(in)).arg(count));
    check("a histogram and durations have the curve of it", shown(by("durations").scene()).curves == curves + 1 && shown(by("histogram").scene()).curves == steps + 1, say(shown(by("durations").scene())) + "; " + say(shown(by("histogram").scene())));
    for (const char *name : { "scatter", "pfpv", "hrpw", "histogram", "durations", "line" }) by(name).chart->grab().save(out.filePath(QString("linked-%1.png").arg(name)));

    // which is that of the interval when it is selected
    for (const char *name : { "durations", "histogram" }) {
        const std::vector<double> pointed = lastCurve(name);
        context->notifyIntervalHover(NULL);
        settle(5);
        if (!qstrcmp(name, "durations")) check("and the stretch has its own again after it", !ofStretch.empty() && lastCurve(name) == ofStretch && ofStretch != pointed);
        QObject elsewhere;
        context->notifyStretchSelected(&elsewhere, ride, interval->start, interval->stop);
        settle(5);
        check(QString("%1: a stretch from the start to the stop of an interval has the curve of it").arg(name), !pointed.empty() && lastCurve(name) == pointed);
        context->notifyStretchSelected(&elsewhere, ride, std::nan(""), std::nan(""));
        settle(5);
        const bool was = interval->selected;
        QList<bool> others;
        for (IntervalItem *i : ride->intervals()) { others << i->selected; i->selected = i == interval; }
        by(name).chart->refresh();
        QVector<double> selected;
        for (const GenericSeriesInfo &s : by(name).chart->*get(UserChartSeries())) if (s.name == "Selected intervals") selected = s.yseries;
        for (int i=0; i<others.count(); i++) ride->intervals()[i]->selected = others[i];
        interval->selected = was;
        by(name).chart->refresh();
        // a step is two samples
        const int each = pointed.size() > size_t(selected.count()) ? 2 : 1;
        bool same = !selected.isEmpty() && int(pointed.size()) == (each == 1 ? selected.count() : 2 * selected.count() - 1);
        for (int i=0; same && i<selected.count(); i++) same = std::abs(pointed[size_t(i*each)] - selected[i]) < 1e-6;
        check(QString("%1: it is the curve it has when it is selected").arg(name), same, QString("%1 and %2").arg(pointed.size()).arg(selected.count()));
        context->notifyIntervalHover(interval);
        settle(5);
    }

    // it is quick, again and again
    QElapsedTimer timer;
    QStringList times;
    double most = 0;
    for (const char *name : { "scatter", "pfpv", "hrpw", "histogram", "durations" }) {
        Open &o = by(name);
        for (Open &other : all) if (other.name != name) other.window->hide();
        double first = 1e9; // the least of a few, as the computer may be busy
        for (int k=0; k<3; k++) {
            context->notifyIntervalHover(NULL);
            o.chart->refresh();
            timer.restart();
            context->notifyIntervalHover(interval);
            first = std::min(first, timer.nsecsElapsed() / 1e6);
        }
        context->notifyIntervalHover(NULL);
        timer.restart();
        context->notifyIntervalHover(interval);
        times << QString("%1 %2 and then %3 ms").arg(name).arg(first, 0, 'f', 1).arg(timer.nsecsElapsed() / 1e6, 0, 'f', 2);
        most = std::max(most, first);
        for (Open &other : all) other.window->show();
        settle(10);
    }
    check("pointing at one takes little time", most < 100, times.join(", "));

    // one that is changed while nothing points at it
    const auto lengthOf = [&]() { DrawList l; by("durations").scene()->draw(l); int n = 0; for (const auto &d : l) if (const Curve *c = std::get_if<Curve>(&d)) if (!c->fill) n = c->x->count(); return n; };
    const int whole = lengthOf();
    context->notifyIntervalHover(NULL);
    interval->stop -= 20;
    context->notifyIntervalHover(interval);
    settle(5);
    check("an interval that was changed has another curve", lengthOf() == whole - 20, QString("%1, then %2").arg(whole).arg(lengthOf()));
    context->notifyIntervalHover(NULL);
    interval->stop += 20;

    // the mouse leaves the list of them
    IntervalTreeView list(context);
    context->notifyIntervalHover(interval);
    QEvent leaves(QEvent::Leave);
    QCoreApplication::sendEvent(list.viewport(), &leaves);
    settle(5);
    check("nothing is pointed at when the mouse has left the list", !by("line").window->host()->pointedAt());

    RideItem *next = NULL;
    for (RideItem *r : context->athlete->rideCache->rides()) if (r != ride && r->sport == ride->sport && r->ride() && r->ride()->isDataPresent(RideFile::watts)) next = r;

    // bars with a line for each interval that is selected, and other series after it
    {
        const auto series = [](const char *name, const char *y, int draw, bool each) { return QString("{\"name\":\"%1\",\"program\":\"{ x { c(1,2,3); } y { %2; } }\",\"xname\":\"n\",\"yname\":\"Watts\",\"line\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true,\"draw\":%3,\"eachinterval\":%4}").arg(name, y).arg(draw).arg(each ? "true" : "false"); };
        std::unique_ptr<GcChartWindow> bars = openSaved(context, 46, { { "settings", "QString", QString("{\"title\":\"Bars\",\"type\":%1,\"legendpos\":2,\"orientation\":2,\"scale\":1,\"SERIES\":[%2],\"AXES\":[{\"name\":\"n\",\"type\":0,\"orientation\":1,\"visible\":true},{\"name\":\"Watts\",\"type\":0,\"orientation\":2,\"visible\":true}]}")
            .arg(GC_CHART_BAR).arg(QStringList({ series("Each", "c(4,5,6); } d { c(8,8,8)", GC_CHART_LINE, true), series("Bars", "c(7,8,9)", GC_CHART_BAR, false), series("Line", "c(1,2,3)", GC_CHART_LINE, false), series("After", "length(curve(1, d)) > 1 ? curve(1, d) : c(0,0,0)", GC_CHART_LINE, false) }).join(",")) } });
        bars->resize(700, 450);
        bars->show();
        bars->setProperty("ride", QVariant::fromValue<RideItem*>(ride));
        settle(20);
        UserChart *chart = bars->findChild<UserChart*>();
        const auto ofLine = [&]() { QStringList s; for (const SeriesSpec &x : engines(chart).value(0).scene()->spec().series) if (x.name == "Line") for (double v : valuesOf(x.data, x.y)) s << QString::number(v); return s.join(","); };
        QList<bool> was;
        for (IntervalItem *i : ride->intervals()) { was << i->selected; i->selected = false; }
        chart->refresh();
        const QString none = ofLine();
        int n = 0;
        for (IntervalItem *i : ride->intervals()) i->selected = n++ < 2;
        chart->refresh();
        const int curves = engines(chart).value(0).scene()->spec().series.count();
        check("bars with a line for each interval have their own values", none == "1,2,3" && ofLine() == "1,2,3" && curves == 5, QString("%1 and %2, %3 series").arg(none, ofLine()).arg(curves));
        for (int i=0; i<was.count(); i++) ride->intervals()[i]->selected = false;
        chart->refresh();
        compareWhole(context->tab->view(1), context, false, ride, next);
        context->notifyCompareIntervals(true);
        settle(20);
        check("and can be compared", engines(chart).value(0).scene()->spec().series.count() >= 2, QString::number(engines(chart).value(0).scene()->spec().series.count()));
        context->notifyCompareIntervals(false);
        n = 0;
        for (IntervalItem *i : ride->intervals()) i->selected = n++ < 2;
        chart->refresh();
        context->notifyCompareIntervals(true);
        settle(20);
        QString left;
        const ChartEngine::ChartGroup &plots = engines(chart).value(0).widget->view()->charts();
        for (int i=0; i<plots.count(); i++) for (const SeriesSpec &x : plots.scene(i)->spec().series) if (x.name.contains("After")) for (double v : valuesOf(x.data, x.y)) left += QString::number(v);
        check("and nothing is left of an interval that was selected", !left.isEmpty() && !left.contains("8"), left);
        QString exported;
        for (const QStringList &row : chart->rows()) exported += row.join(",") + ";";
        check("nor is it exported", exported.contains("Line") && !exported.contains("Each"), exported.left(200));
        context->notifyCompareIntervals(false);
        context->compareIntervals.clear();
        context->notifyCompareIntervalsChanged();
        for (int i=0; i<was.count(); i++) ride->intervals()[i]->selected = was[i];
        settle(20);
        drag(0.5, 0.7);
        away(by("line"));
    }

    // a ride in lanes, and in rows
    {
        const auto one = [](const char *name, const char *symbol, const char *axis) { return QString("{\"name\":\"%1\",\"program\":\"{ x { samples(SECS); } y { samples(%2); } }\",\"xname\":\"Time\",\"yname\":\"%3\",\"line\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true}").arg(name, symbol, axis); };
        const auto chartOf = [&](const char *extra) { return QString("{\"title\":\"Rows\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1,%1\"SERIES\":[%2,%3],\"AXES\":[{\"name\":\"Time\",\"type\":2,\"orientation\":1,\"visible\":true},{\"name\":\"Watts\",\"type\":0,\"orientation\":2,\"visible\":true},{\"name\":\"bpm\",\"type\":0,\"orientation\":2,\"visible\":true}]}")
                                                   .arg(extra, one("Power", "POWER", "Watts"), one("Heart", "HEARTRATE", "bpm")); };
        open("rows", chartOf("\"rows\":30,"));
        settle(50);
        Open &o = by("rows");
        ChartWidget *widget = engines(o.chart).value(0).widget;
        ChartGroup &g = widget->view()->charts();
        const double last = ride->ride()->dataPoints().last()->secs;
        const int rows = int(std::ceil(last / 1800));
        check("rows: a ride has one for each half an hour", rows > 1 && g.count() == rows && g.rows() == rows, QString("%1 for %2 s").arg(g.count()).arg(last));
        bool same = true;
        for (int i=1; i<g.count(); i++) for (int k=0; k<2; k++) same &= g.scene(i)->spec().series[k].data == g.scene(0)->spec().series[k].data;
        check("rows: which have the same samples, and no copies", same);
        check("rows: it is saved", o.chart->settings().contains("\"rows\": 30") && !by("line").chart->settings().contains("\"rows\""));
        const auto at = [&](int i, double part) { const QRectF p = g.scene(i)->plot(); return QPointF(p.left() + p.width() * part, p.center().y()); };
        g.press(at(0, 0.5)); g.move(at(0, 0.6)); g.move(at(1, 0.25)); g.release(at(1, 0.25));
        settle(5);
        const auto stretch = by("scatter").window->host()->linked(by("scatter").chart).stretch;
        check("rows: what is selected from one to the next is linked as one", stretch && qAbs(stretch->from - 900) < 5 && qAbs(stretch->to - 2250) < 5, stretch ? QString("%1 to %2").arg(stretch->from).arg(stretch->to) : QString());
        const int had = ride->intervals().count();
        const bool dirty = ride->isDirty();
        QKeyEvent keep(QEvent::KeyPress, Qt::Key_K, Qt::NoModifier);
        QCoreApplication::sendEvent(widget->view(), &keep);
        settle(20);
        IntervalItem *made = ride->intervals().count() == had + 1 ? ride->intervals().last() : NULL;
        check("rows: and kept as one, with the keyboard", made && qAbs(made->start - 900) < 5 && qAbs(made->stop - 2250) < 5 && !g.scene(0)->selecting() && !g.scene(1)->selecting());
        if (made) { ride->removeInterval(made); context->notifyIntervalsUpdate(ride); context->notifyIntervalsChanged(); }
        ride->setDirty(dirty);

        // the settings, and lanes
        QComboBox *choice = NULL;
        for (QComboBox *c : o.chart->settingsTool()->findChildren<QComboBox*>()) if (c->findData(120) >= 0 && c->findData(5) >= 0 && c->findData(45) >= 0) choice = c;
        check("rows: the settings have all eight widths, and say which it is", choice && choice->count() == 9 && choice->currentData() == 30);
        if (choice) {
            choice->setCurrentIndex(choice->findData(5));
            settle(50);
            check("rows: with more of them it scrolls", g.count() == int(std::ceil(last / 300)) && g.scene(g.count() - 1)->rect().bottom() > widget->viewport()->height() + 100 && widget->view()->height() <= widget->viewport()->height(), QString("%1 rows").arg(g.count()));
            g.move(at(0, 0.5)); g.press(at(0, 0.5)); g.release(at(0, 0.5));
            QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
            const auto seen = [&]() { for (int i=0; i<g.count(); i++) if (!g.scene(i)->readout("").isEmpty()) return QRectF(QPointF(0, 0), widget->viewport()->size()).adjusted(-1, -1, 1, 1).contains(g.scene(i)->plot()); return false; };
            for (int i=0; i<2000 && g.scene(6)->readout("").isEmpty(); i++) QCoreApplication::sendEvent(widget->view(), &right);
            check("rows: the keyboard brings the row that it is in into view", !g.scene(6)->readout("").isEmpty() && seen());
            choice->setCurrentIndex(choice->findData(0));
            settle(50);
            check("rows: and none is one chart again", g.count() == 1 && g.rows() == 1);
        }
        o.chart->applySettings(chartOf("\"stack\":true,"));
        settle(50);
        check("lanes: one series for each plot is lanes, with one time axis", g.count() == 2 && g.lanes() && g.scene(0)->axisRect("Time").isEmpty() && !g.scene(1)->axisRect("Time").isEmpty());
        o.chart->applySettings(chartOf("\"stack\":true,\"rows\":30,"));
        settle(50);
        check("lanes: and there can be rows of them", g.count() == 2 * rows && g.lanes() && g.rows() == rows, QString::number(g.count()));
        const auto names = [&](int i) { QString n; for (const AxisSpec &a : g.scene(i)->spec().axes) if (!a.vertical) n = a.name; return n; };
        check("rows: only the last has the name of the axis", names(0).isEmpty() && names(1).isEmpty() && names(g.count() - 1) == "Time");
        {
            int plots = 0;
            QObject here;
            QObject::connect(o.chart->findChild<GenericChart*>(), &GenericChart::pointClicked, &here, [&](QString, int sample, double) { plots += sample; });
            o.chart->findChild<GenericChart*>()->sampleClicked(g.count() - 1, g.scene(g.count() - 1)->spec().series[0].id, 7);
            check("rows: a sample in the last of them can be clicked", plots == 7);
        }
        // side by side has no meaning for rows
        o.chart->applySettings(chartOf("\"rows\":5,").replace("\"orientation\":2,\"scale\"", "\"orientation\":1,\"scale\""));
        settle(50);
        check("rows: they are under each other for a horizontal layout too", g.rows() > 1 && g.scene(0)->rect().height() >= 150 && g.scene(1)->rect().top() > g.scene(0)->rect().top(), QString::number(g.scene(0)->rect().height()));
        // notes, once
        o.chart->applySettings(chartOf("\"rows\":30,").replace("{ x { samples(SECS); } y { samples(POWER)", "{ finalise { annotate(label, \\\"Said\\\"); } x { samples(SECS); } y { samples(POWER)"));
        settle(50);
        QVector<int> notes(g.count());
        for (int i=0; i<g.count(); i++) for (const MarkerSpec &m : g.scene(i)->spec().markers) notes[i] += m.kind == MarkerSpec::Note;
        check("rows: a note is only on the first", g.count() == rows && notes[0] == 1 && notes.count(0) == rows - 1);
        // what marks a time, or a part of it, is in the row that it is in, and the straight line that fits is that of all of it
        const auto noting = [&](const QString &what) { return chartOf("\"rows\":30,").replace("{ x { samples(SECS); } y { samples(POWER)", "{ finalise { " + QString(what).replace("'", ":qu:") + " } x { samples(SECS); } y { samples(POWER)"); };
        o.chart->applySettings(noting("annotate(vline, 'Here', dash, 2700); annotate(vbands, c('A','B'), c('#ff0000','#00ff00'), c(600, 3000)); annotate(lr, solid, 'red');"));
        settle(50);
        {
            for (const GenericSeriesInfo &s : o.chart->*get(UserChartSeries())) if (s.user1) for (const QString &e : static_cast<UserChartData*>(s.user1)->program->getErrors()) check("rows: no errors", false, e);
            const auto textsOf = [&](int i) { DrawList l; g.scene(i)->draw(l); QStringList t; for (const auto &d : l) if (const Text *x = std::get_if<Text>(&d)) t << x->text; return t; };
            QStringList here, trends, bands;
            for (int i=0; i<g.count(); i++) {
                const QRectF p = g.scene(i)->plot();
                DrawList l;
                g.scene(i)->draw(l);
                for (const auto &d : l) if (const Shape *x = std::get_if<Shape>(&d)) if (x->kind == Shape::Line && x->dash.on > 0 && x->a.x() == x->b.x() && x->a.x() >= p.left() && x->a.x() <= p.right()) here << QString("%1 at %2").arg(i).arg((x->a.x() - p.left()) / p.width(), 0, 'f', 2);
                for (const QString &t : textsOf(i)) if (t.startsWith("y = ")) trends << QString::number(i) + ": " + t;
                for (const BandSpec &b : g.scene(i)->spec().bands) if (b.axis != g.scene(i)->spec().series[0].xaxis) bands << QString::number(i);
            }
            check("rows: a line at a time is in the row that has it", here == QStringList("1 at 0.50"), here.join(", "));
            check("rows: bands are along the axis of each row", bands.isEmpty() && g.scene(0)->spec().bands.count() == 2, bands.join(", "));
            check("rows: the trend is written once", trends.count() == 1 && trends[0].startsWith("0: "), trends.join(", "));
            double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
            for (const RideFilePoint *p : ride->ride()->dataPoints()) { n++; sx += p->secs; sy += p->watts; sxx += p->secs * p->secs; sxy += p->secs * p->watts; }
            const double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx);
            check("rows: and is that of the whole ride", trends.count() == 1 && trends[0].contains(QString("y = %1 x").arg(slope, 0, 'f', 3)), QString::number(slope));
        }

        // where the rows start and end
        const auto from = [&](int i) { return g.scene(i)->whole().from; };
        o.chart->applySettings(chartOf("\"rows\":30,").replace("\"name\":\"Time\",\"type\":2", "\"name\":\"Time\",\"fixed\":true,\"minx\":600,\"maxx\":4200,\"type\":2"));
        settle(50);
        o.chart->applySettings(noting("annotate(lr, solid, 'red');").replace("\"name\":\"Time\",\"type\":2", "\"name\":\"Time\",\"fixed\":true,\"minx\":600,\"maxx\":4000,\"type\":2"));
        settle(50);
        {
            double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
            for (const RideFilePoint *p : ride->ride()->dataPoints()) if (p->secs >= 600 && p->secs <= 4000) { n++; sx += p->secs; sy += p->watts; sxx += p->secs * p->secs; sxy += p->secs * p->watts; }
            const QString want = QString("y = %1 x").arg((n * sxy - sx * sy) / (n * sxx - sx * sx), 0, 'f', 3);
            DrawList l;
            g.scene(0)->draw(l);
            QString said;
            for (const auto &d : l) if (const Text *x = std::get_if<Text>(&d)) if (x->text.startsWith("y = ")) said = x->text;
            check("rows: the trend is that of the part that the axis is of", said.contains(want) && g.scene(1)->whole().to == 4200, said + ", for " + want);
        }
        o.chart->applySettings(chartOf("\"rows\":30,").replace("\"name\":\"Time\",\"type\":2", "\"name\":\"Time\",\"fixed\":true,\"minx\":600,\"maxx\":4200,\"type\":2"));
        settle(50);
        check("rows: they are of the part that the axis is of", g.count() == 2 && from(0) == 600 && g.scene(1)->whole().to == 4200, QString("%1 from %2").arg(g.count()).arg(from(0)));
        const QString own = "x { c(seq(5000,5600,1), seq(12000,12600,1)); } y { sapply(c(seq(5000,5600,1), seq(12000,12600,1)), 200); } moments { c(seq(5000,5600,1), seq(12000,12600,1)); } }";
        o.chart->applySettings(chartOf("\"rows\":30,").replace("x { samples(SECS); } y { samples(POWER); } }", own).replace("x { samples(SECS); } y { samples(HEARTRATE); } }", own));
        settle(50);
        check("rows: one that starts late has none before it, and those of a long stop", g.count() == 5 && from(0) == 3600, QString("%1 from %2").arg(g.count()).arg(from(0)));

        // along distance there are lanes, but no rows as they are of time
        for (const char *extra : { "\"stack\":true,\"rows\":30,", "\"rows\":30," }) {
            o.chart->applySettings(chartOf(extra).replace("samples(SECS); }", "samples(DISTANCE); } moments { samples(SECS); }").replace("\"name\":\"Time\",\"type\":2", "\"name\":\"Time\",\"type\":0"));
            settle(50);
            const bool stacked = QString(extra).contains("stack");
            check(QString("along distance: no rows, ") + extra, g.rows() == 1 && g.lanes() == stacked && g.count() == (stacked ? 2 : 1), QString("%1 plots").arg(g.count()));
        }

        // whatever was saved
        for (const auto &[saved, want] : { std::pair("-5", 0), std::pair("99999", 1440), std::pair("7", 7), std::pair("\"a\"", 0) }) {
            o.chart->applySettings(chartOf(qPrintable(QString("\"rows\":%1,").arg(saved))));
            settle(20);
            const int each = want ? qMax(1, int(std::ceil(last / (want * 60)))) : 1;
            check(QString("rows: of %1 minutes, as it was saved").arg(saved), g.rows() == each && (want ? o.chart->settings().contains(QString("\"rows\": %1").arg(want)) : !o.chart->settings().contains("\"rows\"")), QString("%1 rows").arg(g.rows()));
        }

        // compared, and in Trends
        compareWhole(context->tab->view(1), context, false, ride, next);
        for (const char *extra : { "\"stack\":true,\"rows\":30,", "\"rows\":30,", "\"stack\":true," }) {
            o.chart->applySettings(chartOf(extra));
            context->notifyCompareIntervals(true);
            settle(50);
            check(QString("compared, there are no lanes or rows: ") + extra, g.count() > 0 && g.rows() == 1 && !g.lanes(), QString("%1 plots").arg(g.count()));
            context->notifyCompareIntervals(false);
            settle(20);
        }
        context->compareIntervals.clear();
        context->notifyCompareIntervalsChanged();
        o.chart->applySettings(chartOf("\"stack\":true,\"rows\":30,"));
        settle(50);
        check("and they are back after it", g.rows() == rows && g.lanes());
        {
            UserChart tiled(NULL, context, false);
            tiled.settingsTool()->setTiled();
            QComboBox *there = NULL;
            for (QComboBox *c : tiled.settingsTool()->findChildren<QComboBox*>()) if (c->findData(120) >= 0 && c->findData(45) >= 0) there = c;
            check("rows: nor on a tile", there && there->isHidden());
        }
        o.window->hide();
        drag(0.5, 0.7);
        away(by("line"));
    }

    // the last to change counts, and what is of another activity does not
    QObject one, two;
    const auto stretched = [&]() { const auto s = by("scatter").window->host()->linked(by("scatter").chart).stretch; return s ? s->from : -1; };
    context->notifyStretchSelected(&one, ride, 100, 200);
    context->notifyStretchSelected(&two, ride, 300, 400);
    check("the last to select something counts", stretched() == 300, QString::number(stretched()));
    context->notifyStretchSelected(&one, ride, std::nan(""), std::nan(""));
    check("and not another that has nothing any more", stretched() == 300, QString::number(stretched()));
    context->notifyStretchSelected(&one, next, 500, 600);
    context->notifyMomentPointed(&one, next, 500);
    check("what is of another activity is not shown", next && stretched() == 300 && !by("scatter").window->host()->linked(by("scatter").chart).moment, QString::number(stretched()));
    context->notifyStretchSelected(&two, ride, std::nan(""), std::nan(""));
    drag(0.2, 0.4);
    check("a selection takes the place of it", stretched() > 400, QString::number(stretched()));

    // nothing is linked while intervals are compared
    compareWhole(context->tab->view(1), context, false, ride, next);
    context->notifyCompareIntervals(true);
    settle(20);
    int sent = 0;
    const QMetaObject::Connection hears = QObject::connect(context, &Context::stretchSelected, [&](QObject *, const RideItem *, double from, double) { sent += std::isfinite(from); });
    drag(0.2, 0.4);
    check("nothing is linked when comparing", !sent && shown(by("scatter").scene()).grey == 0, QString("%1 sent, %2").arg(sent).arg(say(shown(by("scatter").scene()))));
    context->compareIntervals.removeLast(); // one is drawn as if it was selected
    context->notifyCompareIntervalsChanged();
    settle(20);
    drag(0.2, 0.4);
    QObject::disconnect(hears);
    context->notifyStretchSelected(&two, ride, 100, 200);
    check("nor with one", !sent && shown(by("scatter").scene()).grey == 0, QString("%1 sent, %2").arg(sent).arg(say(shown(by("scatter").scene()))));
    context->notifyStretchSelected(&two, ride, std::nan(""), std::nan(""));
    context->compareIntervals.clear();
    context->notifyCompareIntervals(false);
    settle(50);
    drag(0.2, 0.4);

    // the perspective is changed and changed back, which tells every chart of the same activity again
    for (Open &o : all) o.window->hide();
    settle(20);
    for (Open &o : all) { o.window->show(); o.window->setProperty("ride", QVariant::fromValue<RideItem*>(ride)); }
    context->notifyRideSelected(ride);
    settle(50);
    check("a selection is linked again when its perspective is", shown(by("scatter").scene()).grey > 0, say(shown(by("scatter").scene())));

    // the chart that has the selection is removed
    open("other", line);
    settle(20);
    {
        ChartGroup &g = engines(by("other").chart).value(0).widget->view()->charts();
        const QRectF p = by("other").scene()->plot();
        g.press(QPointF(p.left() + p.width() * 0.6, p.center().y()));
        g.move(QPointF(p.left() + p.width() * 0.7, p.center().y()));
        g.release(QPointF(p.left() + p.width() * 0.7, p.center().y()));
        settle(5);
    }
    const bool before = shown(by("scatter").scene()).grey > 0;
    delete by("other").chart; // as a tile does
    all.pop_back();
    settle(5);
    check("a chart that is removed takes its selection with it", before && shown(by("scatter").scene()).grey == 0, say(shown(by("scatter").scene())));
    drag(0.2, 0.4);

    // each is told of another activity in turn, the first while the others still have what was selected
    context->ride = next;
    for (const char *name : { "scatter", "pfpv", "line" }) by(name).window->setProperty("ride", QVariant::fromValue<RideItem*>(next));
    settle(20);
    check("nothing of the activity before is on the one after", shown(by("scatter").scene()).grey == 0 && shown(by("pfpv").scene()).grey == 0, say(shown(by("scatter").scene())));
    context->ride = ride;
    for (Open &o : all) o.window->setProperty("ride", QVariant::fromValue<RideItem*>(ride));
    settle(20);
    drag(0.2, 0.4);

    // an interval that is gone, and another activity
    IntervalItem elsewhere;
    elsewhere.start = interval->start;
    elsewhere.stop = interval->stop;
    context->notifyIntervalHover(&elsewhere);
    settle(5);
    check("one that is not of this activity is not shown", shown(by("durations").scene()).curves == curves + 1 && lastCurve("durations") == ofStretch, say(shown(by("durations").scene()))); // only that of the stretch
    context->notifyIntervalHover(NULL);
    settle(5);
    // a drag adds nothing, and is only kept when that is asked for
    {
        const QList<IntervalItem*> had = ride->intervals();
        check("a drag adds no interval, and leaves the activity as it was", had.count() == intervalsWere && ride->isDirty() == dirtyWas);
        ChartGroup &g = engines(by("line").chart).value(0).widget->view()->charts();
        const ChartScene &s = *by("line").scene();
        const auto stretch = s.linked().stretch;
        const auto press = [&](QRectF r) { g.move(r.center()); g.press(r.center()); g.release(r.center()); settle(5); };
        const QRectF button = s.buttonRect("keep");
        // what it would be called is taken
        const QString first = QObject::tr("Interval") + " 1", second = QObject::tr("Interval") + " 2";
        IntervalItem *taken = had.isEmpty() ? NULL : had.first();
        const QString called = taken ? taken->name : QString();
        if (taken) taken->name = first;
        int told = 0;
        const QMetaObject::Connection hears = QObject::connect(context, &Context::intervalSelected, [&]() { told++; });
        press(button);
        QObject::disconnect(hears);
        if (taken) taken->name = called;
        check("others are told that it is selected", told == 1, QString::number(told));
        check("and it has a name that no other has", taken && !ride->intervals().isEmpty() && ride->intervals().last()->name == second, ride->intervals().isEmpty() ? QString() : ride->intervals().last()->name);
        {
            // a chart that follows the intervals is drawn again once for that, however often it is told
            context->notifyIntervalsChanged();
            by("durations").chart->refresh();
            const auto now = []() { return Column::created(); };
            int before = now();
            context->notifyIntervalsChanged();
            context->notifyIntervalSelected();
            const bool same = now() == before;
            IntervalItem *other = ride->intervals().last();
            before = now();
            other->selected = !other->selected;
            context->notifyIntervalSelected();
            const int after = now();
            other->selected = !other->selected;
            context->notifyIntervalSelected();
            check("a chart is not worked out again for the same intervals, but is for others", same && after != before);
        }
        const QList<IntervalItem*> now = ride->intervals();
        IntervalItem *made = now.count() == had.count() + 1 ? now.last() : NULL;
        check("keep as interval adds one of that stretch", made && stretch && qAbs(made->start - stretch->from) < 1.5 && qAbs(made->stop - stretch->to) < 1.5 && ride->isDirty(),
              made ? QString("%1, %2 to %3 s, %4 to %5 km").arg(made->name).arg(made->start).arg(made->stop).arg(made->startKM).arg(made->stopKM) : QString("none, button %1 wide").arg(button.width()));
        check("which is selected in its place", made && made->selected && !s.selecting() && made->stopKM > made->startKM);
        check("and has a name of its own", made && made->name.startsWith(ChartHost::tr("Interval")) && std::none_of(had.begin(), had.end(), [&](IntervalItem *i) { return i->name == made->name; }));
        if (made) { ride->removeInterval(made); context->notifyIntervalsUpdate(ride); context->notifyIntervalsChanged(); }
        ride->setDirty(dirtyWas);
        check("one is taken out again", ride->intervals().count() == had.count());
        settle(20);
        drag(0.2, 0.4);
    }
    check("a selection is shown again once nothing is pointed at", shown(by("scatter").scene()).chosen == some.chosen, say(shown(by("scatter").scene())));
    context->ride = next;
    context->notifyRideSelected(next);
    settle(20);
    check("and is gone with the activity", !by("scatter").window->host()->linked(by("scatter").chart).stretch);

    // every step of a drag picks out the samples in the others, which is most for the longest activity
    RideItem *longest = ride;
    for (RideItem *r : context->athlete->rideCache->rides()) if (r->sport == ride->sport && r->getForSymbol("workout_time") > longest->getForSymbol("workout_time")) longest = r;
    context->ride = longest;
    context->notifyRideSelected(longest);
    for (Open &o : all) if (o.name != "line") o.window->setVisible(o.name == "scatter");
    for (Open &o : all) if (o.window->isVisible()) o.window->setProperty("ride", QVariant::fromValue<RideItem*>(longest));
    settle(100);
    by("line").window->show();
    by("line").window->setProperty("ride", QVariant::fromValue<RideItem*>(longest));
    settle(100);
    Open &dragged = by("line");
    ChartGroup &plots = engines(dragged.chart).value(0).widget->view()->charts();
    const QRectF plot = dragged.scene()->plot();
    plots.press(QPointF(plot.left() + 0.1 * plot.width(), plot.center().y()));
    QVector<double> took;
    for (int i=0; i<20; i++) {
        took << busy(by("scatter").window.get(), [&]() { plots.move(QPointF(plot.left() + (0.2 + 0.03 * i) * plot.width(), plot.center().y())); });
        settle(20);
    }
    plots.release(QPointF(plot.left() + 0.77 * plot.width(), plot.center().y()));
    settle(20);
    const Shown those = shown(by("scatter").scene());
    for (const char *name : { "histogram", "durations" }) {
        for (Open &o : all) if (o.name != "line") o.window->setVisible(o.name == name);
        by(name).window->setProperty("ride", QVariant::fromValue<RideItem*>(longest));
        settle(100);
        plots.press(QPointF(plot.left() + 0.1 * plot.width(), plot.center().y()));
        QVector<double> each;
        for (int i=0; i<20; i++) {
            each << busy(by(name).window.get(), [&]() { plots.move(QPointF(plot.left() + (0.2 + 0.03 * i) * plot.width(), plot.center().y())); });
            settle(20);
        }
        plots.release(QPointF(plot.left() + 0.77 * plot.width(), plot.center().y()));
        settle(20);
        std::sort(each.begin(), each.end());
        check(QString("%1: nor does it hold up a drag").arg(name), each[10] < 16, QString("%1 ms, %2 at most").arg(each[10], 0, 'f', 1).arg(each.last(), 0, 'f', 1));
    }
    std::sort(took.begin(), took.end());
    check("a step of a drag on the longest activity takes less than a frame", those.grey > 1000 && took[10] < 16, QString("%1 ms, %2 at most, %3 samples picked out of %4").arg(took[10], 0, 'f', 1).arg(took.last(), 0, 'f', 1).arg(those.chosen).arg(those.chosen + those.grey));
    context->ride = ride;
    context->notifyRideSelected(ride);
}

}
#endif
