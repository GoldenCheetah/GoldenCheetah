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
    printf("chart\tdata\tselect cpu\tselect done\tredraw cpu\tredraw done\thover cpu\thover done\n");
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
        printf("%s\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\n", qPrintable(name), data, select.cpu, select.done, redraw.cpu, redraw.done, hover.cpu, hover.done);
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
    return 0;
}

#endif
