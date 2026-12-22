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
#include "GenericPlot.h"
#include "WorkoutWizard.h"

#include <qpa/qwindowsysteminterface.h>

namespace {

struct EngineMouse
{
    ChartEngine::ChartView *view;
    void send(QEvent::Type type, QPointF p, Qt::MouseButton button, Qt::MouseButtons buttons, int wait = 5)
    {
        QMouseEvent e(type, p, view->mapToGlobal(p), button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(view, &e);
        settle(wait);
    }
    void move(QPointF p, bool held = false) { send(QEvent::MouseMove, p, Qt::NoButton, held ? Qt::LeftButton : Qt::NoButton); }
    void click(QPointF p) { move(p); send(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton); send(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton); }
    void drag(QPointF from, QPointF to)
    {
        move(from);
        send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
        for (int i=1; i<=5; i++) move(from + (to-from) * i / 5, true);
        send(QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    }
    void twice(QPointF p) { send(QEvent::MouseButtonDblClick, p, Qt::LeftButton, Qt::LeftButton); send(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton, 400); }
    void leave() { QEvent e(QEvent::Leave); QCoreApplication::sendEvent(view, &e); settle(5); }
    void wheel(QPointF p, int delta)
    {
        QWheelEvent e(p, view->mapToGlobal(p), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(view, &e);
        settle(5);
    }
};

void testScene(QString name, ChartEngine::ChartView *view, ChartEngine::ChartScene &s, Context *context)
{
    using namespace ChartEngine;
    EngineMouse mouse { view };
    const QRectF plot = s.plot();
    auto at = [&](double x, double y) { return QPointF(plot.x() + plot.width() * x, plot.y() + plot.height() * y); };
    auto values = [&]() { int n = 0; for (const SeriesSpec &c : s.spec().series) n += !s.readout(c.id).isEmpty(); return n; };
    const int all = int(s.spec().series.size());
    const SeriesSpec first = s.spec().series[0];

    if (first.type == SeriesSpec::Bar || first.type == SeriesSpec::Pie) {
        const bool pie = first.type == SeriesSpec::Pie;
        mouse.move(pie ? s.position(first.id, 1) : QPointF(s.position(first.id, 1).x(), at(0, 0.5).y()));
        results.check(pie ? "hover shows the value of a slice" : "hover shows every bar in the category",
                      values() == all && s.readout(first.id).toDouble() == (*first.data->column(first.y))[1], QString("%1 values").arg(values()));
        mouse.leave();
        results.check("the legend clears when the pointer moves off", values() == 0);
        if (!pie) {
            mouse.click(s.legendRect(first.id).center());
            settle(400);
            const bool hid = s.hidden(first.id) && s.opacity(first.id) == 0;
            mouse.click(s.legendRect(first.id).center());
            settle(400);
            results.check("click a legend entry to hide a series, and again to show it", hid && s.opacity(first.id) == 1);
        }
        return;
    }

    if (name.endsWith("Rides")) {
        const int sample = first.data->column(0)->count() / 3;
        const double x = (*first.data->column(first.x))[sample], y = (*first.data->column(first.y))[sample];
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
    if (scatter) {
        const QPointF pointed = s.position(first.id, first.data->column(0)->count() / 2) + QPointF(3,-2); // upwards, as it may be on the bottom edge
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
        mouse.move(at(0.97, 0.03));
        results.check("away from any point, the legend is empty", values() == 0);
    } else {
        mouse.move(at(0.5, 0.5));
        bool right = true;
        for (const SeriesSpec &c : s.spec().series) {
            const Column &xs = *c.data->column(c.x), &ys = *c.data->column(c.y);
            auto away = [&](int i) { return qAbs(s.position(c.id, i).x() - at(0.5, 0).x()); };
            double least = 1e99;
            for (int i=0; i<xs.count(); i++) least = qMin(least, away(i));
            bool one = false; // of those that are as near, when the pointer is half way between two
            for (int i=0; i<xs.count(); i++) one |= away(i) < least + 0.01 && qAbs(s.readout(c.id).toDouble() - ys[i]) <= 0.006; // it is rounded
            right &= one;
        }
        results.check("hover shows the nearest value of each series", right && values() == all, QString("%1 of %2 values").arg(values()).arg(all));
    }

    // the pointer's value is on every axis
    mouse.move(at(0.5, 0.31));
    DrawList over;
    s.drawOverlay(over);
    int axes = 0, written = 0;
    for (const AxisSpec &a : s.spec().axes) {
        if (!a.vertical) continue;
        axes++;
        bool found = false;
        for (const auto &i : over) if (auto t = std::get_if<Text>(&i)) if (s.axisRect(a.id).adjusted(-1,-1,1,1).contains(t->at) && qAbs(t->at.y() - at(0, 0.31).y()) < 1) found = true;
        written += found;
    }
    results.check("the pointer's value is on every y axis", axes && written == axes, QString("%1 of %2").arg(written).arg(axes));

    bool isolated = true;
    for (const AxisSpec &a : s.spec().axes) {
        if (!a.vertical) continue;
        mouse.move(s.axisRect(a.id).center());
        settle(400);
        for (const SeriesSpec &c : s.spec().series) if (s.opacity(c.id) != (c.yaxis == a.id ? 1 : 0)) isolated = false;
        mouse.move(at(0.5, 0.5));
        settle(400);
        for (const SeriesSpec &c : s.spec().series) if (s.opacity(c.id) != 1) isolated = false;
    }
    results.check("hover over an axis shows only its series, until the pointer leaves", isolated, QString("%1 axes").arg(axes));

    mouse.click(s.legendRect(first.id).center());
    settle(400);
    const bool hid = s.hidden(first.id) && s.opacity(first.id) == 0;
    mouse.click(s.legendRect(first.id).center());
    settle(400);
    results.check("click a legend entry to hide a series, and again to show it", hid && s.opacity(first.id) == 1, first.id);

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
    const QPointF grip = before.center(), by(-plot.width() * 0.05, 0);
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
    mouse.click(scatter ? at(0.01, 0.02) : at(0.9, 0.5));
    results.check("click without dragging clears the selection", !s.selecting());

    // all of that without copying a sample, or sending one to the GPU a second time
    const qint64 sent = RhiRenderer::sampleBytesSent();
    mouse.move(at(0.2, 0.4)); mouse.move(at(0.7, 0.6));
    mouse.drag(from, to);
    mouse.click(scatter ? at(0.01, 0.02) : at(0.9, 0.5));
    const QSize size = view->window()->size();
    view->window()->setFixedSize(size - QSize(40, 40));
    settle(100);
    view->window()->setFixedSize(size);
    settle(100);
    results.check("no samples are copied, or sent to the GPU again", Column::created() == made && RhiRenderer::sampleBytesSent() == sent,
                  QString("%1 columns, %2 bytes").arg(Column::created() - made).arg(RhiRenderer::sampleBytesSent() - sent));
    mouse.leave();
    settle(400);
    const int frames = view->frames();
    settle(300);
    results.check("nothing is drawn while nothing changes", view->frames() == frames);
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
    settle(100);
}

// a page of charts with no room for them all
void testScroll(ChartWidget *widget)
{
    ChartEngine::ChartView *view = widget->view();
    QWidget *window = view->window();
    const QSize size = window->size();
    window->setFixedSize(size.width(), 500);
    settle(200);
    const double top = view->scene(0)->rect().top(), tall = view->scene(0)->rect().height();
    const QPointF at = view->rect().center();
    // as it comes from the system, since Qt passes only those on to a parent
    QWindowSystemInterface::handleWheelEvent(window->windowHandle(), view->mapTo(window, at), view->mapToGlobal(at), QPoint(), QPoint(0, -120));
    settle(100);
    const double after = view->scene(0)->rect().top();
    results.check("charts that do not fit are no smaller than they may be, and the wheel scrolls them", top == 0 && tall >= 225 && after < 0, QString("%1 high, moved %2").arg(tall).arg(after));
    results.check("and they are drawn on no more than can be seen", view->height() < tall * view->count(), QString("%1 of %2").arg(view->height()).arg(tall * view->count()));
    window->setFixedSize(size);
    settle(200);
    results.check("until there is room again", view->scene(0)->rect().top() == 0);
}

// with (old) in its sub-title it is drawn by QtCharts, at once, and without it by the engine again
void testSwitch(GcChartWindow *chart)
{
    UserChart *user = chart->findChild<UserChart*>();
    QLineEdit *title = NULL;
    if (user) foreach (QFormLayout *form, user->settingsTool()->findChildren<QFormLayout*>())
        foreach (QLineEdit *edit, user->settingsTool()->findChildren<QLineEdit*>())
            if (QLabel *label = qobject_cast<QLabel*>(form->labelForField(edit))) if (label->text() == "Sub-title") title = edit;
    if (!title) return; // a script sets it
    auto drawn = [&]() { int n = 0; foreach (GenericPlot *plot, chart->findChildren<GenericPlot*>()) n += plot->isVisible(); return n; };
    auto engine = [&]() { int n = 0; foreach (ChartWidget *widget, chart->findChildren<ChartWidget*>()) n += widget->isVisible() && widget->view()->frames() > 0; return n; };
    const QString was = title->text();
    title->setText(was + " (old)");
    settle(500);
    const int plots = drawn(), engines = engine();
    title->setText(was);
    settle(500);
    results.check("(old) in its sub-title has QtCharts draw it at once, and taking that out the engine", plots > 0 && engines == 0 && drawn() == 0 && engine() == 1,
                  QString("%1 plots and %2 engines, then %3 and %4").arg(plots).arg(engines).arg(drawn()).arg(engine()));
}

// false if it is not drawn by the engine
bool testEngine(QString name, GcChartWindow *chart, Context *context)
{
    settle(500);
    bool any = false;
    foreach (ChartWidget *widget, chart->findChildren<ChartWidget*>()) {
        if (!widget->isVisible()) continue;
        any = true;
        results.chart = name + " engine";
        results.check("the GPU draws it", widget->view()->renderer() == ChartEngine::ChartView::Gpu && widget->view()->frames() > 0);
        for (int i=0; i<widget->view()->count(); i++) testScene(name, widget->view(), *widget->view()->scene(i), context);
        if (widget->view()->count() > 1) testScroll(widget);
        if (!name.endsWith("Rides")) testSvg(chart); // which has gone to another view
    }
    if (any && !name.endsWith("Rides")) testSwitch(chart);
    return any;
}

}
#endif
