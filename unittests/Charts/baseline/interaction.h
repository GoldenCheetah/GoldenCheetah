// SPDX-License-Identifier: GPL-2.0-or-later
//
// How a chart answers the mouse, checked by sending it mouse events. This is the
// behaviour in CHARTING.md 7.1, which a chart must keep when it is replaced.
// Included by baseline.cpp, and run by baseline.py --test

#include "GenericPlot.h"
#include "GenericLegend.h"
#include "GenericSelectTool.h"

READER(PlotView, QChartView *GenericPlot::*, &GenericPlot::chartview)
READER(PlotChart, QChart *GenericPlot::*, &GenericPlot::qchart)
READER(PlotSelector, GenericSelectTool *GenericPlot::*, &GenericPlot::selector)
READER(PlotLegend, GenericLegend *GenericPlot::*, &GenericPlot::legend)
typedef QMap<QAbstractAxis*, QRectF> AxisAreas;
READER(PlotAxes, AxisAreas GenericPlot::*, &GenericPlot::axisRect)
typedef QMap<QString, GenericLegendItem*> LegendItems;
READER(LegendEntries, LegendItems GenericLegend::*, &GenericLegend::items)
READER(EntryHasValue, bool GenericLegendItem::*, &GenericLegendItem::hasvalue)
READER(EntryHasText, bool GenericLegendItem::*, &GenericLegendItem::hasstring)
READER(EntryValue, double GenericLegendItem::*, &GenericLegendItem::value)
READER(EntryText, QString GenericLegendItem::*, &GenericLegendItem::string)
READER(ToolPoints, QList<SeriesPoint> GenericSelectTool::*, &GenericSelectTool::hoverpoints)
READER(ToolPoint, GPointF GenericSelectTool::*, &GenericSelectTool::hoverpoint)
READER(ToolRect, QRectF GenericSelectTool::*, &GenericSelectTool::rect)
typedef QMap<QAbstractSeries*, GenericCalculator> SeriesStats;
READER(ToolStats, SeriesStats GenericSelectTool::*, &GenericSelectTool::stats)

struct Results {
    QString chart;
    int failed = 0, passed = 0;
    void check(QString what, bool ok, QString detail = "") {
        (ok ? passed : failed)++;
        fprintf(stdout, "%s\t%s\t%s\t%s\n", ok ? "pass" : "FAIL", chart.toUtf8().constData(), what.toUtf8().constData(), detail.toUtf8().constData());
        fflush(stdout);
    }
} results;

// the mouse, over one plot, in the coordinates of its chart view. On an Overview the
// events go to the page, since that is the only widget there to receive them
class Mouse {
    GenericPlot *plot;
    QGraphicsView *page = NULL;
    QGraphicsProxyWidget *proxy = NULL;

    QWidget *target() { return page ? page->viewport() : (plot->*get(PlotView()))->viewport(); }
    QPointF map(QPointF p) {
        if (!page) return p;
        QPoint in = (plot->*get(PlotView()))->mapTo(proxy->widget(), p.toPoint());
        return page->mapFromScene(proxy->mapToScene(in));
    }
    void send(QEvent::Type type, QPointF p, Qt::MouseButton button, Qt::MouseButtons buttons) {
        QPointF at = map(p), global = target()->mapToGlobal(at);
        pointer = global.toPoint();
        QMouseEvent e(type, at, global, button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(target(), &e);
        settle(5);
    }

    public:
        // how far out a position can be, as the mouse moves in whole pixels and a tile may be drawn smaller than it is
        double step() const { return page ? 2 + 1 / page->transform().m11() : 2; }
        bool onTile() const { return page; }

        Mouse(GenericPlot *plot, QGraphicsView *page = NULL) : plot(plot), page(page) {
            for (QWidget *w = plot; w && !proxy; w = w->parentWidget()) proxy = w->graphicsProxyWidget();
        }
        void move(QPointF p, bool held = false) { send(QEvent::MouseMove, p, Qt::NoButton, held ? Qt::LeftButton : Qt::NoButton); }
        void press(QPointF p) { send(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton); }
        void release(QPointF p) { send(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton); }
        void drag(QPointF from, QPointF to) {
            move(from); press(from);
            for (int i=1; i<=5; i++) move(from + (to-from) * i / 5, true);
            release(to);
        }
        void wheel(QPointF p, int delta) {
            QPointF at = map(p);
            QWheelEvent e(at, target()->mapToGlobal(at), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(target(), &e);
            settle(5);
        }
};

struct Plot {
    GenericPlot *plot;
    QChart *chart;
    GenericSelectTool *tool;
    LegendItems entries;
    Plot(GenericPlot *p) : plot(p), chart(p->*get(PlotChart())), tool(p->*get(PlotSelector())), entries((p->*get(PlotLegend()))->*get(LegendEntries())) {}

    // the chart's own series, and not those added for a selection or to decorate another
    QList<QXYSeries*> series() {
        QList<QXYSeries*> list;
        foreach (QAbstractSeries *s, chart->series())
            if (entries.contains(s->name()) && plot->curve(s->name()) == s) if (auto xy = qobject_cast<QXYSeries*>(s)) list << xy;
        return list;
    }
    int visible() { int n = 0; foreach (QXYSeries *s, series()) n += s->isVisible(); return n; }
    bool filled(QString name) { GenericLegendItem *i = entries.value(name); return i && (i->*get(EntryHasValue()) || i->*get(EntryHasText())); }
    int filled() { int n = 0; foreach (QString name, entries.keys()) n += filled(name); return n; }
    double value(QString name) { return entries.value(name)->*get(EntryValue()); }
    QPointF at(double x, double y) { QRectF a = chart->plotArea(); return QPointF(a.x() + a.width() * x, a.y() + a.height() * y); }
    GenericCalculator stats(QAbstractSeries *s) { return (tool->*get(ToolStats())).value(s); }
};

void testAxisAndLegend(Plot &p, Mouse &mouse)
{
    // the height of the pointer is written on every y axis, so each one looks different when it moves
    auto look = [&](double y) { mouse.move(p.at(0.5, y)); mouse.move(p.at(0.501, y)); return (p.plot->*get(PlotView()))->grab().toImage(); };
    QImage high = look(0.3), low = look(0.7);
    double scale = double(high.width()) / (p.plot->*get(PlotView()))->width();
    AxisAreas all_axes = p.plot->*get(PlotAxes());
    int written = 0, vertical = 0;
    foreach (QAbstractAxis *axis, all_axes.keys()) {
        if (axis->orientation() != Qt::Vertical) continue;
        QRectF r = all_axes[axis];
        QRect part(r.x()*scale, r.y()*scale, r.width()*scale, r.height()*scale);
        vertical++;
        if (high.copy(part) != low.copy(part)) written++;
    }
    results.check("the pointer's value is on every y axis", vertical && written == vertical, QString("%1 of %2").arg(written).arg(vertical));

    int all = p.visible();
    bool isolated = true;
    int axes = 0;
    AxisAreas areas = p.plot->*get(PlotAxes());
    foreach (QAbstractAxis *axis, areas.keys()) {
        if (axis->orientation() != Qt::Vertical) continue;
        axes++;
        // it acts on where the pointer was before, so it takes two moves
        mouse.move(areas[axis].center()); mouse.move(areas[axis].center() + QPointF(0,1));
        foreach (QXYSeries *s, p.series()) if (s->isVisible() != s->attachedAxes().contains(axis)) isolated = false;
        mouse.move(p.at(0.5, 0.5)); mouse.move(p.at(0.51, 0.5));
        if (p.visible() != all) isolated = false;
    }
    results.check("hover over an axis shows only its series, until the pointer leaves", axes && isolated, QString("%1 axes").arg(axes));

    QString name = p.series().first()->name();
    GenericLegendItem *entry = p.entries[name];
    auto click = [&]() {
        entry->setAttribute(Qt::WA_UnderMouse, true);
        QMouseEvent e(QEvent::MouseButtonPress, QPointF(5,5), entry->mapToGlobal(QPointF(5,5)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(entry, &e);
        entry->setAttribute(Qt::WA_UnderMouse, false);
        settle(20);
    };
    click();
    bool hid = !p.plot->curve(name)->isVisible() && p.visible() == all-1;
    click();
    results.check("click a legend entry to hide a series, and again to show it", hid && p.visible() == all, name);
}

void testLine(Plot &p, Mouse &mouse)
{
    mouse.move(p.at(0.4, 0.5)); mouse.move(p.at(0.5, 0.5));
    bool right = true;
    int marked = 0;
    foreach (SeriesPoint point, p.tool->*get(ToolPoints())) {
        marked++;
        if (qAbs(p.chart->mapToPosition(point.xy, point.series).x() - p.at(0.5, 0.5).x()) > mouse.step()) right = false;
        if (!p.filled(point.series->name()) || p.value(point.series->name()) != point.xy.y()) right = false;
    }
    int values = 0; foreach (QXYSeries *s, p.series()) values += p.filled(s->name());
    results.check("hover marks each series at x, and the legend has its value", right && marked && values == p.series().count(),
                  QString("%1 marked, %2 values, %3 series").arg(marked).arg(values).arg(p.series().count()));
    testAxisAndLegend(p, mouse);

    // select, and compare the statistics with our own
    auto agrees = [&]() {
        bool ok = true;
        foreach (QXYSeries *s, p.series()) {
            double low = p.tool->minx(s), high = p.tool->maxx(s), min = 1e99, max = -1e99, sum = 0;
            int n = 0;
            foreach (QPointF v, s->points()) if (v.x() >= low && v.x() <= high) { n++; sum += v.y(); min = qMin(min, v.y()); max = qMax(max, v.y()); }
            GenericCalculator c = p.stats(s);
            if (!n || c.count != n || c.y.min != min || c.y.max != max || qAbs(c.y.mean - sum/n) > 1e-6 * qMax(1.0, qAbs(sum/n))) ok = false;
        }
        return ok;
    };
    mouse.drag(p.at(0.3, 0.5), p.at(0.4, 0.6));
    double width = (p.tool->*get(ToolRect())).width(), left = p.tool->pos().x();
    results.check("drag selects a range of x", p.tool->state == GenericSelectTool::ACTIVE && qAbs(width - p.chart->plotArea().width()*0.1) < mouse.step(), QString("%1 wide, asked for %2, within %3").arg(width).arg(p.chart->plotArea().width()*0.1).arg(mouse.step()));
    results.check("statistics are of the points selected", agrees());

    mouse.drag(p.at(0.35, 0.5), p.at(0.55, 0.5));
    results.check("drag a selection moves it, keeping its width", p.tool->state == GenericSelectTool::ACTIVE && qAbs(p.tool->pos().x() - left - p.chart->plotArea().width()*0.2) < mouse.step()
                  && (p.tool->*get(ToolRect())).width() == width);
    results.check("statistics follow the selection", agrees());

    mouse.move(p.at(0.9, 0.5)); mouse.press(p.at(0.9, 0.5)); mouse.release(p.at(0.9, 0.5));
    results.check("click without dragging clears the selection", p.tool->state == GenericSelectTool::INACTIVE);
}

void testScatter(Plot &p, Mouse &mouse)
{
    // near a point that has room around it, or the nearest could be another
    QXYSeries *s = p.series().first();
    QPointF value = s->points()[s->count()/2], there = p.chart->mapToPosition(value, s), pointed = there + QPointF(3,2);
    mouse.move(pointed + QPointF(30,30)); mouse.move(pointed);
    double nearest = 1e99;
    foreach (QXYSeries *each, p.series()) foreach (QPointF v, each->points()) nearest = qMin(nearest, (p.chart->mapToPosition(v, each) - pointed).manhattanLength());
    GPointF found = p.tool->*get(ToolPoint());
    double distance = (p.tool->mapToScene(QPointF(found.x(), found.y())) - pointed).manhattanLength();
    results.check("hover finds the nearest point", found.index >= 0 && distance <= nearest + 0.5, QString("%1 pixels away, nearest is %2").arg(distance).arg(nearest));
    int filled = 0; foreach (QXYSeries *each, p.series()) filled += p.filled(each->name());
    results.check("the legend has the value of that point only", filled == 1);
    testAxisAndLegend(p, mouse);

    // a click on a point goes to its ride, so start where there are none
    QPointF empty = p.at(0.97, 0.03);
    mouse.move(empty); mouse.move(empty - QPointF(1,0));
    results.check("away from any point, the legend is empty", p.filled() == 0, QString("%1 values").arg(p.filled()));
    mouse.drag(empty, p.at(0.4, 0.6));
    QRectF rect = p.tool->*get(ToolRect());
    results.check("drag selects a rectangle", p.tool->state == GenericSelectTool::ACTIVE && qAbs(rect.width()) > 50 && qAbs(rect.height()) > 50);
    mouse.wheel(p.at(0.6, 0.3), 120);
    double bigger = (p.tool->*get(ToolRect())).width() / rect.width();
    mouse.wheel(p.at(0.6, 0.3), -120);
    double smaller = (p.tool->*get(ToolRect())).width() / rect.width();
    // a tile is not sent the wheel. This is how it is today, and not how it should be
    if (mouse.onTile()) results.check("the wheel leaves a selection on a tile alone", bigger == 1 && smaller == 1);
    else results.check("the wheel makes a selection larger or smaller", qAbs(bigger - 1.1) < 0.01 && qAbs(smaller - 0.99) < 0.01, QString("x%1 then x%2").arg(bigger).arg(smaller));
    mouse.move(p.at(0.02, 0.03)); mouse.press(p.at(0.02, 0.03)); mouse.release(p.at(0.02, 0.03));
    results.check("click without dragging clears the selection", p.tool->state == GenericSelectTool::INACTIVE);
}

void testClickThrough(Plot &p, Mouse &mouse, Context *context)
{
    QXYSeries *s = p.series().first();
    QPointF value = s->points()[s->count()/3], there = p.chart->mapToPosition(value, s);
    RideItem *before = context->ride;
    mouse.move(there + QPointF(40,40)); mouse.move(there); mouse.press(there); mouse.release(there);
    settle(300);
    RideItem *now = context->ride;
    results.check("click a point to select its ride", now && now != before && qAbs(now->getForSymbol("total_distance") - value.x()) < 0.01
                  && qAbs(now->getForSymbol("average_power") - value.y()) < 0.01, now ? now->fileName : "none");
}

void testBarsOrPie(Plot &p, Mouse &mouse, bool pie, int series)
{
    // look for a bar or slice by sweeping the plot
    int most = 0;
    for (int i=0; i<40 && most < series; i++) {
        mouse.move(p.at(0.02 + i * 0.024, pie ? 0.4 : 0.95));
        int n = 0; foreach (QString name, p.entries.keys()) n += p.filled(name);
        most = qMax(most, n);
    }
    results.check(pie ? "hover shows the value of a slice" : "hover shows every bar in the category", most >= series, QString("%1 values").arg(most));
    mouse.move(p.at(0.001, 0.02)); mouse.move(p.at(0.002, 0.02));
    results.check("the legend clears when the pointer moves off", p.filled() == 0, QString("%1 values left").arg(p.filled()));
}

#ifdef GC_WANT_R
READER(RChartContext, Context *RChart::*, &RChart::context)

// a chart that can be asked the name of its recording
struct RecordedChart : public RChart {
    RecordedChart(Context *context) : RChart(context, false) {}
    QString name() const { return recording(); }
};

void testRRemoved(Context *context)
{
    auto kept = [](QString name) {
        rtool->messages.clear();
        rtool->R->parseEvalNT(QString("cat(exists('%1', envir=globalenv()))\n").arg(name));
        QString said = rtool->messages.join("");
        rtool->messages.clear();
        rtool->R->program.clear();
        return said;
    };
    RecordedChart *chart = new RecordedChart(context);
    chart->resize(600, 400);
    chart->show();
    settle(100);
    chart->setScript("plot(1:10)\n");
    chart->runScript();
    QString name = chart->name(), before = kept(name);
    delete chart;
    QString after = kept(name);
    results.check("removing a chart lets go of what R recorded", before.contains("TRUE") && after.contains("FALSE"), before + " then " + after);
}

void testRResize(RChart *chart, QString name)
{
    QString script = chart->getScript();
    auto runs = [&]() { return int(chart->console->toPlainText().count("RAN")); };
    auto picture = [&]() { return chart->canvas->grab().toImage(); };
    chart->setConsole(true);
    settle(500);
    QSplitter *splitter = NULL;
    foreach (QSplitter *s, chart->findChildren<QSplitter*>()) if (s->orientation() == Qt::Horizontal) splitter = s;
    int w = splitter->width();
    auto divide = [&](double part) { splitter->setSizes({ int(w*part), w - int(w*part) }); };

    // wide to start with, so that a page arranged by its shape would change
    divide(0.1);
    settle(500);
    chart->setScript(script + "\ncat('RAN')\n");
    chart->runScript();
    settle(300);
    int before = runs();

    // R has one device for every chart, so draw something else on it first
    RCanvas other(chart->*get(RChartContext()), NULL);
    other.resize(300, 300);
    rtool->canvas = &other;
    rtool->R->parseEvalNT("plot(1:3, main='Other')\n");
    rtool->canvas = NULL;
    rtool->messages.clear();

    bool all = name.endsWith("R_text");
    divide(0.5);
    settle(500);
    QImage replayed = picture();
    results.check("resize lays the page out again, without running the script", !chart->canvas->pageIsStale() && runs() == before);
    chart->runScript();
    settle(300);
    if (name.endsWith("R_base") || name.endsWith("R_grid"))
        results.check("R keeps its first legend or arrangement of panels, until the script runs", replayed != picture());
    else results.check("and as the script would have, whatever else has been drawn", replayed == picture());
    if (!all) { chart->setScript(script); chart->setConsole(false); settle(500); return; }

    before = runs();
    bool waited = true;
    for (int i=0; i<20; i++) { divide(0.2 + i*0.01); settle(30); if (!chart->canvas->pageIsStale()) waited = false; }
    settle(500);
    results.check("it waits while the size is still changing", waited && !chart->canvas->pageIsStale() && runs() == before);

    rtool->R->parseEvalNT("for (n in ls(all.names=TRUE, pattern='^[.]GC[.]page')) assign(n, NULL)\n");
    rtool->messages.clear();
    divide(0.3);
    settle(700);
    results.check("without a recording it runs the script, once", runs() == before+1 && !chart->canvas->pageIsStale(), QString("%1 runs").arg(runs()-before));

    chart->setScript("GC.page(400,300)\n" + script + "\ncat('RAN')\n");
    chart->runScript();
    before = runs();
    divide(0.5);
    settle(500);
    results.check("a script that set its own page size is left alone", runs() == before && chart->canvas->sceneRect().size() == QSizeF(400,300));

    chart->setScript(script);
    chart->setConsole(false);
    settle(500);
}
#endif

void test(QString name, GcChartWindow *chart, Context *context)
{
    settle(500);
    results.chart = name;
#ifdef GC_WANT_R
    if (QRegularExpression("R_(base|text|raster|grid)$").match(name).hasMatch()) {
        testRResize(qobject_cast<RChart*>(chart), name);
        if (name.endsWith("R_text")) testRRemoved(context);
        return;
    }
#endif
    // on an Overview the plots are in a scene, in the order they were added
    QList<QPair<GenericPlot*, QGraphicsView*>> plots;
    foreach (GenericPlot *plot, chart->findChildren<GenericPlot*>()) if (plot->isVisible()) plots.append({ plot, NULL });
    foreach (QGraphicsView *view, chart->findChildren<QGraphicsView*>()) {
        if (!view->isVisible() || !view->scene() || qobject_cast<QChartView*>(view)) continue;
        foreach (QGraphicsItem *item, view->scene()->items(Qt::AscendingOrder)) {
            QGraphicsProxyWidget *proxy = dynamic_cast<QGraphicsProxyWidget*>(item);
            if (proxy && proxy->widget()) foreach (GenericPlot *plot, proxy->widget()->findChildren<GenericPlot*>()) plots.append({ plot, view });
        }
    }
    for (auto &each : plots) {
        Plot p(each.first);
        Mouse mouse(each.first, each.second);
        QAbstractSeries *first = p.chart->series().value(0);
        if (!first) continue;
        results.chart = name + (each.second ? " tile" : "");
        if (first->type() == QAbstractSeries::SeriesTypeLine) testLine(p, mouse);
        else if (name.endsWith("Rides")) testClickThrough(p, mouse, context);
        else if (first->type() == QAbstractSeries::SeriesTypeScatter) testScatter(p, mouse);
        else testBarsOrPie(p, mouse, first->type() == QAbstractSeries::SeriesTypePie, first->type() == QAbstractSeries::SeriesTypePie ? 1 : 3);
    }
    if (plots.isEmpty()) results.check("has a plot to test", false);
}
