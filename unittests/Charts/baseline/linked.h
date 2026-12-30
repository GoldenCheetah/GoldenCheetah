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

    // an interval that is pointed at in the list
    IntervalItem *interval = NULL;
    for (IntervalItem *i : ride->intervals()) if (i->stop - i->start > 60 && i->stop - i->start < 0.8 * secs.highest() && (!interval || i->start > 0)) interval = i;
    check("there is an interval to point at", interval);
    if (!interval) return;
    const int curves = shown(by("durations").scene()).curves, steps = shown(by("histogram").scene()).curves;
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
        const auto last = [&]() {
            DrawList l;
            by(name).scene()->draw(l);
            Column::Handle y;
            for (const auto &d : l) if (const Curve *c = std::get_if<Curve>(&d)) if (!c->fill) y = c->y;
            return y ? std::vector<double>(y->values().begin(), y->values().end()) : std::vector<double>();
        };
        const std::vector<double> pointed = last();
        context->notifyIntervalHover(NULL);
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
    check("one that is not of this activity is not shown", shown(by("durations").scene()).curves == curves);
    context->notifyIntervalHover(NULL);
    settle(5);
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
    std::sort(took.begin(), took.end());
    const Shown those = shown(by("scatter").scene());
    check("a step of a drag on the longest activity takes less than a frame", those.grey > 1000 && took[10] < 16, QString("%1 ms, %2 at most, %3 samples picked out of %4").arg(took[10], 0, 'f', 1).arg(took.last(), 0, 'f', 1).arg(those.chosen).arg(those.chosen + those.grey));
    context->ride = ride;
    context->notifyRideSelected(ride);
}

}
#endif
