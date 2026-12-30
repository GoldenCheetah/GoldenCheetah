// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_linked_h
#define GC_baseline_linked_h

// The charts of an activity show what is pointed at and selected in each other, and an interval that is pointed
// at in a list. Included by baseline.cpp, after durations.h.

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
        const double a = pointed.empty() ? -1 : *std::max_element(pointed.begin(), pointed.end()), b = selected.isEmpty() ? -2 : *std::max_element(selected.begin(), selected.end());
        check(QString("%1: it is the curve it has when it is selected").arg(name), a == b, QString("%1 and %2").arg(a).arg(b));
        context->notifyIntervalHover(interval);
        settle(5);
    }

    // it is quick, again and again
    QElapsedTimer timer;
    QStringList times;
    double most = 0;
    for (const char *name : { "scatter", "pfpv", "hrpw", "histogram", "durations" }) {
        Open &o = by(name);
        context->notifyIntervalHover(NULL);
        o.chart->refresh();
        for (Open &other : all) if (other.name != name) other.window->hide();
        timer.restart();
        context->notifyIntervalHover(interval);
        const double first = timer.nsecsElapsed() / 1e6;
        context->notifyIntervalHover(NULL);
        timer.restart();
        context->notifyIntervalHover(interval);
        times << QString("%1 %2 and then %3 ms").arg(name).arg(first, 0, 'f', 1).arg(timer.nsecsElapsed() / 1e6, 0, 'f', 2);
        most = std::max(most, first);
        for (Open &other : all) other.window->show();
        settle(10);
    }
    check("pointing at one takes little time", most < 100, times.join(", "));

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
    context->notifyRideSelected(ride);
    settle(20);
    check("and is gone with the activity", !by("scatter").window->host()->linked(by("scatter").chart).stretch);
}

}
#endif
