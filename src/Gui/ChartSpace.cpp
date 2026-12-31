/*
 * Copyright (c) 2020 Mark Liversedge (liversedge@gmail.com)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc., 51
 * Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#include "ChartSpace.h"

#include "AbstractView.h"
#include "Athlete.h"
#include "RideCache.h"
#include "DataFilter.h"
#include "Perspective.h"
#include "SearchFilterBox.h"
#include "Colors.h"

#include <cmath>
#include <QToolTip>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>

static const double gl_near = 20;      // close to the edge of a tile, inside it in units
static const double gl_beyond = 5;     // and outside it in pixels (will be factored by dpiXFactor)
static const double gl_threshold = 4;  // pixels the mouse goes before something is dragged
static const int gl_pause = 250;       // ms it rests before other tiles make way
static const int gl_glide = 220;       // ms they take
static const int gl_least = 5;         // rows
static const int gl_narrow = 800;      // the least a column can be made
static const int gl_undos = 100;
static const double gl_comparedtop = ROWHEIGHT * 1.6, gl_comparedbottom = 30; // clear of the title and the buttons

// How many pixels there are to a unit, unless there are too many columns to fit in at that. It is about
// what a page of 5 columns had in a window of 1400 pixels when the whole of it was scaled to fit
static const double gl_zoom = 0.22;
static const double gl_squeeze = 0.75; // how far columns are squeezed before the page is made smaller

static const double gl_radius = 8;     // pixels, of the corners of a tile

using namespace ChartEngine;

ChartSpaceItemRegistry *ChartSpaceItemRegistry::_instance;

ChartSpace::ChartSpace(Context *context, OverviewScope scope, GcWindow *window) :
    ChartPage(context->mainWindow, NULL), state(NONE), context(context), scope(scope), mincols(5), window(window), group(NULL)
{
    setContentsMargins(0,0,0,0);

    // by default these are the column sizes (user can adjust)
    columns << 1200 << 1200 << 1200 << 1200 << 1200 << 1200 << 1200 << 1200 << 1200 << 1200;

    // for changing the view
    group = new QParallelAnimationGroup(this);
    zoomchange = new QPropertyAnimation(this, "zoom", this);
    zoomchange->setEasingCurve(QEasingCurve(QEasingCurve::OutQuint));
    zoomchange->setDuration(400); // tempting to make this longer but feels ponderous at longer durations

    pause.setSingleShot(true);
    pause.setInterval(gl_pause);
    connect(&pause, &QTimer::timeout, this, [this]() { if (held.started) moveTiles(held.now, true, held.item); });
    scroll.setInterval(16);
    connect(&scroll, &QTimer::timeout, this, &ChartSpace::scrollAtEdge);

    // once all widgets created we can connect the signals
    connect(context, &Context::configChanged, this, &ChartSpace::configChanged); // as AthleteView takes it away

    // set the widgets etc
    configChanged(CONFIG_APPEARANCE);

    // we're ready to plot, but not configured
    configured=false;
    stale=true;
    currentRideItem=NULL;
}

// the tiles are not widgets, or the children of any
ChartSpace::~ChartSpace()
{
    group->stop();
    zoomchange->stop();
    front = full = NULL;
    qDeleteAll(items);
    items.clear();
}

// add the item
void
ChartSpace::addItem(int order, int column, int span, int deep, ChartSpaceItem *item)
{
    item->order= order;
    item->span= span;
    item->column = column;
    item->deep = deep;
    forgetChanges();
    items.append(item);
    if (!stale) tell(item); // or with all the others, when the page is told what it is of
}

ChartHost *
ChartSpace::host() const
{
    GcChartWindow *chart = qobject_cast<GcChartWindow*>(window);
    return chart ? chart->host() : NULL;
}

bool
ChartSpace::comparing() const
{
    return host() && host()->comparing(!(scope & OverviewScope::ANALYSIS));
}

QVector<TileSubject>
ChartSpace::subjects(const ChartSpaceItem *item) const
{
    QVector<TileSubject> list;
    const bool dates = !(scope & OverviewScope::ANALYSIS);
    foreach (const ChartSubject &s, host()->subjects(dates).subjects) {
        TileSubject subject { s.name, s.color, s.athlete, s.ride, DateRange(), FilterSet() };
        if (dates) {
            subject.range = DateRange(s.from, s.to, s.label);
            subject.ride = DataFilter::activityFor(s.athlete, subject.range);
            subject.only = filters(item, s.athlete, Specification(s.specification).filterSet());
        }
        if (subject.ride || dates) list << subject;
    }
    return list;
}

// which activities a tile is limited to: those that pass already, and then the filters of the page and its own.
// They are of all dates, as a formula may ask for others
FilterSet
ChartSpace::filters(const ChartSpaceItem *item, Context *athlete, FilterSet fs) const
{
    // it is set after the page is made, so may not be there yet
    Perspective *page = window->myPerspective;
    if (page && page->isFiltered()) {
        if (!telling) pageFilters.clear();
        if (!pageFilters.contains(athlete)) pageFilters.insert(athlete, page->filterlist(DateRange(), false, QStringList(), athlete));
        fs.addFilter(true, pageFilters.value(athlete));
    }
    if (item->datafilter != "") fs.addFilter(true, SearchFilterBox::matches(athlete, item->datafilter));
    return fs;
}

void
ChartSpace::tell(ChartSpaceItem *item)
{
    const bool was = item->comparing;
    tellOne(item);
    if (item->onscene && (was || item->comparing)) { updateGeometry(); updateView(); }
}

void
ChartSpace::tellAll()
{
    const bool was = showsCompared;
    showsCompared = comparing();
    pageFilters.clear();
    telling = true; // the page leaves out the same for all of them
    foreach (ChartSpaceItem *item, items) tellOne(item);
    telling = false;
    if (was || showsCompared) updateGeometry(); // they may be taller, or no longer
}

void
ChartSpace::tellOne(ChartSpaceItem *item)
{
    const bool was = item->comparing;
    item->comparing = comparing();
    if (item->onscene) item->fade();
    if (was != item->comparing) item->itemGeometryChanged(); // it has other parts

    if (item->comparing) item->setCompared(subjects(item));
    else if (scope & (OverviewScope::TRENDS | OverviewScope::PLAN)) item->setDateRange(currentDateRange);
    else if (scope & OverviewScope::ANALYSIS) item->setData(currentRideItem); // or none, so that it lets go of the one it had
    showsCompared |= item->comparing;
    item->update();
}

void
ChartSpace::compareChanged()
{
    // something may be added to the list before it is used
    if (comparing() || showsCompared) refresh();
}

void
ChartSpace::removeItem(ChartSpaceItem *item)
{
    forgetChanges();
    if (front == item) front = NULL;
    if (full == item) full = NULL;
    for(int i=0; i<items.count(); i++) {
        ChartSpaceItem *p = items.at(i);
        if (p == item) {
            TileGrid g = grid();
            bool placed = true;
            for (const GridTile &t : g.tiles) placed &= t.row >= 0;
            items.removeAt(i);
            delete p;
            if (placed) { // those below it close up
                g.remove(i);
                use(g);
            }
            return;
        }
    }
}

// when a ride is selected we need to notify all the ChartSpaceItems
void
ChartSpace::rideSelected(RideItem *item)
{
    // don't plot when we're not visible, unless we have nothing plotted yet
    if (!isVisible() && currentRideItem != NULL && item != NULL) {
        stale=true;
        return;
    }

    // don't replot .. we already did this one
    if (currentRideItem == item && stale == false) {
        return;
    }

    // ok, remember we did this one. First, as those that can't be seen will ask for it later
    currentRideItem = item;
    const bool same = showsCompared && comparing() && !stale; // whichever is selected
    stale=false;
    if (same) return;

    // ride item changed
    tellAll();

    // update
    repaintTiles();
    updateView();
}

void
ChartSpace::refresh()
{
    stale = true;
    if (scope & (OverviewScope::TRENDS | OverviewScope::PLAN)) dateRangeChanged(currentDateRange);
    else if (scope & OverviewScope::ANALYSIS) rideSelected(currentRideItem);
}

void
ChartSpace::filterChanged()
{
    // redo trends
    dateRangeChanged(currentDateRange);
}

void
ChartSpace::dateRangeChanged(DateRange dr)
{
    // remember
    currentDateRange = dr;

    // don't plot when we're not visible, unless we have nothing plotted yet
    if (!isVisible()) {
        stale=true;
        return;
    }

    // they have dates and filters of their own
    if (showsCompared && comparing() && !stale) return;

    // ride item changed
    tellAll();

    // update
    repaintTiles();
    updateView();

    // ok, remember we did this one
    stale=false;
}

QColor
ChartSpaceItem::color()
{
    return QColor(bgcolor);
}

QColor
ChartSpaceItem::textColor() const
{
    return GCColor::luminance(RGBColor(const_cast<ChartSpaceItem*>(this)->color())) < 127 ? QColor(200,200,200) : QColor(70,70,70);
}

bool ChartSpaceItem::inSight() const { return onscene && parent->isVisible() && parent->inView(this); }
QRectF ChartSpaceItem::inside() const { return QRectF(20, ROWHEIGHT * 2, geometry().width() - 40, geometry().height() - (ROWHEIGHT * 2 + 20)); }

void
ChartSpaceItem::paintMessage(QPainter *painter, const QString &text) const
{
    painter->setPen(textColor());
    painter->setFont(parent->smallfont);

    // of what doesn't fit the end is shown, as scripts say last what is wrong
    const QRectF in = inside();
    const int how = Qt::AlignLeft | Qt::TextWrapAnywhere;
    const bool fits = painter->boundingRect(in, how | Qt::AlignTop, text).height() <= in.height();
    painter->save();
    painter->setClipRect(in, Qt::IntersectClip);
    painter->drawText(in, how | (fits ? Qt::AlignTop : Qt::AlignBottom | Qt::TextDontClip), text); // or Qt leaves out the last lines
    painter->restore();
}

bool
ChartSpaceItem::paintCompared(QPainter *painter) const
{
    if (!comparing) return false;
    compared.paint(painter, QRectF(ROWHEIGHT/2, gl_comparedtop, geometry().width() - ROWHEIGHT, geometry().height() - gl_comparedtop - gl_comparedbottom), { parent->midfont, parent->smallfont, parent->tinyfont }, textColor());
    return true;
}

int
ChartSpaceItem::deepToCompare(double width) const
{
    if (!comparing || !growsToCompare()) return deep;
    const double height = compared.height(width - ROWHEIGHT, { parent->midfont, parent->smallfont, parent->tinyfont });
    return qMax(deep, int(std::ceil((gl_comparedtop + height + gl_comparedbottom) / ROWHEIGHT)));
}

void
ChartSpaceItem::setData(RideItem *item)
{
    Q_UNUSED(item);
    // ignored
}

void
ChartSpaceItem::go(Moving &what, double to, double ms)
{
    if (what.target() == to) return;
    what.go(to, parent->animates() ? ms : 0);
    moved();
}

bool
ChartSpaceItem::advance(double ms)
{
    bool more = false;
    for (Moving *m : { &lift, &hover, &overConfig, &overEdit }) more |= m->advance(ms);
    return more;
}

void
ChartSpaceItem::setDrag(bool x)
{
    drag = x;
    go(lift, x, x ? 140 : 180);
}

bool
ChartSpaceItem::mouse(const PageMouse &event)
{
    // it has buttons in its corner when the mouse is over it, and they look different when it is over them
    const bool here = event.type != PageMouse::Leave;
    incorner = here && inCorner();
    inedit = here && inEdit();
    go(hover, here, 150);
    go(overConfig, incorner, 100);
    go(overEdit, inedit, 100);
    return false;
}

static Shape
card(const QRectF &r, QColor color, double opacity, double blur = 0, double ring = 0)
{
    color.setAlphaF(color.alphaF() * opacity);
    Shape c { Shape::Card, r.topLeft(), r.bottomRight(), color, QColor(), 1, {} };
    c.radius = gl_radius;
    c.blur = blur;
    c.ring = ring;
    return c;
}

void
ChartSpaceItem::drawBelow(DrawList &list, const QRectF &at) const
{
    // a dark page needs a darker one to be seen
    const int dark = GCColor::luminance(GColor(COVERVIEWBACKGROUND)) < 127 ? 190 : 70;
    const double up = lift.now();
    if (up < 1) list.push_back(card(at.translated(0, 1.5), QColor(0, 0, 0, dark), (1 - up) * 0.55 * (1 + 0.5 * hover.now()), 6));
    if (up > 0) list.push_back(card(at.translated(0, 12), QColor(0, 0, 0, qMin(255, dark * 2)), up * 0.8, 22));
}

void
ChartSpaceItem::drawAbove(DrawList &list, const QRectF &at) const
{
    const double shown = hover.now() * (1 - lift.now()), zoom = parent->zoom();
    if (shown <= 0) return;
    auto fill = [&](Shape::Kind kind, QPointF middle, double size, double opacity) {
        QColor color = textColor();
        color.setAlphaF(opacity);
        list.push_back(Shape { kind, middle - QPointF(size, size), middle + QPointF(size, size), color, QColor(), 1, {} });
    };
    if (showconfig) {
        const QPointF middle = at.topRight() + QPointF(-ROWHEIGHT/2 - 28, ROWHEIGHT/2 + 24) * zoom;
        if (overConfig.now() > 0) fill(Shape::Ellipse, middle, 50 * zoom, 0.12 * overConfig.now());
        for (int i=-1; i<=1; i++) fill(Shape::Ellipse, middle + QPointF(i * 23 * zoom, 0), 7.5 * zoom, shown * (0.55 + 0.45 * overConfig.now()));
    }
    if (showEdit()) {
        const QPointF middle = at.topRight() + QPointF(-ROWHEIGHT*1.5 - 60, ROWHEIGHT/2 + 24) * zoom;
        const double size = ROWHEIGHT * 0.4 * zoom;
        if (overEdit.now() > 0) fill(Shape::Ellipse, middle, 50 * zoom, 0.12 * overEdit.now());
        list.push_back(Picture { parent->editIcon(textColor()), QRectF(middle - QPointF(size, size), QSizeF(size, size) * 2), shown * (0.55 + 0.45 * overEdit.now()) });
    }
    if (parent->canArrange()) {
        // where to take hold of it to change its size
        QColor color = textColor();
        color.setAlphaF(0.5 * shown);
        for (int i=1; i<=2; i++) list.push_back(Shape { Shape::Line, at.bottomRight() - QPointF(4 + 4*i, 4), at.bottomRight() - QPointF(4, 4 + 4*i), color, QColor(), 1.4, {} });
    }
}

bool
ChartSpaceItem::inHotspot()
{
    if (showconfig == false && showEdit() == false) return false;

    QPointF spos = parent->pointer();

    QRectF spot(hotspot().topLeft()+geometry().topLeft(), hotspot().bottomRight()+geometry().topLeft());
    if (spot.width() >0 && spot.contains(spos.x(), spos.y()))  return true;
    return false;
}

bool
ChartSpaceItem::inCorner()
{
    if (showconfig == false) return false;

    QPointF spos = parent->pointer();

    if (geometry().contains(spos.x(), spos.y())) {
        if (spos.y() - geometry().top() < (ROWHEIGHT+40) &&
            geometry().width() - (spos.x() - geometry().x()) < (ROWHEIGHT+40))
            return true;
    }
    return false;

}

bool
ChartSpaceItem::inEdit()
{
    if (showEdit() == false) return false;

    QPointF spos = parent->pointer();

    if (geometry().contains(spos.x(), spos.y())) {
        if (spos.y() - geometry().top() < (ROWHEIGHT + 40) &&
            geometry().width() - (spos.x() - geometry().x()) > (ROWHEIGHT + 40) &&
            geometry().width() - (spos.x() - geometry().x()) < (2*ROWHEIGHT + 80)) {
            return true;
        }
    }
    return false;
}

bool
ChartSpaceItem::underMouse()
{
    QPointF spos = parent->pointer();

    if (geometry().contains(spos.x(), spos.y())) return true;
    return false;
}

double
ChartSpaceItem::cornerRadius() const
{
    return gl_radius / parent->zoom();
}

void
ChartSpaceItem::paint(QPainter *painter) {

    QPainterPath path;
    const double radius = cornerRadius();
    path.addRoundedRect(QRectF(0,0,geometry().width(),geometry().height()), radius, radius);
    painter->setPen(Qt::NoPen);
    painter->setBrush(RGBColor(color()));
    painter->drawPath(path);
    painter->setBrush(Qt::NoBrush);

    painter->setPen(textColor());
    painter->setFont(parent->titlefont);
    painter->drawText(QPointF(ROWHEIGHT /2.0f, QFontMetrics(parent->titlefont, parent->device()).height()), name);

    // item paints itself and can completely repaint everything
    // including the title etc, in case this is useful
    itemPaint(painter);

}

//
// Where tiles go
//
TileGrid
ChartSpace::grid() const
{
    TileGrid g { columns, {} };
    foreach (const ChartSpaceItem *item, items) g.tiles << GridTile { item->column, item->row, item->span, item->deep, item->order };
    return g;
}

TileGrid
ChartSpace::shownGrid() const
{
    // some are taller while comparing, and those below them move down. That is never saved
    TileGrid g = grid();
    for (int i=0; i<items.count(); i++) g.tiles[i].deep = items[i]->deepToCompare(rect(g, i).width());
    g.makeRoom();
    return g;
}

void
ChartSpace::use(const TileGrid &now)
{
    columns = now.columns;
    for (int i=0; i<items.count(); i++) {
        items[i]->column = now.tiles[i].column;
        items[i]->row = now.tiles[i].row;
        items[i]->span = now.tiles[i].span;
        items[i]->deep = now.tiles[i].deep;
        items[i]->order = now.tiles[i].order;
    }
}

void
ChartSpace::change(const TileGrid &g)
{
    const TileGrid was = grid();
    if (was == g) return;
    undos << was;
    if (undos.count() > gl_undos) undos.removeFirst();
    TileGrid now = g;
    now.toOrder();
    use(now);
    emit undoChanged(true);
}

void
ChartSpace::undo()
{
    if (state != NONE || undos.isEmpty()) return;
    fill(NULL);
    use(undos.takeLast());
    emit undoChanged(canUndo());
    updateGeometry();
    updateView();
}

void
ChartSpace::tidy()
{
    if (state != NONE || items.isEmpty()) return;
    fill(NULL);
    TileGrid g = grid();
    g.closeUp();
    g.closeColumns();
    change(g);
    updateGeometry();
    updateView();
}

// tiles are known by where they are in the list, which is about to change
void
ChartSpace::forgetChanges()
{
    cancel();
    if (undos.isEmpty()) return;
    undos.clear();
    emit undoChanged(false);
}

// how wide the columns are to be, and the page, so that they fill it
void
ChartSpace::fit()
{
    // moving something about would be hard if the page changed under it. It is done when they let go
    if (state != NONE && fits > 0) return;

    // those in use, and as many as were asked for
    int count = qMin(mincols, int(columns.count()));
    foreach (ChartSpaceItem *item, items) count = qMax(count, qMin(item->column + item->span, int(columns.count())));
    double content = 0, least = columns[0];
    for (int i=0; i<count; i++) { content += columns[i]; least = qMin(least, double(columns[i])); }
    if (content <= 0) return;

    const double gaps = (count + 1) * SPACING, room = viewSize().width(), zoom = gl_zoom * dpiXFactor;
    stretch = (room / zoom - gaps) / content;
    fits = zoom;
    const double floor = qBound(gl_squeeze, narrowest / least, 1.0);
    if (stretch < floor) {
        stretch = floor;
        fits = room / (content * stretch + gaps);
    }
}

double
ChartSpace::columnLeft(const TileGrid &g, int column) const
{
    // the gaps between them stay the same, and so do rows
    double x = SPACING;
    for (int i=0; i<column && i<g.columns.count(); i++) x += g.columns[i] * stretch + SPACING;
    return x;
}

QRectF
ChartSpace::rect(const TileGrid &g, int item) const
{
    const GridTile &t = g.tiles[item];
    double width = 0;
    for (int i=t.column; i<t.column + t.span && i<g.columns.count(); i++) width += g.columns[i] * stretch + (i > t.column ? SPACING : 0);
    return QRectF(columnLeft(g, t.column), SPACING + t.row * ROWHEIGHT, width, t.deep * ROWHEIGHT);
}

void
ChartSpace::setNarrowest(int width)
{
    narrowest = width;
    updateGeometry(false);
    updateView();
}

void
ChartSpace::updateGeometry(bool animate)
{
    // can't update geom if nothing to see. It is done when they let go of something
    if (items.count() == 0 || state != NONE) return;

    // Those that have no row get one, from their order. A page that was saved without any is laid out
    // as it was then, and one that is added to a page goes above those that were there
    TileGrid g = grid();
    QVector<int> added;
    for (int i=0; i<items.count(); i++) if (g.tiles[i].row < 0) added << i;
    if (added.count() == items.count()) {
        g.fromOrder();
        g.makeRoom();
    } else {
        g.insert(added);
        if (!added.isEmpty()) g.toOrder();
    }
    if (closedup) { g.closeUp(); g.closeColumns(); }
    if (!added.isEmpty() || closedup) use(g);

    fit();
    const TileGrid shown = shownGrid();
    grown = !(shown == grid());
    moveTiles(shown, animate);
}

void
ChartSpace::moveTiles(const TileGrid &g, bool animate, int except)
{
    bool animated=false;

    // this may be because it has just finished, and it is still saying so
    group->disconnect(this);
    group->stop();
    group->deleteLater();
    group = new QParallelAnimationGroup(this);

    for (int i=0; i<items.count(); i++) {
        if (i == except) continue;
        ChartSpaceItem *item = items[i];
        const QRectF to = item == full ? filled() : rect(g, i);

        // add to the page if new
        if (!item->onscene) {
            item->setGeometry(to);
            item->onscene = true;
            addTile(item);

        } else if (to != item->geometry()) {

            if (!animate || !isVisible() || !animates()) { item->setGeometry(to); continue; }

            // we've got an animation to perform -- because we are moving an item
            animated = true;
            QPropertyAnimation *animation = new QPropertyAnimation(item, "geometry");
            animation->setDuration(gl_glide);
            animation->setStartValue(item->geometry());
            animation->setEndValue(to); // moving to here
            animation->setEasingCurve(QEasingCurve(QEasingCurve::OutCubic));
            group->addAnimation(animation);
        }
    }
    extent = SPACING + g.bottom() * ROWHEIGHT + SPACING;

    // once they have stopped, there may be others to see
    auto stopped = [this]() {
        if (front && state == NONE && front != full) { front->setZValue(10); front = NULL; }
        viewChanged();
    };
    connect(group, &QParallelAnimationGroup::finished, this, stopped);
    if (animated) group->start();
    else if (front && state == NONE && front != full) stopped();
}

void
ChartSpace::configChanged(qint32 why)
{
    setAnimates(appsettings->value(this, GC_ANIMATE, true).toBool());

    // set fonts
    bigfont.setPixelSize(pixelSizeForFont(bigfont, ROWHEIGHT *2.5f));
    bigfont.setHintingPreference(QFont::HintingPreference::PreferNoHinting);
    titlefont.setPixelSize(pixelSizeForFont(titlefont, ROWHEIGHT)); // need a bit of space
    titlefont.setHintingPreference(QFont::HintingPreference::PreferNoHinting);
    midfont.setPixelSize(pixelSizeForFont(midfont, ROWHEIGHT *0.8f));
    midfont.setHintingPreference(QFont::HintingPreference::PreferNoHinting);
    smallfont.setPixelSize(pixelSizeForFont(smallfont, ROWHEIGHT*0.7f));
    smallfont.setHintingPreference(QFont::HintingPreference::PreferNoHinting);
    tinyfont.setPixelSize(pixelSizeForFont(smallfont, ROWHEIGHT*0.5f));
    tinyfont.setHintingPreference(QFont::HintingPreference::PreferNoHinting);

    setProperty("color", GColor(COVERVIEWBACKGROUND));
    setBackground(GColor(COVERVIEWBACKGROUND));
    scrollbar->setStyleSheet(AbstractView::ourStyleSheet());

    // text edit colors
    QPalette palette;
    palette.setColor(QPalette::Window, GColor(COVERVIEWBACKGROUND));

    // only change base if moved away from white plots
    // which is a Mac thing
#ifndef Q_OS_MACOS
    if (GColor(COVERVIEWBACKGROUND) != Qt::white)
#endif
    {
        //palette.setColor(QPalette::Base, GCColor::alternateColor(GColor(CTRAINPLOTBACKGROUND)));
        palette.setColor(QPalette::Base, GColor(COVERVIEWBACKGROUND));
        palette.setColor(QPalette::Window, GColor(COVERVIEWBACKGROUND));
    }

#ifndef Q_OS_MACOS // the scrollers appear when needed on Mac, we'll keep that
    //code->setStyleSheet(TabView::ourStyleSheet());
#endif

    palette.setColor(QPalette::WindowText, GCColor::invertColor(GColor(COVERVIEWBACKGROUND)));
    palette.setColor(QPalette::Text, GCColor::invertColor(GColor(COVERVIEWBACKGROUND)));
    //code->setPalette(palette);

    foreach(ChartSpaceItem *item, items) item->configChanged(why);

    repaintTiles();
}

void
ChartSpace::updateView()
{
    setTall(extent);

    if (fits > 0 && zoom() != fits) {
        // straight away if it isn't by much, or it feels unresponsive
        if (!isVisible() || !animates() || qAbs(fits / zoom() - 1) < 0.01) {
            zoomchange->stop();
            setZoom(fits);
        } else if (zoomchange->state() != QAbstractAnimation::Running || zoomchange->endValue().toDouble() != fits) {
            zoomchange->stop();
            zoomchange->setStartValue(zoom());
            zoomchange->setEndValue(fits);
            zoomchange->start();
        }
    }

    // not beyond the end, which may have moved
    if (state == NONE && !scrolling && getViewY() > bottom()) setViewY(bottom());
    viewChanged();
    redraw();
}

void
ChartSpace::resizeEvent(QResizeEvent *event)
{
    cancel();
    ChartPage::resizeEvent(event);
    zoomchange->stop();
    updateGeometry(false);
    if (fits > 0) setZoom(fits); // at once, or it is always behind
    updateView();
}

void
ChartSpace::showEvent(QShowEvent *event)
{
    ChartPage::showEvent(event);
    updateGeometry(false);
    updateView();
}

void
ChartSpace::viewChanged()
{
    // one that is dragged stays under the mouse, and one that fills the page does so wherever it is
    if (held.started) dragged();
    if (full && full->onscene && group->state() != QAbstractAnimation::Running) full->setGeometry(filled());

    foreach (ChartSpaceItem *item, items) if (item->inSight()) item->seen();
}

void
ChartSpace::hideEvent(QHideEvent *event)
{
    cancel();
    ChartPage::hideEvent(event);
}

// where it will be, below the tiles, and its outline over any that have not made way
void
ChartSpace::drawUnder(DrawList &list) const
{
    if (!held.landing.isNull()) list.push_back(card(toView(held.landing), GColor(CPLOTMARKER), 0.18));
}

void
ChartSpace::drawBetween(DrawList &list) const
{
    if (!held.landing.isNull()) list.push_back(card(toView(held.landing).adjusted(-1.25, -1.25, 1.25, 1.25), GColor(CPLOTMARKER), 0.9, 0, 2.5));
    const int column = state == DIVIDER ? held.column : divider;
    if (column < 0) return;
    const double x = toView(QPointF(columnLeft(state == DIVIDER ? held.now : grid(), column + 1) - SPACING/2, 0)).x();
    QColor color = GColor(CPLOTMARKER);
    color.setAlphaF(0.9);
    list.push_back(Shape { Shape::Line, QPointF(x, 0), QPointF(x, viewSize().height()), color, QColor(), 3, {} });
}

std::shared_ptr<const QImage>
ChartSpace::editIcon(const QColor &color) const
{
    const int size = qMax(16, int(std::ceil(ROWHEIGHT * 0.8 * zoom() * devicePixelRatioF())));
    if (size != editSize) { editIcons.clear(); editSize = size; }
    std::shared_ptr<const QImage> &icon = editIcons[color.rgb()];
    if (!icon) {
        icon = std::make_shared<const QImage>(colouredIconFromPNG(":images/tile-edit.png", color).pixmap(QSize(size, size), 1.0).toImage().convertToFormat(QImage::Format_RGBA8888_Premultiplied));
    }
    return icon;
}

//
// One that fills the page
//
QRectF
ChartSpace::filled() const
{
    const QRectF all = seen();
    return all.adjusted(SPACING/2, SPACING/2, -SPACING/2, -SPACING/2);
}

void
ChartSpace::fill(ChartSpaceItem *item)
{
    if (item == full) return;
    if (item) {
        if (front && front != item) front->setZValue(10);
        front = item;
        item->setZValue(Front);
    }
    full = item;
    hovered(NULL);
    updateGeometry();
    updateView();
}

void
ChartSpace::doubleClicked(PageItem *on)
{
    ChartSpaceItem *item = static_cast<ChartSpaceItem*>(on);
    const QPointF at = pointer() - item->geometry().topLeft();
    if (closedup || state != NONE || at.y() > ROWHEIGHT * 1.6 || item->inCorner() || item->inEdit()) return;
    fill(full ? NULL : item);
}

//
// Moving tiles and changing their size
//
ChartSpace::Edge
ChartSpace::edgeAt(QPointF at) const
{
    const double beyond = gl_beyond * dpiXFactor / zoom();
    for (int i=0; i<items.count(); i++) {
        ChartSpaceItem *item = items[i];
        const QRectF r = item->geometry();
        if (!r.adjusted(0, 0, beyond, beyond).contains(at)) continue;

        // what is on a tile comes first
        if (r.contains(at) && (item->inCorner() || item->inEdit() || answered(at))) return Edge();
        const double right = r.right() - at.x(), bottom = r.bottom() - at.y();
        const bool side = right < gl_near && !closedup, low = bottom < gl_near;
        if (!closedup && ((side && bottom < gl_near * 2) || (low && right < gl_near * 2))) return Edge { CORNER, i, -1 };
        if (low) return Edge { BOTTOM, i, -1 };
        if (side) return Edge { SIDE, i, -1 };
        return Edge();
    }

    // between columns
    if (!closedup) {
        const TileGrid g = grid();
        double x = SPACING;
        for (int c=0; c+1<columnsShown(g); c++) {
            x += columns[c] * stretch;
            if (at.x() > x && at.x() < x + SPACING) return tileAt(at) ? Edge() : Edge { DIVIDER, -1, c }; // it may be spanned
            x += SPACING;
        }
    }
    return Edge();
}

void
ChartSpace::hovered(PageItem *on)
{
    if (state != NONE) return;
    const Edge edge = canArrange() || closedup ? edgeAt(pointer()) : Edge();
    if (edge.column != divider) { divider = edge.column; redraw(); }

    ChartSpaceItem *item = static_cast<ChartSpaceItem*>(on);
    const bool hold = item && canArrange() && !item->inCorner() && !item->inEdit() && !item->inHotspot();
    setShape(edge.what == BOTTOM ? Qt::SizeVerCursor : edge.what == SIDE ? Qt::SizeHorCursor : edge.what == CORNER ? Qt::SizeFDiagCursor
           : edge.what == DIVIDER ? Qt::SplitHCursor : hold ? Qt::OpenHandCursor : Qt::ArrowCursor);
}

void
ChartSpace::setShape(Qt::CursorShape now)
{
    if (now == shape) return;
    shape = now;
    if (now == Qt::ArrowCursor) unsetCursor();
    else setCursor(now);
}

bool
ChartSpace::grabEdge(QMouseEvent *)
{
    const Edge edge = edgeAt(pointer());
    if (edge.what == NONE || grown || full) return false;
    press(edge);
    return true;
}

bool
ChartSpace::grabPressed(PageItem *on, QMouseEvent *event)
{
    ChartSpaceItem *item = static_cast<ChartSpaceItem*>(on);

    // the item may have a hotspot it wants us to honour
    if (item->inHotspot()) return false;

    // trigger config. so drop out completely as
    // we may end up deleting the item etc
    if (item->inCorner()) {
        emit itemConfigRequested(item, event->globalPosition().toPoint());
        return true;
    }

    // trigger date edit menu
    if (item->inEdit()) {
        item->displayTileEditMenu(event->globalPosition().toPoint());
        return true;
    }

    // or it may do something else, and if not we're grabbing it
    if (!clickOverride(item, pointer())) press(Edge { DRAG, int(items.indexOf(item)), -1 });
    return true;
}

void
ChartSpace::press(const Edge &edge)
{
    if (full) return;
    if (grown) {
        QToolTip::showText(mousePoint(), tr("Tiles have grown to show what is being compared.\nTo arrange them, stop comparing."), this);
        return;
    }
    releaseMouse();
    state = edge.what;
    held = Grab();
    static_cast<Edge&>(held) = edge;
    held.began = pointer();
    if (edge.item >= 0) held.off = held.began - items[edge.item]->geometry().topLeft();
    held.before = held.now = grid();
}

// the mouse has gone far enough
void
ChartSpace::begin()
{
    held.started = true;
    scroll.start();
    if (held.item < 0) return;

    // it goes where the mouse does, and no longer to where it was going
    ChartSpaceItem *item = items[held.item];
    for (int i=group->animationCount()-1; i>=0; i--) {
        QPropertyAnimation *animation = static_cast<QPropertyAnimation*>(group->animationAt(i));
        if (animation->targetObject() == item) delete group->takeAnimation(i);
    }
    if (front && front != item) front->setZValue(10);
    front = item;
    item->setZValue(Front);
    if (state == DRAG) { item->setDrag(true); setShape(Qt::ClosedHandCursor); }
}

void
ChartSpace::grabMoved(QMouseEvent *)
{
    if (!held.started) {
        if (QLineF(toView(held.began), viewPointer()).length() < gl_threshold * dpiXFactor) return;
        begin();
    }
    dragged();
}

// Work out how everything would be if it was let go here, from how it was before
void
ChartSpace::dragged()
{
    const QPointF pos = pointer();
    TileGrid g = held.before;

    if (state == DIVIDER) {

        // what one gets the other gives, so that no others change
        int &left = g.columns[held.column], &right = g.columns[held.column+1];
        const int least = qMin(gl_narrow, qMin(left, right));
        const int by = qBound(least - left, int(std::lround((pos.x() - held.began.x()) / stretch / 20)) * 20, right - least);
        left += by;
        right -= by;
        if (held.now == g) return;
        held.now = g;
        moveTiles(g, false);
        redraw();
        return;
    }

    ChartSpaceItem *item = items[held.item];
    GridTile &t = g.tiles[held.item];
    const QRectF was = rect(held.before, held.item);

    if (state == DRAG) {

        item->setPos(pos.x() - held.off.x(), pos.y() - held.off.y());
        if (newColumn(g)) return;
        dragTile(g);

    } else {

        // it is as large as the mouse makes it, and then goes to a whole number of rows and columns
        QRectF r = was;
        const QPointF by = pos - held.began;
        if (state != SIDE) {
            r.setHeight(qMax(double(gl_least * ROWHEIGHT), was.height() + by.y()));
            t.deep = qMax(gl_least, int(std::lround(r.height() / ROWHEIGHT)));
        }
        if (state != BOTTOM) {
            r.setWidth(qMax(gl_narrow / 2.0, was.width() + by.x()));
            double nearest = 1e9;
            for (int span=1; t.column + span <= columnsShown(held.before); span++) {
                const int then = t.span;
                t.span = span;
                const double off = qAbs(rect(g, held.item).right() - r.right());
                if (off < nearest) nearest = off;
                else t.span = then;
            }
        }
        item->setGeometry(r);
    }

    g.resized(held.item, held.before.tiles[held.item]);
    if (closedup) g.closeUp(held.item);
    land(g, rect(g, held.item));
}

// the column and row that it would go in
void
ChartSpace::dragTile(TileGrid &g)
{
    const GridTile &was = held.before.tiles[held.item];
    const QRectF now = items[held.item]->geometry();
    GridTile &t = g.tiles[held.item];

    double nearest = 1e9;
    for (int i=0; i==0 || i + t.span <= columnsShown(held.before); i++) {
        const double off = qAbs(columnLeft(g, i) - now.left());
        if (off < nearest) { nearest = off; t.column = i; }
    }

    // close to where it was is where it was, before it lines up with anything else
    const double row = (now.top() - SPACING) / ROWHEIGHT;
    if (t.column != was.column || qAbs(row - was.row) >= 1.5) t.row = g.rowFor(held.item, row);
}

// Beyond the first or last column. Others stay until it is let go, as the page gets another column
bool
ChartSpace::newColumn(TileGrid &g)
{
    const int shown = columnsShown(g), used = g.used();
    const double x = pointer().x(), right = columnLeft(g, shown) - SPACING;
    const bool first = x < SPACING && used < g.columns.count(), last = x > right && shown < g.columns.count();
    if (!first && !last) return false;

    GridTile was = held.before.tiles[held.item];
    if (first) {
        was.column++;
        for (GridTile &t : g.tiles) t.column++;
        g.columns.removeLast();
        g.columns.insert(0, 1200);
    }
    GridTile &t = g.tiles[held.item];
    t.column = first ? 0 : shown;
    t.span = 1;
    t.row = g.rowFor(held.item, (items[held.item]->geometry().top() - SPACING) / ROWHEIGHT);
    g.resized(held.item, was); // those below where it was go up, as in dragged()
    if (closedup) g.closeUp(held.item);
    land(g, QRectF(first ? 20 : right + 20, SPACING + t.row * ROWHEIGHT, SPACING - 40, t.deep * ROWHEIGHT));
    return true;
}

void
ChartSpace::land(const TileGrid &g, const QRectF &landing)
{
    if (landing != held.landing) {
        held.landing = landing;
        // the page doesn't get another column until it is let go
        if (g.columns == held.before.columns && g.tiles[held.item].column < columnsShown(held.before)) pause.start();
        else {
            pause.stop();
            moveTiles(held.before, true, held.item);
        }
    }
    held.now = g;
    redraw();
}

void
ChartSpace::grabReleased(QMouseEvent *)
{
    const Grab was = held;
    letGo();
    if (!was.started) return;
    change(was.now);
    updateGeometry();
    updateView();
}

// how it was, whatever has been done with it since
void
ChartSpace::cancel()
{
    if (state == NONE) return;
    const bool started = held.started;
    letGo();
    if (!started) return;
    updateGeometry();
    updateView();
}

void
ChartSpace::letGo()
{
    pause.stop();
    scroll.stop();
    ChartSpaceItem *item = held.started && state == DRAG ? items[held.item] : NULL;
    state = NONE;
    held = Grab();
    if (item) item->setDrag(false);
    redraw();
}

// Faster the closer the mouse is to the edge, and beyond it
void
ChartSpace::scrollAtEdge()
{
    if (state != DRAG && state != BOTTOM && state != CORNER) return;
    const double zone = 50 * dpiXFactor, top = viewPointer().y(), low = viewSize().height() - top;
    double by = 0;
    if (top < zone) by = -(zone - qMax(top, -zone)) * 0.9;
    else if (low < zone) by = (zone - qMax(low, -zone)) * 0.9;
    if (by == 0) return;

    // some way beyond the end, to make room there
    const double end = qMax(extent, SPACING * 2.0 + held.now.bottom() * ROWHEIGHT) + 400;
    const int most = qMax(bottom(), int(end - seen().height()));
    const int to = qBound(0, getViewY() + int(by), qMax(most, getViewY()));
    if (to == getViewY() || (by > 0 && to > most)) return;
    setTall(qMax(end, to + seen().height()));
    setViewY(to);
}

bool
ChartSpace::event(QEvent *event)
{
    // before the menus and other windows
    if (event->type() == QEvent::ShortcutOverride) {
        QKeyEvent *key = static_cast<QKeyEvent*>(event);
        if ((key->matches(QKeySequence::Undo) && canUndo()) || (key->key() == Qt::Key_Escape && (state != NONE || full))) {
            event->accept();
            return true;
        }
    }
    return ChartPage::event(event);
}

void
ChartSpace::keyPressEvent(QKeyEvent *event)
{
    if (state == NONE && chartKey(event)) return; // a chart lets go of what it has before the tile does
    if (event->key() == Qt::Key_Escape && state != NONE) cancel();
    else if (event->key() == Qt::Key_Escape && full) fill(NULL);
    else if (event->matches(QKeySequence::Undo) && canUndo()) undo();
    else ChartPage::keyPressEvent(event);
}

ChartSpaceItemDetail
ChartSpaceItemRegistry::detailForType(int type)
{
    for(int i=0; i<_items.count(); i++) {
        if (_items.at(i).type == type) return _items.at(i);
    }

    // not found :(
    return ChartSpaceItemDetail();
}
