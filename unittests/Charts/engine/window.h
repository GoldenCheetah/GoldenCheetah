// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_engine_window_h
#define GC_engine_window_h

#include "times.h"

#include <QtWidgets>
#include <QVideoWidget>
#include <QWebEngineView>
#include <sys/resource.h>
#ifdef Q_OS_MACOS
#include <mach/mach.h>
#endif

// Charts on one surface, in columns, that move to where they belong. A stand-in
// for ChartPage, with a web view and a video widget among them. The surface is only
// as large as what can be seen, and the charts are moved across it to scroll
class Page : public QWidget
{
public:
    Page(const Rides &rides, ChartView::Renderer renderer, int charts, bool widgets) : view(new ChartView(this, renderer))
    {
        view->setBackground(QColor(18, 18, 18));
        for (int i = 0; i < charts; i++) {
            ChartScene *s = view->add();
            const Ride &r = i % 2 ? rides.typical : rides.stress;
            s->setSpec(i % 4 == 1 ? scatterSpec(r) : i % 4 == 3 ? zonesSpec(r) : rideSpec(r, 4, i % 4 == 2), false);
            order << i;
        }
        if (widgets) {
            QWebEngineView *web = new QWebEngineView(view);
            web->setHtml("<body style='background:#234;color:white;font:24px sans-serif'>A web view<div style='width:60px;height:60px;background:#fa0;animation:m 2s infinite alternate'></div>"
                         "<style>@keyframes m{to{transform:translateX(200px)}}</style></body>");
            QVideoWidget *video = new QVideoWidget(view);
            QLabel *clear = new QLabel("A translucent widget\nover the charts", view);
            clear->setStyleSheet("background: rgba(60,120,255,110); color: white; font-size: 18px; border-radius: 10px");
            clear->setAlignment(Qt::AlignCenter);
            clear->setAttribute(Qt::WA_TransparentForMouseEvents);
            others << web << video;
            floating = clear;
        }
        bar = new QScrollBar(Qt::Vertical, this);
        connect(bar, &QScrollBar::valueChanged, this, [this]() { place(false); });
        view->beforeFrame = [this](double ms) { return step(ms); };
    }

    void shuffle()
    {
        std::shuffle(order.begin(), order.end(), *QRandomGenerator::global());
        place(true);
    }

    ChartView *view;
    QScrollBar *bar;
    QList<QWidget*> others;

protected:
    void resizeEvent(QResizeEvent *) override
    {
        const int w = bar->sizeHint().width();
        bar->setGeometry(width() - w, 0, w, height());
        view->setGeometry(0, 0, width() - w, height());
        place(false);
    }
    void wheelEvent(QWheelEvent *e) override { bar->setValue(bar->value() - (e->pixelDelta().isNull() ? e->angleDelta().y() / 2 : e->pixelDelta().y())); }

private:
    void place(bool animate)
    {
        const int across = 3, total = int(order.size() + others.size());
        const double w = double(view->width()) / across, h = 260;
        bar->setRange(0, std::max(0, int(std::ceil(double(total) / across) * h) - view->height()));
        bar->setPageStep(view->height());
        const int top = bar->value();
        auto slot = [&](int i) { return QRectF(i % across * w + 4, i / across * h + 4 - top, w - 8, h - 8); };
        from.clear();
        to.clear();
        for (int i = 0; i < order.size(); i++) from << view->scene(i)->rect();
        to = QVector<QRectF>(order.size());
        // the widgets keep the second row
        for (int i = 0; i < others.size(); i++) others[i]->setGeometry(slot(across + i).toRect());
        for (int i = 0; i < order.size(); i++) to[order[i]] = slot(i < across ? i : i + int(others.size()));
        if (floating) floating->setGeometry(QRect(int(w * 0.7), 60 - top, int(w * 0.6), 100));
        at = animate ? 0 : 1;
        if (!animate) for (int i = 0; i < to.size(); i++) view->scene(i)->setRect(to[i]);
        view->redraw(ChartScene::Everything);
    }

    bool step(double ms)
    {
        if (at >= 1) return false;
        at = std::min(1.0, at + ms / 300);
        const double k = 1 - std::pow(1 - at, 3);
        for (int i = 0; i < to.size(); i++) view->scene(i)->setRect(QRectF(from[i].topLeft() * (1 - k) + to[i].topLeft() * k, from[i].size() * (1 - k) + to[i].size() * k));
        return at < 1;
    }

    QVector<int> order;
    QVector<QRectF> from, to;
    QWidget *floating = nullptr;
    double at = 1;
};

class Window : public QMainWindow
{
public:
    Window(const Rides &rides, ChartView::Renderer renderer) : rides(rides)
    {
        setWindowTitle(renderer == ChartView::Gpu ? "Chart engine" : "Chart engine, drawn by QPainter");
        Canvas::setFailed([this]() { statusBar()->showMessage("The GPU could not be used. QPainter is drawing, and nothing is animated."); });
        QTabWidget *tabs = new QTabWidget;
        setCentralWidget(tabs);
        const QStringList names { "Ride", "Scatter", "Zones", "Shapes" };
        for (int i = 0; i < names.size(); i++) {
            ChartView *v = new ChartView(nullptr, renderer);
            v->setBackground(gl_ground);
            v->add()->setSpec(spec(i), false);
            connect(v, &ChartView::clicked, this, [this](ChartScene *, const QString &series, int sample) { statusBar()->showMessage(QString("Clicked sample %1 of %2").arg(sample).arg(series), 3000); });
            tabs->addTab(v, names[i]);
            views << v;
        }
        page = new Page(rides, renderer, 18, true);
        tabs->addTab(page, "Page");

        QToolBar *bar = addToolBar("Chart");
        bar->addAction("Change ride", this, [this]() {
            stress = !stress;
            for (int i = 0; i < 3; i++) { views[i]->scene()->setSpec(spec(i), true); views[i]->redraw(ChartScene::Everything); }
        })->setShortcut(QKeySequence("R"));
        bar->addAction("Zoom to selection", this, [tabs]() { if (auto v = qobject_cast<ChartView*>(tabs->currentWidget())) v->redraw(v->scene()->zoomToSelection()); })->setShortcut(QKeySequence("Z"));
        bar->addAction("Show all", this, [tabs]() { if (auto v = qobject_cast<ChartView*>(tabs->currentWidget())) v->redraw(v->scene()->resetZoom()); })->setShortcut(QKeySequence("A"));
        bar->addAction("Shuffle page", this, [this]() { page->shuffle(); })->setShortcut(QKeySequence("S"));
        bar->addAction("Save as SVG…", this, [this, tabs]() {
            ChartView *v = qobject_cast<ChartView*>(tabs->currentWidget());
            const QString file = v ? QFileDialog::getSaveFileName(this, "Save", "chart.svg", "SVG (*.svg)") : QString();
            if (!file.isEmpty()) v->saveSvg(file);
        });
        statusBar()->showMessage("Drag to select, drag the selection to move it, double click it to zoom. Hold still, then drag, to pan. Ctrl (⌘ on a Mac) and wheel to zoom.");
    }

private:
    ChartSpec spec(int i) const
    {
        const Ride &r = stress ? rides.stress : rides.typical;
        return i == 0 ? rideSpec(r) : i == 1 ? scatterSpec(r) : i == 2 ? zonesSpec(r) : shapesSpec();
    }
    const Rides &rides;
    bool stress = false;
    QVector<ChartView*> views;
    Page *page;
};

// ---- what needs a real screen --------------------------------------------------

inline double cpuSeconds()
{
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    return r.ru_utime.tv_sec + r.ru_stime.tv_sec + (r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1e6;
}
inline double megabytes() // in use now, with what the GPU has
{
#ifdef Q_OS_MACOS
    task_vm_info_data_t info;
    mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&info), &n) == KERN_SUCCESS) return info.phys_footprint / 1048576.0;
#endif
    return 0;
}

// keeps something moving for a while, and says how evenly the frames came
inline void smooth(const QString &name, QList<ChartView*> views, std::function<void()> again, int ms = 2500)
{
    QVector<double> gaps;
    QElapsedTimer last, whole;
    int seen = views[0]->frames();
    const int first = seen;
    const double cpu = cpuSeconds();
    last.start();
    whole.start();
    while (whole.elapsed() < ms) {
        bool idle = true;
        for (ChartView *v : views) for (int i = 0; i < v->count(); i++) idle &= !v->scene(i)->moving();
        if (idle) again();
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 5);
        if (views[0]->frames() == seen) continue;
        seen = views[0]->frames();
        gaps << last.nsecsElapsed() / 1e6;
        last.restart();
    }
    const int frames = seen - first;
    std::sort(gaps.begin(), gaps.end());
    printf("%s\t%.1f fps\tmiddle %.1f ms\t95%% within %.1f ms\tworst %.1f ms\tcpu %.2f ms a frame\n", qPrintable(name), frames * 1000.0 / whole.elapsed(), middle(gaps),
           gaps.isEmpty() ? 0 : gaps[int(gaps.size() * 0.95)], gaps.isEmpty() ? 0 : gaps.last(), (cpuSeconds() - cpu) * 1000 / std::max(1, frames));
    fflush(stdout);
}

inline int runScreen(const Rides &rides, const QString &only)
{
    auto open = [](QWidget &w) { w.setAttribute(Qt::WA_ShowWithoutActivating); w.resize(1530, 863); w.show(); QTest::qWait(600); };
    int turn = 0;
    auto zoom = [&](ChartView *v) {
        for (int i = 0; i < v->count(); i++) {
            ChartScene *s = v->scene(i);
            const QString x = s->spec().axes[0].id;
            if (turn % 2) s->resetZoom(); else { const Range r = s->range(x); s->zoomTo(x, { r.from + r.span() * 0.3, r.to - r.span() * 0.3 }); }
        }
        v->redraw(ChartScene::Everything);
    };
    if (only.isEmpty() || only == "chart") {
        ChartView v;
        v.add()->setSpec(rideSpec(rides.typical), false);
        open(v);
        check(v.renderer() == ChartView::Gpu && v.frames() > 0, "a chart is drawn on the GPU in a window");
        smooth("typical ride, zooming", { &v }, [&]() { turn++; zoom(&v); });
        v.scene()->setSpec(rideSpec(rides.stress), false);
        smooth("stress ride, zooming", { &v }, [&]() { turn++; zoom(&v); });
        bool stress = true;
        smooth("changing ride, cross-fading", { &v }, [&]() { stress = !stress; v.scene()->setSpec(rideSpec(stress ? rides.stress : rides.typical, 7), true); v.redraw(ChartScene::Everything); });
        const int still = v.frames();
        QTest::qWait(500);
        check(v.frames() - still <= 20, "it stops drawing when nothing moves");

        // into another window, and back
        const qint64 sent = RhiRenderer::sampleBytesSent();
        QMainWindow *other = new QMainWindow;
        open(*other);
        const int before = v.frames();
        other->setCentralWidget(&v);
        v.show();
        QTest::qWait(500);
        check(v.renderer() == ChartView::Gpu && v.frames() > before, QString("it survives moving to another window, which sent %1 KB again").arg((RhiRenderer::sampleBytesSent() - sent) / 1024));
        check(!v.grab().toImage().isNull(), "and can still be grabbed");
        other->takeCentralWidget();
        delete other;
        const int left = v.frames();
        open(v);
        check(v.renderer() == ChartView::Gpu && v.frames() > left, "and outlives that window");
    }
    if (only.isEmpty() || only == "chart") {
        // to a window that is already open, with nothing else on the GPU in it
        QMainWindow plain;
        open(plain);
        ChartView *late = new ChartView(&plain);
        late->add()->setSpec(rideSpec(rides.typical), false);
        late->resize(800, 400);
        late->show();
        QTest::qWait(400);
        check(late->renderer() == ChartView::Gpu && late->frames() > 0, "a chart added to an open window is drawn on the GPU");
    }
    if (only.isEmpty() || only == "page") {
        Page page(rides, ChartView::Gpu, 18, true);
        open(page);
        smooth("page of 18 beside a web view and video, tiles moving and charts zooming", { page.view }, [&]() { turn++; page.shuffle(); zoom(page.view); });
        QTimer scroll;
        QObject::connect(&scroll, &QTimer::timeout, &page, [&]() { page.bar->setValue((page.bar->value() + 7) % std::max(1, page.bar->maximum())); });
        scroll.start(16);
        smooth("the same while scrolling", { page.view }, [&]() { turn++; zoom(page.view); });
        check(page.view->renderer() == ChartView::Gpu, "the page is still drawn on the GPU beside them");
    }
    if (only.isEmpty() || only == "many") {
        {
            ChartView one; // so that what every chart shares is not counted
            one.add()->setSpec(rideSpec(rides.typical, 7), false);
            open(one);
        }
        const double before = megabytes();
        QWidget w;
        QGridLayout *g = new QGridLayout(&w);
        QList<ChartView*> views;
        for (int i = 0; i < 35; i++) {
            ChartView *v = new ChartView(&w);
            v->add()->setSpec(rideSpec(i % 2 ? rides.typical : rides.stress, 7), false);
            g->addWidget(v, i / 7, i % 7);
            views << v;
        }
        open(w);
        bool all = true;
        for (ChartView *v : views) all &= v->renderer() == ChartView::Gpu && v->frames() > 0;
        check(all, QString("35 charts, each a widget of its own, are live in one window. They use %1 MB").arg(megabytes() - before, 0, 'f', 0));
        smooth("35 widgets, every chart zooming", views, [&]() { turn++; for (ChartView *v : views) zoom(v); });
    }
    printf("%d of %d checks failed\n", gl_failed, gl_checked);
    return gl_failed ? 1 : 0;
}

#endif
