// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_tiles_h
#define GC_baseline_tiles_h

// The tiles of an Overview that are not User Charts: what each of them holds, for
// comparing whatever draws it, and how they answer the mouse. They are painted by
// hand, so there is no chart to ask. Included by baseline.cpp.
//
// Nothing here knows where a tile puts things. It moves the mouse over the tile until
// something answers, so that it stays true when tiles are laid out in another way.

#include "Overview.h"
#include "OverviewItems.h"
#include "UserChartOverviewItem.h"
#include "MetricOverrideDialog.h"
#include "IntervalItem.h"
#include "AthleteView.h"

// what QtTest uses for its mouse, which is not linked here
Q_GUI_EXPORT extern void qt_handleMouseEvent(QWindow *window, const QPointF &local, const QPointF &global, Qt::MouseButtons state, Qt::MouseButton button, QEvent::Type type, Qt::KeyboardModifiers mods, int timestamp);


READER(SparkPoints, QList<QPointF> Sparkline::*, &Sparkline::points)
READER(SparkMin, double Sparkline::*, &Sparkline::min)
READER(SparkMax, double Sparkline::*, &Sparkline::max)
READER(BubblePoints, QList<BPointF> BubbleViz::*, &BubbleViz::points)
READER(BubbleMinX, double BubbleViz::*, &BubbleViz::minx)
READER(BubbleMaxX, double BubbleViz::*, &BubbleViz::maxx)
READER(BubbleMinY, double BubbleViz::*, &BubbleViz::miny)
READER(BubbleMaxY, double BubbleViz::*, &BubbleViz::maxy)
READER(RatingValue, QString RPErating::*, &RPErating::value)
READER(RatingText, QString RPErating::*, &RPErating::description)
READER(RouteTracks, QVector<Routeline::Track> Routeline::*, &Routeline::tracks)
READER(BarStart, double ProgressBar::*, &ProgressBar::start)
READER(BarStop, double ProgressBar::*, &ProgressBar::stop)
READER(CardBackup, Button *AthleteCard::*, &AthleteCard::backupButton)
READER(CardUnsaved, Button *AthleteCard::*, &AthleteCard::saveAllUnsavedRidesButton)

namespace {

using namespace ChartEngine;

//
// What they hold
//
void dump(QTextStream &s, Sparkline *line)
{
    if (!line) return;
    s << "  line " << num(line->*get(SparkMin())) << " to " << num(line->*get(SparkMax())) << "\n";
    foreach (QPointF p, line->*get(SparkPoints())) s << "   " << pt(p) << "\n";
}

bool isPie(ChartSpaceItem *item)
{
    return item->charts->count() && item->charts->scene()->spec().series.count() && item->charts->scene()->spec().series[0].type == SeriesSpec::Pie;
}

// what a User Chart has in it. All of the values when there are few, as in one of zones or a donut
QStringList valuesOf(const ChartScene *scene, const SeriesSpec &series)
{
    const auto column = series.data->column(series.y);
    if (series.type != SeriesSpec::Pie && (series.type != SeriesSpec::Bar || column->count() > 20)) return { series.name + QString::number(column->count()) + num(column->highest()) };
    // when comparing, a slice that only others have is 0 of a donut, and missing from bars
    QStringList says;
    for (int i=0; i<column->count(); i++) if (!std::isnan((*column)[i]) && (series.type != SeriesSpec::Pie || (*column)[i] != 0)) says << (series.type == SeriesSpec::Pie ? series.data->keys().value(i) : scene->spec().axes.value(0).categories.value(i)) + " " + num((*column)[i]);
    return says;
}

void dumpTiles(QTextStream &s, ChartSpace *space)
{
    const bool activity = space->scope & OverviewScope::ANALYSIS;
    s << "columns";
    foreach (int width, space->columnWidths()) s << " " << width;
    s << "\n";
    foreach (ChartSpaceItem *item, space->allItems()) {
        s << "tile " << item->type << " \"" << item->name << "\" column " << item->column << " order " << item->order << " span " << item->span << " deep " << item->deep << "\n";
        // up and rank are only set when there is something to compare with
        auto trend = [&](bool range, bool up, QString value, QString upper, QString lower, QString mean) {
            s << " value \"" << value << "\"";
            if (range) s << " upper \"" << upper << "\" lower \"" << lower << "\" mean \"" << mean << "\"" << (up ? " up" : " down");
            s << "\n";
        };
        switch (item->type) {
        case OverviewItemType::RPE: {
            auto t = static_cast<RPEOverviewItem*>(item);
            trend(t->showrange, t->up, t->value, t->upper, t->lower, t->mean);
            s << "  rating \"" << t->rperating->*get(RatingValue()) << "\" " << t->rperating->*get(RatingText()) << "\n";
            dump(s, t->sparkline);
            break;
        }
        case OverviewItemType::METRIC: {
            auto t = static_cast<MetricOverviewItem*>(item);
            trend(t->showrange, t->up, t->value, t->upper, t->lower, t->mean);
            s << "  units \"" << t->units << "\"";
            if (activity && t->metric && !t->metric->isDate()) s << " rank " << t->rank << " \"" << t->beststring << "\"";
            s << "\n";
            dump(s, t->sparkline);
            break;
        }
        case OverviewItemType::META: {
            auto t = static_cast<MetaOverviewItem*>(item);
            trend(t->sparkline && t->showrange, t->up, t->value, t->upper, t->lower, t->mean);
            dump(s, t->sparkline);
            break;
        }
        case OverviewItemType::USERCHART:
            for (int c=0; c<item->charts->count(); c++) foreach (const SeriesSpec &series, item->charts->scene(c)->spec().series) foreach (const QString &v, valuesOf(item->charts->scene(c), series)) s << "  " << v << "\n";
            break;
        case OverviewItemType::PMC: {
            auto t = static_cast<PMCOverviewItem*>(item);
            s << "  " << num(t->sts) << " " << num(t->lts) << " " << num(t->sb) << " " << num(t->rr) << " " << num(t->stress) << "\n";
            break;
        }
        case OverviewItemType::KPI: {
            auto t = static_cast<KPIOverviewItem*>(item);
            s << "  value \"" << t->value << "\" units \"" << t->units << "\" bar " << num(t->progressbar->getCurrentValue())
              << " of " << num(t->progressbar->*get(BarStart())) << " to " << num(t->progressbar->*get(BarStop())) << "\n";
            break;
        }
        case OverviewItemType::TOPN:
            foreach (const topnentry &e, static_cast<TopNOverviewItem*>(item)->ranked)
                s << "  " << e.date.toString(Qt::ISODate) << " " << num(e.v) << " \"" << e.value << "\" " << e.color.name() << "\n";
            break;
        case OverviewItemType::DATATABLE: {
            auto t = static_cast<DataOverviewItem*>(item);
            s << "  sorted " << t->lastsort << " " << int(t->lastorder) << (t->multirow ? " rows" : "") << "\n";
            foreach (QString v, t->names) s << "  name \"" << v << "\"\n";
            foreach (QString v, t->units) s << "  unit \"" << v << "\"\n";
            foreach (QString v, t->values) s << "  value \"" << v << "\"\n";
            foreach (QString v, t->files) s << "  file \"" << v << "\"\n";
            foreach (QString v, t->intervals) s << "  interval \"" << v << "\"\n";
            foreach (double v, t->heat) s << "  heat " << num(v) << "\n";
            break;
        }
        case OverviewItemType::ROUTE: {
            // as parts of how wide it is
            foreach (const Routeline::Track &t, static_cast<RouteOverviewItem*>(item)->routeline->*get(RouteTracks()))
                for (int i=0; i<t.x->count(); i++) s << "  " << pt(QPointF((*t.x)[i] - t.bounds.left(), (*t.y)[i] - t.bounds.top()) / t.bounds.width()) << "\n";
            break;
        }
        case OverviewItemType::INTERVAL:
        case OverviewItemType::ACTIVITIES: {
            BubbleViz *b = static_cast<IntervalOverviewItem*>(item)->bubble;
            s << "  x " << num(b->*get(BubbleMinX())) << " " << num(b->*get(BubbleMaxX())) << " y " << num(b->*get(BubbleMinY())) << " " << num(b->*get(BubbleMaxY())) << "\n";
            foreach (const BPointF &p, b->*get(BubblePoints()))
                s << "  " << num(p.x) << " " << num(p.y) << " " << num(p.z) << " " << p.fill.name() << " \"" << p.label << "\"\n";
            break;
        }
        }
    }
}

//
// How they answer the mouse
//
// The only part that knows what the page is made of
struct TileMouse
{
    ChartSpace *space;
    explicit TileMouse(ChartSpace *space) : space(space) {}

    QWidget *target() const { return space; }
    QRectF rect(ChartSpaceItem *tile) const { return space->toView(tile->geometry()); }
    // a part of a tile, from 0 to 1 each way
    QPointF at(ChartSpaceItem *tile, double x, double y) const { const QRectF r = rect(tile); return r.topLeft() + QPointF(r.width() * x, r.height() * y); }

    // bring it into view, whole or as much as there is room for
    void show(ChartSpaceItem *tile)
    {
        space->scrollTo(int(tile->geometry().top()) - SPACING);
        settle(500);
    }
    void send(QEvent::Type type, QPointF p, Qt::MouseButton button = Qt::NoButton, Qt::MouseButtons buttons = Qt::NoButton, int wait = 2)
    {
        const QPointF global = target()->mapToGlobal(p);
        pointer = global.toPoint();
        QMouseEvent e(type, p, global, button, buttons, Qt::NoModifier);
        QCoreApplication::sendEvent(target(), &e);
        for (int i=0; i<3; i++) QCoreApplication::sendPostedEvents();
        QEvent paint(QEvent::UpdateRequest);
        QCoreApplication::sendEvent(target()->window(), &paint);
        settle(wait);
    }
    void move(QPointF p, bool held = false) { send(QEvent::MouseMove, p, Qt::NoButton, held ? Qt::LeftButton : Qt::NoButton); }
    void press(QPointF p) { send(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton); }
    void release(QPointF p) { send(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton); }
    void click(QPointF p) { move(p); press(p); release(p); }
    // before anything has been painted
    void quickClick(QPointF p)
    {
        const QPointF global = target()->mapToGlobal(p);
        pointer = global.toPoint();
        for (auto type : { QEvent::MouseMove, QEvent::MouseButtonPress, QEvent::MouseButtonRelease }) {
            QMouseEvent e(type, p, global, type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(target(), &e);
        }
        settle(50);
    }
    void drag(QPointF from, QPointF to)
    {
        move(from);
        press(from);
        for (int i=1; i<=8; i++) move(from + (to - from) * i / 8, true);
        release(to);
        settle(900);
    }
    void wheel(QPointF p, int delta, int wait = 400)
    {
        QWheelEvent e(p, target()->mapToGlobal(p), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(target(), &e);
        settle(wait);
    }
    void leave() { move(QPointF(1, 1)); }

    // the first place on a tile where something answers a move of the mouse, or null
    QPointF find(ChartSpaceItem *tile, std::function<bool()> answers, double top = 0.12, double step = 0.02)
    {
        for (double y=top; y<0.97; y+=step) for (double x=0.03; x<0.97; x+=step) {
            const QPointF p = at(tile, x, y);
            move(p);
            if (answers()) return p;
        }
        return QPointF();
    }
};

ChartSpaceItem *tileOf(ChartSpace *space, int type, std::function<bool(ChartSpaceItem*)> which = [](ChartSpaceItem*) { return true; })
{
    foreach (ChartSpaceItem *item, space->allItems()) if (item->type == type && which(item)) return item;
    return NULL;
}

// How long a move of the mouse takes over each kind of tile that answers it, wherever it is on
// the page. The middle one of 40 places on it, and the slowest but one
void timeTiles(QTextStream &index, QString name, MainWindow *window, ChartSpace *space)
{
    TileMouse mouse(space);
    for (auto kind : { qMakePair(int(OverviewItemType::DATATABLE), "table"), qMakePair(int(OverviewItemType::TOPN), "bests"), qMakePair(int(OverviewItemType::INTERVAL), "intervals"),
                       qMakePair(int(OverviewItemType::ACTIVITIES), "activities"), qMakePair(int(OverviewItemType::RPE), "rating"), qMakePair(int(OverviewItemType::USERCHART), "donut"),
                       qMakePair(int(OverviewItemType::METRIC), "metric") }) {
        ChartSpaceItem *tile = tileOf(space, kind.first, [&](ChartSpaceItem *i) { return kind.first == OverviewItemType::USERCHART ? isPie(i) : kind.first != OverviewItemType::DATATABLE || static_cast<DataOverviewItem*>(i)->multirow; });
        if (!tile) continue;
        mouse.show(tile);
        mouse.move(mouse.at(tile, 0.1, 0.2));
        settle(500); // for its buttons to fade in
        QVector<double> times;
        for (int i=0; i<41; i++) {
            const QPointF p = mouse.at(tile, 0.1 + 0.8 * ((i * 7) % 41) / 41.0, 0.2 + 0.7 * i / 41.0);
            const double ms = busy(window, [&]() {
                pointer = mouse.target()->mapToGlobal(p).toPoint();
                QMouseEvent e(QEvent::MouseMove, p, mouse.target()->mapToGlobal(p), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                QCoreApplication::sendEvent(mouse.target(), &e);
            });
            if (i) times << ms;
            settle(1);
        }
        std::sort(times.begin(), times.end());
        index << name << "\ttile\t" << kind.second << "\t-\t-\t" << QString::number(times[times.count()/2], 'f', 2) << "\t-\tslowest " << QString::number(times[times.count()-2], 'f', 2) << "\n";
        mouse.leave();
    }
    space->scrollTo(0);
    settle(500);

    // One step of moving a tile and of changing its size, which paints it again. For the largest that can be seen
    ChartSpaceItem *big = NULL;
    foreach (ChartSpaceItem *item, space->allItems())
        if (space->seen().contains(item->geometry()) && (!big || item->geometry().width() * item->geometry().height() > big->geometry().width() * big->geometry().height())) big = item;
    if (big) for (bool size : { false, true }) {
        const QPointF from = size ? mouse.rect(big).bottomRight() - QPointF(2, 2) : mouse.at(big, 0.3, 0) + QPointF(0, 8);
        mouse.move(from);
        mouse.press(from);
        QVector<double> times;
        for (int i=1; i<=40; i++) {
            const QPointF p = from + QPointF(i * 3, i * 2) * (size ? -1 : 1);
            const double ms = busy(window, [&]() { mouse.send(QEvent::MouseMove, p, Qt::NoButton, Qt::LeftButton, 0); });
            if (i > 3) times << ms;
        }
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(space, &escape);
        mouse.release(from);
        settle(500);
        std::sort(times.begin(), times.end());
        index << name << "\ttile\t" << (size ? "resize " : "drag ") << big->name << "\t-\t-\t" << QString::number(times[times.count()/2], 'f', 2) << "\t-\tslowest " << QString::number(times[times.count()-2], 'f', 2) << "\n";
    }

    // a frame while things move: every tile fading, the largest growing with those below going down, and a column's width dragged
    auto row = [&](QString what, QVector<double> times) {
        std::sort(times.begin(), times.end());
        index << name << "\ttile\t" << what << "\t-\t-\t" << QString::number(times[times.count()/2], 'f', 2) << "\t-\tslowest " << QString::number(times.last(), 'f', 2) << "\n";
    };
    auto during = [&](QString what, std::function<void()> start) {
        QVector<double> times;
        for (int go=0; go<3; go++) {
            start();
            settle(20);
            for (int i=0; i<8; i++) { times << busy(window, [&]() { space->redraw(); }); settle(12); }
            settle(600);
        }
        row(what, times);
    };
    during("fade all", [&]() { foreach (ChartSpaceItem *item, space->allItems()) item->fade(); });
    if (big) {
        const int deep = big->deep;
        during("grow", [&]() { big->deep = big->deep == deep ? deep + 6 : deep; space->updateGeometry(); space->updateView(); });
        big->deep = deep;
        space->updateGeometry();
        space->updateView();
        settle(900);
        ChartSpaceItem *left = big;
        foreach (ChartSpaceItem *item, space->allItems()) if (item->column == 0 && item->span == 1 && item->geometry().top() < 2 * SPACING) left = item;
        const QPointF gap(mouse.rect(left).right() + SPACING * 0.7 * space->zoom(), mouse.rect(left).center().y());
        mouse.move(gap);
        mouse.press(gap);
        QVector<double> times;
        for (int i=1; i<=30; i++) {
            const double ms = busy(window, [&]() { mouse.send(QEvent::MouseMove, gap + QPointF(i * 3, 0), Qt::NoButton, Qt::LeftButton, 0); });
            if (i > 3) times << ms;
        }
        const bool changed = space->state == ChartSpace::DIVIDER;
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(space, &escape);
        mouse.release(gap);
        settle(500);
        row(changed ? "divider" : "divider, which was missed", times);
    }
    index.flush();
}

void testPage(QString name, GcChartWindow *chart, Context *context)
{
    ChartSpace *space = chart->findChild<ChartSpace*>();
    results.chart = name;
    if (!space) { results.check("has a page", false); return; }
    settle(1500); // for things to stop moving
    TileMouse mouse(space);

    // which ride was last chosen by clicking on something, without going to it
    QStringList went;
    auto follow = QObject::connect(context, &Context::rideSelected, context, [&](RideItem *item) { went << (item ? item->fileName : "none"); });
    // as before Activities has been opened, when to select an activity is not enough to go to it
    AthleteTab *tab = static_cast<MainWindow*>(chart->window())->athleteTab();
    tab->setNoSwitch(true);
    bool left = true; // did each click go there
    // going to an activity from Trends leaves the page that is being tested
    auto back = [&]() {
        left &= !space->isVisible();
        if (space->isVisible()) return;
        static_cast<MainWindow*>(chart->window())->selectTrends();
        settle(300);
    };
    // asking for the settings of a tile opens a dialog that waits for an answer
    ChartSpaceItem *asked = NULL;
    QObject::disconnect(space, SIGNAL(itemConfigRequested(ChartSpaceItem*,QPoint)), chart, NULL);
    auto asking = QObject::connect(space, &ChartSpace::itemConfigRequested, space, [&](ChartSpaceItem *item, QPoint) { asked = item; });

    if (auto rpe = static_cast<RPEOverviewItem*>(tileOf(space, OverviewItemType::RPE))) {
        mouse.show(rpe);
        const QString before = rpe->value;
        QStringList seen;
        QPointF on = mouse.find(rpe, [&]() { return rpe->value != before; });
        // that is its very edge, so go to the middle of it
        double last = on.y();
        for (double y=on.y(); y<mouse.rect(rpe).bottom(); y+=2) { mouse.leave(); mouse.move(QPointF(on.x(), y)); mouse.move(QPointF(on.x() + 1, y)); if (rpe->value == before) break; last = y; }
        on.setY((on.y() + last) / 2);
        mouse.leave();
        for (double x=0.03; x<0.97; x+=0.01) { mouse.move(QPointF(mouse.at(rpe, x, 0).x(), on.y())); if (!seen.contains(rpe->value)) seen << rpe->value; }
        bool ten = true;
        for (int i=0; i<=10; i++) ten &= seen.contains(QString::number(i));
        results.check("the mouse chooses a rating, from 0 to 10", !on.isNull() && ten, seen.join(" "));
        mouse.leave();
        results.check("which is put back when it leaves", rpe->value == before, rpe->value);
        RideItem *ride = space->currentRideItem;
        const QString was = ride->getText("RPE", "");
        mouse.move(on);
        const QString chosen = rpe->value;
        mouse.press(on);
        mouse.release(on);
        mouse.leave();
        results.check("a click keeps it, and does not move the tile", chosen != before && ride->getText("RPE", "") == chosen && space->state == ChartSpace::NONE,
                      QString("chose %1 over %2, saved %3, state %4").arg(chosen, before, ride->getText("RPE", "")).arg(int(space->state)));
        ride->ride()->setTag("RPE", was);
        ride->setDirty(false);
        rpe->setData(ride);
    }

    if (auto donut = tileOf(space, OverviewItemType::USERCHART, isPie)) {
        mouse.show(donut);
        const ChartScene *scene = donut->charts->scene();
        const auto over = [&]() { return scene->picked().sample; };
        const QPointF on = mouse.find(donut, [&]() { return over() >= 0; });
        const QImage with = space->grab(mouse.rect(donut).toRect()).toImage();
        const int slice = over();
        mouse.leave();
        settle(200);
        const QImage without = space->grab(mouse.rect(donut).toRect()).toImage();
        // in the hole, which is empty otherwise
        const QPoint hole = with.rect().center() + QPoint(0, with.height()/12);
        int drawn = 0;
        for (int x=-with.width()/12; x<with.width()/12; x++) for (int y=-with.height()/12; y<with.height()/12; y++) drawn += with.pixel(hole + QPoint(x, y)) != without.pixel(hole + QPoint(x, y));
        results.check("the mouse over a slice says how much it is", !on.isNull() && slice >= 0 && drawn > 20, QString("slice %1, %2 pixels").arg(slice).arg(drawn));
        results.check("until it leaves", over() < 0, QString::number(over()));
    } else if (space->scope & OverviewScope::TRENDS) results.check("there is a donut", false);

    if (auto table = static_cast<DataOverviewItem*>(tileOf(space, OverviewItemType::DATATABLE, [](ChartSpaceItem *i) { return static_cast<DataOverviewItem*>(i)->multirow; }))) {
        mouse.show(table);
        const int rows = table->values.count() / table->names.count();
        // a click on each heading, wherever they are
        QSet<int> sorted;
        QPointF heading;
        for (double y=0.1; y<0.4 && sorted.count() < table->names.count(); y+=0.02) for (double x=0.03; x<0.97; x+=0.02) {
            const int before = table->lastsort;
            table->lastsort = -1;
            mouse.click(mouse.at(table, x, y));
            back(); // if that was a row
            if (table->lastsort == -1) { table->lastsort = before; continue; }
            sorted << table->lastsort;
            heading = mouse.at(table, x, y);
        }
        results.check("a click on a heading sorts by that column", sorted.count() == table->names.count(), QString("%1 of %2 columns").arg(sorted.count()).arg(table->names.count()));
        if (!heading.isNull()) {
            const int column = table->lastsort;
            const Qt::SortOrder order = table->lastorder;
            const QStringList down = table->values.mid(rows * column, rows);
            mouse.leave();
            mouse.quickClick(heading);
            results.check("however quick the click", table->lastsort == column && table->lastorder != order);
            if (table->lastorder == order) mouse.click(heading);
            QStringList up = table->values.mid(rows * column, rows);
            std::reverse(up.begin(), up.end());
            results.check("and again, the other way round", table->lastsort == column && table->lastorder != order && up == down);
        }
        if (table->scrollbar->canscroll()) {
            const double before = table->scrollbar->pos();
            const int page = space->getViewY();
            mouse.move(mouse.at(table, 0.4, 0.6));
            mouse.move(mouse.at(table, 0.5, 0.6));
            mouse.wheel(mouse.at(table, 0.5, 0.6), -120);
            const double after = table->scrollbar->pos();
            results.check("the wheel scrolls its rows and not the page", after > before && space->getViewY() == page, QString("from %1 to %2").arg(before).arg(after));
            for (int i=0; i<40 && table->scrollbar->pos() > 0; i++) mouse.wheel(mouse.at(table, 0.5, 0.6), 120, 5);
            results.check("as far as the first", table->scrollbar->pos() == 0);
            // the bar is on the right, and starts at the top
            bool dragged = false;
            for (double x=0.999; x>0.9 && !dragged; x-=0.003) for (double y=0.2; y<0.5 && !dragged; y+=0.05) {
                const QPointF from = mouse.at(table, x, y), to = mouse.at(table, x, y + 0.2);
                if (space->state != ChartSpace::NONE) break;
                mouse.move(from);
                mouse.press(from);
                if (space->state != ChartSpace::NONE) { mouse.release(from); settle(900); continue; } // its edge
                mouse.move(to, true);
                dragged = table->scrollbar->pos() > 0;
                mouse.release(to);
            }
            results.check("and its bar can be dragged", dragged && space->state == ChartSpace::NONE);
        }
        if (!table->files.isEmpty()) {
            went.clear();
            for (double y=0.4; y<0.9 && went.isEmpty(); y+=0.05) mouse.click(mouse.at(table, 0.5, y));
            left = true;
            back();
            results.check("a click on a row goes to its activity", left && went.count() == 1 && table->files.contains(went.value(0)), went.join(" "));
        }
        if (!table->intervals.isEmpty()) {
            QStringList hovered;
            auto watch = QObject::connect(context, &Context::intervalHover, context, [&](IntervalItem *i) { if (i) hovered << i->name; });
            for (double y=0.2; y<0.95; y+=0.02) mouse.move(mouse.at(table, 0.5, y));
            QObject::disconnect(watch);
            bool all = true;
            foreach (QString s, hovered) all &= table->intervals.contains(s);
            results.check("the mouse over a row tells other charts which interval it is", !hovered.isEmpty() && all, hovered.join(", "));
        }
    }

    for (int type : { OverviewItemType::INTERVAL, OverviewItemType::ACTIVITIES }) {
        auto tile = static_cast<IntervalOverviewItem*>(tileOf(space, type));
        if (!tile) continue;
        mouse.show(tile);
        const QList<BPointF> points = tile->bubble->*get(BubblePoints());
        if (points.isEmpty()) continue;
        QStringList hovered;
        went.clear();
        auto watch = QObject::connect(context, &Context::intervalHover, context, [&](IntervalItem *i) { if (i) hovered << i->name; });
        if (space->scope & OverviewScope::ANALYSIS) {
            const QPointF on = mouse.find(tile, [&]() { return !hovered.isEmpty(); });
            bool known = false;
            foreach (const BPointF &p, points) known |= p.label == hovered.value(0);
            results.check("the mouse over a bubble tells other charts which interval it is", !on.isNull() && known, hovered.join(", "));
        } else {
            for (double y=0.15; y<0.95 && went.isEmpty(); y+=0.03) for (double x=0.05; x<0.95 && went.isEmpty(); x+=0.03) mouse.click(mouse.at(tile, x, y));
            bool known = false;
            foreach (const BPointF &p, points) known |= p.item && p.item->fileName == went.value(0);
            left = true;
            back();
            results.check("a click on a bubble goes to its activity", left && went.count() == 1 && known, went.join(" "));
        }
        QObject::disconnect(watch);
    }

    // a point of a User Chart that says which activity each is of
    if (auto shown = tileOf(space, OverviewItemType::USERCHART, [](ChartSpaceItem *i) { return i->name.startsWith("Scatter"); })) mouse.show(shown);
    for (const Engine &w : engines(chart)) {
        if (!(space->scope & OverviewScope::TRENDS)) break;
        const ChartEngine::ChartScene &s = *w.scene();
        const ChartEngine::SeriesSpec first = s.spec().series.value(0);
        if (first.type != ChartEngine::SeriesSpec::Scatter || first.data->origins().isEmpty()) continue;
        settle(500);
        EngineMouse m(w);
        went.clear();
        int sample = -1;
        for (int i=0; i<first.data->origins().count() && sample < 0; i++) if (s.plot().adjusted(9, 9, -9, -9).contains(s.position(first.id, i))) sample = i;
        const QString of = first.data->origins().value(sample);
        if (sample >= 0) m.click(s.position(first.id, sample));
        left = true;
        back();
        results.check("a click on a point goes to its activity", left && went.count() == 1 && went[0] == of, QString("%1 for %2").arg(went.join(" "), of));
        break;
    }

    if (auto bests = static_cast<TopNOverviewItem*>(tileOf(space, OverviewItemType::TOPN, [](ChartSpaceItem *i) { return !static_cast<TopNOverviewItem*>(i)->ranked.isEmpty(); }))) {
        mouse.show(bests);
        QStringList order;
        left = true;
        for (double y=0.1; y<0.97 && order.count() < 4; y+=0.02) {
            went.clear();
            mouse.click(mouse.at(bests, 0.5, y));
            if (!went.isEmpty()) back();
            if (went.count() == 1 && (order.isEmpty() || order.last() != went[0])) order << went[0];
        }
        bool right = left && !order.isEmpty();
        for (int i=0; i<order.count(); i++) right &= i < bests->ranked.count() && bests->ranked[i].item && bests->ranked[i].item->fileName == order[i];
        results.check("a click on each of the best goes to its activity", right, QString("%1 of %2").arg(order.count()).arg(bests->ranked.count()));
    }
    QObject::disconnect(follow);
    tab->setNoSwitch(false);

    // dates that were chosen before the page could be seen, as when we start in Trends
    if (space->scope & OverviewScope::TRENDS) {
        Perspective *page = tab->view(0)->page();
        const QVariant was = page->property("dateRange");
        const DateRange other(QDate(2026,11,1), QDate(2026,11,30), "November");
        page->hide();
        page->setProperty("dateRange", QVariant::fromValue<DateRange>(other));
        page->show();
        settle(300);
        const DateRange now = chart->property("dateRange").value<DateRange>();
        results.check("a page that is shown has the dates chosen while it was hidden", now.from == other.from && now.to == other.to, now.from.toString(Qt::ISODate));
        page->setProperty("dateRange", was);
        settle(500);
    }

    // the buttons in a corner
    if (auto metric = static_cast<MetricOverviewItem*>(tileOf(space, OverviewItemType::METRIC))) {
        mouse.show(metric);
        asked = NULL;
        mouse.click(mouse.rect(metric).topRight() + QPointF(-10, 10));
        results.check("a click in the corner asks for its settings", asked == metric && space->state == ChartSpace::NONE);

        if (space->scope & OverviewScope::ANALYSIS) {
            bool opened = false;
            for (int x=20; x<80 && !opened; x+=4) {
                const QPointF p = mouse.rect(metric).topRight() + QPointF(-x, 10);
                mouse.move(p);
                if (!metric->inEdit()) continue;
                mouse.press(p);
                mouse.release(p);
                foreach (QWidget *w, QApplication::topLevelWidgets()) if (auto d = qobject_cast<MetricOverrideDialog*>(w)) { opened = true; d->close(); }
            }
            settle(100);
            results.check("the button beside it opens the value to be changed", opened);
        }
    }

    // moving and resizing. The first tile of the first column, and whatever is in the second
    ChartSpaceItem *first = NULL, *second = NULL;
    foreach (ChartSpaceItem *item, space->allItems()) {
        if (item->column == 0 && item->span == 1 && (!first || item->order < first->order)) first = item;
        if (item->column == 1 && (!second || item->order < second->order)) second = item;
    }
    if (first && second) {
        space->scrollTo(0);
        settle(500);
        auto config = [&]() { return chart->property("config").toString(); };
        auto places = [&]() { QVector<QRectF> all; foreach (ChartSpaceItem *item, space->allItems()) all << item->geometry(); return all; };
        auto apart = [&]() {
            foreach (ChartSpaceItem *a, space->allItems()) foreach (ChartSpaceItem *b, space->allItems()) if (a != b && a->geometry().intersects(b->geometry())) return false;
            return true;
        };
        auto key = [&](int code, Qt::KeyboardModifiers with = Qt::NoModifier) {
            QKeyEvent asked(QEvent::ShortcutOverride, code, with), e(QEvent::KeyPress, code, with);
            asked.ignore();
            // to whatever a press on the page left with the focus, as a window would
            QWidget *focused = space->QWidget::window()->focusWidget();
            if (!focused) return false;
            QCoreApplication::sendEvent(focused, &asked);
            QCoreApplication::sendEvent(focused, &e);
            settle(600);
            return asked.isAccepted();
        };
        chart->setFocus(); // so that it is the press that takes it
        const bool elsewhere = !space->hasFocus() && space->QWidget::window()->focusWidget() != space;
        {
            // as one from the window system, as Qt gives the keyboard for no other
            QWidget *top = space->QWidget::window();
            const QPointF at = mouse.at(first, 0.3, 0) + QPointF(0, 8), global = mouse.target()->mapToGlobal(at), local = top->mapFromGlobal(global);
            qt_handleMouseEvent(top->windowHandle(), local, global, Qt::LeftButton, Qt::LeftButton, QEvent::MouseButtonPress, Qt::NoModifier, 1000);
            settle(50);
            qt_handleMouseEvent(top->windowHandle(), local, global, Qt::NoButton, Qt::LeftButton, QEvent::MouseButtonRelease, Qt::NoModifier, 1050);
            settle(600);
            QWidget *focused = top->focusWidget();
            results.check("a press on the page gives it the keyboard", elsewhere && focused == space, QString("%1, then %2").arg(elsewhere ? "elsewhere" : "already here").arg(focused ? focused->metaObject()->className() : "nothing"));
        }
        const QString before = config();
        const QVector<QRectF> placed = places();
        const int deep = first->deep;

        // saved and loaded again, with rows and as a release without them would save it
        auto loaded = [&](QString text) {
            OverviewWindow other(context, space->scope);
            other.setConfiguration(text);
            return other.getConfiguration();
        };
        results.check("a layout that is loaded and saved again is the same", loaded(before) == before);
        results.check("and one without rows has its tiles in the same places", loaded(QString(before).remove(QRegularExpression("\"row\":[0-9]+,"))) == before && before.contains("\"row\":"));

        // nothing is drawn once all is still, and what is exported looks like what is on the screen
        mouse.leave();
        settle(600);
        const int frames = space->frames();
        settle(400);
        results.check("nothing is drawn while nothing changes", space->frames() == frames, QString("%1 frames").arg(space->frames() - frames));
        const QImage seen = space->grab().toImage().convertToFormat(QImage::Format_RGB32);
        QImage exported(seen.size(), QImage::Format_RGB32);
        exported.setDevicePixelRatio(seen.devicePixelRatio());
        {
            QPainter p(&exported);
            space->paintTo(p);
        }
        const QSize size = space->viewSize() * seen.devicePixelRatio();
        qint64 differ = 0;
        for (int y=0; y<size.height(); y++) for (int x=0; x<size.width(); x++) {
            const QRgb a = seen.pixel(x, y), b = exported.pixel(x, y);
            differ += qMax(qAbs(qRed(a) - qRed(b)), qMax(qAbs(qGreen(a) - qGreen(b)), qAbs(qBlue(a) - qBlue(b)))) > 40;
        }
        exported.save(out.filePath(QString("%1_exported.png").arg(name).replace(' ', '_')));
        results.check("what is exported looks as it does on the screen", differ < 0.02 * size.width() * size.height(), QString("%1% of it differs").arg(100.0 * differ / size.width() / size.height(), 0, 'f', 2));

        const QPointF bottom = mouse.rect(first).bottomLeft() + QPointF(mouse.rect(first).width() / 2, -2);
        mouse.drag(bottom, bottom + QPointF(0, mouse.rect(first).height() / 2));
        results.check("dragging the bottom of a tile makes it taller", first->deep > deep && apart(), QString("%1 rows, then %2").arg(deep).arg(first->deep));
        results.check("undo is for the page to do, and puts the layout back", key(Qt::Key_Z, Qt::ControlModifier) && config() == before && places() == placed);
        results.check("and there is no more to undo", !space->canUndo() && !key(Qt::Key_Z, Qt::ControlModifier));

        // let go of in between, so it is not only the drag that is put back
        // (the order, which only older releases use, is put right by the first change to a page where it wasn't)
        auto unordered = [](QString text) { return text.remove(QRegularExpression("\"order\":[0-9]+,")); };
        const double rows = ROWHEIGHT * space->zoom();
        QPointF edge = QPointF(mouse.rect(first).center().x(), mouse.rect(first).bottom() - 2);
        mouse.drag(edge, edge + QPointF(0, 4 * rows));
        const bool taller = first->deep == deep + 4 && config() != before && apart();
        edge = QPointF(mouse.rect(first).center().x(), mouse.rect(first).bottom() - 2);
        mouse.drag(edge, edge - QPointF(0, 4 * rows));
        results.check("those below follow the bottom of a tile down, and back up", taller && unordered(config()) == unordered(before) && places() == placed, QString("%1 rows, then %2").arg(deep).arg(first->deep));
        while (space->canUndo()) space->undo();
        settle(600);

        const QPointF side = QPointF(mouse.rect(first).right() + 2, mouse.rect(first).top() + mouse.rect(first).height() * 0.7);
        mouse.drag(side, side + QPointF(mouse.rect(second).width() * 0.8, 0));
        results.check("dragging its side makes it span the next column", first->span == 2 && apart(), QString("spans %1").arg(first->span));
        space->undo();
        settle(600);

        // the middle of the gap, beside anything that is on both sides of it
        const QVector<int> widths = space->columnWidths();
        const QPointF gap(mouse.rect(first).right() + SPACING * 0.7 * space->zoom(), mouse.rect(first).center().y());
        mouse.drag(gap, gap + QPointF(40, 0));
        const QVector<int> now = space->columnWidths();
        results.check("dragging the gap between two columns gives one what the other loses", now[0] > widths[0] && now[0] + now[1] == widths[0] + widths[1], QString("%1 and %2, then %3 and %4").arg(widths[0]).arg(widths[1]).arg(now[0]).arg(now[1]));
        space->undo();
        settle(600);

        const QPointF title = mouse.at(first, 0.3, 0) + QPointF(0, 8), there = mouse.at(second, 0.5, 0.2);
        const QRectF was = second->geometry();
        mouse.move(title);
        mouse.press(title);
        mouse.move(title + QPointF(2, 0), true);
        const bool still = first->geometry() == placed[space->allItems().indexOf(first)] && !first->drag;
        for (int i=1; i<=8; i++) mouse.move(title + (there - title) * i / 8, true);
        const bool stayed = second->geometry() == was;
        space->grab().save(out.filePath(QString("%1_dragged.png").arg(name).replace(' ', '_')));
        settle(700);
        results.check("a tile is not dragged until the mouse has gone some way", still);
        results.check("others make way for one that is dragged, only once the mouse rests", stayed && second->geometry().top() > was.top() && config() == before);
        results.check("escape is for the page to do, and puts all of it back", key(Qt::Key_Escape) && space->state == ChartSpace::NONE && config() == before && places() == placed && !space->canUndo());
        mouse.release(there);

        // a double click on its title, or escape
        auto twice = [&](QPointF p) { mouse.click(p); mouse.send(QEvent::MouseButtonDblClick, p, Qt::LeftButton, Qt::LeftButton); mouse.release(p); settle(900); };
        twice(title);
        const QRectF large = first->geometry();
        space->grab().save(out.filePath(QString("%1_filled.png").arg(name).replace(' ', '_')));
        const bool filled = large.contains(QPointF(space->seen().center())) && large.width() > space->seen().width() * 0.9 && large.height() > space->seen().height() * 0.9;
        const bool escaped = key(Qt::Key_Escape) && places() == placed;
        twice(title);
        twice(mouse.at(first, 0.3, 0) + QPointF(0, 8));
        results.check("a tile fills the page after a double click on its title, until another or escape", filled && escaped && places() == placed && config() == before);

        mouse.press(title);
        mouse.move(there, true);
        space->hide();
        space->show();
        settle(900);
        results.check("and so does hiding the page", space->state == ChartSpace::NONE && !first->drag && config() == before && places() == placed);
        mouse.release(there);

        mouse.drag(title, there);
        results.check("a tile dragged to another column stays there, above what was there", first->column == second->column && first->order < second->order && space->state == ChartSpace::NONE,
                      QString("column %1 order %2, above order %3").arg(first->column).arg(first->order).arg(second->order));
        results.check("no tile is on top of another", apart());

        // beyond the last column it gets one of its own, and those that were below it go up
        {
            const QString then = config();
            ChartSpaceItem *below = NULL;
            foreach (ChartSpaceItem *item, space->allItems())
                if (item != first && item->column == first->column && item->span == 1 && item->row == first->row + first->deep + 1) below = item;
            const int row = first->row;
            int used = 0;
            double right = 0;
            foreach (ChartSpaceItem *item, space->allItems()) { used = qMax(used, item->column + item->span); right = qMax(right, item->geometry().right()); }
            const QPointF held = mouse.at(first, 0.3, 0) + QPointF(0, 8), beyond(space->toView(QPointF(right + SPACING * 0.9, 0)).x(), held.y());
            mouse.drag(held, beyond);
            settle(600);
            results.check("a tile dragged beyond the last column has a new one, and those below it go up", first->column == used && first->span == 1 && below && below->row == row && apart(),
                          QString("column %1 of %2, the one below at row %3, was %4").arg(first->column).arg(used).arg(below ? below->row : -1).arg(row));
            space->undo();
            settle(600);
            results.check("and undo puts them back", config() == then);
        }

        // held at the bottom, the page scrolls until it is let go of, and takes the tile with it
        {
            const QPointF held = mouse.at(first, 0.3, 0) + QPointF(0, 8), low(held.x(), space->viewSize().height() - 10);
            const double from = first->geometry().top();
            const QString then = config();
            space->setFocus(); // as a real press would, after the page was hidden
            mouse.press(held);
            mouse.move(low, true);
            settle(800);
            const int down = space->getViewY();
            const double to = first->geometry().top();
            key(Qt::Key_Escape);
            mouse.release(low);
            settle(600);
            const int stopped = space->getViewY();
            settle(300);
            results.check("the page scrolls while a tile is held at its edge, and stops with the drag", down > 50 && to > from + down && space->getViewY() == stopped && config() == then,
                          QString("scrolled %1, tile from %2 to %3, then at %4 and %5, layout %6").arg(down).arg(from).arg(to).arg(stopped).arg(space->getViewY()).arg(config() == then ? "as it was" : "changed"));
            space->scrollTo(0);
            settle(500);
        }

        // with animation turned off, tiles are there at once
        appsettings->setValue(GC_ANIMATE, false);
        space->configChanged(CONFIG_APPEARANCE);
        const QString arranged = config();
        space->undo();
        const bool once = places() == placed;
        appsettings->setValue(GC_ANIMATE, true);
        space->configChanged(CONFIG_APPEARANCE);
        results.check("with animation off, tiles are in their places at once", once && config() == before && config() != arranged);

        space->tidy();
        settle(600);
        const QString tidied = config();
        space->tidy();
        results.check("tidying closes the gaps, and once is enough", apart() && config() == tidied && loaded(tidied) == tidied);

        const QString moved = chart->property("config").toString();
        const int count = space->allItems().count();
        ChartSpaceItem *gone = tileOf(space, first->type), *under = NULL;
        foreach (ChartSpaceItem *item, space->allItems())
            if (item->column == gone->column && item->span == 1 && gone->span == 1 && item->row == gone->row + gone->deep + 1) under = item;
        const int freed = gone->row;
        space->removeItem(gone);
        space->updateGeometry();
        space->updateView();
        settle(900);
        results.check("a tile can be removed", space->allItems().count() == count - 1 && chart->property("config").toString() != moved);
        if (under) results.check("and the one below it takes its place", under->row == freed && apart());

        // a new one goes to the top of the first column, as the wizard adds it
        ChartSpaceItem *added = new MetaOverviewItem(space, "Added", "Sport");
        space->addItem(0, 0, 1, 7, added);
        space->updateGeometry();
        space->updateView();
        settle(900);
        results.check("a new tile goes to the top left, and the others make way", added->geometry().topLeft() == QPointF(SPACING, SPACING) && apart());

        // what a tile shows changes by fading, and is in between on the way
        const QImage old = space->grab().toImage();
        added->name = "Changed";
        added->fade();
        settle(120);
        const QImage between = space->grab().toImage();
        settle(500);
        const QImage after = space->grab().toImage();
        const int still2 = space->frames();
        settle(200);
        results.check("what a tile shows fades into what it is to be, and then is still", between != old && between != after && after != old && space->frames() == still2);
    }
    QObject::disconnect(asking);
    QObject::connect(space, SIGNAL(itemConfigRequested(ChartSpaceItem*,QPoint)), chart, SLOT(configItem(ChartSpaceItem*,QPoint)));
}

// the cards of the athlete view, which is a page of its own
void testAthletes(MainWindow *window, Context *context)
{
    results.chart = "athlete view";
    window->selectAthlete();
    AthleteView *view = window->findChild<AthleteView*>();
    // it looked in the usual folder, and not in the one the program was given, so has none yet
    QDir folder(context->athlete->home->root());
    folder.cdUp();
    gcroot = folder.canonicalPath();
    if (view && view->allItems().isEmpty()) {
        foreach (QString name, folder.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) emit window->newAthlete(name);
        view->setBootStrapAthlete(context);
    }
    settle(1000);
    AthleteCard *card = NULL;
    if (view) foreach (ChartSpaceItem *item, view->allItems()) if (item->name == context->athlete->cyclist) card = static_cast<AthleteCard*>(item);
    results.check("the GPU draws it, with a card for the athlete", view && view->isVisible() && view->usesGpu() && view->frames() > 0 && card,
                  view ? QString("%1, %2 frames, %3 of %4 cards").arg(view->isVisible() ? "shown" : "hidden").arg(view->frames()).arg(card ? "one" : "none").arg(view->allItems().count()) : QString("no view"));
    if (!card) return;
    view->grab().save(out.filePath("athletes.png"));
    TileMouse mouse(view);
    mouse.show(card);
    auto middle = [&](Button *b) { return QRectF(view->toView(b->geometry().translated(card->geometry().topLeft()))).center(); };

    // without what it does, which waits for an answer
    Button *backup = card->*get(CardBackup()), *unsaved = card->*get(CardUnsaved());
    int clicks = 0;
    for (Button *b : { backup, unsaved }) { QObject::disconnect(b, &Button::clicked, NULL, NULL); QObject::connect(b, &Button::clicked, view, [&]() { clicks++; }); }
    mouse.click(middle(backup));
    results.check("a click on a button is given to it, and does not move the card", clicks == 1 && view->state == ChartSpace::NONE, QString("%1 clicks").arg(clicks));

    RideItem *ride = context->athlete->rideCache->rides().first();
    const bool before = unsaved->isVisible();
    ride->setDirty(true);
    emit context->rideChanged(ride);
    settle(100);
    const bool there = unsaved->isVisible();
    mouse.click(middle(unsaved));
    ride->setDirty(false);
    emit context->rideChanged(ride);
    settle(100);
    results.check("there is a button for unsaved activities, only while there are some", !before && there && clicks == 2 && !unsaved->isVisible());

    const QPointF title = mouse.rect(card).topLeft() + QPointF(60, 8);
    mouse.move(title);
    mouse.press(title);
    mouse.move(title + QPointF(30, 20), true);
    mouse.move(title + QPointF(60, 40), true);
    const bool dragging = view->state == ChartSpace::DRAG && card->drag && backup->isVisible();
    mouse.release(title + QPointF(60, 40));
    settle(900);
    results.check("a card can be dragged, with its buttons on it", dragging && view->state == ChartSpace::NONE && !card->drag && backup->isVisible());

    // the application expects a close button on the left of each tab, which there is not in the style used off screen
    foreach (QTabBar *bar, window->findChildren<QTabBar*>())
        for (int i=0; i<bar->count(); i++) if (bar->tabText(i) == card->name && !bar->tabButton(i, QTabBar::LeftSide)) bar->setTabButton(i, QTabBar::LeftSide, new QWidget);
    window->setWindowTitle("");
    mouse.click(view->toView(card->geometry().topLeft() + QPointF(ROWHEIGHT * 3, ROWHEIGHT * 4)));
    settle(500);
    results.check("a click on the picture makes it the current athlete, and does not move the card", window->windowTitle() == card->name && view->state == ChartSpace::NONE);
}

//
// Comparing
//

// what a tile says of what is selected, in the form that it has when it is one of several
QStringList saysAlone(ChartSpaceItem *item)
{
    QStringList says;
    switch (item->type) {
    case OverviewItemType::RPE: says << static_cast<RPEOverviewItem*>(item)->value; break;
    case OverviewItemType::METRIC: says << static_cast<MetricOverviewItem*>(item)->value; break;
    case OverviewItemType::META: says << static_cast<MetaOverviewItem*>(item)->value.simplified(); break;
    case OverviewItemType::KPI: says << static_cast<KPIOverviewItem*>(item)->value; break;
    case OverviewItemType::PMC: { auto t = static_cast<PMCOverviewItem*>(item); for (double v : { t->sb, t->lts, t->sts, t->rr }) says << QString("%1").arg(round(v)); break; }
    case OverviewItemType::TOPN: foreach (const topnentry &e, static_cast<TopNOverviewItem*>(item)->ranked) says << e.date.toString(Qt::ISODate) + " " + e.value; break;
    case OverviewItemType::DATATABLE: foreach (const QString &v, static_cast<DataOverviewItem*>(item)->values) says << v; break;
    case OverviewItemType::ROUTE: foreach (const Routeline::Track &t, static_cast<RouteOverviewItem*>(item)->routeline->*get(RouteTracks())) for (int i=0; i<t.x->count(); i++) says << num((*t.x)[i]) + num((*t.y)[i]); break;
    case OverviewItemType::ACTIVITIES: foreach (const BPointF &p, static_cast<IntervalOverviewItem*>(item)->bubble->*get(BubblePoints())) says << num(p.x + p.xoff) + " " + num(p.y) + " " + num(p.z); break;
    case OverviewItemType::USERCHART: if (item->charts && item->charts->count()) foreach (const SeriesSpec &s, item->charts->scene()->spec().series) says << valuesOf(item->charts->scene(), s); break;
    }
    return says;
}

// and when it is one of several
QStringList saysOf(ChartSpaceItem *item, int k, const QString &name, const QColor &color)
{
    QStringList says;
    switch (item->type) {
    case OverviewItemType::RPE:
    case OverviewItemType::METRIC:
    case OverviewItemType::META:
    case OverviewItemType::KPI:
    case OverviewItemType::PMC: if (k < item->compared.rows.count() && item->compared.rows[k].color == color) says = item->compared.rows[k].values; break;
    case OverviewItemType::TOPN: foreach (const topnentry &e, static_cast<TopNOverviewItem*>(item)->ranked) if (e.color == color) says << e.date.toString(Qt::ISODate) + " " + e.value; break;
    case OverviewItemType::DATATABLE: {
        auto t = static_cast<DataOverviewItem*>(item);
        if (t->names.isEmpty()) { foreach (const ComparedValues::Row &row, t->compared.rows) says << row.values.value(k); break; }
        const int rows = t->owners.count();
        for (int c=0; c<t->names.count(); c++) for (int r=0; r<rows; r++) if (t->owners[r] == color) says << t->values[c*rows + r];
        break;
    }
    case OverviewItemType::ROUTE: foreach (const Routeline::Track &t, static_cast<RouteOverviewItem*>(item)->routeline->*get(RouteTracks())) if (t.color == color) for (int i=0; i<t.x->count(); i++) says << num((*t.x)[i]) + num((*t.y)[i]); break;
    case OverviewItemType::ACTIVITIES: foreach (const BPointF &p, static_cast<IntervalOverviewItem*>(item)->bubble->*get(BubblePoints())) if (p.fill == color) says << num(p.x + p.xoff) + " " + num(p.y) + " " + num(p.z); break;
    case OverviewItemType::USERCHART:
        for (int c=0; c<item->charts->count(); c++) foreach (const SeriesSpec &s, item->charts->scene(c)->spec().series) if (s.who == name || (s.type == SeriesSpec::Pie && item->charts->scene(c)->spec().panel == name)) says << valuesOf(item->charts->scene(c), s);
        break;
    }
    return says;
}

// the rides have no positions, so send them round a loop, and the second of them round part of it
void addCourse(RideFile *ride, double part)
{
    const int n = ride->dataPoints().count();
    for (int i=0; i<n; i++) {
        const double a = 2 * M_PI * part * i / n;
        ride->dataPoints()[i]->lat = 51.5 + 0.05 * sin(a) + 0.01 * sin(5*a);
        ride->dataPoints()[i]->lon = -0.1 + 0.12 * cos(a);
    }
    ride->setDataPresent(RideFile::lat, true);
    ride->setDataPresent(RideFile::lon, true);
}

void testComparedTiles(Perspective *page, Context *context, bool dates, const QList<Compared> &subjects, std::function<void(int)> tickOnly, std::function<void(bool)> compare)
{
    results.chart = dates ? "trends compared tiles" : "activities compared tiles";
    GcChartWindow *chart = NULL;
    const QList<GcChartWindow*> charts = page->*get(PageCharts());
    for (int c=0; c<charts.count(); c++) if (charts[c]->title() == "Every tile compared") { page->tabSelected(c); chart = charts[c]; }
    settle(1500);
    ChartSpace *space = chart ? chart->findChild<ChartSpace*>() : NULL;
    if (!space) { results.check("there is a page of tiles to compare", false); return; }
    space->resize(space->width(), 4000); // so that all of them can be seen
    settle(500);
    auto pick = [&](const Compared &s) { choose(context, chart, { dates ? "dateRange" : "ride", s.select }); settle(300); };
    auto contents = [&]() { QString text; QTextStream s(&text); dumpTiles(s, space); return text; };
    auto look = [&](const char *name) { settle(1200); space->grab().save(out.filePath(QString("%1_%2.png").arg(results.chart, name).replace(' ', '_'))); };
    auto color = [&](int k) { return dates ? context->compareDateRanges[k].color : context->compareIntervals[k].color; };
    auto label = [&](ChartSpaceItem *item) { return QString("%1 %2").arg(item->type).arg(item->name); };

    QVector<QMap<ChartSpaceItem*, QStringList>> alone;
    QStringList texts;
    const auto lookAtEach = [&]() {
        alone.clear();
        texts.clear();
        pick(subjects.last()); // so that the first is told of it afresh
        foreach (const Compared &s, subjects) {
            pick(s);
            settle(1200);
            QMap<ChartSpaceItem*, QStringList> says;
            foreach (ChartSpaceItem *item, space->allItems()) says[item] = saysAlone(item);
            alone << says;
            texts << contents();
        }
    };
    lookAtEach();
    look("alone");

    bool ordered = true; // what is in a tile is in the same order
    auto check = [&](const QString &what, const QList<int> &which) {
        QStringList wrong, nothing;
        foreach (ChartSpaceItem *item, space->allItems()) {
            if (item->type == OverviewItemType::INTERVAL) {
                // a bubble for each, as an interval has none of its own
                auto t = static_cast<IntervalOverviewItem*>(item);
                const QList<BPointF> points = t->bubble->*get(BubblePoints());
                bool ok = points.count() == which.count();
                for (int i=0; ok && i<which.count(); i++) ok = points[i].fill == color(which[i]) && qAbs(points[i].y - qvariant_cast<RideItem*>(subjects[which[i]].select)->getForSymbol(t->ysymbol)) < 0.01;
                if (!ok) wrong << QString("%1 has %2, %3 %4").arg(label(item)).arg(points.count()).arg(t->ysymbol).arg(points.count() ? points[0].y : 0);
                continue;
            }
            for (int i=0; i<which.count(); i++) {
                QStringList is = saysOf(item, i, subjects[which[i]].name, color(which[i])), was = alone[which[i]][item];
                if (item->type == OverviewItemType::RPE && was == QStringList("0")) was = QStringList(""); // not rated
                if (item->type == OverviewItemType::DATATABLE && !dates && was != is && is.join("").isEmpty()) continue; // of intervals, which an interval has none of
                // the user chart is checked in full in a window. One of one looks as it does when selected
                if (item->type == OverviewItemType::USERCHART && which.count() == 1) is = saysAlone(item);
                if (is.join("").isEmpty() && was.join("").isEmpty()) nothing << label(item) + " of " + subjects[which[i]].name;
                if (!ordered) { is.sort(); was.sort(); }
                // by date, a tile leaves out the first tenth of the days when it isn't comparing
                if (item->type == OverviewItemType::ACTIVITIES) foreach (const QString &one, QStringList(is)) if (!was.contains(one) && was.count()) is.removeOne(one);
                if (is != was) wrong << QString("%1 of %2: %3 and not %4").arg(label(item), subjects[which[i]].name, is.join(","), was.join(",")).left(200);
            }
        }
        results.check(what, wrong.isEmpty() && nothing.isEmpty(), wrong.join("; ") + (nothing.isEmpty() ? "" : " nothing to compare in " + nothing.join(", ")));
    };

    QList<int> all;
    for (int i=0; i<subjects.count(); i++) all << i;
    tickOnly(-1);
    const QString saved = chart->property("config").toString();
    QMap<ChartSpaceItem*, QRectF> placed;
    foreach (ChartSpaceItem *item, space->allItems()) placed[item] = item->geometry();
    compare(true);
    settle(300);
    check("each tile has for each subject what it has when selected", all);
    look("all");

    // the differences are those between what is written
    bool right = true;
    int differences = 0;
    foreach (ChartSpaceItem *item, space->allItems()) for (int r=1; item->compared.headings.isEmpty() && r<item->compared.rows.count(); r++) {
        const QString value = item->compared.rows[r].values[0], first = item->compared.rows[0].values[0], change = item->compared.rows[r].changes[0];
        if (value.contains(':') || first.contains(':') || change == "") continue;
        differences++;
        const double by = value.toDouble() - first.toDouble();
        right &= change == "=" ? by == 0 : qAbs(QString(change).replace(QChar(0x2212), '-').toDouble() - by) < 1e-6;
    }
    results.check("with how much each differs from the first", differences > 3 && right, QString("%1 differences").arg(differences));

    // with five of them, tiles with one value grow and the others only move down
    QMap<ChartSpaceItem*, ComparedValues> kept;
    foreach (ChartSpaceItem *item, space->allItems()) {
        kept[item] = item->compared;
        if (item->growsToCompare()) while (item->compared.rows.count() < 5) item->compared.rows << item->compared.rows.last();
    }
    space->updateGeometry();
    settle(600);
    int grew = 0;
    QStringList not_;
    foreach (ChartSpaceItem *item, space->allItems()) {
        const QRectF now = item->geometry();
        grew += now.height() > placed[item].height();
        if (item->growsToCompare() ? item->compared.fit(QSizeF(now.width() - ROWHEIGHT, now.height() - ROWHEIGHT*1.6 - 30), { space->midfont, space->smallfont, space->tinyfont }).more > 0
                                   : now.height() != placed[item].height()) not_ << label(item);
        foreach (ChartSpaceItem *other, space->allItems()) if (other != item && other->geometry().intersects(now)) not_ << label(item) + " on " + label(other);
    }
    results.check("tiles with one value grow to show all of five, and no others do", grew > 0 && not_.isEmpty(), QString("%1 grew. ").arg(grew) + not_.join(", "));
    look("five");
    results.check("which is not saved", chart->property("config").toString() == saved);
    {
        TileMouse mouse(space);
        ChartSpaceItem *item = space->allItems().first();
        const QRectF was = item->geometry();
        mouse.drag(mouse.at(item, 0.3, 0) + QPointF(0, 8), mouse.at(item, 0.3, 0) + QPointF(200, 200));
        results.check("and they can't be arranged until it ends", item->geometry() == was && space->state == ChartSpace::NONE);
        mouse.leave();
    }
    foreach (ChartSpaceItem *item, space->allItems()) item->compared = kept[item];
    space->updateGeometry();
    settle(600);

    const QString compared = contents();
    const int painted = space->painted();
    pick(subjects[0]);
    results.check("selecting something else changes nothing", contents() == compared && space->painted() == painted, QString("%1 painted again").arg(space->painted() - painted));

    // the mouse
    TileMouse mouse(space);
    foreach (ChartSpaceItem *item, space->allItems()) for (double y=0.1; y<1; y+=0.2) for (double x=0.1; x<1; x+=0.2) mouse.move(mouse.at(item, x, y));
    mouse.leave();
    bool edits = false;
    foreach (ChartSpaceItem *item, space->allItems()) edits |= item->showEdit();
    results.check("what is compared can't be edited", !edits);
    if (auto table = static_cast<DataOverviewItem*>(tileOf(space, OverviewItemType::DATATABLE, [](ChartSpaceItem *i) { return static_cast<DataOverviewItem*>(i)->owners.count(); }))) {
        table->sort(1, Qt::DescendingOrder);
        ordered = false;
        check("a table that is sorted still knows whose each row is", all);
    }

    tickOnly(1);
    compare(true);
    settle(300);
    check("and of one", { 1 });

    tickOnly(-2);
    compare(true);
    settle(300);
    check("and of none", { });
    look("none");

    // as if it were on another tab
    tickOnly(-1);
    space->hide();
    compare(true);
    space->show();
    settle(500);

    compare(false);
    settle(600);
    QStringList off;
    foreach (ChartSpaceItem *item, space->allItems()) {
        const QRectF now = item->geometry(), was = placed[item];
        if (now != was) off << QString("%1 at %2,%3 %4x%5 and not %6,%7 %8x%9").arg(label(item)).arg(now.x()).arg(now.y()).arg(now.width()).arg(now.height()).arg(was.x()).arg(was.y()).arg(was.width()).arg(was.height());
    }
    foreach (ChartSpaceItem *item, space->allItems()) if (item->type == OverviewItemType::DATATABLE) {
        static_cast<DataOverviewItem*>(item)->lastsort = -1;
        static_cast<DataOverviewItem*>(item)->lastorder = Qt::AscendingOrder;
    }
    if (chart->property("config").toString() != saved) off << "what is saved differs"; // once the table is not sorted by the clicks above
    results.check("and when it ends they are where they were", off.isEmpty(), off.join("; "));
    pick(subjects[1]);
    pick(subjects[0]);
    settle(1200);
    QStringList was = texts[0].split('\n'), is = contents().split('\n'), differ;
    for (int i=0; i<qMax(was.count(), is.count()) && differ.count() < 6; i++) if (was.value(i) != is.value(i)) differ << QString("%1: %2 and not %3").arg(i).arg(is.value(i), was.value(i));
    results.check("each is as it was when comparing ends", differ.isEmpty(), differ.join("; "));

    // the filter of the page is for what is compared too
    if (dates) {
        const auto without = alone;
        page->setExpression("Distance > 40");
        lookAtEach();
        QStringList changed;
        foreach (ChartSpaceItem *item, space->allItems()) if (alone[0][item] != without[0][item]) changed << label(item);
        results.check("a filter on the page changes the tiles", changed.count() > 5, changed.join(", "));
        compare(true);
        settle(600);
        check("and each has that when it is compared", all);
        compare(false);
        page->setExpression("");
        settle(600);
    }

    // whatever there is to show, it fits
    const QList<QFont> fonts { space->midfont, space->smallfont, space->tinyfont };
    QStringList over;
    for (int rows : { 1, 2, 3, 5, 10, 40 }) for (int columns : { 1, 4, 10 }) for (double width : { 900.0, 1200.0, 2500.0 }) for (double height : { 240.0, 600.0 }) {
        ComparedValues v;
        for (int c=0; c<columns && columns > 1; c++) v.headings << "Heading";
        for (int r=0; r<rows; r++) {
            ComparedValues::Row row { "A rather long name for a season", Qt::red, {}, {} };
            for (int c=0; c<columns; c++) { row.values << "1:23:45"; row.changes << (r ? "+1:02:03" : ""); }
            v.rows << row;
        }
        const auto f = v.fit(QSizeF(width, height), fonts);
        if (f.columns < 1 || f.rows + f.more != rows || f.name < 100 || f.name + f.columns * f.column > width + 0.01 || (f.rows + (f.more ? 1 : 0) + (columns > 1 ? 1 : 0)) * f.line > height + 0.01)
            over << QString("%1 by %2 in %3 by %4").arg(rows).arg(columns).arg(width).arg(height);
    }
    results.check("values fit the tile, or say how many more there are", over.isEmpty(), over.join(", "));
}

}
#endif
