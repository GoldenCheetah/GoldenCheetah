// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_engine_legendtests_h
#define GC_engine_legendtests_h

// What the legend says, where it is, and what a click on it does. Included by tests.h, of which it uses the helpers

// the gauges, which are all that is drawn above the plot besides text
inline QVector<Shape> gauges(const DrawList &l, double above)
{
    QVector<Shape> all;
    for (const auto &i : l) if (auto s = std::get_if<Shape>(&i)) if (s->b.y() < above && (s->kind == Shape::Card || s->kind == Shape::Line || s->kind == Shape::Ellipse)) all << *s;
    return all;
}
inline bool alike(const QVector<Shape> &a, const QVector<Shape> &b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Shape &x, const Shape &y) { return x.kind == y.kind && x.a == y.a && x.b == y.b && x.color == y.color && x.dash.on == y.dash.on; });
}
// of one entry: how full it is, and where its ticks are, each from 0 to 1
inline double fullOf(const ChartScene &s, const QString &id)
{
    const QRectF r = s.nameRect(id);
    double full = 0;
    for (const Shape &g : gauges(drawn(s), s.plot().top())) if (g.color == s.spec().find(id)->color && r.contains(QRectF(g.a, g.b).center())) full = std::max(full, (g.b.x() - r.left()) / r.width());
    return full;
}
inline QVector<double> ticksOf(const ChartScene &s, const QString &id)
{
    const QRectF r = s.nameRect(id);
    QVector<double> all;
    for (const Shape &g : gauges(over(s), s.plot().top())) if (g.kind == Shape::Card && r.contains(QRectF(g.a, g.b).center())) all << ((g.a.x() + g.b.x()) / 2 - r.left()) / r.width();
    return all;
}
inline QMap<QString, double> placesOf(const ChartScene &s)
{
    QMap<QString, double> all;
    for (const SeriesSpec &x : s.spec().series) all[x.id] = s.nameRect(x.id).left();
    all[""] = s.nameRect("").right();
    return all;
}

inline void testLegend(const Rides &rides)
{
    const auto click = [](auto &s, QPointF at) { s.move(at); s.press(at); s.release(at); };
    ChartSpec c = rideSpec(rides.typical, 3);
    ChartScene s;
    s.setAnimated(false);
    s.setRect(QRectF(0, 0, 1200, 600));
    s.setSpec(c, false);
    const QRectF p = s.plot();
    {
        ChartSpec bare = c;
        bare.legend = ChartSpec::Nowhere;
        ChartScene none;
        none.setAnimated(false);
        none.setRect(s.rect());
        none.setSpec(bare, false);
        check(near(none.plot().left(), p.left(), 0.001) && near(none.plot().right(), p.right(), 0.001) && none.plot().top() < p.top() && near(none.plot().bottom(), p.bottom(), 0.001), "legend: the plot is as wide as with none, and only its top is lower");
        check(near(s.nameRect("WATTS").left(), p.left(), 0.001) && near(s.nameRect("").right(), p.right(), 0.001), "legend: it goes from the left of the plot to the right of it");
    }

    // at rest
    const auto &w = *rides.typical.data->column(rides.typical.column("WATTS"));
    double sum = 0; int n = 0;
    for (int i = 0; i < w.count(); i++) if (std::isfinite(w[i])) { sum += w[i]; n++; }
    check(writes(over(s), QString::number(std::lround(sum / n))) && writes(over(s), "Average of"), QString("legend: at rest it has the average of a ride, %1").arg(sum / n));
    const QVector<Shape> rest = gauges(drawn(s), p.top());
    for (const char *id : { "WATTS", "HR" }) {
        const ChartEngine::Column &y = *rides.typical.data->column(rides.typical.column(id));
        double all = 0; int m = 0;
        for (int i = 0; i < y.count(); i++) if (std::isfinite(y[i])) { all += y[i]; m++; }
        const Range r = s.range(id);
        check(near(fullOf(s, id), (all / m - r.from) / r.span(), 0.01) && ticksOf(s, id).isEmpty(), QString("legend: a gauge is as full as the average is high, with no tick, %1").arg(fullOf(s, id)));
    }

    // the pointer, a pin, a selection and zooming leave the gauges as they were
    const QMap<QString, double> places = placesOf(s);
    bool still = true, same = true, high = true;
    int dots = 0;
    const int made = s.restsMade();
    for (int i = 0; i <= 50; i++) {
        s.move(QPointF(p.left() + p.width() * i / 50, p.center().y()));
        still &= placesOf(s) == places;
        same &= alike(gauges(drawn(s), p.top()), rest);
        for (const auto &d : over(s)) if (auto e = std::get_if<Shape>(&d)) if (e->kind == Shape::Ellipse && i % 10 == 5) {
            const double part = (p.bottom() - (e->a.y() + e->b.y()) / 2) / p.height();
            bool has = false;
            for (const SeriesSpec &x : s.spec().series) for (double t : ticksOf(s, x.id)) has |= near(t, part, 0.015);
            high &= has;
            dots++;
        }
    }
    check(still, "legend: nothing in it moves as the pointer does");
    check(high && dots >= 10, "legend: a tick is as far along as the dot on the curve is high");
    check(s.restsMade() == made, "legend: what it has at rest is not worked out again for each move");
    click(s, p.center());
    s.move(p.center() + QPointF(200, 0));
    same &= alike(gauges(drawn(s), p.top()), rest);
    const auto levels = [&](const char *id) { // of the pin and of the pointer
        const ChartEngine::Column &x = *rides.typical.data->column(rides.typical.column("SECS")), &y = *rides.typical.data->column(rides.typical.column(id));
        const Range r = s.range(id);
        QVector<double> all;
        for (double at : { p.center().x(), p.center().x() + 200 }) all << (y[nearestSample(x, s.xAt(QPointF(at, p.center().y())), y.count()).sample] - r.from) / r.span();
        return all;
    };
    const auto alikes = [](QVector<double> a, QVector<double> b) { std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end()); return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](double x, double y) { return near(x, y, 0.01); }); };
    check(s.pinned() && alikes(ticksOf(s, "HR"), levels("HR")) && alikes(ticksOf(s, "WATTS"), levels("WATTS")) && !words(over(s)).filter(QRegularExpression("^From ")).isEmpty(), "legend: with a pin there are two ticks, and it says from where");
    s.key(Qt::Key_Escape, false);
    s.press(QPointF(p.left() + p.width() * 0.25, p.center().y())); s.move(QPointF(p.left() + p.width() * 0.4, p.center().y())); s.move(QPointF(p.left() + p.width() * 0.5, p.center().y())); s.release(QPointF(p.left() + p.width() * 0.5, p.center().y()));
    s.leave();
    same &= alike(gauges(drawn(s), s.plot().top()), rest);
    const auto averaged = [&](double from, double to) {
        const ChartEngine::Column &x = *rides.typical.data->column(rides.typical.column("SECS")), &y = *rides.typical.data->column(rides.typical.column("HR"));
        double all = 0; int m = 0;
        for (int i = 0; i < y.count(); i++) if (std::isfinite(y[i]) && x[i] >= from && x[i] <= to) { all += y[i]; m++; }
        const Range r = s.range("HR");
        return ticksOf(s, "HR").size() == 1 && near(ticksOf(s, "HR")[0], (all / m - r.from) / r.span(), 0.01) && writes(over(s), QString::number(std::lround(all / m)));
    };
    check(averaged(s.stats("HR").minx, s.stats("HR").maxx) && near(s.stats("HR").maxx - s.stats("HR").minx, s.whole().span() / 4, s.whole().span() / 200) && writes(over(s), "Average of"), "legend: the average of what is selected, and a tick");
    s.zoomToSelection();
    finish(s);
    s.leave();
    same &= alike(gauges(drawn(s), s.plot().top()), rest);
    check(averaged(s.range("x").from, s.range("x").to) || averaged(s.xAt(QPointF(-1e9, 0)), s.xAt(QPointF(1e9, 0))), "legend: and so has that of what is seen, zoomed in");
    check(same, "legend: the gauges are the same through all of that");
    s.doubleClick(s.plot().center());
    finish(s);

    // with a clock
    s.leave();
    s.setPaced(true);
    const auto greys = [&]() { int k = 0; for (const auto &i : drawn(s)) if (auto x = std::get_if<Curve>(&i)) k += x->color == c.theme.grid; return k; };
    bool grey = false;
    for (int ms = 0; ms < 230; ms += 10) { s.move(QPointF(s.nameRect("WATTS").left() + ms, s.nameRect("WATTS").center().y())); s.pass(10); grey |= greys() > 0; }
    s.move(p.center());
    s.pass(300);
    check(!grey && greys() == 0, "legend: crossing it greys nothing");
    s.move(s.nameRect("HR").center());
    s.pass(100);
    const int early = greys();
    s.pass(200);
    check(early == 0 && greys() == 2, "legend: resting on a name does");
    s.leave();
    over(s);
    s.pass(100);
    const int spoken = s.legend().spoken();
    for (int i = 0; i < 100; i++) { s.move(QPointF(p.left() + 100 + i * 5, p.center().y())); over(s); s.pass(10); over(s); }
    const int said = s.legend().spoken() - spoken;
    s.pass(100);
    check(said > 5 && said <= 13 && writes(over(s), s.readout("WATTS")), QString("legend: its words change %1 times in a second of moves, and are those of the last").arg(said));
    s.setPaced(false);

    // where there is no average the gauge is a key
    {
        ChartScene d;
        d.setAnimated(false);
        d.setRect(QRectF(0, 0, 1000, 500));
        const auto key = [&](const ChartSpec &of, const QString &what) {
            d.setSpec(of, false);
            const QString id = of.series[0].id;
            d.move(d.position(id, d.spec().find(id)->data->column(d.spec().find(id)->y)->count() / 2));
            check(d.nameRect(id).isValid() && fullOf(d, id) > 0.9 && ticksOf(d, id).isEmpty(), "legend: the gauge is only a key, on " + what);
            d.leave();
        };
        key(scatterSpec(rides.typical), "a scatter");
        key(bestsSpec(), "durations");
    }

    // dates have their last
    {
        ChartSpec d = markedSpec();
        d.series.removeFirst();
        d.markers.clear();
        d.series[0].data = numbers({ { 46100, 46107, 46114, 46121 }, { 1, 1, 1, 1 }, { 5, 9, 7, std::nan("") } });
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, 900, 500));
        l.setSpec(d, false);
        check(writes(over(l), "7") && writes(over(l), "On") && writes(over(l), QDate(1900, 1, 1).addDays(46114).toString("dd MMM yy")), "legend: among dates it is the last that is not missing, and when");
    }

    // what scripts have come with
    {
        ChartScene l;
        l.setAnimated(false);
        const auto lines = [&](int many, std::vector<double> y, const std::function<QString(int)> &name) {
            ChartSpec d;
            d.theme = darkTheme();
            d.axes << AxisSpec { "x", "X", AxisSpec::Time, false } << AxisSpec { "y", "Y" };
            for (int i = 0; i < many; i++) {
                std::vector<double> x;
                for (size_t k = 0; k < y.size(); k++) x.push_back(double(k));
                SeriesSpec one { QString("s%1").arg(i), name(i), SeriesSpec::Line, "x", "y", numbers({ x, y }), 0, 1, -1, QColor("#ffaa00") };
                d.series << one;
            }
            return d;
        };
        const double nan = std::nan(""), inf = std::numeric_limits<double>::infinity();
        const auto finite = [](const DrawList &list) { for (const auto &i : list) { if (auto g = std::get_if<Shape>(&i); g && !(std::isfinite(g->a.x()) && std::isfinite(g->b.x()) && std::isfinite(g->a.y()) && std::isfinite(g->b.y()))) return false; if (auto t = std::get_if<Text>(&i); t && (t->text.contains("nan") || t->text.contains("inf"))) return false; } return true; };
        for (QSizeF size : { QSizeF(1200, 600), QSizeF(500, 300), QSizeF(260, 140), QSizeF(90, 60), QSizeF(20, 20) }) {
            l.setRect(QRectF(QPointF(), size));
            bool fine = true;
            for (const ChartSpec &d : { lines(30, { 1, 2, 3 }, [](int i) { return QString("Curve %1").arg(i); }), lines(2, { 1, 2, 3 }, [](int) { return QString(80, 'W'); }), lines(3, { 1, 2 }, [](int) { return QString(); }), lines(2, {}, [](int) { return QString("Same"); }),
                                        lines(1, { 5, 5, 5 }, [](int) { return QString("Flat"); }), lines(1, { nan, nan }, [](int) { return QString("Missing"); }), lines(1, { 1, inf, -inf }, [](int) { return QString("Infinite"); }), lines(1, { 4 }, [](int) { return QString("One"); }), lines(2, { -1e15, 1e15 }, [](int) { return QString("Large"); }) }) {
                l.setSpec(d, false);
                if (size.width() > 1000) fine &= l.legend().height() > 0 && (d.series[0].name.isEmpty() || !l.nameRect(d.series[0].id).isEmpty());
                l.move(l.plot().center());
                fine &= finite(drawn(l)) && finite(over(l));
                l.leave();
                fine &= finite(over(l)) && l.plot().height() >= 1;
                for (const SeriesSpec &one : d.series) if (const QRectF r = l.nameRect(one.id); !r.isEmpty()) fine &= r.right() <= l.plot().right() + 1 && r.bottom() <= l.plot().top();
            }
            check(fine, QString("legend: whatever a script draws is inside, %1 x %2").arg(size.width()).arg(size.height()));
        }
        // with more than there is room for, a click shows the rest
        l.setRect(QRectF(0, 0, 700, 500));
        l.setSpec(lines(30, { 1, 2, 3 }, [](int i) { return QString("Curve %1").arg(i); }), false);
        QSet<QString> had;
        const double top = l.plot().top();
        bool steady = true;
        for (int i = 0; i < 30; i++) {
            for (const SeriesSpec &one : l.spec().series) if (!l.nameRect(one.id).isEmpty()) had << one.id;
            steady &= near(l.plot().top(), top, 0.001) && !l.legend().more().isEmpty() && !l.nameRect("s0").isEmpty();
            click(l, l.legend().more().center());
        }
        check(had.size() == 30 && steady, QString("legend: a click on how many more there are goes through all, %1 of 30").arg(had.size()));
    }

    // What there is nothing to say of has no number. A time axis has averages, and one of plain numbers none
    {
        const double nan = std::nan("");
        const auto lines = [&](std::vector<double> x, std::vector<std::vector<double>> ys, AxisSpec::Kind kind = AxisSpec::Time) {
            ChartSpec d;
            d.theme = darkTheme();
            d.axes << AxisSpec { "x", "X", kind, false } << AxisSpec { "y", "Y" };
            for (size_t i = 0; i < ys.size(); i++) d.series << SeriesSpec { QString("s%1").arg(i), QString("Curve %1").arg(i), SeriesSpec::Line, "x", "y", numbers({ x, ys[i] }), 0, 1, -1, QColor("#ffaa00") };
            return d;
        };
        std::vector<double> x, whole, half;
        for (int i = 0; i < 1000; i++) { x.push_back(i); whole.push_back(100 + i % 7); half.push_back(i < 500 ? 777 : nan); }
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, 1000, 600));
        l.setSpec(lines(x, { whole, half }), false);
        const auto at = [&](double part) { return QPointF(l.plot().left() + l.plot().width() * part, l.plot().center().y()); };
        const auto numbered = [&](const QString &id) { // its number, by where it is
            const QRectF r = l.nameRect(id);
            QStringList all;
            for (const auto &i : over(l)) if (auto t = std::get_if<Text>(&i); t && t->at.y() < l.plot().top() && near(t->at.x(), r.left(), 0.5) && t->at.y() > r.top() + 2 && !t->text.isEmpty()) all << t->text;
            return all;
        };
        check(numbered("s1") == QStringList("777"), "legend: the average is of the samples there are");
        l.press(at(0.7)); l.move(at(0.75)); l.move(at(0.9)); l.release(at(0.9)); l.leave();
        check(l.selecting() && l.stats("s1").count == 0 && numbered("s1").isEmpty() && !numbered("s0").isEmpty(), "legend: there is no number for a series that has nothing in what is selected");
        l.deselect();
        click(l, at(0.8));
        const bool under = l.pinned().has_value() && numbered("s1").isEmpty();
        l.leave();
        check(under && l.pinned() && numbered("s1").isEmpty() && !numbered("s0").isEmpty(), "legend: nor where it has nothing at the pin");
        l.move(at(0.2));
        check(numbered("s1").isEmpty() && !numbered("s0").isEmpty(), "legend: or elsewhere, as there is no difference from it");

        l.setSpec(lines(x, { whole }, AxisSpec::Linear), false);
        check(numbered("s0").isEmpty() && l.legend().height() > 0 && fullOf(l, "s0") > 0.99, "legend: along plain numbers there is no average");
        l.move(at(0.5));
        check(!numbered("s0").isEmpty(), "legend: but there is a value at the pointer");
        l.leave();
        ChartSpec along = lines(x, { whole }, AxisSpec::Linear);
        along.series[0].passes = true;
        l.setSpec(along, false);
        check(numbered("s0") == QStringList("103"), "legend: along a distance there is");
        ChartSpec bests = lines(x, { whole });
        bests.series[0].passes = false;
        l.setSpec(bests, false);
        check(numbered("s0").isEmpty(), "legend: along durations there is none, whatever their axis");

        // a log axis has no place for 0
        ChartSpec logs = lines({ 0, 1, 2, 3 }, { { 0, 0, 0, 0 }, { 1, 10, 100, 1000 } });
        logs.axes[1].log = true;
        l.setSpec(logs, false);
        l.move(at(0.4));
        check(near(ticksOf(l, "s1").value(0, -1), (1 - l.range("y").from) / l.range("y").span(), 0.01), "legend: a tick on a log axis is as far along as the curve is high");
        l.leave();
        check(numbered("s0") == QStringList("0") && fullOf(l, "s0") == 0 && !gauges(drawn(l), l.plot().top()).isEmpty(), "legend: a gauge that is log is empty for 0, and not full");

        // a difference, and very large values, have room
        l.setSpec(lines({ 0, 1, 2, 3 }, { { -9000000.37, 9000000.37, -9000000.37, 9000000.37 } }), false);
        click(l, l.position("s0", 1));
        l.move(l.position("s0", 2));
        const QRectF r = l.nameRect("s0");
        double right = 0;
        for (const auto &i : over(l)) if (auto t = std::get_if<Text>(&i); t && t->text.contains("18000000")) right = t->at.x() + QFontMetricsF(t->font).horizontalAdvance(t->text);
        check(right > r.left() + 96 && right <= r.right() + 1, "legend: there is room for the largest difference");
        l.setSpec(lines({ 0, 1 }, { { 1e300, 1e300 } }), false);
        bool brief = true;
        for (const QString &text : words(over(l)) + words(drawn(l))) brief &= text.size() < 30;
        check(brief && writes(over(l), "1e+300"), "legend: a very large value is written with an exponent");
    }

    // among dates, that of a zero that is still to come is not the last, and one that is from an earlier day says so
    {
        ChartSpec d;
        d.theme = darkTheme();
        d.axes << AxisSpec { "x", "X", AxisSpec::Category, false } << AxisSpec { "y", "Y" };
        d.axes[0].categories = QStringList { "Mon", "Tue", "Wed", "Thu", "Fri" };
        d.axes[0].dated = AxisSpec::Days;
        d.series << SeriesSpec { "a", "Load", SeriesSpec::Bar, "x", "y", numbers({ { 5, 0, 7, 0, 0 } }), 0, 0, -1, QColor("#ffaa00") } << SeriesSpec { "b", "Time", SeriesSpec::Bar, "x", "y", numbers({ { 61, 62, std::nan(""), std::nan(""), std::nan("") } }), 0, 0, -1, QColor("#00aaff") };
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, 900, 500));
        l.setSpec(d, false);
        check(writes(over(l), "Fri") && writes(over(l), "On") && writes(over(l), ", Tue"), "legend: a number from an earlier day than the right end says which");
        for (const char *name : { "Wed", "MMM", "WW WW" }) { // some are wider than others that are as long
            ChartSpec w = d;
            w.axes[0].categories = QStringList { "iii", "ill", "lil", "il il", name };
            l.setSpec(w, false);
            check(writes(over(l), name), QString("legend: there is room for what is at the right, %1").arg(name));
        }
        d.series[0].until = 2;
        l.setSpec(d, false);
        check(writes(over(l), "Wed") && writes(over(l), "7") && writes(over(l), ", Tue"), "legend: a zero that is still to come is not the last");
        d.series[0].until = 3;
        l.setSpec(d, false);
        check(writes(over(l), "Thu") && writes(over(l), "0"), "legend: one that is not to come is");
        d.axes[0].dated = AxisSpec::Periods;
        l.setSpec(d, false);
        check(writes(over(l), "At") && !writes(over(l), "On"), "legend: it is only on a day");
    }

    // where there is no room to say so, one from an earlier day has no number, as it would be that of the day at the right
    for (bool tile : { false, true }) {
        ChartSpec d;
        d.theme = darkTheme();
        d.tile = tile;
        d.axes << AxisSpec { "x", "X", AxisSpec::Date, false } << AxisSpec { "y", "Y" };
        std::vector<double> x, whole, gap;
        for (int i = 0; i < 100; i++) { x.push_back(46000 + i); whole.push_back(200 + i); gap.push_back(i < 60 || i > 90 ? 500 + i : std::nan("")); }
        d.series << SeriesSpec { "a", "Whole", SeriesSpec::Line, "x", "y", numbers({ x, whole }), 0, 1, -1, QColor("#ffaa00") } << SeriesSpec { "b", "One with a name that is as wide as its entry", SeriesSpec::Line, "x", "y", numbers({ x, gap }), 0, 1, -1, QColor("#00aaff") };
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, 700, 400));
        l.setSpec(d, false);
        const bool both = writes(over(l), "299") && writes(over(l), "599");
        l.zoomTo("x", { 46000, 46080 }, false);
        finish(l);
        check(both && l.legend().low() == tile && !writes(over(l), "559") && !writes(over(l), "299") && writes(over(l), "280") && !l.nameRect("").isEmpty(), QString("legend: a number is never under the day of another%1").arg(tile ? ", in the low form" : ""));
        if (tile) continue;
        d.series[1].name = "Gap";
        l.setSpec(d, false);
        l.zoomTo("x", { 46000, 46080 }, false);
        finish(l);
        check(writes(over(l), "559") == writes(over(l), ", " + QDate(1900, 1, 1).addDays(46059).toString("dd MMM yy")), "legend: it has both or neither");
    }

    // what is only there for a while does not change how it looks
    for (int high = 280; high <= 420; high += 5) {
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, 1000, high));
        l.setSpec(c, false);
        const bool low = l.legend().low();
        const double tall = l.legend().height();
        const QRectF q = l.plot();
        l.press(QPointF(q.left() + 200, q.center().y())); l.move(QPointF(q.left() + 210, q.center().y())); l.move(QPointF(q.left() + 400, q.center().y())); l.release(QPointF(q.left() + 400, q.center().y()));
        const bool selected = l.selecting() && l.legend().low() == low && l.legend().height() == tall;
        l.zoomToSelection();
        finish(l);
        check(selected && l.legend().low() == low && l.legend().height() == tall, QString("legend: it has the same form selected and zoomed in, %1 high").arg(high));
    }

    // whatever it was before, it is as a new one of that size is, also with room for one, and a click still goes through all
    for (AxisSpec::Kind kind : { AxisSpec::Time, AxisSpec::Category }) {
        ChartSpec many;
        many.theme = darkTheme();
        many.axes << AxisSpec { "x", "X", kind, false } << AxisSpec { "y", "Y" };
        if (kind == AxisSpec::Category) many.axes[0].categories = QStringList { "One", "Two", "Three" };
        for (int i = 0; i < 9; i++) many.series << (kind == AxisSpec::Category ? SeriesSpec { QString("s%1").arg(i), QString("Curve %1").arg(i), SeriesSpec::Bar, "x", "y", numbers({ { 1, 2, 3 } }), 0, 0, -1, QColor("#ffaa00") }
                                                                               : SeriesSpec { QString("s%1").arg(i), QString("Curve %1").arg(i), SeriesSpec::Line, "x", "y", numbers({ { 0, 1, 2 }, { 1, 2, 3 } }), 0, 1, -1, QColor("#ffaa00") });
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, 200, 500));
        l.setSpec(many, false);
        bool alike = true, through = true;
        int least = 99;
        for (int width = 200; width <= 900; width += 20) {
            l.setRect(QRectF(0, 0, width, 500));
            ChartScene fresh;
            fresh.setAnimated(false);
            fresh.setRect(l.rect());
            fresh.setSpec(many, false);
            alike &= placesOf(l) == placesOf(fresh);
            if (fresh.legend().more().isEmpty()) continue;
            QSet<QString> had;
            int in = 0;
            for (int i = 0; i < 12; i++) {
                in = 0;
                for (const SeriesSpec &one : many.series) if (!fresh.nameRect(one.id).isEmpty()) { had << one.id; in++; }
                least = std::min(least, in);
                click(fresh, fresh.legend().more().center());
            }
            through &= had.size() == 9;
        }
        check(alike, "legend: one that gets wider is as one that was so from the start");
        check(through && least == 1, QString("legend: with room for %1 a click still goes through all").arg(least));
    }

    // so it is when some names are longer than there is room for with the right end
    for (int width = 120; width <= 400; width += 10) {
        ChartSpec d;
        d.theme = darkTheme();
        d.tile = true;
        d.axes << AxisSpec { "x", "X", AxisSpec::Category, false } << AxisSpec { "y", "Y" };
        d.axes[0].categories = QStringList { "One", "Two", "Three" };
        const QStringList named { "HR", "Average Power of it all", "W", "Average Heart Rate", "Load", "Cadence" };
        for (const QString &one : named) d.series << SeriesSpec { one, one, SeriesSpec::Bar, "x", "y", numbers({ { 1, 2, 3 } }), 0, 0, -1, QColor("#ffaa00") };
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, width, 160));
        l.setSpec(d, false);
        QSet<QString> had;
        bool there = l.legend().height() > 0;
        if (!there && width < 200) continue; // there is no room for any
        for (int i = 0; i < 12 && there; i++) {
            for (const QString &one : named) if (!l.nameRect(one).isEmpty()) had << one;
            if (!l.legend().more().isEmpty()) click(l, l.legend().more().center());
            there = l.legend().height() > 0;
        }
        check(there && had.size() == named.size(), QString("legend: a click goes through names of any length, %1 wide, %2 of %3").arg(width).arg(had.size()).arg(named.size()));
    }

    // however many there are, each has as much of its name as can be read. Their numbers have more decimals on the axis than in the legend
    for (int width = 400; width <= 1400; width += 100) {
        ChartSpec many = c;
        many.series.clear();
        for (int i = 0; i < 24; i++) { many.series << c.series[0]; many.series.last().id = QString("s%1").arg(i); many.series.last().name = QString("%1 s average").arg(30 * i); }
        for (AxisSpec &a : many.axes) a.decimals = 3;
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, width, 600));
        l.setSpec(many, false);
        int there = 0, named = 0;
        DrawList list = drawn(l);
        for (const SeriesSpec &one : many.series) if (const QRectF r = l.nameRect(one.id); !r.isEmpty()) {
            there++;
            for (const auto &i : list) if (auto t = std::get_if<Text>(&i); t && r.contains(t->at) && t->text.startsWith(one.name.first(2))) named++;
        }
        check(there && named == there && !l.legend().more().isEmpty(), QString("legend: each of many has a name, %1 of %2 at %3").arg(named).arg(there).arg(width));
    }

    // those that are there stay when one is clicked and a part is selected
    {
        ChartSpec many = c;
        many.series.clear();
        for (int i = 0; i < 9; i++) { many.series << c.series[0]; many.series.last().id = QString("s%1").arg(i); many.series.last().name = QString("Curve %1").arg(i); }
        ChartScene l;
        l.setAnimated(false);
        l.setRect(QRectF(0, 0, 420, 300));
        l.setSpec(many, false);
        const auto there = [&](const auto &has) { QStringList all; for (const SeriesSpec &one : many.series) if (!has.rect(one.id).isEmpty()) all << one.id; return all; };
        click(l, l.legend().more().center());
        const QStringList page = there(l.legend());
        click(l, l.nameRect(page.last()).center());
        l.leave();
        const QStringList kept = there(l.legend());
        const QRectF q = l.plot();
        l.press(q.center()); l.move(q.center() + QPointF(10, 0)); l.move(q.center() + QPointF(80, 0)); l.release(q.center() + QPointF(80, 0));
        check(l.selecting() && page.size() > 1 && page.size() < 9 && kept == page && there(l.legend()) == page, "legend: those there is room for stay when one is kept and a part is selected");
        ChartSpec ways = many; // other labels under the plot may be wider or narrower
        for (AxisSpec &a : ways.axes) if (a.id == many.series[0].xaxis) { a.kind = AxisSpec::Linear; a.decimals = 3; }
        std::vector<double> x, y;
        for (int i = 0; i <= 1000; i++) { x.push_back(i * 1234.567); y.push_back(i % 9); }
        for (SeriesSpec &one : ways.series) { one.data = numbers({ x, y }); one.x = 0; one.y = 1; one.tint = one.moment = -1; }
        ChartScene z;
        z.setAnimated(false);
        z.setRect(l.rect());
        z.setSpec(ways, false);
        click(z, z.legend().more().center());
        const QStringList second = there(z.legend());
        click(z, z.nameRect(second.last()).center());
        z.leave();
        bool stay = second.size() > 1 && second.contains("s0"), wider = false;
        const double was = z.plot().width();
        for (double to : { 0.6, 0.37, 0.013, 0.0001 }) {
            const Range all = z.whole();
            z.zoomTo(ways.series[0].xaxis, { all.from, all.from + all.span() * to }, false);
            stay &= there(z.legend()) == second;
            wider |= z.plot().width() != was;
        }
        check(stay && wider, QString("legend: and when it is zoomed in, %1").arg(!stay ? "but they change" : !wider ? "but the plot is as wide" : "with other labels"));

        // two short names with no room for the right end, which a bar chart would keep
        ChartSpec bars;
        bars.theme = darkTheme();
        bars.tile = true;
        bars.axes << AxisSpec { "x", "X", AxisSpec::Category, false } << AxisSpec { "y", "Y" };
        bars.axes[0].categories = QStringList { "A category with a long name", "Two", "Three" };
        for (int i = 0; i < 6; i++) bars.series << SeriesSpec { QString("s%1").arg(i), QString("N%1").arg(i), SeriesSpec::Bar, "x", "y", numbers({ { 1, 2, 3 } }), 0, 0, -1, QColor("#ffaa00") };
        int some = 0;
        bool same = true;
        for (int width = 200; width <= 340; width += 10) {
            ChartScene b;
            b.setAnimated(false);
            b.setRect(QRectF(0, 0, width, 160));
            b.setSpec(bars, false);
            if (b.legend().more().isEmpty()) continue;
            click(b, b.legend().more().center());
            QStringList second;
            for (const SeriesSpec &one : bars.series) if (!b.nameRect(one.id).isEmpty()) second << one.id;
            if (second.size() < 2 || !b.nameRect("").isEmpty()) continue;
            some++;
            click(b, b.nameRect(second.last()).center());
            for (const SeriesSpec &one : bars.series) same &= second.contains(one.id) == !b.nameRect(one.id).isEmpty();
        }
        check(some && same, QString("legend: and with no right end, %1 widths").arg(some));

        ChartGroup g;
        g.setAnimated(false);
        g.setCount(3);
        g.setShape(1, true);
        g.share(QRectF(0, 0, 420, 700), false);
        for (int k = 0; k < 3; k++) { ChartSpec one = many; one.series = many.series.mid(3 * k, 3); g.scene(k)->setSpec(one, false); }
        g.arrange();
        click(g, g.legend().more().center());
        const QStringList before = there(g.legend());
        click(g, g.legend().rect(before.last()).center());
        check(before.size() > 1 && before.size() < 9 && there(g.legend()) == before, "legend: and in lanes");
    }

    // words that wait and are not drawn do not keep a clock going
    {
        s.leave();
        s.setPaced(true);
        over(s);
        s.pass(100);
        s.move(QPointF(p.left() + 100, p.center().y())); over(s);
        s.move(QPointF(p.left() + 300, p.center().y())); over(s);
        const bool waits = s.busy(), once = s.pass(100) != ChartScene::Nothing, twice = s.pass(100) != ChartScene::Nothing;
        check(waits && once && !twice && !s.busy(), "legend: words that wait say so once");
        s.setPaced(false);
        s.leave();
    }

    // straight from an entry to the axis beside the plot
    s.move(s.nameRect("HR").center());
    const int greyed = greys();
    s.move(s.axisRect("WATTS").isEmpty() ? s.axisRect(s.inFront()->yaxis).center() : s.axisRect("WATTS").center());
    check(greyed == 2 && s.inFront()->id == "WATTS" && s.along() == s.inFront()->yaxis, "legend: what was pointed at in it is let go of over an axis");
    s.leave();

    // two quick clicks are two
    s.doubleClick(s.eyeRect("HR").center());
    const bool one = s.hidden("HR");
    s.doubleClick(s.eyeRect("HR").isEmpty() ? s.nameRect("HR").center() : s.eyeRect("HR").center());
    check(one && !s.hidden("HR"), "legend: the second of two quick clicks counts");
    s.leave();

    // less room: each step comes at one width, and none comes back
    {
        const ChartSpec seven = rideSpec(rides.typical, 7);
        ChartScene l;
        l.setAnimated(false);
        QStringList steps;
        for (int width = 1400; width > 60; width -= 10) {
            l.setRect(QRectF(0, 0, width, 600));
            l.setSpec(seven, false);
            const Legend &g = l.legend();
            int in = 0;
            QSet<double> rows;
            for (const SeriesSpec &x : seven.series) if (const QRectF r = l.nameRect(x.id); !r.isEmpty()) { in++; rows << r.top(); }
            const QString now = g.height() <= 0 ? QString("none") : QString("%1%2%3").arg(g.low() ? "low" : "full").arg(rows.size()).arg(!g.more().isEmpty() ? " some" : l.nameRect("").isEmpty() ? " alone" : "");
            check(in == 7 || !g.more().isEmpty() || in == 0, "legend: all are there, or it says how many are not");
            if (steps.isEmpty() || steps.last() != now) steps << now;
        }
        check(steps.size() == QSet<QString>(steps.begin(), steps.end()).size() && steps.first() == "full1" && steps.contains("full1 alone") && steps.contains("low2") && steps.contains("low2 some"), "legend: with less room it is " + steps.join(", "));
    }

    // a legend for several
    {
        ChartSpec both = comparedSpec();
        ChartScene k;
        k.setAnimated(false);
        k.setRect(QRectF(0, 0, 1200, 500));
        k.setSpec(both, false);
        click(k, k.legend().key("Longest").center());
        k.leave();
        check(k.inFront()->id == "1/s1" && writes(over(k), "70.00") == false && !k.hidden("0/s1"), "legend: a click on what subjects each have brings that of all in front");
        click(k, QPointF(k.legend().key("Longest").right() - 4, k.legend().key("Longest").center().y()));
        check(k.hidden("1/s1") && k.hidden("1/s2") && k.hidden("1/s3") && !k.hidden("0/s1"), "legend: and its eye hides it for all");
        k.setHidden(QStringList { "1/s1", "1/s2", "1/s3" }, false);
        while (k.key(Qt::Key_Escape, false)) finish(k);

        // letting go of a key goes back to what there was
        const QString first = k.inFront()->id;
        click(k, k.nameRect("0/s2").center());
        const QString kept = k.inFront()->id;
        click(k, k.legend().key("Longest").center());
        k.leave();
        const QString other = k.inFront()->id;
        click(k, k.legend().key("Longest").center());
        k.leave();
        check(first == "0/s1" && kept == "0/s2" && other == "1/s2" && k.inFront()->id == "0/s2", "legend: letting go of a key brings back what was in front, " + QStringList({ first, kept, other, k.inFront()->id }).join(" "));

        // its keys stay inside, whatever the width
        bool in = true;
        int with = 0;
        for (int width = 1300; width > 300; width--) {
            k.setRect(QRectF(0, 0, width, 500));
            for (const char *name : { "Longest", "Distance" }) if (const QRectF r = k.legend().key(name); !r.isEmpty()) { in &= r.right() <= k.plot().right() + 0.02 && (k.nameRect("").isEmpty() || k.nameRect("").top() != r.top() || r.right() <= k.nameRect("").left()); with++; }
        }
        check(in && with > 100, "legend: the keys are inside it at any width");
    }
    for (int rows : { 1, 4 }) for (int lanes : { 1, 3 }) {
        if (rows * lanes == 1) continue;
        ChartGroup g;
        g.setAnimated(false);
        g.setCount(rows * lanes);
        g.setShape(rows, lanes > 1);
        const QString what = QString(", %1 rows of %2").arg(rows).arg(lanes);
        const double high = 120.0 * rows * lanes, seen = 500;
        g.share(QRectF(0, 0, 1000, high), false, seen);
        for (int k = 0; k < lanes; k++) {
            const ChartSpec one = lanes > 1 ? laneOf(c, k) : c;
            const QList<ChartSpec> all = rows > 1 ? rowsOf(one, rows, 7200.0 / rows) : QList<ChartSpec>{ one };
            for (int r = 0; r < rows; r++) g.scene(r * lanes + k)->setSpec(all[r], false);
        }
        g.arrange();
        int in = 0;
        for (const SeriesSpec &x : c.series) in += !g.legend().rect(x.id).isEmpty();
        bool own = false;
        for (int i = 0; i < g.count(); i++) own |= g.scene(i)->legend().height() > 0;
        check(in == 3 && !own && near(g.legend().rect("WATTS").left(), g.scene(0)->plot().left(), 0.01), "legend: there is one for all" + what);
        const QRectF was = g.legend().rect("HR");
        const double first = g.scene(0)->plot().top();
        if (high > seen) {
            g.share(QRectF(0, -150, 1000, high), false, seen);
            DrawList l; g.draw(l, QRectF(0, 0, 1000, seen));
            bool under = true;
            QRectF clip;
            size_t legend = 0;
            for (size_t i = 0; i < l.size(); i++) if (auto t = std::get_if<Text>(&l[i]); t && t->text == "Heart Rate" && t->at.y() < g.legendHeight()) legend = i;
            for (size_t i = 0; i < legend; i++) {
                if (auto k = std::get_if<Clip>(&l[i])) clip = k->rect;
                else if (auto k = std::get_if<Curve>(&l[i])) under &= clip.top() >= g.legendHeight() - 0.01 || k->clip.top() >= g.legendHeight() - 0.01;
            }
            check(near(g.scene(0)->plot().top(), first - 150, 0.01) && g.legend().rect("HR") == was && legend > 0 && under, "legend: it stays where it is, and what scrolls goes under it" + what);
        }
        click(g, g.legend().eye("HR").center());
        bool all = true;
        for (int i = 0; i < g.count(); i++) if (g.scene(i)->spec().find("HR")) all &= g.scene(i)->hidden("HR");
        check(all && !g.legend().rect("HR").isEmpty(), "legend: hiding works from it" + what);
        click(g, g.legend().rect("HR").center());
        click(g, g.legend().rect("KPH").center());
        for (int i = 0; i < g.count(); i++) if (g.scene(i)->spec().find("KPH")) all &= g.scene(i)->inFront()->id == "KPH" && !g.scene(i)->hidden("HR");
        check(all, "legend: and keeping one in front" + what);
        g.leave();
        for (int i = 0; i < 4; i++) g.key(Qt::Key_Escape, false);
        bool let = true;
        for (int i = 0; i < g.count(); i++) let &= !g.scene(i)->keepsAny();
        check(let, "legend: escape lets go of it in all" + what);

        // what is not on the screen has the numbers too
        DrawList l;
        g.drawWords(l, QRectF(0, 0, 1000, seen));
        const int said = g.legend().spoken();
        g.drawWords(l, QRectF(0, 0, 1000, seen));
        check(writes(l, "Average of") && words(l).size() >= 8 && g.legend().spoken() == said, "legend: its words can be drawn on their own" + what);
    }
    {   // the keyboard goes on when the lane that it was in is hidden
        ChartGroup g;
        g.setAnimated(false);
        g.setCount(3);
        g.setShape(1, true);
        g.share(QRectF(0, 0, 1000, 600), false);
        for (int k = 0; k < 3; k++) g.scene(k)->setSpec(laneOf(c, k), false);
        g.arrange();
        click(g, g.scene(1)->plot().center());
        const QString id = g.scene(1)->spec().series[0].id;
        click(g, g.legend().eye(id).center());
        g.leave();
        const bool gone = g.scene(1)->blank();
        const bool moved = g.key(Qt::Key_Right, false);
        bool any = false;
        for (int k : { 0, 2 }) any |= g.scene(k)->pointerX().has_value();
        check(gone && moved && any, "legend: with the lane that the keyboard was in hidden, it is in the nearest");
    }
    {   // it is as wide as the plots, however high they are
        int off = 0;
        for (int high = 150; high <= 700; high += 25) {
            ChartGroup g;
            g.setAnimated(false);
            g.setCount(2);
            g.setShape(1, true);
            g.share(QRectF(0, 0, 1000, high), false);
            for (int k = 0; k < 2; k++) {
                ChartSpec d;
                d.theme = darkTheme();
                d.axes << AxisSpec { "x", "X", AxisSpec::Time, false } << AxisSpec { "y", "Y" };
                d.series << SeriesSpec { QString("s%1").arg(k), "Curve", SeriesSpec::Line, "x", "y", numbers({ { 0, 1, 2 }, { 0, 0.5, 1 } }), 0, 1, -1, QColor("#ffaa00") };
                g.scene(k)->setSpec(d, false);
            }
            g.arrange();
            if (g.legend().height() > 0) for (int k = 0; k < 2; k++) off += !near(g.scene(k)->plot().left(), g.legend().rect("s0").left(), 0.01);
        }
        check(!off, QString("legend: it begins where the plots do, but for %1").arg(off));
    }
    for (bool first : { true, false }) { // lanes of subjects: the numbers are of the key that is kept, whoever else is
        ChartGroup g;
        g.setAnimated(false);
        g.setCount(2);
        g.setShape(1, true);
        g.share(QRectF(0, 0, 1000, 600), false);
        for (int k = 0; k < 2; k++) {
            ChartSpec d;
            d.theme = darkTheme();
            const QString kind = k ? "HR" : "Power";
            d.axes << AxisSpec { "x", "X", AxisSpec::Time, false } << AxisSpec { "y", kind };
            for (int i = 0; i < 2; i++) {
                const double v = (k ? 100 : 200) + 11 * i;
                SeriesSpec one { (i ? "Bob " : "Ann ") + kind, kind, SeriesSpec::Line, "x", "y", numbers({ { 0, 1, 2 }, { v, v, v } }), 0, 1, -1, QColor("#ffaa00") };
                one.subject = one.who = i ? "Bob" : "Ann";
                d.series << one;
            }
            g.scene(k)->setSpec(d, false);
        }
        g.arrange();
        const auto key = [&]() { click(g, g.legend().key("HR").center()); }; const auto ann = [&]() { click(g, g.legend().rect("Ann Power").center()); };
        if (first) { key(); ann(); } else { ann(); key(); }
        g.leave();
        DrawList l;
        g.drawOverlay(l, QRectF(0, 0, 1000, 600));
        check(writes(l, "100") && writes(l, "111") && !writes(l, "200") && !writes(l, "211"), QString("legend: the numbers of lanes are of the key that is kept, %1").arg(first ? "before a subject" : "after a subject"));
        if (!first) continue;
        g.scene(0)->key(Qt::Key_Down, false); // it has none of that
        g.scene(0)->key(Qt::Key_Up, false);
        const bool at = g.scene(0)->inFront() && g.scene(0)->inFront()->subject == "Ann";
        g.scene(0)->key(Qt::Key_Down, false);
        check(at && g.scene(0)->inFront()->subject == "Bob", "legend: and up and down still go from one to the next in a lane without it");
    }
    {   // all lanes hidden can be brought back
        ChartGroup g;
        g.setAnimated(false);
        g.setCount(3);
        g.setShape(1, true);
        g.share(QRectF(0, 0, 1000, 600), false);
        for (int k = 0; k < 3; k++) g.scene(k)->setSpec(laneOf(c, k), false);
        g.arrange();
        for (const SeriesSpec &x : c.series) click(g, g.legend().eye(x.id).center());
        bool hid = true, back = true;
        for (int k = 0; k < 3; k++) hid &= g.scene(k)->blank();
        DrawList l; g.draw(l, QRectF(0, 0, 1000, 600)); g.drawOverlay(l, QRectF(0, 0, 1000, 600));
        for (const SeriesSpec &x : c.series) click(g, g.legend().rect(x.id).center());
        for (int k = 0; k < 3; k++) back &= !g.scene(k)->blank() && g.scene(k)->plot().height() > 100;
        check(hid && back, "legend: with every lane hidden it can bring each back");
    }
}
#endif
