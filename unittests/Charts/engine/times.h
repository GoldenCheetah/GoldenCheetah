// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_engine_times_h
#define GC_engine_times_h

#include "tests.h"
#include <QElapsedTimer>

// As baseline.py measures GoldenCheetah's charts: the same rides, at 3060 x 1726
// pixels, each the median of 21 after one that does not count. "cpu" is the time
// to describe the chart and record its drawing. "done" adds waiting for the GPU.
struct Timing { double cpu = 0, done = 0; };

inline double middle(QVector<double> v) { std::sort(v.begin(), v.end()); return v.isEmpty() ? 0 : v[v.size() / 2]; }

inline Timing measure(Offscreen &gpu, std::vector<ChartScene*> scenes, std::function<bool(int)> change, int times = 22)
{
    QVector<double> cpu, done;
    for (int i = 0; i < times; i++) {
        QElapsedTimer t;
        t.start();
        const bool all = change(i);
        DrawList base, overlay;
        for (ChartScene *s : scenes) { if (all) s->draw(base); s->drawOverlay(overlay); }
        double recorded = 0;
        gpu.draw(base, overlay, gl_ground, all, nullptr, &recorded);
        const double whole = t.nsecsElapsed() / 1e6;
        if (i) { done << whole; cpu << whole - recorded; }
    }
    return { middle(cpu), middle(done) };
}

inline int runTimes(const Rides &rides)
{
    Offscreen gpu;
    printf("chart\tdata\tselect cpu\tselect done\tredraw cpu\tredraw done\thover cpu\thover done\taxis cpu\taxis done\n");
    auto row = [&](const QString &name, const char *data, QSize size, std::function<ChartSpec(int)> spec) {
        gpu.size(size, 2);
        ChartScene s;
        s.setAnimated(false);
        s.setRect(QRectF(QPointF(0, 0), size));
        // a ride that has not been drawn before, every time
        const Timing select = measure(gpu, { &s }, [&](int i) { s.setSpec(spec(i), false); return true; });
        const QString x = s.spec().axes[0].id;
        const Range full = s.range(x);
        const Timing redraw = measure(gpu, { &s }, [&](int i) { s.zoomTo(x, { full.from, full.to - full.span() * (i % 2 ? 0.001 : 0.002) }, false); s.advance(16); return true; });
        s.resetZoom();
        const Timing hover = measure(gpu, { &s }, [&](int i) { s.move(QPointF(size.width() * (0.2 + 0.025 * i), size.height() * 0.45)); return false; });
        const SeriesSpec *front = s.inFront();
        const QPointF on = front ? s.axisRect(front->yaxis).center() : QPointF();
        const Timing along = measure(gpu, { &s }, [&](int i) { s.move(QPointF(on.x(), size.height() * (0.2 + 0.025 * i))); return true; });
        printf("%s\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\n", qPrintable(name), data, select.cpu, select.done, redraw.cpu, redraw.done, hover.cpu, hover.done, along.cpu, along.done);
        fflush(stdout);
    };
    auto fresh = [](const Ride &r) { // the same samples in new columns
        std::vector<Column::Handle> columns;
        for (int i = 0; i < r.data->columns(); i++) { const auto v = r.data->column(i)->values(); columns.push_back(Column::make(std::vector<double>(v.begin(), v.end()))); }
        return Ride { Dataset::make(std::move(columns)), r.names };
    };
    const QSize large(1530, 863), small(400, 200);
    for (const Ride *r : { &rides.typical, &rides.stress }) {
        const char *data = r == &rides.typical ? "typical" : "stress";
        std::vector<Ride> made;
        for (int i = 0; i < 22; i++) made.push_back(fresh(*r));
        row("Seven series", data, large, [&](int i) { return rideSpec(made[size_t(i)], 7); });
        row("All series", data, large, [&](int i) { return rideSpec(made[size_t(i)]); });
        row("Seven series, small", data, small, [&](int i) { return rideSpec(made[size_t(i)], 7); });
        row("Scatter", data, large, [&](int i) { return scatterSpec(made[size_t(i)]); });
    }

    // what is worked out again for each frame, one thing at a time, of the longest ride there is and of many bars
    printf("\nwhat a frame has to work out\tcpu\tdone\n");
    auto frame = [&](const char *name, const ChartSpec &spec, bool all, std::function<void(ChartScene &, int)> change) {
        gpu.size(large, 2);
        ChartScene s;
        s.setAnimated(false);
        s.setRect(QRectF(QPointF(0, 0), large));
        s.setSpec(spec, false);
        DrawList first;
        s.draw(first);
        change(s, -1);
        const Timing t = measure(gpu, { &s }, [&](int i) { change(s, i); return all; });
        printf("%s\t%.2f\t%.2f%s\n", name, t.cpu, t.done, s.selecting() ? qPrintable(QString("\t%1 selected").arg(s.stats(spec.series[0].id).count)) : "");
        fflush(stdout);
    };
    // wider with each frame, up to nearly all of it
    auto drag = [&](ChartScene &s, int i) {
        const QRectF p = s.plot();
        if (i < 0) s.press(p.topLeft() + QPointF(p.width() * 0.05, 5));
        s.move(QPointF(p.left() + p.width() * (0.5 + 0.02 * std::max(0, i)), p.center().y()));
    };
    auto redraw = [](ChartScene &s, int) { s.advance(16); };
    ChartSpec dashed = rideSpec(rides.stress, 7);
    for (SeriesSpec &s : dashed.series) s.line = Qt::DashLine;
    auto bars = [&](int series, int each, ChartSpec::Bars kind) {
        ChartSpec c = barsSpec(kind);
        const SeriesSpec like = c.series[0];
        c.series.clear();
        for (AxisSpec &a : c.axes) a.categories.clear();
        for (int i = 0; i < series; i++) {
            SeriesSpec s = like;
            s.id = s.name = QString("b%1").arg(i);
            s.values = true;
            s.data = numbers({ std::vector<double>(size_t(each), 5.0 + i) });
            c.series << s;
        }
        return c;
    };
    ChartSpec pie = pieSpec();
    pie.series[0].data = numbers({ std::vector<double>(200, 1.0) });
    frame("seven lines, redrawn", rideSpec(rides.stress, 7), true, redraw);
    frame("seven dashed lines, redrawn", dashed, true, redraw);
    // power at random about the limit of a zone, as no two samples in a row are of the same
    ChartSpec zoned = rideSpec(rides.stress, 1);
    SeriesSpec &noisy = zoned.series[0];
    std::vector<double> tints(size_t(noisy.data->column(noisy.y)->count()));
    for (size_t i = 0; i < tints.size(); i++) tints[i] = double((i * 7919 % 13 < 6 ? QColor(Qt::red) : QColor(Qt::blue)).rgb());
    noisy.type = SeriesSpec::Area;
    noisy.tint = noisy.data->columns();
    noisy.data = noisy.data->with(Column::make(std::move(tints)));
    frame("an area of zones, where each sample may be in another", zoned, true, redraw);
    frame("a selection of seven lines, dragged", rideSpec(rides.stress, 7), false, drag);
    frame("a selection of a scatter, dragged", scatterSpec(rides.stress), false, drag);
    frame("520 bars with their values", bars(1, 520, ChartSpec::Grouped), true, redraw);
    frame("10 stacked for each of 520 weeks", bars(10, 520, ChartSpec::Stacked), true, redraw);
    frame("a pie of 200", pie, true, redraw);
    pie.series[0].data = numbers({ std::vector<double>(10, 1.0) });
    frame("a pie of 10", pie, true, redraw);

    // a page of charts on one surface, all animating at once
    printf("\npage on one surface, 1530 x 863, every chart zooming\tcpu\tdone\tworst done\n");
    for (int n : { 1, 10, 20, 35 }) {
        gpu.size(large, 2);
        std::vector<std::unique_ptr<ChartScene>> page;
        std::vector<ChartScene*> all;
        const int across = int(std::ceil(std::sqrt(n)));
        for (int i = 0; i < n; i++) {
            page.push_back(std::make_unique<ChartScene>());
            ChartScene *s = page.back().get();
            all.push_back(s);
            const double w = double(large.width()) / across, h = double(large.height()) / ((n + across - 1) / across);
            s->setRect(QRectF(i % across * w, i / across * h, w - 4, h - 4));
            s->setSpec(i % 3 == 2 ? scatterSpec(rides.typical) : rideSpec(i % 2 ? rides.typical : rides.stress, 4), false);
        }
        QVector<double> cpu, done;
        for (int round = 0; round < 4; round++) {
            for (ChartScene *s : all) { if (round % 2) s->resetZoom(); else { const Range r = s->range(s->spec().axes[0].id); s->zoomTo(s->spec().axes[0].id, { r.from + r.span() * 0.3, r.to - r.span() * 0.3 }); } }
            for (int f = 0; f < 15; f++) {
                const Timing t = measure(gpu, all, [&](int i) { if (i) for (ChartScene *s : all) s->advance(16); return true; }, 2);
                cpu << t.cpu;
                done << t.done;
            }
        }
        printf("%d charts\t%.2f\t%.2f\t%.2f\n", n, middle(cpu), middle(done), *std::max_element(done.begin(), done.end()));
        fflush(stdout);
    }
    // every row and lane is a chart, of which only those that can be seen are drawn
    printf("\nrows of the longest ride, 1530 x 863\tcharts\tset\tscroll\tmove\tdrag\tdraw\tGPU done\n");
    for (int lanes : { 1, 7 }) for (int minutes : { 5, 20 }) {
        ChartSpec c = rideSpec(rides.stress, 7);
        for (SeriesSpec &s : c.series) s.moment = s.x;
        const int rows = int(std::ceil(rides.stress.data->column(0)->highest() / 60 / minutes));
        const double high = rows * std::max(170, lanes > 1 ? 90 * lanes : 0);
        QList<QList<ChartSpec>> all;
        for (int k = 0; k < lanes; k++) {
            all << rowsOf(lanes > 1 ? laneOf(c, k) : c, rows, minutes * 60);
        }
        ChartGroup g;
        QElapsedTimer t;
        const auto took = [&](int times, std::function<void(int)> what) { t.start(); for (int i = 0; i < times; i++) what(i); return double(t.nsecsElapsed()) / 1e6 / times; };
        const double set = took(3, [&](int) {
            g.setCount(rows * lanes);
            g.setShape(rows, lanes > 1);
            g.share(QRectF(0, 0, 1530, high), false);
            for (int r = 0; r < rows; r++) for (int k = 0; k < lanes; k++) g.scene(r * lanes + k)->setSpec(all[k][r], false);
            g.arrange();
        });
        const double scroll = took(20, [&](int i) { g.share(QRectF(0, -20 * i, 1530, high), false); });
        g.share(QRectF(0, 0, 1530, high), false);
        const double move = took(20, [&](int i) { g.move(QPointF(300 + 20 * i, 100)); });
        g.press(QPointF(300, 100));
        const double drag = took(20, [&](int i) { g.move(QPointF(400 + 20 * i, 700)); });
        g.release(QPointF(800, 700));
        const double draw = took(20, [&](int) { DrawList l; g.draw(l, QRectF(0, 0, 1530, 863)); g.drawOverlay(l, QRectF(0, 0, 1530, 863)); });
        gpu.size(QSize(1530, 863), 2);
        const auto frame = [&](int) { DrawList l, o; g.draw(l, QRectF(0, 0, 1530, 863)); g.drawOverlay(o, QRectF(0, 0, 1530, 863)); gpu.draw(l, o, gl_ground); };
        frame(0);
        const double done = took(20, frame);
        printf("%d minutes, %d lanes\t%d\t%.1f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\n", minutes, lanes, rows * lanes, set, scroll, move, drag, draw, done);
    }
    return 0;
}

#endif
