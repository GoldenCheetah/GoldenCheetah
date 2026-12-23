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
#include "../../../src/Core/main.cpp"
#undef main

#include "AbstractView.h"
#include "AthleteTab.h"
#include "Perspective.h"
#include "RideCache.h"
#include "Estimator.h"
#include "ComparePane.h"
#include "ChartView.h"
#include "ChartWidget.h"

#include <QDropEvent>
#include <QMimeData>

#include <QAreaSeries>
#include <QBarSet>
#include <QAbstractBarSeries>
#include <QChart>
#include <QChartView>
#include <QPieSeries>
#include <QPieSlice>
#include <QValueAxis>
#include <QLogValueAxis>
#include <QXYSeries>
#include <QWebEngineView>
#ifdef GC_WANT_PYTHON
#include "PythonChart.h"
#endif
#ifdef GC_WANT_R
#include "RChart.h"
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
READER(TabContext, Context *AthleteTab::*, &AthleteTab::context)
READER(ViewLayouts, QString AbstractView::*, &AbstractView::viewCfgPath)
READER(CacheEstimator, Estimator *RideCache::*, &RideCache::estimator)
READER(CacheFirst, bool RideCache::*, &RideCache::first)

namespace {

QDir out;

// let everything that is waiting to happen, happen
void settle(int ms)
{
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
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

void dump(QTextStream &s, const QXYSeries *xy)
{
    s << " points " << xy->count() << "\n";
    foreach (QPointF p, xy->points()) s << "  " << pt(p) << "\n";
}

void dump(QTextStream &s, const QChart *chart)
{
    s << "qchart \"" << chart->title() << "\"\n";
    foreach (QAbstractAxis *axis, chart->axes()) {
        s << " axis " << int(axis->type()) << " " << int(axis->alignment()) << " \"" << axis->titleText() << "\"" << (axis->isVisible() ? "" : " hidden");
        if (auto v = qobject_cast<QValueAxis*>(axis)) s << " " << num(v->min()) << " " << num(v->max());
        if (auto v = qobject_cast<QLogValueAxis*>(axis)) s << " " << num(v->min()) << " " << num(v->max());
        s << "\n";
    }
    foreach (QAbstractSeries *series, chart->series()) {
        s << " series " << int(series->type()) << " \"" << series->name() << "\"" << (series->isVisible() ? "" : " hidden");
        if (auto xy = qobject_cast<QXYSeries*>(series)) {
            s << " colour " << xy->color().name(QColor::HexArgb);
            dump(s, xy);
        } else if (auto area = qobject_cast<QAreaSeries*>(series)) {
            s << " colour " << area->color().name(QColor::HexArgb);
            if (area->upperSeries()) dump(s, area->upperSeries());
        } else if (auto bars = qobject_cast<QAbstractBarSeries*>(series)) {
            s << "\n";
            foreach (QBarSet *set, bars->barSets()) {
                s << "  set \"" << set->label() << "\" colour " << set->color().name(QColor::HexArgb) << " points " << set->count() << "\n";
                for (int i=0; i<set->count(); i++) s << "   " << num(set->at(i)) << "\n";
            }
        } else if (auto pie = qobject_cast<QPieSeries*>(series)) {
            s << "\n";
            foreach (QPieSlice *slice, pie->slices()) s << "  slice \"" << slice->label() << "\" " << num(slice->value()) << "\n";
        } else s << "\n";
    }
}

// Those drawn by the engine that can be seen, in the chart or on its tiles. A tile is in
// a scene, so it is no child of the chart
QList<ChartWidget*> engines(QWidget *chart)
{
    QList<ChartWidget*> list;
    foreach (ChartWidget *widget, chart->findChildren<ChartWidget*>()) if (widget->isVisible()) list << widget;
    foreach (QGraphicsView *view, chart->findChildren<QGraphicsView*>()) {
        if (!view->isVisible() || !view->scene() || qobject_cast<QChartView*>(view)) continue;
        foreach (QGraphicsItem *item, view->scene()->items(Qt::AscendingOrder)) {
            QGraphicsProxyWidget *proxy = dynamic_cast<QGraphicsProxyWidget*>(item);
            if (proxy && proxy->widget()) foreach (ChartWidget *widget, proxy->widget()->findChildren<ChartWidget*>()) if (widget->isVisible()) list << widget;
        }
    }
    return list;
}

// drawn by the engine
void dump(QTextStream &s, const ChartEngine::ChartView *view)
{
    using namespace ChartEngine;
    for (int i=0; i<view->count(); i++) {
        const ChartScene *scene = view->scene(i);
        s << "engine " << (view->renderer() != ChartView::Painter ? "gpu" : "qpainter") << " \"" << scene->spec().title << "\"" << (scene->spec().panel.isEmpty() ? QString() : " " + scene->spec().panel) << "\n";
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
    QImage last;
    steady = false;
    for (int i=0; i<40 && !steady; i++) {
        settle(150);
        QImage now = w->grab().toImage();
        steady = (now == last);
        last = now;
    }
    return last;
}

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
    int plots = 0, charts = 0, drawn = 0;
    foreach (ChartWidget *widget, engines(chart)) { dump(s, widget->view()); drawn++; }
    foreach (QwtPlot *plot, chart->findChildren<QwtPlot*>()) if (plot->isVisible()) { dump(s, plot); plots++; }
    foreach (QChartView *view, chart->findChildren<QChartView*>()) if (view->isVisible()) { dump(s, view->chart()); charts++; }
    // charts in an Overview tile sit in a scene, inside a proxy
    foreach (QGraphicsView *view, chart->findChildren<QGraphicsView*>()) {
        if (!view->isVisible() || !view->scene() || qobject_cast<QChartView*>(view)) continue;
        foreach (QGraphicsItem *item, view->scene()->items(Qt::AscendingOrder)) {
            QGraphicsProxyWidget *proxy = dynamic_cast<QGraphicsProxyWidget*>(item);
            if (!proxy || !proxy->widget()) { if (auto c = dynamic_cast<QChart*>(item)) { dump(s, c); charts++; } continue; }
            foreach (QChartView *inner, proxy->widget()->findChildren<QChartView*>()) { dump(s, inner->chart()); charts++; }
        }
    }
    s.flush();

    index << name << "\t" << int(chart->type()) << "\t" << chart->metaObject()->className() << "\t"
          << chart->title() << "\t" << image.width() << "x" << image.height() << "\t"
          << "qwt=" << plots << " qtcharts=" << charts << (drawn ? QString(" engine=%1").arg(drawn) : QString()) << (web ? " web" : "") << (steady ? "" : " unsteady") << "\n";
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
void redraw(GcChartWindow *chart, int i)
{
    foreach (QwtPlot *plot, chart->findChildren<QwtPlot*>()) if (plot->isVisible()) plot->replot();
    foreach (ChartWidget *widget, engines(chart)) widget->view()->redraw(ChartEngine::ChartScene::Everything);
    foreach (QGraphicsView *view, chart->findChildren<QGraphicsView*>()) {
        if (!view->isVisible()) continue;
        QList<QChart*> charts;
        if (auto c = qobject_cast<QChartView*>(view)) charts << c->chart();
        else if (view->scene()) {
            foreach (QGraphicsItem *item, view->scene()->items()) {
                auto proxy = dynamic_cast<QGraphicsProxyWidget*>(item);
                if (!proxy || !proxy->widget()) continue;
                foreach (QChartView *inner, proxy->widget()->findChildren<QChartView*>()) charts << inner->chart();
            }
        }
        foreach (QChart *c, charts) foreach (QAbstractAxis *axis, c->axes(Qt::Horizontal))
            if (auto v = qobject_cast<QValueAxis*>(axis)) v->setMax(v->max() + (v->max() - v->min()) * (i%2 ? 0.001 : -0.001));
        view->viewport()->update();
    }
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
    if (!dynamic_cast<QGraphicsView*>(target->parentWidget()) || dynamic_cast<QChartView*>(target->parentWidget()))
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
    foreach (QGraphicsView *view, chart->findChildren<QGraphicsView*>()) if (view->isVisible()) return view->viewport();
    return NULL;
}

// scripts ask for the ride selected in the application, other charts are given it
void choose(Context *context, GcChartWindow *chart, QPair<QString,QVariant> subject)
{
    if (subject.first == "ride") context->ride = subject.second.value<RideItem*>();
    chart->setProperty(subject.first.toLatin1(), subject.second);
}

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
        foreach (ChartWidget *widget, engines(chart)) {
            ChartEngine::ChartView *view = widget->view();
            const int before = view->frames();
            const auto data = view->scene()->spec().series.value(0).data;
            busy(window, [&]() { choose(context, chart, other); });
            const bool drawn = view->frames() > before && (!data || view->scene()->spec().series.value(0).data != data);
            busy(window, [&]() { choose(context, chart, here); });
            if (!drawn && view->scene()->spec().series.value(0).type != ChartEngine::SeriesSpec::Bar && view->scene()->spec().series.value(0).type != ChartEngine::SeriesSpec::Pie) qFatal("%s was not drawn again when something else was selected", name.toLocal8Bit().constData());
        }
        settle(300);
        QString drawn = median(window, [&](int i) { redraw(chart, i); });
        QWidget *target = hoverTarget(chart);
        QString hovered = target ? hovering(window, target) : "-";
        if (target) { pointer = QPoint(-10000,-10000); QEvent leave(QEvent::Leave); QCoreApplication::sendEvent(target, &leave); }
        index << name << "\t" << chart->metaObject()->className() << "\t" << subjects[s].first << "\t"
              << QString::number(times[times.count()/2], 'f', 2) << "\t" << drawn << "\t" << hovered;
        if (qobject_cast<ChartEngine::ChartView*>(target)) index << "\t" << QString::number(canvasWaited, 'f', 2);
        else index << "\t-";
        if (ChartSpace *space = chart->findChild<ChartSpace*>()) { // a new size for all that is on it, every time
            const QRectF rect = space->getViewRect();
            index << "\t" << median(window, [&](int i) { space->setViewRect(rect.adjusted(0, 0, 40 * (i + 1), 0)); });
            space->setViewRect(rect);
        }
        index << "\n";
        index.flush();
    }
}

}

#include "interaction.h"
#include "engine.h"
#include "definitions.h"
#include "host.h"
#include "compare.h"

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
            if (compared && (v.view == 2 || (timing && !only.contains("compare")) || testing)) continue;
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
                QList<GcChartWindow*> charts = page->findChildren<GcChartWindow*>();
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
                    if (testing) { if (!testEngine(name, chart, context)) test(name, chart, context); }
                    else if (!timing) record(index, name, chart);
                    else if (compared) {
                        // as when something is ticked, but only what this chart does then. It is all computed again
                        settle(300);
                        const QString change = median(window, [&](int) { emit chart->host()->changed(v.view == 1 ? ChartHost::CompareIntervals : ChartHost::CompareDates); });
                        const QString drawn = median(window, [&](int i) { redraw(chart, i); });
                        QWidget *target = hoverTarget(chart);
                        index << name << "\t" << chart->metaObject()->className() << "\t" << (v.view == 1 ? "2 rides" : "3 ranges") << "\t" << change << "\t" << drawn << "\t" << (target ? hovering(window, target) : "-") << "\t" << QString::number(canvasWaited, 'f', 2) << "\n";
                        index.flush();
                    }
                    else if (v.view == 1) timings(index, context, window, name, chart, {
                        { "typical", { "ride", QVariant::fromValue<RideItem*>(ride) } }, { "stress", { "ride", QVariant::fromValue<RideItem*>(stress) } } });
                    else timings(index, context, window, name, chart, {
                        { "6 months", { "dateRange", QVariant::fromValue<DateRange>(range) } },
                        { "3 months", { "dateRange", QVariant::fromValue<DateRange>(DateRange(QDate(2026,9,22), QDate(2026,12,21), "Shorter")) } } });
                }
                if (searched) context->clearFilter();
            }
        }
        context->notifyCompareIntervals(false);
        context->notifyCompareDateRanges(false);
        if (testing && v.view != 2) {
            view->perspectiveSelected(perspectives-1);
            settle(200);
            if (only.isEmpty() || only.contains("compared")) {
                if (view->page()->title() != "Compared") qFatal("the page of charts to compare is missing");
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
                context->compareIntervals.clear();
                context->compareDateRanges.clear();
                context->notifyCompareIntervalsChanged();
                context->notifyCompareDateRangesChanged();
                if (v.view == 1) context->notifyRideSelected(ride);
                else context->notifyDateRangeChanged(range);
                settle(200);
            }
            testSubjects(view->page(), context, v.view == 0, [&]() { if (v.view == 1) compareIntervals(view, context, ride, stress); else compareDateRanges(view, context); });
        }
    }
    if (testing) testVisibility(context);
    if (testing) testWizard(context);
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
        if (mainwindows.isEmpty() || !mainwindows.first()->init) return;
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
