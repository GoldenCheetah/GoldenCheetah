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
#include "SearchFilterBox.h"
#include "Colors.h"

#include <cmath>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>

static double gl_near = 20; // close to boundary in pixels (will be factored by dpiXFactor)

// How many pixels there are to a unit, unless there are too many columns to fit in at that. It is about
// what a page of 5 columns had in a window of 1400 pixels when the whole of it was scaled to fit
static const double gl_zoom = 0.22;
static const double gl_squeeze = 0.75; // how far columns are squeezed before the page is made smaller

static QIcon grayConfig, whiteConfig, accentConfig;
static QIcon grayEdit, whiteEdit, accentEdit;

ChartSpaceItemRegistry *ChartSpaceItemRegistry::_instance;

ChartSpace::ChartSpace(Context *context, OverviewScope scope, GcWindow *window) :
    ChartPage(context->mainWindow, NULL), state(NONE), context(context), scope(scope), mincols(5), window(window), group(NULL),
    yresizecursor(false), xresizecursor(false), lasty(-1)
{
    setContentsMargins(0,0,0,0);

    // by default these are the column sizes (user can adjust)
    columns << 1200 << 1200 << 1200 << 1200 << 1200 << 1200 << 1200 << 1200 << 1200 << 1200;

    // for changing the view
    group = new QParallelAnimationGroup(this);
    zoomchange = new QPropertyAnimation(this, "zoom", this);
    zoomchange->setEasingCurve(QEasingCurve(QEasingCurve::OutQuint));
    zoomchange->setDuration(400); // tempting to make this longer but feels ponderous at longer durations

    // once all widgets created we can connect the signals
    connect(context, SIGNAL(configChanged(qint32)), this, SLOT(configChanged(qint32)));

    // set the widgets etc
    configChanged(CONFIG_APPEARANCE);

    // we're ready to plot, but not configured
    configured=false;
    stale=true;
    currentRideItem=NULL;
}

// add the item
void
ChartSpace::addItem(int order, int column, int span, int deep, ChartSpaceItem *item)
{
    item->order= order;
    item->span= span;
    item->column = column;
    item->deep = deep;
    items.append(item);
    tell(item);
}

const ChartHost *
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
            subject.only = Specification(s.specification).filterSet();
            subject.only.addFilter(item->datafilter != "", SearchFilterBox::matches(s.athlete, item->datafilter));
        }
        if (subject.ride || dates) list << subject;
    }
    return list;
}

void
ChartSpace::tell(ChartSpaceItem *item)
{
    const bool was = item->comparing;
    item->comparing = comparing();
    if (was != item->comparing) item->itemGeometryChanged(); // it has other parts

    if (item->comparing) item->setCompared(subjects(item));
    else if (scope & (OverviewScope::TRENDS | OverviewScope::PLAN)) item->setDateRange(currentDateRange);
    else if (scope & OverviewScope::ANALYSIS && (currentRideItem || was)) item->setData(currentRideItem);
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
    for(int i=0; i<items.count(); i++) {
        ChartSpaceItem *p = items.at(i);
        if (p == item) {
            items.removeAt(i);
            delete p;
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
    showsCompared = comparing();
    if (same) return;

    // ride item changed
    foreach(ChartSpaceItem *item, items) tell(item);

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
    showsCompared = comparing();

    // ride item changed
    foreach(ChartSpaceItem *item, items) tell(item);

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

bool
ChartSpaceItem::paintCompared(QPainter *painter) const
{
    if (!comparing) return false;
    const double top = ROWHEIGHT * 1.6; // clear of the title and the buttons
    compared.paint(painter, QRectF(ROWHEIGHT/2, top, geometry().width() - ROWHEIGHT, geometry().height() - top - 30), { parent->midfont, parent->smallfont, parent->tinyfont }, textColor());
    return true;
}

void
ChartSpaceItem::setData(RideItem *item)
{
    Q_UNUSED(item);
    // ignored
}

void
ChartSpaceItem::setDrag(bool x)
{
    if (drag == x) return; // unchanged

    drag = x;

    // hide stuff
    chartsShown = !drag;
    dragChanged(drag);
    if (!drag) itemGeometryChanged();
    update();
}

bool
ChartSpaceItem::mouse(const PageMouse &event)
{
    // the buttons in its corner look different when the mouse is over it, and over them
    if (event.type == PageMouse::Enter || event.type == PageMouse::Leave || inCorner() != incorner || inEdit() != inedit) {
        incorner = inCorner();
        inedit = inEdit();
        update();
    }
    return false;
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

// ChartSpaceItems need to show they are in config mode
void
ChartSpaceItem::paint(QPainter *painter) {

    if (drag) painter->setBrush(QBrush(GColor(CPLOTMARKER)));
    else painter->setBrush(RGBColor(color()));

    QPainterPath path;
    path.addRoundedRect(QRectF(0,0,geometry().width(),geometry().height()), ROWHEIGHT/5, ROWHEIGHT/5);
    painter->setPen(Qt::NoPen);
    //painter->fillPath(path, brush.color());
    painter->drawPath(path);
    painter->setPen(GColor(CPLOTGRID));
    //XXXpainter->drawLine(QLineF(0,ROWHEIGHT*2,geometry().width(),ROWHEIGHT*2));
    //painter->fillRect(QRectF(0,0,geometry().width()+1,geometry().height()+1), brush);
    //titlefont.setWeight(QFont::Bold);
    painter->setPen(textColor());

    painter->setFont(parent->titlefont);
    painter->drawText(QPointF(ROWHEIGHT /2.0f, QFontMetrics(parent->titlefont, parent->device()).height()), name);

    // only paint contents if not dragging
    if (drag) return;

    // not dragging so we can get to work painting the rest

    // config icon
    if (showconfig) {
        if (parent->state != ChartSpace::DRAG && underMouse()) {

            if (inCorner()) {

                // if hovering over the button show a background to indicate
                // that pressing a button is good
                QPainterPath path;
                path.addRoundedRect(QRectF(geometry().width()-40-ROWHEIGHT,0,
                                    ROWHEIGHT+40, ROWHEIGHT+40), ROWHEIGHT/5, ROWHEIGHT/5);
                painter->setPen(Qt::NoPen);
                QColor darkgray(RGBColor(color()).lighter(200));
                painter->setBrush(darkgray);
                painter->drawPath(path);
                painter->fillRect(QRectF(geometry().width()-40-ROWHEIGHT, 0, ROWHEIGHT+40-(ROWHEIGHT/5), ROWHEIGHT+40), QBrush(darkgray));
                painter->fillRect(QRectF(geometry().width()-40-ROWHEIGHT, ROWHEIGHT/5, ROWHEIGHT+40, ROWHEIGHT+40-(ROWHEIGHT/5)), QBrush(darkgray));

                // draw the config button and make it more obvious
                // when hovering over the card
                painter->drawPixmap(geometry().width()-20-(ROWHEIGHT*1), 20, ROWHEIGHT*1, ROWHEIGHT*1, accentConfig.pixmap(QSize(ROWHEIGHT*1, ROWHEIGHT*1)));

            } else {

                // hover on card - make it more obvious there is a config button
                painter->drawPixmap(geometry().width()-20-(ROWHEIGHT*1), 20, ROWHEIGHT*1, ROWHEIGHT*1, whiteConfig.pixmap(QSize(ROWHEIGHT*1, ROWHEIGHT*1)));
            }

        } else painter->drawPixmap(geometry().width()-20-(ROWHEIGHT*1), 20, ROWHEIGHT*1, ROWHEIGHT*1, grayConfig.pixmap(QSize(ROWHEIGHT*1, ROWHEIGHT*1)));
    }

    // edit icon
    if (showEdit()) {
        if (parent->state != ChartSpace::DRAG && underMouse()) {

            if (inEdit()) {

                // if hovering over the button show a background to indicate
                // that pressing a button is good
                painter->setPen(Qt::NoPen);
                QColor darkgray(RGBColor(color()).lighter(200));
                painter->setBrush(darkgray);
                painter->fillRect(QRectF(geometry().width()-80-2*ROWHEIGHT, 0, ROWHEIGHT + 40, ROWHEIGHT + 40), QBrush(darkgray));

                // draw the edit button and make it more obvious
                // when hovering over the card
                painter->drawPixmap(geometry().width()-60-(2*ROWHEIGHT), 20, ROWHEIGHT, ROWHEIGHT, accentEdit.pixmap(QSize(ROWHEIGHT, ROWHEIGHT)));

            }
            else {

                // hover on card - make it more obvious there is a edit button
                painter->drawPixmap(geometry().width()-60-(2*ROWHEIGHT), 20, ROWHEIGHT, ROWHEIGHT, whiteEdit.pixmap(QSize(ROWHEIGHT, ROWHEIGHT)));
            }

        }
        else painter->drawPixmap(geometry().width()-60-(2*ROWHEIGHT), 20, ROWHEIGHT, ROWHEIGHT, grayEdit.pixmap(QSize(ROWHEIGHT, ROWHEIGHT)));
    }

    // thin border
    if (!drag) {
        QPainterPath path;
        path.addRoundedRect(QRectF(1*dpiXFactor,1*dpiXFactor,geometry().width()-(2*dpiXFactor),geometry().height()-(2*dpiXFactor)), ROWHEIGHT/5, ROWHEIGHT/5);
        QColor edge(RGBColor(color()));
        edge = edge.darker(105);
        QPen pen(edge);
        pen.setWidth(3*dpiXFactor);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(path);
    }

    // item paints itself and can completely repaint everything
    // including the title etc, in case this is useful
    itemPaint(painter);

}

// convenient way to check if an item spans across a particular column
// this is distinct from it being in that column, it must span it to the right
static bool spanned(int column, LayoutChartSpaceItem item)
{
    if (item.column+1 <= column && (item.column + item.span -1) >= column) return true;
    return false;
}

bool LayoutChartSpaceItem::LayoutChartSpaceItemSort(const LayoutChartSpaceItem left, const LayoutChartSpaceItem right) {
    return (left.column < right.column ? true : (left.column == right.column && left.order < right.order ? true : false));
}

// Layout items, refactored out of old updateGeometry code
// to isolate the before and after positioning of items from
// the animations.
QList<LayoutChartSpaceItem> ChartSpace::layoutItems()
{
    // remembering items that span columns
    QList<QRectF> spanners;

    // make a list of items to layout
    QList<LayoutChartSpaceItem> items;
    foreach(ChartSpaceItem *item, this->items)  items << LayoutChartSpaceItem(item);

    // nothing to layout
    if (items.count() == 0) return items;

    //fprintf(stderr, "BEFORE: ");
    //foreach(LayoutChartSpaceItem item, items)  fprintf(stderr, "%d:%d ", item.column, item.order);
    //fprintf(stderr, "\n"); fflush(stderr);

    // we iterate when a spanner moves, its the simplest way
    // to redo layout code without lots of looping code
repeatlayout:

    // order the items to their positions
    std::sort(items.begin(), items.end(), LayoutChartSpaceItem::LayoutChartSpaceItemSort);

    // whatever we had, we need to start again
    spanners.clear();

    // starting from the top
    int y=SPACING;
    int maxy = y;
    int column=-1;

    int x=SPACING;

    // ensure columns always start from 0
    // can get out of whack when last entry
    // from column 0 is dragged across to the right
    // bit of a hack but easier to fix here
    int diff=items[0].column;
    for(int i=0; i<items.count(); i++)  items[i].column -= diff;

    //fprintf(stderr, "RENUMBER: ");
    //foreach(LayoutChartSpaceItem item, items)  fprintf(stderr, "%d:%d ", item.column, item.order);
    //fprintf(stderr, "\n"); fflush(stderr);

    // just set their geometry for now, no interaction
    for(int i=0; i<items.count(); i++) {

repeat:
        // move on to next column, check if first item too
        if (items[i].column > column) {

            // once past the first column we need to update x
            if (column >= 0) {

                // the next column is contiguous so just move on
                if (items[i].column == column+1) x+= columns[column] + SPACING; // onto next column then
                else {

                    // there are some empty columns, are they really empty
                    // or does a spanned tile cover the first one?
                    bool isspanned = false;
                    for(int k=i-1; k>=0; k--)
                        if (spanned(column+1, items[k]))
                            isspanned = true;

                    // the column is spanned, so its ok to move on
                    if (isspanned) {
                        // update x and try again
                        x += columns[column] + SPACING;
                        y = SPACING;
                        column++;

                        // we only checked if the first column is empty
                        // but spanned, so lets loop round again in case
                        // there are more (e.g. tile that spans many columns)
                        // goto is simpler than a complete refactor here
                        goto repeat;
                    }

                    // we missed some columns, there is a gap
                    int diff = items[i].column - column - 1;
                    if (diff > 0) {
                        // there are empty columns so shift the cols to the right
                        // to the left to fill  the gap left and all  the column
                        // widths also need to move down too
                        for(int j=items[i].column-1; j < 8; j++) columns[j]=columns[j+1];
                        for(int j=i; j<items.count();j++) items[j].column -= diff;
                    }
                }
            }
            y=SPACING; column = items[i].column;

        }

        // set geometry
        int ty = y;
        int tx = x;

        // tile width is for the column, or for the columns it spans
        int twidth = columns[column];
        for(int c=1; c<items[i].span && (c+column)<columns.count(); c++) twidth += columns[column+c] + SPACING;

        int theight = items[i].deep * ROWHEIGHT;

        // make em smaller when configuring visual cue stolen from Windows Start Menu
        int add = 0; //XXX PERFORMANCE ISSSE XXX (state == DRAG) ? (ROWHEIGHT/2) : 0;

        // check we don't overlap with any spanning items in earlier columns etc
again:
        for(int j=0; j< spanners.count(); j++) {
            if (spanners[j].intersects(QRect(tx,ty,twidth,theight + (SPACING/2)))) {
                ty = spanners[j].bottomLeft().y() + SPACING;
                goto again;
            }
        }

        // for setting the scene rectangle - but ignore a ChartSpaceItem if we are dragging it
        if (maxy < ty+theight+SPACING) maxy = ty+theight+SPACING;

        // add to scene if new
        if (!items[i].onscene) items[i].geometry = QRectF(tx, ty, twidth, theight);
        else if ((items[i].geometry.x() != tx+add ||
                    items[i].geometry.y() != ty+add ||
                    items[i].geometry.width() != twidth-(add*2) ||
                    items[i].geometry.height() != theight-(add*2))) {

            items[i].geometry = QRect(tx+add,ty+add,twidth-(add*2),theight-(add*2));

            // when we move a spanner the impact needs to be
            // addressed against all items, so sadly we need
            // to start from scratch.
            if (items[i].span > 1) goto repeatlayout;
        }

        // add us to spanners, so next tiles interaction
        if (items[i].span > 1) {
            if (items[i].drag)  spanners << QRectF(tx,ty,twidth-1,theight-1);
            else spanners << items[i].geometry;
        }

        // set spot for next tile
        y = ty + theight + SPACING;

    }

    //fprintf(stderr, "RESIZED: ");
    //foreach(LayoutChartSpaceItem item, items)  fprintf(stderr, "%d:%d ", item.column, item.order);
    //fprintf(stderr, "\n"); fflush(stderr);

    // set the scene rectangle, columns start at 0
    // bearing in mind we may have a spanner that extends across
    // columns, so lets check that too?
    x = x + columns[column];
    foreach(QRectF spanner, spanners) {
        if (spanner.topRight().x() > x) x = spanner.topRight().x();
    }

    // lets see if we need to increase the scene rectangle
    // to show the minimum number of columns?
    int minwidth=SPACING;
    for(int i=0; i<mincols && i<columns.count(); i++)  minwidth += columns[i] + SPACING;
    if (x < minwidth) x= minwidth;

    // now set the scene rectangle
    sceneRect = QRectF(0, 0, x + SPACING, maxy);

    return items;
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

void
ChartSpace::place(LayoutChartSpaceItem &item) const
{
    // the gaps between them stay the same, and so do rows
    double x = SPACING, width = 0;
    for (int i=0; i<item.column && i<columns.count(); i++) x += columns[i] * stretch + SPACING;
    for (int i=item.column; i<item.column + item.span && i<columns.count(); i++) width += columns[i] * stretch + (i > item.column ? SPACING : 0);
    item.geometry = QRectF(x, item.geometry.y(), width, item.geometry.height());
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
    // can't update geom if nothing to see.
    if (items.count() == 0) return;

    bool animated=false;

    // prevent a memory leak
    group->stop();
    delete group;
    group = new QParallelAnimationGroup(this);

    QList<LayoutChartSpaceItem> layout = layoutItems();
    foreach (const LayoutChartSpaceItem &item, layout) item.item->column = item.column;
    fit();

    for (LayoutChartSpaceItem &item : layout) {

        place(item);

        // add to the page if new
        if (!item.onscene) {
            item.item->setGeometry(item.geometry);
            item.item->onscene = true;
            addTile(item.item);

        } else if (item.invisible == false && item.geometry != item.item->geometry()) {

            if (!animate || !isVisible()) { item.item->setGeometry(item.geometry); continue; }

            // we've got an animation to perform -- because we are moving an item
            animated = true;

            // add an animation for this movement
            QPropertyAnimation *animation = new QPropertyAnimation(item.item, "geometry");
            animation->setDuration(300);
            animation->setStartValue(item.item->geometry());
            animation->setEndValue(item.geometry); // moving to here

            // when placing a little feedback helps
            if (item.item->placing) {
                animation->setEasingCurve(QEasingCurve(QEasingCurve::OutBack));
                item.item->placing = false;
            } else animation->setEasingCurve(QEasingCurve(QEasingCurve::OutQuint));

            group->addAnimation(animation);
        } else if (item.invisible && landingzone != item.geometry) {
            landingzone = item.geometry;
            redraw();
        }
    }

    // once they have stopped, there may be others to see
    connect(group, &QParallelAnimationGroup::finished, this, &ChartSpace::viewChanged);
    if (animated) group->start();
}

void
ChartSpace::configChanged(qint32 why)
{
    grayConfig = colouredIconFromPNG(":images/configure.png", GColor(COVERVIEWBACKGROUND).lighter(75));
    whiteConfig = colouredIconFromPNG(":images/configure.png", QColor(100,100,100));
    accentConfig = colouredIconFromPNG(":images/configure.png", QColor(150,150,150));

    grayEdit = colouredIconFromPNG(":images/tile-edit.png", GColor(COVERVIEWBACKGROUND).lighter(75));
    whiteEdit = colouredIconFromPNG(":images/tile-edit.png", QColor(100, 100, 100));
    accentEdit = colouredIconFromPNG(":images/tile-edit.png", QColor(150, 150, 150));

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
    setTall(sceneRect.height());

    if (fits > 0 && zoom() != fits) {
        // straight away if it isn't by much, or it feels unresponsive
        if (!isVisible() || qAbs(fits / zoom() - 1) < 0.01) {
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
    // one that is dragged stays under the mouse
    if (state == DRAG) {
        const QPointF pos = pointer();
        stateData.drag.item->setPos(pos.x()-stateData.drag.offx, pos.y()-stateData.drag.offy);
    }

    if (!isVisible()) return;
    foreach (ChartSpaceItem *item, items) if (item->onscene && inView(item)) item->seen();
}

int
ChartSpace::bottom() const
{
    // except when we're resizing on Y as we are expanding the page by increasing the size of an object
    return state == YRESIZE ? 1000000 : ChartPage::bottom();
}

void
ChartSpace::drawUnder(ChartEngine::DrawList &list) const
{
    if (landingzone.isNull()) return;
    using ChartEngine::Shape;
    QColor color = GColor(CCARDBACKGROUND);
    const QRectF zone = toView(landingzone);
    const double edge = 10 * dpiXFactor * zoom() / 2;
    const QRectF out = zone.adjusted(-edge, -edge, edge, edge), in = zone.adjusted(edge, edge, -edge, -edge);
    auto fill = [&](QPointF a, QPointF b, int alpha) { color.setAlpha(alpha); list.push_back(Shape { Shape::Rect, a, b, color, QColor(), 1, {} }); };
    fill(in.topLeft(), in.bottomRight(), 100);
    fill(out.topLeft(), QPointF(out.right(), in.top()), 200);
    fill(QPointF(out.left(), in.bottom()), out.bottomRight(), 200);
    fill(QPointF(out.left(), in.top()), in.bottomLeft(), 200);
    fill(in.topRight(), QPointF(out.right(), in.bottom()), 200);
}

void
ChartSpace::edgeScroll(bool down)
{
    // already scrolling, so don't move
    if (scrolling) return;
    // we basically scroll the view if the cursor is at or above
    // the top of the view, or at or below the bottom and the mouse
    // is moving away. Needs to work in normal and full screen.
    if (state == DRAG || state == YRESIZE) {

        QPointF pos = viewPointer();

        if (!down && pos.y() <= 0) {

            // at the top of the screen, go up a qtr of a screen
            scrollTo(getViewY() - (seen().height()/4));

        } else if (down && (geometry().height()-pos.y()) <= 0) {

            // at the bottom of the screen, go down a qtr of a screen
            scrollTo(getViewY() + (seen().height()/4));

        }
    }
}

int
ChartSpace::columnCount(int col)
{
    int count = 0;
    for(int i=0; i<items.count(); i++) {
        if (items[i]->column == col)
            count++;
    }
    return count;
}

bool
ChartSpace::grabPressed(PageItem *on, QMouseEvent *event)
{
    ChartSpaceItem *item = static_cast<ChartSpaceItem*>(on);
    const QPointF pos = pointer();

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

    // are we on the boundary of the ChartSpaceItem?
    double offx = pos.x()-item->geometry().x();
    double offy = pos.y()-item->geometry().y();

    if (clickOverride(item, pos)) {

        // thanks we'll take that

    } else if (item->geometry().height()-offy < (gl_near*dpiXFactor)) {

        releaseMouse();
        state = YRESIZE;

        stateData.yresize.item = item;
        stateData.yresize.deep = item->deep;
        stateData.yresize.posy = pos.y();

    } else if (item->geometry().width()-offx < (gl_near*dpiXFactor)) {

        // We can span resize a specific chartspaceitem
        // by pressing SHIFT when we click
        releaseMouse();
        if (event->modifiers() & Qt::ShiftModifier) state = SPAN;
        else state = XRESIZE;

        stateData.xresize.item = item;
        stateData.xresize.column = item->column+item->span-1;
        stateData.xresize.width = columns[item->column];
        stateData.xresize.posx = pos.x();

    } else {

        // we're grabbing a ChartSpaceItem, so lets
        // work out the offset so we can move
        // it around when we start dragging
        releaseMouse();
        state = DRAG;

        item->invisible = true;
        item->setDrag(true);
        item->setZValue(100);

        stateData.drag.item = item;
        stateData.drag.offx = offx;
        stateData.drag.offy = offy;
        stateData.drag.width = columns[item->column];
        landingzone = QRectF();
    }
    return true;
}

void
ChartSpace::grabReleased(QMouseEvent *)
{
    landingzone = QRectF();

    // set back to visible if dragging
    ChartSpaceItem *dragged = NULL;
    if (state == DRAG) {
        dragged = stateData.drag.item;
        dragged->invisible = false;
        dragged->setZValue(10);
        dragged->placing = true;
    }

    // end state;
    state = NONE;

    // drop it down
    updateGeometry();
    updateView();

    // clear drag status once its been placed, regardless
    // we need to leave the item marked as dragging until
    // it has been placed, since it may overlap with another
    // tile based upon where the user dragged it to
    // and we don't want to move tiles out of the way of where
    // it currently is (unplaced, hovering over something)
    // when they release it to drop into place
    if (dragged) dragged->setDrag(false);
}

void
ChartSpace::hovered(PageItem *item)
{
    // are we on the boundary of the ChartSpaceItem?
    const QPointF off = item ? pointer() - item->geometry().topLeft() : QPointF();
    const bool y = item && item->geometry().height()-off.y() < (gl_near*dpiXFactor);
    const bool x = item && !y && item->geometry().width()-off.x() < (gl_near*dpiXFactor);
    if (y == yresizecursor && x == xresizecursor) return;
    yresizecursor = y;
    xresizecursor = x;
    if (x || y) setCursor(y ? Qt::SizeVerCursor : Qt::SizeHorCursor);
    else unsetCursor();
}

void
ChartSpace::grabMoved(QMouseEvent *)
{
    // where is the mouse now?
    const QPointF pos = pointer();

    // check for autoscrolling at edges
    if (state == DRAG || state == YRESIZE) edgeScroll(lasty < pos.y());

    // remember pos
    lasty = pos.y();

    if (state == DRAG && !scrolling) {          // dragging?
        // whilst mouse moves, only update geom when changed
        bool changed = false;

        // move the ChartSpaceItem being dragged
        stateData.drag.item->setPos(pos.x() - stateData.drag.offx, pos.y() - stateData.drag.offy);

        // Nothing to do when mouse is over the landingzone
        if (   landingzone.isNull()
            || ! landingzone.contains(pos)) {
            // What is my target column? Because of spans we can't rely only on overlaps
            int x = SPACING;
            int targetcol = -1;
            for (int i = 0; i < 10; i++) {
                if (pos.x() > x && pos.x() < (x + columns[i] * stretch + SPACING)) {
                    targetcol = i;
                    break;
                }
                x += columns[i] * stretch + SPACING;
            }

            // Do we overlap?
            ChartSpaceItem *over = nullptr;
            for (ChartSpaceItem *item : items) {
                if (item->geometry().contains(pos) && item != stateData.drag.item && item->column == targetcol) {
                    over = item;
                    break;
                }
            }

            // Find
            // * the highest column in active use
            // * all items currently placed in targetcol (excluding the dragged item)
            // This excludes items "only" spanning over this column
            QList<ChartSpaceItem*> columnItems;
            int highestcol = -1;
            for (ChartSpaceItem *item : items) {
                if (item->column == targetcol && item != stateData.drag.item) {
                    columnItems << item;
                }
                highestcol = std::max(highestcol, item->column + item->span - 1);
            }
            std::sort(columnItems.begin(), columnItems.end(), LayoutChartSpaceItem::LayoutChartSpaceItemSort);

            // Correct targetcol if it exceeds highestcol with a (then) empty highestcol
            targetcol = std::min(targetcol, highestcol + 1);
            if (   highestcol >= 0
                && targetcol > highestcol
                && columnCount(highestcol) == 1
                && stateData.drag.item->column == highestcol) {
                targetcol = highestcol;
            }

            if (over != nullptr) {
                if (pos.y() - over->geometry().y() > over->geometry().height() / 2) {
                    // place below the one its over
                    if (   stateData.drag.item->column != over->column
                        || stateData.drag.item->order <= over->order) {
                        stateData.drag.item->column = over->column;
                        stateData.drag.item->order = over->order + 1;
                        changed = true;
                        for (int i = columnItems.indexOf(over); i < columnItems.count(); i++) {
                            if (   columnItems[i]->order > over->order
                                && columnItems[i] != stateData.drag.item) {
                                columnItems[i]->order += 1;
                            }
                        }
                    }
                } else {
                    // place above the one its over
                    if (   stateData.drag.item->column != over->column
                        || stateData.drag.item->order >= over->order) {
                        stateData.drag.item->column = over->column;
                        stateData.drag.item->order = over->order;
                        changed = true;
                        for (ChartSpaceItem *colItem : columnItems) {
                            if (   colItem->order >= (over->order)
                                && colItem != stateData.drag.item) {
                                colItem->order += 1;
                            }
                        }
                    }
                }
            } else {
                if (targetcol < 0) {
                    // create a new column to the right?
                    if (highestcol < 9 && columnCount(0) > 1) {
                        // Drop as new first column
                        // don't keep moving - if we're already alone in column 0 then no move is needed
                        // new col to left
                        for (ChartSpaceItem *item : items) {
                            item->column += 1;
                        }
                        stateData.drag.item->column = 0;
                        stateData.drag.item->order = 0;

                        // shift columns widths to the right
                        for (int i = 9; i > 0; i--) {
                            columns[i] = columns[i - 1];
                        }
                        columns[0] = stateData.drag.width;

                        changed = true;
                    }
                } else if (targetcol <= 9) {
                    if (columnItems.count() > 0) {
                        if (pos.y() > columnItems.last()->geometry().bottom()) {
                            // Append below last
                            if (   stateData.drag.item->column != targetcol
                                || (   stateData.drag.item->column == targetcol
                                    && stateData.drag.item->order <= columnItems.last()->order)) {
                                stateData.drag.item->column = targetcol;
                                stateData.drag.item->order = columnItems.last()->order + 1;
                                changed = true;
                            }
                        } else {
                            // Insert above item
                            for (ChartSpaceItem *colItem : columnItems) {
                                if (! changed && pos.y() < colItem->geometry().top()) {
                                    if (   stateData.drag.item->column != targetcol
                                        || (   stateData.drag.item->column == targetcol
                                            && stateData.drag.item->order >= colItem->order)) {
                                        stateData.drag.item->column = targetcol;
                                        stateData.drag.item->order = colItem->order;
                                        changed = true;
                                    }
                                    if (! changed) {
                                        break;
                                    }
                                }
                                if (changed) {
                                    ++colItem->order;
                                }
                            }
                        }
                    } else {
                        // Add as first item
                        if (   stateData.drag.item->column != targetcol
                            || stateData.drag.item->order != 0) {
                            stateData.drag.item->column = targetcol;
                            stateData.drag.item->order = 0;
                            changed = true;
                        }
                    }
                }
            }
        }

        if (changed || landingzone.isNull()) {
            // drop it down
            updateGeometry();
            updateView();
        }
    } else if (state == YRESIZE) {

        // resize in rows, so in 75px units
        int addrows = (pos.y() - stateData.yresize.posy) / ROWHEIGHT;
        int setdeep = stateData.yresize.deep + addrows;

        //min height
        if (setdeep < 5) setdeep=5; // min of 5 rows

        stateData.yresize.item->deep = setdeep;

        // drop it down
        updateGeometry();
        updateView();

    } else if (state == SPAN) {

        // which column is the cursor currently in?
        int col = columnForX(pos.x());
        int span = stateData.xresize.item->span;
        int newspan = col-stateData.xresize.item->column+1;
        if (span != newspan) stateData.xresize.item->span = newspan;

        // animate
        updateGeometry();
        updateView();


    } else if ( state == XRESIZE) {

        // multiples of 50 (smaller than margin)
        int addblocks = (pos.x() - stateData.xresize.posx) / stretch / 50;
        int setcolumn = stateData.xresize.width + (addblocks * 50);

        // min max width
        if (setcolumn < 800) setcolumn = 800;
        if (setcolumn > 4400) setcolumn = 4400;

        columns[stateData.xresize.column] = setcolumn;

        // animate
        updateGeometry();
        updateView();
    }
}


// for x position, which column is that (starting at column 0) ?
// used when span resizing a chartspace item
int
ChartSpace::columnForX(int x)
{
    int returning = 0;
    int offset = SPACING;
    for(int i=0; i<columns.count(); i++) {
        if (x > offset) returning = i;
        offset += columns[i] * stretch + SPACING;
    }

    return returning;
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
