// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_engine_h
#define GC_baseline_engine_h

// The checks of interaction.h for charts drawn by the engine, by sending mouse events
// to the widget and looking at what the chart then says. Where CHARTING.md 7.2 changes
// what a chart does, this checks the new way. Included by baseline.cpp.

#include "ChartWidget.h"
#include "ChartView.h"
#include "rhi/RhiRenderer.h"
#include "UserChart.h"
#include "ChartSpace.h"
#include "WorkoutWizard.h"
#include "AddDeviceWizard.h"

#include <qpa/qwindowsysteminterface.h>

namespace {

// The mouse, in the coordinates of a chart. For one on a tile the events go to the page,
// as they do from the system
struct EngineMouse
{
    Engine engine;

    explicit EngineMouse(const Engine &engine) : engine(engine) {}
    QWidget *target() const { return engine.target(); }
    QPointF map(QPointF p) const { return engine.map(p); }
    // where it is once it is on a whole pixel of the page, which is several of the chart's
    QPointF snap(QPointF p) const { return engine.tile ? engine.unmap(map(p).toPoint()) : p; }
    void sendTo(QPointF at, QEvent::Type type, Qt::MouseButton button, Qt::MouseButtons buttons, int wait = 5)
    {
        const QPointF global = target()->mapToGlobal(at);
        pointer = global.toPoint();
        QMouseEvent e(type, at, global, button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(target(), &e);
        settle(wait);
    }
    void send(QEvent::Type type, QPointF p, Qt::MouseButton button, Qt::MouseButtons buttons, int wait = 5) { sendTo(map(p), type, button, buttons, wait); }
    void move(QPointF p, bool held = false) { send(QEvent::MouseMove, p, Qt::NoButton, held ? Qt::LeftButton : Qt::NoButton); }
    void click(QPointF p) { move(p); send(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton); send(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton); }
    void drag(QPointF from, QPointF to)
    {
        move(from);
        send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
        for (int i=1; i<=5; i++) move(from + (to-from) * i / 5, true);
        send(QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    }
    // the first press and release of a double click are an ordinary click
    void twice(QPointF p) { click(p); send(QEvent::MouseButtonDblClick, p, Qt::LeftButton, Qt::LeftButton); send(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton, 400); }
    void leave()
    {
        if (engine.tile) { sendTo(QPointF(2, 2), QEvent::MouseMove, Qt::NoButton, Qt::NoButton); return; } // off the tile
        QEvent e(QEvent::Leave);
        QCoreApplication::sendEvent(target(), &e);
        settle(5);
    }
    void wheel(QPointF p, int delta)
    {
        QWheelEvent e(map(p), target()->mapToGlobal(map(p)), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(target(), &e);
        settle(5);
    }
};

// until nothing moves. A frame moves things on by at most 0.1 s, so on a busy computer it takes longer
void still(const ChartEngine::ChartScene &s)
{
    settle(400);
    for (int i=0; i<500 && s.moving(); i++) settle(10);
}

void testScene(QString name, const Engine &engine, ChartEngine::ChartScene &s, Context *context, QWidget *window)
{
    using namespace ChartEngine;
    EngineMouse mouse(engine);
    const QRectF plot = s.plot();
    auto at = [&](double x, double y) { return mouse.snap(QPointF(plot.x() + plot.width() * x, plot.y() + plot.height() * y)); };
    auto values = [&]() { int n = 0; for (const SeriesSpec &c : s.spec().series) n += !s.readout(c.id).isEmpty(); return n; };
    const int all = int(s.spec().series.size());
    const SeriesSpec first = s.spec().series[0];
    // several charts may have one legend for them all, and it has no eyes where there is little room
    ChartGroup &group = *engine.charts();
    const auto eye = [&]() {
        const Legend &legend = group.joined() ? group.legend() : s.legend();
        if (const QRectF r = legend.eye(first.id); !r.isEmpty()) { mouse.click(r.center()); return; }
        if (legend.height() > 0 && !legend.low()) results.check("every name in the legend has an eye", false, first.id);
        s.setHidden(first.id, !s.hidden(first.id));
        group.arrange();
        emit group.changed(ChartScene::Everything);
    };

    if (first.type == SeriesSpec::Bar || first.type == SeriesSpec::Pie) {
        const bool pie = first.type == SeriesSpec::Pie;
        mouse.move(pie ? s.position(first.id, 1) : QPointF(s.position(first.id, 1).x(), at(0, 0.5).y()));
        results.check(pie ? "hover shows the value of a slice" : "hover shows every bar in the category",
                      values() == all && s.readout(first.id).toDouble() == (*first.data->column(first.y))[1], QString("%1 values").arg(values()));
        mouse.leave();
        results.check("the legend clears when the pointer moves off", values() == 0);
        if (!pie) {
            eye();
            still(s);
            const bool hid = s.hidden(first.id) && s.opacity(first.id) == 0;
            eye();
            still(s);
            results.check("click an eye to hide a series, and again to show it", hid && s.opacity(first.id) == 1);
        }
        return;
    }

    if (name == "Rides") {
        const int sample = first.data->column(0)->count() / 3;
        const double x = (*first.data->column(first.x))[sample], y = (*first.data->column(first.y))[sample];
        // from another ride, as the page before may have left this one selected
        foreach (RideItem *other, context->athlete->rideCache->rides()) if (qAbs(other->getForSymbol("average_power") - y) > 1) { context->notifyRideSelected(other); break; }
        settle(300);
        RideItem *before = context->ride;
        mouse.click(s.position(first.id, sample));
        settle(300);
        RideItem *now = context->ride;
        results.check("click a point to select its ride", now && now != before && qAbs(now->getForSymbol("total_distance") - x) < 0.01
                      && qAbs(now->getForSymbol("average_power") - y) < 0.01, now ? now->fileName : "none");
        return;
    }

    const int made = Column::created();

    // hover
    const bool scatter = first.type == SeriesSpec::Scatter;
    QPointF empty; // of any point, in a scatter chart
    if (scatter) {
        const QPointF pointed = mouse.snap(s.position(first.id, first.data->column(0)->count() / 2) + QPointF(3,-2)); // upwards, as it may be on the bottom edge
        mouse.move(pointed);
        double nearest = 1e99;
        for (const SeriesSpec &c : s.spec().series) for (int i=0; i<c.data->column(c.x)->count(); i++) {
            const QPointF d = s.position(c.id, i) - pointed;
            nearest = qMin(nearest, std::hypot(d.x(), d.y()));
        }
        const auto pick = s.picked();
        const QPointF d = pick.sample < 0 ? QPointF(1e9, 0) : s.position(pick.series, pick.sample) - pointed;
        results.check("hover finds the nearest point", std::hypot(d.x(), d.y()) <= nearest + 1e-6, QString("%1 pixels away, nearest is %2").arg(std::hypot(d.x(), d.y())).arg(nearest));
        results.check("the legend has the value of that point only", values() == 1);
        // the emptiest place there is
        double most = 0;
        for (int i=1; i<20; i++) for (int j=1; j<20; j++) {
            const QPointF p = at(i / 20.0, j / 20.0);
            double least = 1e99;
            for (const SeriesSpec &c : s.spec().series) for (int k=0; k<c.data->column(c.x)->count(); k += 7) {
                const QPointF d = s.position(c.id, k) - p;
                least = qMin(least, std::hypot(d.x(), d.y()));
            }
            if (least > most) { most = least; empty = p; }
        }
        mouse.move(empty);
        results.check("away from any point, the legend is empty", values() == 0, QString("%1 pixels from the nearest").arg(most));
    } else {
        mouse.move(at(0.5, 0.5));
        bool right = true;
        int there = 0;
        for (const SeriesSpec &c : s.spec().series) {
            const Column &xs = *c.data->column(c.x), &ys = *c.data->column(c.y);
            if (!xs.count()) { right &= s.readout(c.id).isEmpty(); continue; } // such as intervals, when none are selected
            // of rides being compared, a short one is over by then
            if (!c.subject.isEmpty() && s.position(c.id, xs.count() - 1).x() < at(0.5, 0).x()) { right &= s.readout(c.id).isEmpty(); continue; }
            there++;
            auto away = [&](int i) { return qAbs(s.position(c.id, i).x() - at(0.5, 0).x()); };
            double least = 1e99;
            for (int i=0; i<xs.count(); i++) least = qMin(least, away(i));
            bool one = false; // of those that are as near, when the pointer is half way between two
            for (int i=0; i<xs.count(); i++) one |= away(i) < least + 0.01 && qAbs(s.readout(c.id).toDouble() - ys[i]) <= 0.006; // it is rounded
            if (c.steps) { // it is in one, and not nearest to one
                int in = 0;
                for (int i=0; i<xs.count(); i++) if (s.position(c.id, i).x() <= at(0.5, 0).x() + 0.01) in = i;
                one = qAbs(s.readout(c.id).toDouble() - ys[in]) <= 0.006;
            }
            right &= one;
        }
        results.check("hover shows the nearest value of each series", right && there && values() == there, QString("%1 of %2 values").arg(values()).arg(there));
    }

    // the pointer's value is on every axis
    mouse.move(at(0.5, 0.31));
    DrawList over;
    s.drawOverlay(over);
    int axes = 0, written = 0;
    for (const AxisSpec &a : s.spec().axes) {
        if (!a.vertical || s.axisRect(a.id).isEmpty()) continue;
        axes++;
        bool found = false;
        for (const auto &i : over) if (auto t = std::get_if<Text>(&i)) if (s.axisRect(a.id).adjusted(-1,-1,1,1).contains(t->at) && qAbs(t->at.y() - at(0, 0.31).y()) < 1) found = true;
        written += found;
    }
    results.check("the pointer's value is on the y axis, and there is one", axes == 1 && written == axes, QString("%1 of %2").arg(written).arg(axes));

    // how much was at each value, but not on a chart of durations, or of how much there already is of each
    const bool steps = std::any_of(s.spec().series.begin(), s.spec().series.end(), [](const SeriesSpec &c) { return c.steps && c.dates < 0; });
    if (const AxisSpec *along = s.spec().axis(first.xaxis); along && !along->log && !(steps && along->kind != AxisSpec::Time && along->kind != AxisSpec::Date)) {
        const SeriesSpec *front = s.inFront();
        mouse.move(s.axisRect(front->yaxis).center());
        still(s);
        DrawList above;
        s.drawOverlay(above);
        for (const auto &i : above) if (std::holds_alternative<Curve>(i)) results.check("no curve is drawn over a chart, where the GPU has none", false);
        const bool says = !s.beyond().isEmpty() || !front->data->column(front->y)->count();
        mouse.move(at(0.5, 0.5));
        results.check("pointing at the y axis says how much was above that, until the pointer leaves", says && s.beyond().isEmpty(), front->id);
    }

    if (first.legend) { // it may have none
        eye();
        still(s);
        const bool hid = s.hidden(first.id) && s.opacity(first.id) == 0;
        eye();
        still(s);
        results.check("click an eye to hide a series, and again to show it", hid && s.opacity(first.id) == 1, first.id);
    }

    // selection, with statistics compared with our own
    QString found;
    auto agrees = [&]() {
        bool ok = true, some = false;
        found.clear();
        const QRectF r = s.selection().normalized();
        for (const SeriesSpec &c : s.spec().series) {
            const Column &ys = *c.data->column(c.y);
            double min = 1e99, max = -1e99, sum = 0;
            int n = 0;
            for (int i=0; i<ys.count(); i++) {
                const QPointF p = s.position(c.id, i);
                if (p.x() < r.left() || p.x() > r.right() || (scatter && (p.y() < r.top() || p.y() > r.bottom()))) continue;
                n++; sum += ys[i]; min = qMin(min, ys[i]); max = qMax(max, ys[i]);
            }
            const auto k = s.stats(c.id);
            found += QString("%1: %2 of %3, y %4 to %5 of %6 to %7. ").arg(c.id).arg(k.count).arg(n).arg(k.miny).arg(k.maxy).arg(min).arg(max);
            // one on the very edge may be counted by one and not by the other
            some |= n > 0; // a rectangle may have none of one series in it
            if (k.count != n && k.count && n && qAbs(k.meany - sum/n) > (qMax(max, k.maxy) - qMin(min, k.miny)) / qMin(double(n), double(k.count)) + 1e-6) ok = false;
            if (qAbs(k.count - n) > 1 || (n && (k.count == n && (k.miny != min || k.maxy != max || qAbs(k.meany - sum/n) > 1e-6 * qMax(1.0, qAbs(sum/n)))))) ok = false;
        }
        return ok && (some || first.data->column(0)->count() < 10); // so few that none may be in it
    };
    const QPointF from = scatter ? at(0.97, 0.03) : at(0.3, 0.5), to = scatter ? at(0.4, 0.6) : at(0.4, 0.6);
    mouse.drag(from, to);
    const QRectF drawn = s.selection().normalized();
    results.check(scatter ? "drag selects a rectangle" : "drag selects a range of x", s.selecting() && qAbs(drawn.width() - qAbs(to.x() - from.x())) < 1.5 && (!scatter || qAbs(drawn.height() - qAbs(to.y() - from.y())) < 1.5));
    { const bool ok = agrees(); results.check("statistics are of the points selected", ok, found); }
    if (scatter) {
        mouse.wheel(drawn.center(), 120);
        const double bigger = s.selection().normalized().width();
        mouse.wheel(drawn.center(), -120);
        const double smaller = s.selection().normalized().width();
        results.check("the wheel makes a selection larger or smaller", bigger > drawn.width() && smaller < bigger, QString("%1, %2, %3").arg(drawn.width()).arg(bigger).arg(smaller));
    }
    const QRectF before = s.selection().normalized();
    const QPointF grip = mouse.snap(before.center()), by = mouse.snap(grip - QPointF(plot.width() * 0.05, 0)) - grip;
    mouse.drag(grip, grip + by);
    const QRectF moved = s.selection().normalized();
    results.check("drag a selection moves it, keeping its size", s.selecting() && qAbs(moved.left() - before.left() - by.x()) < 1.5 && qAbs(moved.width() - before.width()) < 1e-6);
    { const bool ok = agrees(); results.check("statistics follow the selection", ok, found); }

    // zoom is new
    const QString x = first.xaxis;
    const Range full = s.range(x);
    mouse.twice(moved.center());
    const bool zoomed = s.range(x).span() < full.span() * 0.9;
    mouse.twice(at(0.5, 0.5));
    results.check("double click a selection to zoom to it, and again to see everything", zoomed && s.range(x) == full);
    mouse.drag(from, to);
    mouse.click(scatter ? empty : at(0.9, 0.5));
    if (s.pinned()) {
        results.check("a click pins, and leaves the selection", s.selecting());
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        for (int i=0; i<2; i++) QCoreApplication::sendEvent(mouse.target(), &escape);
        results.check("escape lets go of both", !s.pinned() && !s.selecting());
    } else results.check("click without dragging clears the selection", !s.selecting());

    // all of that without copying a sample, or sending one to the GPU a second time
    const qint64 sent = RhiRenderer::sampleBytesSent();
    mouse.move(at(0.2, 0.4)); mouse.move(at(0.7, 0.6));
    mouse.drag(from, to);
    mouse.click(scatter ? empty : at(0.9, 0.5));
    const QSize size = window->size();
    window->setFixedSize(size - QSize(40, 40));
    settle(100);
    window->setFixedSize(size);
    settle(engine.tile ? 700 : 100); // tiles slide into place
    results.check("no samples are copied, or sent to the GPU again", Column::created() == made && RhiRenderer::sampleBytesSent() == sent,
                  QString("%1 columns, %2 bytes").arg(Column::created() - made).arg(RhiRenderer::sampleBytesSent() - sent));
    mouse.leave();
    still(s);
    const int frames = engine.frames();
    settle(300);
    results.check("nothing is drawn while nothing changes", engine.frames() == frames);
}

// the plot in the workout wizard, which is not a chart window
void testWizard(Context *context)
{
    results.chart = "workout wizard";
    int tries = 0;
    WorkoutWizard *wizard = new WorkoutWizard(context);
    wizard->show();
    settle(300);
    wizard->next();
    settle(500);
    ChartEngine::ChartView *view = wizard->currentPage() ? wizard->currentPage()->findChild<ChartEngine::ChartView*>() : NULL;
    results.check("the GPU draws its plot", view && view->renderer() == ChartEngine::ChartView::Gpu && view->frames() > 0);
    if (wizard->currentPage()) {
        // rows are removed, added and inserted by the first three buttons
        const QList<QPushButton*> buttons = wizard->currentPage()->findChildren<QPushButton*>();
        for (int i=0; i<2 && buttons.count() > 1; i++) { buttons[1]->click(); settle(50); }
        QTableWidget *table = wizard->currentPage()->findChild<QTableWidget*>();
        for (int row=0; table && row<table->rowCount(); row++) for (int c=0; c<2; c++) table->setItem(row, c, new QTableWidgetItem(QString::number(c == 0 ? 10 : 200 + 50 * row)));
        settle(300);
        wizard->grab().save(out.filePath("wizard.png"));
    }
    if (view) {
        const auto &scene = *view->scene();
        results.check("which has the workout in it, 10 minutes at 200 W and then at 250 W", !scene.spec().axis("x")->vertical && scene.range("x") == ChartEngine::Range { 0, 20 }
                      && scene.spec().series[0].data->column(1)->highest() == 250 && scene.range("y").to >= 250, QString("%1 points, to %2 minutes").arg(scene.spec().series[0].data->column(0)->count()).arg(scene.range("x").to));
        QTableWidget *table = wizard->currentPage()->findChild<QTableWidget*>();
        while (table->rowCount()) { table->selectRow(0); wizard->currentPage()->findChildren<QPushButton*>()[0]->click(); if (++tries > 20) break; }
        QMetaObject::invokeMethod(table->parentWidget(), "dataChanged"); // which deleting a row does not say
        settle(100);
        results.check("and nothing in it when there are no rows", table->rowCount() == 0 && scene.spec().series[0].data->column(0)->count() == 0, QString("%1 rows, %2 points").arg(table->rowCount()).arg(scene.spec().series[0].data->column(0)->count()));
    }
    delete wizard;
    settle(100);
}

// and the one of virtual power, in the wizard that adds a trainer
void testDeviceWizard(Context *context)
{
    using namespace ChartEngine;
    results.chart = "device wizard";
    AddDeviceWizard *wizard = new AddDeviceWizard(context);
    AddVirtualPower *page = new AddVirtualPower(wizard);
    page->setParent(NULL); // by itself, as the wizard isn't shown
    page->resize(900, 700);
    page->show();
    settle(300);
    ChartView *view = page->findChild<ChartView*>();
    QTableWidget *table = page->findChild<QTableWidget*>();
    results.check("the GPU draws its plot", view && view->renderer() == ChartView::Gpu && view->frames() > 0);
    if (view && table) {
        // 10 W for each kph
        table->blockSignals(true);
        table->setRowCount(4);
        for (int row=0; row<4; row++) for (int c=0; c<2; c++) table->setItem(row, c, new QTableWidgetItem(QString::number((row + 1) * (c ? 100 : 10))));
        table->blockSignals(false);
        page->findChild<QDoubleSpinBox*>()->setValue(1);
        table->item(3, 1)->setText("400.0");
        settle(500);
        const ChartSpec &spec = view->scene()->spec();
        const SeriesSpec *fit = spec.find("fit"), *points = spec.find("points");
        bool line = fit && fit->data->column(0)->count() > 100;
        for (int i=0; line && i<fit->data->column(0)->count(); i++) line = qAbs((*fit->data->column(1))[i] - 10 * (*fit->data->column(0))[i]) < 1;
        results.check("which has the points and where they meet 0, and the curve through them", line && points && points->data->column(0)->count() == 5 && points->data->column(1)->highest() == 400,
                      QString("%1 points, up to %2 W").arg(points ? points->data->column(0)->count() : 0).arg(fit ? fit->data->column(1)->highest() : 0));
        page->grab().save(out.filePath("device_wizard.png"));
    }
    delete page;
    delete wizard;
    settle(100);
}

// saved as lines and text, and not as a picture of them
void testSvg(GcChartWindow *chart)
{
    const QString name = out.filePath("export.svg");
    chart->saveImage(name);
    QFile file(name);
    const QByteArray svg = file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    int longest = 0; // picture
    for (qsizetype i = svg.indexOf("<image"); i >= 0; i = svg.indexOf("<image", i + 1)) longest = qMax(longest, int(svg.indexOf('>', i) - i));
    results.check("it is exported as lines and text", svg.count("<text") > 2 && svg.count("<path") + svg.count("<polyline") > 2 && longest < 20000,
                  QString("%1 KB, %2 texts, largest picture %3 bytes").arg(svg.size() / 1024).arg(svg.count("<text")).arg(longest));

    // with what the legends say. Of a page, only those on the tiles that can be seen
    int all = 0, there = 0;
    for (const Engine &e : engines(chart)) {
        ChartEngine::DrawList words;
        e.charts()->drawWords(words, QRectF(0, 0, 1e5, 1e5));
        for (const auto &one : words) if (const auto *text = std::get_if<ChartEngine::Text>(&one); text && !text->text.isEmpty() && e.target()->rect().contains(e.map(text->at).toPoint())) { all++; there += svg.contains((">" + text->text.toHtmlEscaped() + "</text>").toUtf8()); }
    }
    results.check("and the numbers of its legend are in it", there == all, QString("%1 of %2").arg(there).arg(all));
    settle(100);
}

// a page of charts with no room for them all
void testScroll(ChartWidget *widget)
{
    ChartEngine::ChartView *view = widget->view();
    QWidget *window = view->window();
    const QSize size = window->size();
    const bool lanes = view->charts().lanes(); // which may be lower, so that a few of them fit
    window->setFixedSize(size.width(), 500);
    settle(200);
    const auto under = [&]() { return view->charts().joined() ? view->charts().legendHeight() : 0; }; // it stays where it is
    const double top = view->scene(0)->rect().top() - under(), tall = view->scene(0)->rect().height();
    const QPointF at = view->rect().center();
    // as it comes from the system, since Qt passes only those on to a parent
    QWindowSystemInterface::handleWheelEvent(window->windowHandle(), view->mapTo(window, at), view->mapToGlobal(at), QPoint(), QPoint(0, -120));
    settle(100);
    const double after = view->scene(0)->rect().top() - under();
    if (lanes && 90 * dpiYFactor * view->count() + view->charts().legendHeight() <= view->height()) results.check("lanes that fit are all there, and nothing scrolls", top == 0 && after == 0 && qAbs(view->scene(view->count() - 1)->rect().bottom() - view->height()) <= 1, QString("%1 high of %2, from %3, moved %4, to %5").arg(tall).arg(view->height()).arg(top).arg(after).arg(view->scene(view->count() - 1)->rect().bottom()));
    else {
    results.check("charts that do not fit are no smaller than they may be, and the wheel scrolls them", top == 0 && tall >= (lanes ? 85 : 225) && after < 0, QString("%1 high, moved %2").arg(tall).arg(after));
    results.check("and they are drawn on no more than can be seen", view->height() < tall * view->count(), QString("%1 of %2").arg(view->height()).arg(tall * view->count()));
    }
    window->setFixedSize(size);
    settle(200);
    results.check("until there is room again", view->scene(0)->rect().top() == under());
}

// CHARTING.md 10.5: what charts on an Overview must leave to it, and to each other
void testTiles(GcChartWindow *chart, const QList<Engine> &all)
{
    using namespace ChartEngine;
    ChartSpace *space = chart->findChild<ChartSpace*>();
    EngineMouse mouse(all[0]);
    auto part = [](const Engine *w, double x, double y) { const QRectF r = w->scene()->plot(); return QPointF(r.x() + r.width() * x, r.y() + r.height() * y); };
    auto kind = [](const Engine *w) { return w->scene()->spec().series.value(0).type; };

    const Engine *lines = NULL, *scatter = NULL, *bars = NULL, *other = NULL;
    for (const Engine &each : all) {
        const Engine *w = &each;
        if (kind(w) == SeriesSpec::Scatter) { if (w->scene()->spec().series[0].data->origins().isEmpty()) scatter = w; } // a click on one that has them leaves this view
        else if (kind(w) == SeriesSpec::Bar) bars = w;
        else if (kind(w) == SeriesSpec::Line && !lines) lines = w;
        if (w != lines && !other) other = w;
    }
    if (!lines || !other) { results.check("has the tiles to test", false); return; }
    const int made = Column::created();
    const qint64 sent = RhiRenderer::sampleBytesSent();

    for (const Engine &e : all) for (int i=0; i<9; i++) e.scene()->letGo(); // of what was done to them before
    // a drag that ends over another
    {
        EngineMouse m(*lines), o(*other);
        const QPointF from = m.snap(part(lines, 0.5, 0.5));
        m.move(from);
        m.send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
        for (double x : { 0.55, 0.6, 0.7 }) m.move(part(lines, x, 0.5), true);
        o.move(part(other, 0.5, 0.5), true);
        const QRectF there = lines->scene()->selection().normalized();
        const bool alone = !other->scene()->selecting() && space->state == ChartSpace::NONE;
        o.send(QEvent::MouseButtonRelease, part(other, 0.5, 0.5), Qt::LeftButton, Qt::NoButton);
        o.move(part(other, 0.4, 0.5));
        m.move(part(lines, 0.2, 0.5));
        const QRectF after = lines->scene()->selection().normalized();
        results.check("a drag that crosses into another tile stays with its own chart, which gets the release", there.width() > 50 && alone && qAbs(after.left() - there.left()) < 0.01 && qAbs(after.width() - there.width()) < 0.01);
        m.click(part(lines, 0.01, 0.5));
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        for (int i=0; i<2; i++) QCoreApplication::sendEvent(m.target(), &escape);
        results.check("the tile that was clicked has the keyboard, and escape clears it", !lines->scene()->selecting() && !lines->scene()->pinned());

        const auto press = [&](int key, Qt::KeyboardModifiers with = Qt::NoModifier) { QKeyEvent e(QEvent::KeyPress, key, with); QCoreApplication::sendEvent(m.target(), &e); settle(5); };
        // a line is drawn around the one that is tabbed to
        const auto ringed = [&]() {
            int most = 0;
            ChartEngine::Surface::Frame f = space->frame();
            for (const auto &i : f.overlay) if (const Shape *s = std::get_if<Shape>(&i)) most += s->kind == Shape::Card && s->ring > 0 && s->color == QGuiApplication::palette().color(QPalette::Highlight);
            return most;
        };
        const auto pointed = [&]() { QStringList l; for (const Engine &e : all) if (!e.scene()->readout("").isEmpty()) l << QString::number(quintptr(e.scene())); return l; };
        for (int i=0; i<9; i++) press(Qt::Key_Escape);
        const int top = space->getViewY();
        press(Qt::Key_Tab);
        const bool first = ringed() == 1;
        press(Qt::Key_Right);
        const QString said = space->accessibleDescription();
        int tabs = 1;
        while (ringed() == 1 && tabs < 50) { press(Qt::Key_Tab); if (ringed() == 1) tabs++; }
        results.check("tab goes from chart to chart, and says what each has", first && tabs > 1 && tabs < 50 && !said.isEmpty(), QString("%1: %2").arg(tabs).arg(said));
        for (const Engine &e : all) for (int i=0; i<9; i++) e.scene()->letGo();
        space->setFocus();
        m.move(part(lines, 0.5, 0.5));
        m.click(part(lines, 0.5, 0.5));
        press(Qt::Key_Escape);
        press(Qt::Key_Escape);
        for (int i=0; i<9; i++) press(Qt::Key_Escape);
        const QString front = lines->scene()->inFront()->id;
        press(Qt::Key_Down);
        results.check("and once escape has nothing left the arrows are for the page", lines->scene()->inFront()->id == front);
        // a click beside the charts takes the keys from the one that had them
        m.click(part(lines, 0.5, 0.5));
        lines->scene()->letGo();
        QMouseEvent beside(QEvent::MouseButtonPress, QPointF(2, 2), space->mapToGlobal(QPointF(2, 2)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier), up(QEvent::MouseButtonRelease, QPointF(2, 2), space->mapToGlobal(QPointF(2, 2)), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(space, &beside);
        QCoreApplication::sendEvent(space, &up);
        press(Qt::Key_Right);
        results.check("as they are after a click beside the charts", !lines->scene()->key(Qt::Key_Escape, false).has_value());
        space->scrollTo(top);
        settle(600);
    }

    // a hand is not perfectly still when it clicks
    if (scatter) {
        EngineMouse m(*scatter);
        ChartScene &s = *scatter->scene();
        const QPointF at = m.map(part(scatter, 0.97, 0.03));
        m.sendTo(at, QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        m.sendTo(at, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        m.sendTo(at + QPointF(1, 1), QEvent::MouseMove, Qt::NoButton, Qt::LeftButton);
        const bool still = !s.selecting();
        m.sendTo(at + QPointF(1, 1), QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        results.check("a click that moves by one pixel of the screen is still a click", still && !s.selecting());
        const QPointF point = s.position(s.spec().series[0].id, 1000);
        m.sendTo(m.map(point) + QPointF(0, point.y() > s.plot().center().y() ? -7 : 7), QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        results.check("a point is found within 10 pixels of the screen", s.picked().sample >= 0);
        // the button is let go of where the page does not hear of it
        const QPointF from = m.map(part(scatter, 0.3, 0.3)), to = m.map(part(scatter, 0.6, 0.6));
        m.sendTo(from, QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        m.sendTo(from, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        m.sendTo((from + to) / 2, QEvent::MouseMove, Qt::NoButton, Qt::LeftButton);
        const bool dragged = scatter->tile->charts->pressed();
        m.sendTo(to, QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        const bool ended = !scatter->tile->charts->pressed();
        m.sendTo(to, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        results.check("a drag in a tile ends when the mouse moves with no button down", dragged && ended);
        scatter->tile->charts->deselect();
        while (scatter->scene()->key(Qt::Key_Escape, false)) {}
    }

    // the wheel
    auto scrolled = [&](std::function<void()> what) { const int before = space->getViewY(); what(); settle(600); return space->getViewY() - before; };
    QWidget *window = chart->window();
    const QSize size = window->size();
    window->setFixedSize(size.width(), 600);
    settle(900);
    {
        EngineMouse m(*lines);
        const QPointF at = m.map(part(lines, 0.5, 0.3)), lower = m.map(part(lines, 0.5, 0.3)); // the same place on the screen
        auto turn = [&](QPointF p, int delta) {
            QWheelEvent e(p, m.target()->mapToGlobal(p), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(m.target(), &e);
        };
        const int down = scrolled([&]() { turn(at, -40); });
        const int up = scrolled([&]() { turn(lower, 40); });
        results.check("the wheel over a chart scrolls the page", down > 0 && up == -down, QString("%1 then %2").arg(down).arg(up));
    }
    if (scatter) {
        EngineMouse m(*scatter);
        ChartScene &s = *scatter->scene();
        m.drag(part(scatter, 0.97, 0.03), part(scatter, 0.6, 0.3));
        const double wide = s.selection().normalized().width();
        const int moved = scrolled([&]() { m.wheel(s.selection().center(), 120); });
        const double wider = s.selection().normalized().width();
        results.check("unless it has a selection, which gets larger, by one step", moved == 0 && qAbs(wider / wide - 1.1) < 0.02, QString("x%1, moved %2").arg(wider / wide).arg(moved));
        m.click(part(scatter, 0.02, 0.03));
    }
    window->setFixedSize(size);
    settle(900);

    // every frame while the page zooms, which is a new size for all that is on it
    {
        const double zoom = space->zoom();
        QVector<double> times;
        int sizes = 0;
        for (int i=0; i<21; i++) { const double was = space->zoom(); times << busy(window, [&]() { space->setZoom(zoom * (1 - 0.005 * (i + 1))); }); sizes += space->zoom() < was; settle(1); }
        std::sort(times.begin(), times.end());
        space->setZoom(zoom);
        settle(100);
        results.check("the page can be zoomed", sizes == 21 && space->zoom() == zoom, QString("%1 ms a frame, with %2 charts").arg(times[10], 0, 'f', 1).arg(all.count()));
    }

    // moving and resizing tiles
    {
        ChartSpaceItem *tile = lines->tile;
        auto on = [&](double x, double y) { return space->toView(tile->geometry().topLeft() + QPointF(x, y)); };
        const int deep = tile->deep;
        const double height = tile->chartsAt.height();
        const QPointF edge = on(tile->geometry().width() / 2, tile->geometry().height() - 8), down = edge + QPointF(0, 5.5 * ROWHEIGHT * space->zoom());
        mouse.sendTo(edge, QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        mouse.sendTo(edge, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        for (double at : { 0.5, 1.0 }) mouse.sendTo(edge + (down - edge) * at, QEvent::MouseMove, Qt::NoButton, Qt::LeftButton);
        mouse.sendTo(down, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        settle(900);
        results.check("dragging the bottom of a tile makes it and its chart taller", tile->deep > deep && tile->chartsAt.height() == height + (tile->deep - deep) * ROWHEIGHT, QString("%1 rows, then %2").arg(deep).arg(tile->deep));
        tile->deep = deep;
        space->updateGeometry();
        space->updateView();
        settle(900);

        const QPointF title = on(300, 60), away = title + QPointF(150, 80);
        mouse.sendTo(title, QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        mouse.sendTo(title, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        mouse.sendTo(away, QEvent::MouseMove, Qt::NoButton, Qt::LeftButton, 50);
        const bool dragging = space->state == ChartSpace::DRAG && tile->chartsShown;
        mouse.sendTo(away, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        settle(900);
        results.check("dragging its title moves the tile, and the chart stays on it", dragging && space->state == ChartSpace::NONE && tile->chartsShown);
    }

    // a press that a chart has no use for
    if (bars) {
        EngineMouse m(*bars);
        m.click(part(bars, 0.5, 0.5));
        results.check("a click on bars starts nothing", space->state == ChartSpace::NONE);
    }
    results.check("all without copying a sample, or sending one to the GPU again", Column::created() == made && RhiRenderer::sampleBytesSent() == sent,
                  QString("%1 columns, %2 bytes").arg(Column::created() - made).arg(RhiRenderer::sampleBytesSent() - sent));
}

// one that is not in view waits until it is
void testUnseen(GcChartWindow *chart, const QList<Engine> &all)
{
    ChartSpace *space = all.first().space;
    QWidget *window = chart->window();
    const QSize size = window->size();
    window->setFixedSize(size.width(), 600);
    auto taller = [&](int by) { for (const Engine &e : all) e.tile->deep += by; space->updateGeometry(); space->updateView(); settle(900); };
    taller(20);
    const Engine *last = NULL;
    for (const Engine &e : all) { // not one that is the same for every ride
        const auto type = e.scene()->spec().series.value(0).type;
        if (!space->inView(e.tile) && (type == ChartEngine::SeriesSpec::Line || type == ChartEngine::SeriesSpec::Scatter)) last = &e;
    }
    RideItem *ride = space->currentRideItem, *another = NULL;
    if (last && ride) {
        auto data = [&]() { return last->scene()->spec().series[0].data; };
        foreach (RideItem *item, space->context->athlete->rideCache->rides()) if (item->fileName.startsWith("2026_12_21_09_00_00")) another = item;
        const auto before = data();
        chart->setProperty("ride", QVariant::fromValue<RideItem*>(another));
        settle(300);
        const bool waits = data() == before;
        space->scrollTo(int(last->tile->geometry().top()) - SPACING);
        settle(900);
        results.check("a tile that can't be seen is not computed until it is scrolled to", waits && data() != before, last->scene()->spec().series[0].name);
        space->scrollTo(0);
        settle(600);
        chart->setProperty("ride", QVariant::fromValue<RideItem*>(ride));
        settle(300);
    }
    taller(-20);
    window->setFixedSize(size);
    settle(900);
}

// false if it is not drawn by the engine
bool testEngine(QString name, GcChartWindow *chart, Context *context)
{
    settle(500);
    seeAll(chart);
    const QList<Engine> all = engines(chart);
    const bool overview = !all.isEmpty() && all.first().tile;
    const Engine *rides = NULL;
    for (const Engine &engine : all) {
        UserChart *user = NULL;
        for (QWidget *w = engine.widget; w && !user; w = w->parentWidget()) user = qobject_cast<UserChart*>(w);
        const QString title = engine.scene()->spec().series.value(0).id;
        if (title == "Rides" && all.count() > 1) { rides = &engine; continue; } // last, as it goes to another view
        results.chart = name + (overview ? " tile " + title : QString(" engine"));
        results.check("the GPU draws it", engine.gpu() && engine.frames() > 0);
        if (overview) { engine.space->scrollTo(int(engine.tile->geometry().top()) - SPACING); settle(500); }
        for (int i=0; i<engine.count(); i++) testScene(title, engine, *engine.scene(i), context, chart->window());
        if (overview) continue;
        if (engine.count() > 1) testScroll(engine.widget);
        if (title == "Rides") continue;
        testSvg(chart);
    }
    if (!overview) return !all.isEmpty(); // and they may have been replaced by now
    all.first().space->scrollTo(0);
    settle(500);
    results.chart = name + " page";
    testTiles(chart, all);
    testUnseen(chart, all);
    testSvg(chart);
    if (rides) {
        results.chart = name + " tile Rides";
        rides->space->scrollTo(int(rides->tile->geometry().top()) - SPACING);
        settle(500);
        testScene("Rides", *rides, *rides->scene(), context, chart->window());
        // back for the charts after this one
        if (!rides->space->isVisible()) mainwindows.first()->selectTrends();
        settle(300);
    }
    return true;
}

}
#endif
