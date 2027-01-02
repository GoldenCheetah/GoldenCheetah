/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Records what the charts draw today: an image of every chart, and the data
 * behind it, for comparing with the same charts after they have been changed.
 * See doc/agents/CHARTING.md (M0). Run it with baseline.py, not directly.
 *
 * This is GoldenCheetah itself, with main() renamed and driven from a timer.
 * Nothing in the application knows about it.
 */

#define main goldencheetah_main
#include "RideFileCache.h"
#include "../../../src/Core/main.cpp"
#undef main

#include "AbstractView.h"
#include "AthleteTab.h"
#include "Perspective.h"
#include "SearchFilterBox.h"
#include "RideCache.h"
#include "Banister.h"
#include "Estimator.h"
#include "ComparePane.h"
#include "ChartView.h"
#include "ChartWidget.h"
#include "ChartSpace.h"
#include "OverviewItems.h"
#include "GcOverlayWidget.h"
#include "ScriptOverviewItem.h"
#include "ScriptQueue.h"

#include <QDropEvent>
#include <QMimeData>

#include <QWebEngineView>
#ifdef GC_WANT_PYTHON
#include "PythonChart.h"
#include "PythonEmbed.h"
#include "PythonScript.h"
#endif
#ifdef GC_WANT_R
#include "RChart.h"
#include "RScript.h"
#endif
#include <QElapsedTimer>
#include <functional>

#include <qwt_plot.h>
#include <qwt_plot_curve.h>
#include <qwt_plot_histogram.h>
#include <qwt_plot_intervalcurve.h>
#include <qwt_plot_marker.h>
#include <qwt_scale_div.h>
#include <qwt_text.h>

//
// Stop the clock. Charts use today's date for forecasts and relative date
// ranges, so without this no baseline could be compared with a later one. The
// application's calls resolve to these in preference to those in QtCore.
//
static const QDateTime frozen(QDate(2026,12,21), QTime(18,0,0));
QDate QDate::currentDate() { return frozen.date(); }
QDateTime QDateTime::currentDateTime() { return frozen; }

// how long the last chart that the engine drew waited for the GPU, from canvas.cpp
extern double canvasWaited;

// And the mouse. Overview tiles ask where the pointer is while they paint
static QPoint pointer(-10000,-10000);
QPoint QCursor::pos() { return pointer; }

// Read protected members without changing the application to suit this program
template<typename Tag, typename Tag::type M> struct Reader { friend typename Tag::type get(Tag) { return M; } };
#define READER(tag, T, M) struct tag { typedef T type; friend type get(tag); }; template struct Reader<tag, M>;
// in the order of their tabs, which that of the children need not be
READER(PageCharts, QList<GcChartWindow*> Perspective::*, &Perspective::charts)
READER(TabContext, Context *AthleteTab::*, &AthleteTab::context)
READER(ViewLayouts, QString AbstractView::*, &AbstractView::viewCfgPath)
READER(CacheEstimator, Estimator *RideCache::*, &RideCache::estimator)
READER(CacheFirst, bool RideCache::*, &RideCache::first)
READER(TileChart, GenericChart *ScriptOverviewItem::*, &ScriptOverviewItem::chart)
READER(ChartBackground, QColor GenericChart::*, &GenericChart::bgcolor)

namespace {

QDir out;

void events(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
}

// let everything that is waiting to happen, happen. Scripts wait for each other
void settle(int ms)
{
    events(ms);
    QElapsedTimer t;
    t.start();
    while (!ScriptQueue::charts().isIdle() && t.elapsed() < 60000) events(5);
    if (!ScriptQueue::charts().isIdle()) qFatal("a script did not end");
}

QString num(double x) { return QString::number(x, 'g', 17); }
QString pt(QPointF p) { return num(p.x()) + " " + num(p.y()); }

//
// Data: one line per point, in the order the chart holds them
//
void dump(QTextStream &s, const QwtPlot *plot)
{
    s << "qwtplot " << plot->metaObject()->className() << " \"" << plot->title().text() << "\"\n";
    for (int pos=0; pos<QwtAxis::AxisPositions; pos++) {
        for (int i=0; i<plot->axesCount(pos); i++) {
            QwtAxisId id(pos,i);
            if (!plot->isAxisVisible(id)) continue;
            const QwtScaleDiv &d = plot->axisScaleDiv(id);
            s << " axis " << pos << "." << i << " \"" << plot->axisTitle(id).text() << "\" "
              << num(d.lowerBound()) << " " << num(d.upperBound()) << "\n";
        }
    }
    foreach (const QwtPlotItem *item, plot->itemList()) {
        s << " item " << item->rtti() << " \"" << item->title().text() << "\" axes "
          << item->xAxis().pos << "." << item->xAxis().id << " " << item->yAxis().pos << "." << item->yAxis().id
          << " z " << num(item->z()) << (item->isVisible() ? "" : " hidden");
        if (auto c = dynamic_cast<const QwtPlotCurve*>(item)) {
            s << " style " << int(c->style()) << " pen " << c->pen().color().name(QColor::HexArgb) << " " << num(c->pen().widthF())
              << " points " << c->dataSize() << "\n";
            for (size_t i=0; i<c->dataSize(); i++) s << "  " << pt(c->sample(int(i))) << "\n";
        } else if (auto c = dynamic_cast<const QwtPlotIntervalCurve*>(item)) {
            s << " points " << c->dataSize() << "\n";
            for (size_t i=0; i<c->dataSize(); i++) {
                QwtIntervalSample v = c->sample(int(i));
                s << "  " << num(v.value) << " " << num(v.interval.minValue()) << " " << num(v.interval.maxValue()) << "\n";
            }
        } else if (auto c = dynamic_cast<const QwtPlotHistogram*>(item)) {
            s << " points " << c->dataSize() << "\n";
            for (size_t i=0; i<c->dataSize(); i++) {
                QwtIntervalSample v = c->sample(int(i));
                s << "  " << num(v.value) << " " << num(v.interval.minValue()) << " " << num(v.interval.maxValue()) << "\n";
            }
        } else if (auto m = dynamic_cast<const QwtPlotMarker*>(item)) {
            // intervals are rounded to 6 digits when the metric cache is saved, and not when they were just found
            s << " at " << QString::number(m->value().x(), 'g', 6) << " " << QString::number(m->value().y(), 'g', 6) << " \"" << QString(m->label().text()).replace("\n","\\n") << "\"\n";
        } else s << "\n";
    }
}

// Charts drawn by the engine, in a window or on a tile
struct Engine
{
    ChartWidget *widget = NULL;
    ChartSpace *space = NULL;
    ChartSpaceItem *tile = NULL;

    ChartEngine::ChartGroup *charts() const { return widget ? &widget->view()->charts() : tile->charts; }
    ChartEngine::ChartScene *scene(int i = 0) const { return charts()->scene(i); }
    int count() const { return charts()->count(); }
    QWidget *target() const { return widget ? static_cast<QWidget*>(widget->view()) : space; } // of the mouse
    bool gpu() const { return widget ? widget->view()->renderer() == ChartEngine::ChartView::Gpu : space->usesGpu(); }
    int frames() const { return widget ? widget->view()->frames() : space->frames(); }

    // from where something is on the chart to where that is on the target, and back
    QPointF map(QPointF p) const { return widget ? p : space->toView(tile->geometry().topLeft() + tile->chartsAt.topLeft() + p); }
    QPointF unmap(QPointF p) const { return widget ? p : space->toPage(p) - tile->geometry().topLeft() - tile->chartsAt.topLeft(); }
};

// those that have something to draw. Zones and donuts are told apart by what is on their tile
QList<Engine> engines(QWidget *chart)
{
    QList<Engine> list;
    foreach (ChartWidget *widget, chart->findChildren<ChartWidget*>()) if (widget->isVisible()) { Engine e; e.widget = widget; list << e; }
    foreach (ChartSpace *space, chart->findChildren<ChartSpace*>()) {
        if (!space->isVisible()) continue;
        foreach (ChartSpaceItem *item, space->allItems()) if (item->charts && item->charts->count()) { Engine e; e.space = space; e.tile = item; list << e; }
    }
    return list;
}

// a tile that has not been seen has nothing on it yet
void seeAll(QWidget *chart)
{
    foreach (ChartSpace *space, chart->findChildren<ChartSpace*>()) {
        if (!space->isVisible()) continue;
        settle(500);
        double tall = 0;
        foreach (ChartSpaceItem *item, space->allItems()) tall = qMax(tall, item->geometry().bottom());
        for (double y=0; y<tall; y+=space->seen().height() / 2) { space->setViewY(int(y)); settle(20); }
        space->setViewY(0);
        settle(50);
    }
}

// drawn by the engine
void dump(QTextStream &s, const Engine &e)
{
    using namespace ChartEngine;
    for (int i=0; i<e.count(); i++) {
        const ChartScene *scene = e.scene(i);
        s << "engine " << (e.gpu() ? "gpu" : "qpainter") << " \"" << scene->spec().title << "\"" << (scene->spec().panel.isEmpty() ? QString() : " " + scene->spec().panel) << "\n";
        for (const AxisSpec &a : scene->spec().axes)
            s << " axis " << (a.vertical ? "y" : "x") << (a.opposite ? " opposite" : "") << " \"" << a.name << "\" kind " << int(a.kind) << (a.log ? " log" : "")
              << " " << num(scene->range(a.id).from) << " " << num(scene->range(a.id).to) << "\n";
        for (const SeriesSpec &c : scene->spec().series) {
            const Column &x = *c.data->column(c.x), &y = *c.data->column(c.y);
            s << " series " << int(c.type) << " \"" << c.name << "\" colour " << c.color.name(QColor::HexArgb) << " points " << y.count();
            if (!c.subject.isEmpty()) s << " of \"" << c.who << "\" line " << int(c.line) << " symbol " << int(c.symbol) << (c.dates < 0 ? "" : " dated");
            s << "\n";
            for (int k=0; k<y.count(); k++) s << "  " << (c.x == c.y ? QString::number(k) : num(x[k])) << " " << num(y[k]) << "\n";
        }
    }
}

// grab until it stops changing, since some charts animate or finish later
QImage picture(QWidget *w, bool &steady)
{
    // an Overview zooms and slides into place, and may be late to start when the machine is busy
    const int wanted = w->findChild<ChartSpace*>() ? 4 : 1;
    QImage last;
    steady = false;
    for (int i=0, still=0; i<40 && !steady; i++) {
        settle(150);
        QImage now = w->grab().toImage();
        still = (now == last) ? still + 1 : 0;
        steady = (still == wanted);
        last = now;
    }
    return last;
}

void dumpTiles(QTextStream &s, ChartSpace *space);

void record(QTextStream &index, QString name, GcChartWindow *chart)
{
    bool web = false;
    foreach (QWebEngineView *view, chart->findChildren<QWebEngineView*>()) if (view->isVisible()) web = true;

    // a Python chart is a page, and looks steady while still blank
    if (chart->type() == GcWindowTypes::Python || chart->type() == GcWindowTypes::PythonSeason) {
        settle(1000);
        foreach (QWebEngineView *view, chart->findChildren<QWebEngineView*>())
            for (int i=0; i<50 && view->page()->isLoading(); i++) settle(200);
        settle(1500);
    }

    seeAll(chart);
    bool steady;
    QImage image = picture(chart, steady);
    image.save(out.filePath(name + ".png"));

    QFile file(out.filePath(name + ".txt"));
    if (!file.open(QFile::WriteOnly)) qFatal("cannot write to the output folder");
    QTextStream s(&file);
    // whatever an R or Python chart printed, errors included
#ifdef GC_WANT_R
    foreach (RConsole *console, chart->findChildren<RConsole*>()) s << console->toPlainText() << "\n";
#endif
#ifdef GC_WANT_PYTHON
    foreach (PythonConsole *console, chart->findChildren<PythonConsole*>()) s << console->toPlainText().replace(QRegularExpression("0x[0-9a-f]+|[0-9.]+ seconds"), "...") << "\n";
#endif
    int plots = 0, drawn = 0;
    foreach (const Engine &e, engines(chart)) { dump(s, e); drawn++; }
    foreach (QwtPlot *plot, chart->findChildren<QwtPlot*>()) if (plot->isVisible()) { dump(s, plot); plots++; }
    s.flush();

    // apart from the rest, as what draws them is no part of it
    if (ChartSpace *space = chart->findChild<ChartSpace*>()) {
        QFile tiles(out.filePath(name + "-tiles.txt"));
        if (!tiles.open(QFile::WriteOnly)) qFatal("cannot write to the output folder");
        QTextStream t(&tiles);
        dumpTiles(t, space);
    }

    // the same for a panel of results over the chart, as Power Duration has
    if (GcOverlayWidget *panel = chart->findChild<GcOverlayWidget*>()) {
        QFile results(out.filePath(name + "-panel.txt"));
        if (!results.open(QFile::WriteOnly)) qFatal("cannot write to the output folder");
        QTextStream t(&results);
        foreach (QLabel *label, panel->findChildren<QLabel*>()) t << label->text() << "\n";
    }

    // And the plots with no legend, nor the names that take its place: these have to stay as they are when those change
    const QList<Engine> drawnBy = engines(chart);
    if (!drawnBy.isEmpty()) {
        const auto each = [&](const std::function<void(ChartEngine::ChartScene*, int)> &what) {
            int n = 0;
            for (const Engine &e : drawnBy) {
                for (int i=0; i<e.count(); i++) what(e.scene(i), n++);
                (e.widget ? e.widget->view()->charts() : *e.tile->charts).arrange(); // as the names took room from all of them
                if (e.widget) e.widget->view()->redraw(ChartEngine::ChartScene::Everything);
                else emit e.tile->charts->changed(ChartEngine::ChartScene::Everything);
            }
        };
        QList<ChartEngine::ChartSpec> specs;
        each([&](ChartEngine::ChartScene *scene, int) {
            specs << scene->spec();
            ChartEngine::ChartSpec bare = scene->spec();
            bare.legend = ChartEngine::ChartSpec::Nowhere;
            scene->setSpec(bare, false);
        });
        bool same;
        picture(chart, same).save(out.filePath(name + "-plot.png"));
        steady &= same;
        each([&](ChartEngine::ChartScene *scene, int i) { scene->setSpec(specs[i], false); });
    }

    index << name << "\t" << int(chart->type()) << "\t" << chart->metaObject()->className() << "\t"
          << chart->title() << "\t" << image.width() << "x" << image.height() << "\t"
          << "qwt=" << plots << (drawn ? QString(" engine=%1").arg(drawn) : QString()) << (web ? " web" : "") << (steady ? "" : " unsteady") << "\n";
    index.flush();
}

//
// Timings: how long the GUI thread is busy, including painting, in ms
//
double busy(QWidget *window, std::function<void()> what)
{
    QElapsedTimer t;
    t.start();
    what();
    // anything it put off until later, then paint whatever that made dirty
    for (int i=0; i<3; i++) QCoreApplication::sendPostedEvents();
    QEvent paint(QEvent::UpdateRequest);
    QCoreApplication::sendEvent(window, &paint);
    return t.nsecsElapsed() / 1e6;
}

// the median, from up to 21 goes or 1 second, after one that does not count
QString median(QWidget *window, std::function<void(int)> what)
{
    QVector<double> times;
    QElapsedTimer t;
    t.start();
    for (int i=0; i<22 && (i<6 || t.elapsed() < 1000); i++) {
        double ms = busy(window, [&]() { what(i); });
        if (i) times << ms;
        settle(1);
    }
    std::sort(times.begin(), times.end());
    return QString::number(times[times.count()/2], 'f', 2);
}

// draw everything again, as after a change of range
void redraw(GcChartWindow *chart)
{
    foreach (QwtPlot *plot, chart->findChildren<QwtPlot*>()) if (plot->isVisible()) plot->replot();
    foreach (ChartWidget *widget, chart->findChildren<ChartWidget*>()) if (widget->isVisible()) widget->view()->redraw(ChartEngine::ChartScene::Everything);
    foreach (ChartSpace *space, chart->findChildren<ChartSpace*>()) if (space->isVisible()) space->repaintTiles();
    chart->update();
}

void hover(QWidget *target, QPointF part)
{
    QPointF at(target->width() * part.x(), target->height() * part.y());
    pointer = target->mapToGlobal(at).toPoint();
    QMouseEvent move(QEvent::MouseMove, at, target->mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(target, &move);
}

// Mouse moves across the middle of a plot. The cost on an Overview depends on
// the tile, so there it is the slowest of 15 places spread over the page
QString hovering(QWidget *window, QWidget *target)
{
    if (!qobject_cast<ChartSpace*>(target))
        return median(window, [&](int i) { hover(target, QPointF(0.2 + 0.025 * i, 0.45)); });

    double worst = 0;
    for (int place=0; place<15; place++) {
        QVector<double> times;
        for (int i=0; i<6; i++) {
            QPointF part(0.1 + 0.2 * (place%5) + 0.003 * i, 0.15 + 0.3 * (place/5));
            double ms = busy(window, [&]() { hover(target, part); });
            if (i) times << ms;
            settle(1);
        }
        std::sort(times.begin(), times.end());
        worst = std::max(worst, times[times.count()/2]);
    }
    return QString::number(worst, 'f', 2);
}

QWidget *hoverTarget(GcChartWindow *chart)
{
    foreach (QwtPlot *plot, chart->findChildren<QwtPlot*>()) if (plot->isVisible()) return plot->canvas();
    foreach (ChartEngine::ChartView *view, chart->findChildren<ChartEngine::ChartView*>()) if (view->isVisible()) return view;
    foreach (ChartSpace *space, chart->findChildren<ChartSpace*>()) if (space->isVisible()) return space;
    foreach (QGraphicsView *view, chart->findChildren<QGraphicsView*>()) if (view->isVisible()) return view->viewport();
    return NULL;
}

// scripts ask for the ride selected in the application, other charts are given it
void choose(Context *context, GcChartWindow *chart, QPair<QString,QVariant> subject)
{
    if (subject.first == "ride") context->ride = subject.second.value<RideItem*>();
    chart->setProperty(subject.first.toLatin1(), subject.second);
}

void timeTiles(QTextStream &index, QString name, MainWindow *window, ChartSpace *space); // in tiles.h

void timings(QTextStream &index, Context *context, MainWindow *window, QString name, GcChartWindow *chart, QList<QPair<QString, QPair<QString,QVariant>>> subjects)
{
    settle(300);
    for (int s=0; s<subjects.count(); s++) {
        auto here = subjects[s].second, other = subjects[(s+1) % subjects.count()].second;
        // time going to this one, and not coming back
        QVector<double> times;
        QElapsedTimer t;
        t.start();
        for (int i=0; i<12 && (i<6 || t.elapsed() < 1000); i++) {
            busy(window, [&]() { choose(context, chart, other); });
            settle(1);
            double ms = busy(window, [&]() { choose(context, chart, here); });
            if (i) times << ms;
            settle(1);
        }
        std::sort(times.begin(), times.end());
        // or it was not the chart that was timed
        foreach (const Engine &e, engines(chart)) {
            if (e.tile && !e.space->inView(e.tile)) continue; // it waits until it is
            const int before = e.frames();
            const auto data = [&]() { QList<std::shared_ptr<const ChartEngine::Dataset>> all; for (const ChartEngine::SeriesSpec &x : e.scene()->spec().series) all << x.data; return all; };
            const auto was = data(); // of all, as bests can be the same for both
            busy(window, [&]() { choose(context, chart, other); });
            const bool drawn = e.frames() > before && (was.isEmpty() || !was[0] || data() != was);
            busy(window, [&]() { choose(context, chart, here); });
            if (!drawn && e.scene()->spec().series.value(0).type != ChartEngine::SeriesSpec::Bar && e.scene()->spec().series.value(0).type != ChartEngine::SeriesSpec::Pie) qFatal("%s was not drawn again when something else was selected", name.toLocal8Bit().constData());
        }
        settle(300);
        QString drawn = median(window, [&](int i) { redraw(chart); });
        const double waited = canvasWaited;
        QWidget *target = hoverTarget(chart);
        QString hovered = target ? hovering(window, target) : "-";
        if (target) { pointer = QPoint(-10000,-10000); QEvent leave(QEvent::Leave); QCoreApplication::sendEvent(target, &leave); }
        index << name << "\t" << chart->metaObject()->className() << "\t" << subjects[s].first << "\t"
              << QString::number(times[times.count()/2], 'f', 2) << "\t" << drawn << "\t" << hovered;
        if (qobject_cast<ChartEngine::ChartView*>(target)) index << "\t" << QString::number(canvasWaited, 'f', 2);
        else if (qobject_cast<ChartSpace*>(target)) index << "\t" << QString::number(waited, 'f', 2) << " of redraw";
        else index << "\t-";
        if (ChartSpace *space = chart->findChild<ChartSpace*>()) { // a new size for all that is on it, every time
            const double zoom = space->zoom();
            index << "\t" << median(window, [&](int i) { space->setZoom(zoom * (1 - 0.005 * (i + 1))); });
            space->setZoom(zoom);
        }
        index << "\n";
        index.flush();
    }
    if (ChartSpace *space = chart->findChild<ChartSpace*>()) if (name.endsWith("Every_tile")) timeTiles(index, name, window, space);
}

}

#include "interaction.h"
#include "common.h"
#include "engine.h"
#include "definitions.h"
#include "host.h"
#include "compare.h"
#include "tiles.h"
#include "parameters.h"
#include "was.h"
#include "grouping.h"
#include "bars.h"
#include "settings.h"
#include "pfpv.h"
#include "scatter.h"
#include "hrpw.h"
#include "histogram.h"
#include "distribution.h"
#include "zonetiles.h"
#include "ltm.h"
#include "mixed.h"
#include "planned.h"
#include "durations.h"
#include "linked.h"
#include "activity.h"
#include "scripts.h"
#include "shipped.h"

namespace {

// fill the compare pane as someone would, by dropping things on it
void drop(AbstractView *view, QString format, std::function<void(QDataStream &)> pack)
{
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_4_6);
    pack(stream);
    QMimeData mime;
    mime.setData(format, bytes);
    ComparePane *pane = view->findChild<ComparePane*>();
    if (!pane) qFatal("there is no compare pane");
    // only what a drag has entered can be dropped on
    QDragEnterEvent enter(QPoint(5,5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(pane, &enter);
    QDropEvent e(QPointF(5,5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(pane, &e);
}

void compareIntervals(AbstractView *view, Context *context, RideItem *ride, RideItem *stress)
{
    const struct { const char *name; RideItem *ride; int start, stop; } intervals[] = {
        { "First", ride, 600, 1800 }, { "Second", ride, 3000, 4500 }, { "Other ride", stress, 600, 1800 } };
    drop(view, "application/x-gc-intervals", [&](QDataStream &stream) {
        stream << quint64(context) << int(3);
        for (auto &i : intervals)
            stream << QString(i.name) << quint64(i.ride) << quint64(i.start) << quint64(i.stop) << quint64(0) << quint64(0) << quint64(0) << QUuid();
    });
    if (context->compareIntervals.count() != 3) qFatal("the intervals were not added");
    context->notifyCompareIntervals(true);
}

void compareDateRanges(AbstractView *view, Context *context)
{
    drop(view, "application/x-gc-seasons", [&](QDataStream &stream) {
        stream << quint64(context) << int(2);
        stream << QString("Summer") << QDate(2026,6,22) << QDate(2026,9,21);
        stream << QString("Autumn") << QDate(2026,9,22) << QDate(2026,12,21);
    });
    if (context->compareDateRanges.count() != 2) qFatal("the date ranges were not added");
    context->notifyCompareDateRanges(true);
}

// two whole rides, or three ranges of dates, and how to select each of them
QList<Compared> compareWhole(AbstractView *view, Context *context, bool dates, RideItem *ride, RideItem *stress)
{
    QList<Compared> subjects;
    if (!dates) {
        drop(view, "application/x-gc-intervals", [&](QDataStream &stream) {
            stream << quint64(context) << int(2);
            for (RideItem *r : { ride, stress }) stream << QString(r == ride ? "Typical" : "Stress") << quint64(r) << quint64(0) << quint64(1000000) << quint64(0) << quint64(0) << quint64(0) << QUuid();
        });
        subjects << Compared { "Typical", QVariant::fromValue<RideItem*>(ride), QDate() } << Compared { "Stress", QVariant::fromValue<RideItem*>(stress), QDate() };
    } else {
        const DateRange ranges[] = { DateRange(QDate(2026,7,1), QDate(2026,9,30), "Summer"), DateRange(QDate(2026,10,1), QDate(2026,12,21), "Autumn"), DateRange(QDate(2026,8,12), QDate(2026,9,2), "August") };
        drop(view, "application/x-gc-seasons", [&](QDataStream &stream) {
            stream << quint64(context) << int(3);
            for (const DateRange &r : ranges) stream << r.name << r.from << r.to;
        });
        for (const DateRange &r : ranges) subjects << Compared { r.name, QVariant::fromValue<DateRange>(r), r.from };
    }
    return subjects;
}

void run(MainWindow *window, Context *context)
{
    window->setFixedSize(1600, 1000);
    window->showSidebar(false);

    QFile file(out.filePath("index.tsv"));
    if (!file.open(QFile::WriteOnly)) qFatal("cannot write to the output folder");
    QTextStream index(&file);

    QString rideName = qEnvironmentVariable("GC_BASELINE_RIDE", "2026_12_20_09_00_00");
    QString only = qEnvironmentVariable("GC_BASELINE_ONLY");
    RideItem *ride = NULL;
    foreach (RideItem *item, context->athlete->rideCache->rides()) if (item->fileName.startsWith(rideName)) ride = item;
    RideItem *stress = NULL;
    foreach (RideItem *item, context->athlete->rideCache->rides()) if (item->fileName.startsWith("2026_12_21_09_00_00")) stress = item;
    if (!ride || !stress) qFatal("the test rides are missing");
    bool testing = qEnvironmentVariableIsSet("GC_BASELINE_TEST");
    bool timing = qEnvironmentVariableIsSet("GC_BASELINE_TIMES");

    const DateRange range(QDate(2026,6,22), QDate(2026,12,21), "Baseline");
    const struct { int view; const char *name; } views[] = { { 1, "activities" }, { 0, "trends" }, { 2, "plan" } };

    for (auto &v : views) {
        // the shipped layout, not whatever was last saved in the athlete. Views load when first selected
        AbstractView *view = window->athleteTab()->view(v.view);
        if (view->page()) qFatal("a view loaded before its layout could be chosen");
        view->*get(ViewLayouts()) = qEnvironmentVariable("GC_BASELINE_LAYOUTS");

        if (v.view == 0) window->selectTrends();
        if (v.view == 1) window->selectAnalysis();
        if (v.view == 2) window->selectPlan();
        window->showSidebar(false);
        settle(500);

        if (v.view == 1) context->notifyRideSelected(ride);
        else context->notifyDateRangeChanged(range);
        settle(500);

        int perspectives = view->findChildren<Perspective*>().count();
        // then again, comparing. Plan has nothing to compare
        for (bool compared : { false, true }) {
            // nor is another activity than the usual one compared, as the intervals may not be in it
            if (compared && (v.view == 2 || (timing && !only.contains("compare")) || testing || qEnvironmentVariableIsSet("GC_BASELINE_RIDE"))) continue;
            if (compared && timing) {
                compareWhole(view, context, v.view == 0, ride, stress);
                if (v.view == 1) context->notifyCompareIntervals(true); else context->notifyCompareDateRanges(true);
            } else if (compared && v.view == 1) compareIntervals(view, context, ride, stress);
            else if (compared) compareDateRanges(view, context);
            settle(500);
            for (int p=0; p<perspectives; p++) {
                view->perspectiveSelected(p);
                settle(200);
                Perspective *page = view->page();
                // as if someone had searched for something that finds every other activity
                const bool searched = page->title() == "Programs searched";
                if (searched) {
                    QStringList found;
                    foreach (RideItem *item, context->athlete->rideCache->rides()) if (item->dateTime.date().dayOfYear() % 2) found << item->fileName;
                    context->setFilter(found);
                    settle(200);
                }
                QList<GcChartWindow*> charts = page->*get(PageCharts());
                for (int c=0; c<charts.count(); c++) {
                    GcChartWindow *chart = charts[c];
                    if (page->currentStyle == 0) {
                        page->tabSelected(c);
                        chart = page->currentChart();
                    }
                    QString name = QString("%1-%2-%3-%4").arg(QString(v.name) + (compared ? "-compare" : "")).arg(p).arg(c, 2, 10, QChar('0'))
                                   .arg(chart->title().replace(QRegularExpression("[^A-Za-z0-9]+"), "_"));
                    if (!only.isEmpty() && !QRegularExpression(only).match(name).hasMatch()) continue;
                    fprintf(stderr, "%s\n", name.toLocal8Bit().constData());
                    if (testing && (page->title() == "Tiles" || chart->title() == "Overview")) testPage(name, chart, context);
                    else if (testing) { if (!testEngine(name, chart, context)) test(name, chart, context); }
                    else if (!timing) record(index, name, chart);
                    else if (compared) {
                        // as when something is ticked, but only what this chart does then. It is all computed again
                        settle(300);
                        const QString change = median(window, [&](int) { emit chart->host()->changed(v.view == 1 ? ChartHost::CompareIntervals : ChartHost::CompareDates); });
                        const QString drawn = median(window, [&](int i) { redraw(chart); });
                        QWidget *target = hoverTarget(chart);
                        index << name << "\t" << chart->metaObject()->className() << "\t" << (v.view == 1 ? "2 rides" : "3 ranges") << "\t" << change << "\t" << drawn << "\t" << (target ? hovering(window, target) : "-") << "\t" << QString::number(canvasWaited, 'f', 2) << "\n";
                        index.flush();
                    }
                    else if (v.view == 1) timings(index, context, window, name, chart, {
                        { "typical", { "ride", QVariant::fromValue<RideItem*>(ride) } }, { "stress", { "ride", QVariant::fromValue<RideItem*>(stress) } } });
                    else timings(index, context, window, name, chart, {
                        { "6 months", { "dateRange", QVariant::fromValue<DateRange>(range) } },
                        // the bests of the last 3 are those of all 6
                        { "3 months", { "dateRange", QVariant::fromValue<DateRange>(name.contains(QRegularExpression("C[PV]$")) ? DateRange(QDate(2026,6,22), QDate(2026,8,31), "Earlier") : DateRange(QDate(2026,9,22), QDate(2026,12,21), "Shorter")) } } });
                }
                if (searched) context->clearFilter();
            }
        }
        context->notifyCompareIntervals(false);
        context->notifyCompareDateRanges(false);
        if (testing && v.view != 2) {
            for (int p=0; p<perspectives && (p == 0 || view->page()->title() != "Compared"); p++) view->perspectiveSelected(p);
            settle(200);
            if (only.isEmpty() || only.contains("compared")) {
                if (view->page()->title() != "Compared") qFatal("the page of charts to compare is missing");
                if (v.view == 1 && QRegularExpression(only).match("activities-compared-Every tile compared").hasMatch()) {
                    addCourse(ride->ride(), 1);
                    addCourse(stress->ride(), 0.6);
                    // nor are they rated, and they have no notes
                    const auto tag = [](RideItem *item, const QMap<QString, QString> &tags) {
                        for (auto i = tags.begin(); i != tags.end(); ++i) item->ride()->setTag(i.key(), i.value());
                        item->notifyRideMetadataChanged(); // as when they are edited
                    };
                    tag(ride, { { "RPE", "4" }, { "Notes", "Steady all the way" }, { "Workout Code", "E1" } });
                    tag(stress, { { "RPE", "8" }, { "Notes", "Hard from the start" }, { "Workout Code", "M2" } });
                }
                if (v.view == 1) {
                    compareIntervals(view, context, ride, stress);
                    results.chart = "activities compared intervals";
                    // a formula has the bests of an interval, not those of the ride it is from
                    const CompareInterval &second = context->compareIntervals[1];
                    const QVector<RideFilePoint*> &points = second.rideItem->ride()->dataPoints();
                    double most = 0, sum = 0;
                    for (int i=0; i<points.count(); i++) {
                        sum += points[i]->watts - (i >= 60 ? points[i-60]->watts : 0);
                        if (i >= 59) most = qMax(most, sum/60);
                    }
                    const auto of = [&](const QString &y) {
                        DataFilter program(NULL, context, "{ " + y + "; }");
                        return program.evaluate(second.rideItem, NULL).number();
                    };
                    const double best = of("best(POWER, 60)");
                    double zones = 0;
                    for (int z=1; z<=7; z++) zones += of(QString("tiz(POWER, %1)").arg(z));
                    results.check("best() is of the interval", most > 0 && qAbs(best - most) <= 1, QString("%1 not %2, of %3 samples").arg(best).arg(most).arg(points.count()));
                    results.check("tiz() is of the interval", qAbs(zones - points.count()) <= 2, QString("%1 not %2").arg(zones).arg(points.count()));
                    context->notifyCompareIntervals(false); // or what is next is still comparing
                    context->compareIntervals.clear();
                    context->notifyCompareIntervalsChanged();
                }
                const QList<Compared> subjects = compareWhole(view, context, v.view == 0, ride, stress);
                // one of them, or all with -1, or none with -2
                auto tick = [&](int which) {
                    for (int i=0; i<context->compareIntervals.count(); i++) context->compareIntervals[i].setChecked(which == -1 || i == which);
                    for (int i=0; i<context->compareDateRanges.count(); i++) context->compareDateRanges[i].setChecked(which == -1 || i == which);
                };
                if (v.view == 1) {
                    // the whole of a ride as an interval, against the ride
                    results.chart = "activities compared intervals";
                    for (int i=0; i<2; i++) {
                        const RideItem *part = context->compareIntervals[i].rideItem, *whole = i ? stress : ride;
                        QStringList differ;
                        foreach (const QString &symbol, RideMetricFactory::instance().allMetrics()) {
                            if (symbol.endsWith("_sustain")) continue; // always 0 for an interval, see SustainMetric.cpp
                            const double a = const_cast<RideItem*>(part)->getForSymbol(symbol), b = const_cast<RideItem*>(whole)->getForSymbol(symbol);
                            if (qAbs(a - b) > 1e-5 * qMax(1.0, qAbs(b))) differ << QString("%1 %2 and not %3").arg(symbol).arg(a).arg(b);
                        }
                        results.check("the metrics of all of a ride are those of the ride", differ.isEmpty(), differ.join(", "));
                    }
                }
                testCompared(QRegularExpression(only), view->page(), context, v.view == 0, subjects, tick, [&](bool on) { if (v.view == 1) context->notifyCompareIntervals(on); else context->notifyCompareDateRanges(on); });
                if (QRegularExpression(only).match(v.view == 1 ? "activities-compared-Every tile compared" : "trends-compared-Every tile compared").hasMatch())
                    testComparedTiles(view->page(), context, v.view == 0, subjects, tick, [&](bool on) { if (v.view == 1) context->notifyCompareIntervals(on); else context->notifyCompareDateRanges(on); });
                context->compareIntervals.clear();
                context->compareDateRanges.clear();
                context->notifyCompareIntervalsChanged();
                context->notifyCompareDateRangesChanged();
                if (v.view == 1) context->notifyRideSelected(ride);
                else context->notifyDateRangeChanged(range);
                settle(200);
            }
            if (!qEnvironmentVariableIsSet("GC_BASELINE_PART")) testSubjects(view->page(), context, v.view == 0, [&]() { if (v.view == 1) compareIntervals(view, context, ride, stress); else compareDateRanges(view, context); });
        }
    }
    if (testing && QRegularExpression(only).match("parameters").hasMatch()) {
        results.chart = "parameters";
        testParameters(context, ride, results);
    }
    if (testing && QRegularExpression(only).match("trend").hasMatch()) {
        results.chart = "trend";
        testTrend(context, ride, results);
    }
    if (testing && QRegularExpression(only).match("dates").hasMatch()) {
        results.chart = "dates";
        testDates(context, results);
    }
    if (testing && QRegularExpression(only).match("distribution").hasMatch()) {
        results.chart = "distribution";
        testDistribution(context, ride, results);
    }
    if (testing && QRegularExpression(only).match("filter").hasMatch()) {
        results.chart = "filter";
        testFilter(context, results);
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("zones").hasMatch()) {
        results.chart = "zones";
        testZoneTiles(window, context, ride, results); // changes some of the rides
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("ltm").hasMatch()) {
        results.chart = "ltm";
        testLTM(context, ride, results); // changes some of the rides
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("mixed").hasMatch()) {
        results.chart = "mixed";
        testMixed(context, ride, results); // of an athlete of its own, see baseline.py
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("planned").hasMatch()) {
        results.chart = "planned";
        testPlanned(context, ride, results); // of the same one
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("durations").hasMatch()) {
        results.chart = "durations";
        testDurations(context, ride); // of an athlete of its own too
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("linked").hasMatch()) {
        testLinked(context, ride);
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("activity").hasMatch()) {
        testActivity(context, ride);
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("scripts").hasMatch()) {
        testScripts(window, context, ride, stress); // opens and closes another athlete
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("shipped").hasMatch()) {
        testShipped(context, ride); // of the athlete of mixed.py
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("history").hasMatch()) {
        results.chart = "history";
        timeHistory(window, context, ride, results);
    }
    if (testing && QRegularExpression(only).match("bars").hasMatch()) {
        results.chart = "bars";
        testBars(ride, context, results);
    }
    if (testing && QRegularExpression(only).match("pfpv").hasMatch()) {
        results.chart = "pfpv";
        testPfPv(context, ride, results);
    }
    if (testing && QRegularExpression(only).match("scatter").hasMatch()) {
        results.chart = "scatter";
        testScatter(context, ride, results);
    }
    if (testing && QRegularExpression(only).match("hrpw").hasMatch()) {
        results.chart = "hrpw";
        testHrPw(context, ride, results);
    }
    if (testing && QRegularExpression(only).match("histogram").hasMatch()) {
        results.chart = "histogram";
        testHistogram(context, ride, results);
    }
    if (testing && QRegularExpression(only).match("settings").hasMatch()) {
        results.chart = "settings";
        testSettings(context, results);
        testKinds(context, ride, results);
    }
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("host").hasMatch()) testVisibility(context); // and in the whole suite, below
    if (testing && qEnvironmentVariableIsSet("GC_BASELINE_PART") && QRegularExpression(only).match("saved").hasMatch()) testDefinitions(context); // last here too
    if (qEnvironmentVariableIsSet("GC_BASELINE_PART")) { file.close(); return; }
    if (testing) testVisibility(context);
    if (testing) testWizard(context);
    testDeviceWizard(context);
    if (testing) testAthletes(window, context);
    // last, as it leaves charts behind
    if (testing) testDefinitions(context);
    file.close();
}

// all metrics calculated, and the first set of CP estimates fitted
bool ready(Context *context)
{
    RideCache *cache = context->athlete->rideCache;
    return !cache->isRunning() && !(cache->*get(CacheFirst())) && (cache->*get(CacheEstimator()))->isFinished();
}

void start()
{
    QElapsedTimer waited;
    waited.start();
    QTimer *timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, qApp, [timer, waited]() {
        if (waited.elapsed() > 300000) { fprintf(stderr, "gave up waiting for the athlete to load\n"); _exit(2); }
        // never leave a question on the screen for someone to answer
        if (QWidget *question = qApp->activeModalWidget()) {
            fprintf(stderr, "stopped by a dialog: %s\n", question->windowTitle().toLocal8Bit().constData());
            _exit(3);
        }
        if (mainwindows.isEmpty() || !mainwindows.first()->init || !mainwindows.first()->isVisible()) return; // charts draw nothing until it is
        MainWindow *window = mainwindows.first();
        Context *context = window->athleteTab()->*get(TabContext());
        if (!ready(context)) return;
        timer->stop();
        settle(2000);
        run(window, context);
        fprintf(stderr, "done\n");
        fflush(stderr);
        // leave without saving layouts, but not looking like a crash
        appsettings->setCValue(context->athlete->cyclist, GC_SAFEEXIT, true);
        appsettings->syncQSettings();
        _exit(0);
    });
    timer->start(50);
}

}

int main(int argc, char *argv[])
{
    out.setPath(qEnvironmentVariable("GC_BASELINE_OUT"));
    if (!out.isAbsolute() || !out.exists()) {
        fprintf(stderr, "Run this with baseline.py, which sets up a throwaway athlete and settings.\n");
        return 1;
    }
    qAddPreRoutine(start);
    return goldencheetah_main(argc, argv);
}
