// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartPage.h"
#include "ChartView.h"
#include "Colors.h"
#include "MainWindow.h"
#include "PainterRenderer.h"

#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <cmath>

using namespace ChartEngine;

static const double gl_wheelscale = 6; // units scrolled for each one of the wheel
static const int gl_step = 80;         // and for a press of an arrow key
static const int gl_fade = 300;        // ms
static const double gl_shade = 40;     // pixels that the shadow of a tile may reach

//
// A tile, or a part of one
//
PageItem::PageItem(PageItem *over) : QObject(over), over(over)
{
    if (over) over->parts << this;
}

PageItem::~PageItem()
{
    if (page) page->forget(this);
    if (over) over->parts.removeAll(this);
    // before those who paint over it are deleted
    foreach (PageItem *part, parts) part->over = NULL;
}

void
PageItem::setGeometry(const QRectF &rect)
{
    if (rect == geom) return;
    const bool size = rect.size() != geom.size();
    geom = rect;
    if (size) resized();
    if (over) update();
    else if (page) page->redraw(); // a tile that has only moved is not painted again
}

void
PageItem::setZValue(int z)
{
    this->z = z;
    if (page) { page->sort(); page->redraw(); }
}

void
PageItem::setVisible(bool x)
{
    if (visible == x) return;
    visible = x;
    update();
}

void
PageItem::update()
{
    PageItem *tile = this;
    while (tile->over) tile = tile->over;
    tile->stale = true;
    if (tile->page) tile->page->redraw();
}

void
PageItem::moved()
{
    const PageItem *tile = this;
    while (tile->over) tile = tile->over;
    if (tile->page) tile->page->redraw();
}

void
PageItem::fade()
{
    if (picture && page && page->animates()) {
        before = picture;
        faded.jump(0);
        faded.go(1, gl_fade);
    }
    update();
}

bool
PageItem::isUnderMouse() const
{
    const PageItem *tile = over ? over : this;
    if (!tile->page) return false;
    const QPointF at = tile->page->pointer();
    return geom.contains(over ? at - over->geom.topLeft() : at);
}

void
PageItem::paintAll(QPainter *painter)
{
    painter->save();
    paint(painter);
    painter->restore();
    QList<PageItem*> order = parts;
    std::stable_sort(order.begin(), order.end(), [](PageItem *a, PageItem *b) { return a->z < b->z; });
    foreach (PageItem *part, order) if (part->visible && !part->draws()) part->paintAll(painter);
}

//
// The page
//
ChartPage::ChartPage(MainWindow *mainWindow, QWidget *parent) : QWidget(parent), canvas(this, this, [this]() { setAnimates(animated); redraw(); }), mainWindow(mainWindow)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);

    scrollbar = new QScrollBar(Qt::Vertical, this);
    scrollbar->setSingleStep(gl_step);
    connect(scrollbar, &QScrollBar::valueChanged, this, [this](int y) { if (!settingScrollbar && !scrolling) setViewY(y); });

    scroller = new QPropertyAnimation(this, "viewY", this);
    scroller->setEasingCurve(QEasingCurve::Linear);
    connect(scroller, &QPropertyAnimation::finished, this, [this]() { scrolling = false; setScrollbar(); viewChanged(); });

    canvas.use(true);
}

ChartPage::~ChartPage()
{
    // they may outlive this, but not by much
    foreach (PageItem *item, tiles) item->page = NULL;
}

void
ChartPage::setAnimates(bool on)
{
    animated = on;
    foreach (PageItem *item, tiles) if (item->charts) item->charts->setAnimated(animates());
}

void
ChartPage::setBackground(const QColor &color)
{
    background = color;
    redraw();
}

void
ChartPage::addTile(PageItem *item)
{
    item->page = this;
    tiles << item;
    sort();
    adopt(item);
    redraw();
}

void
ChartPage::adopt(PageItem *item)
{
    if (!item->charts) return;
    item->charts->setGrain(1 / zoom_);
    item->charts->setAnimated(animates());
    item->charts->setPaced(true);
    connect(item->charts, &ChartGroup::changed, this, [this](int what) { redraw(what); });
    connect(item->charts, &ChartGroup::holding, this, [this](bool on) { if (on) setCursor(Qt::ClosedHandCursor); else unsetCursor(); });
}

void
ChartPage::forget(PageItem *item)
{
    tiles.removeAll(item);
    redraw();
}

void
ChartPage::sort()
{
    std::stable_sort(tiles.begin(), tiles.end(), [](PageItem *a, PageItem *b) { return a->z < b->z; });
}

//
// Where everything is
//
void
ChartPage::setZoom(double zoom)
{
    if (zoom <= 0 || zoom == zoom_) return;
    zoom_ = zoom;
    foreach (PageItem *item, tiles) if (item->charts) item->charts->setGrain(1 / zoom_);
    setScrollbar();
    redraw();
    viewChanged();
}

void
ChartPage::setViewY(int y)
{
    if (viewY == y) return;
    viewY = y;
    setScrollbar();
    redraw();
    viewChanged();
    if (!grabbed() && !pressed && !pressedChart) hover(); // another tile may be there now
}

int
ChartPage::bottom() const
{
    return qMax(0, int(std::ceil(tall - view.height() / zoom_)));
}

void
ChartPage::setTall(double units)
{
    tall = units;
    setScrollbar();
}

void
ChartPage::setScrollbar()
{
    settingScrollbar = true;
    const int most = qMax(0, int(std::ceil(tall - view.height() / zoom_)));
    scrollbar->setRange(0, most);
    scrollbar->setPageStep(view.height() / zoom_);
    scrollbar->setValue(viewY);
    scrollbar->setEnabled(most > 0);
    settingScrollbar = false;
}

void
ChartPage::scrollTo(int y)
{
    y = qBound(0, y, qMax(0, bottom()));
    if (y == viewY) return;

    // it is tedious to wait for a small one
    if (qAbs(viewY - y) < 20 || !animates()) {
        scroller->stop();
        scrolling = false;
        setViewY(y);
        return;
    }
    scrolling = true;
    scroller->stop();
    scroller->setDuration(scrollTime(qAbs(viewY - y)));
    scroller->setStartValue(viewY);
    scroller->setEndValue(y);
    scroller->start();
}

void
ChartPage::resizeEvent(QResizeEvent *)
{
    const int bar = scrollbar->sizeHint().width();
    view = QRect(0, 0, qMax(1, width() - bar), qMax(1, height()));
    scrollbar->setGeometry(view.width(), 0, bar, height());
    canvas.widget()->setGeometry(view);
    setScrollbar();
    redraw();
    viewChanged();
}

//
// Drawing
//
void
ChartPage::redraw(int what)
{
    if (what == ChartScene::Nothing) return;
    dirty |= what;
    canvas.widget()->update();
}

void
ChartPage::repaintTiles()
{
    foreach (PageItem *item, tiles) item->stale = true;
    redraw();
}

QRectF
ChartPage::place(const PageItem *item) const
{
    // everything on it goes with it, so that nothing moves by a pixel against the rest when it scrolls
    const double ratio = devicePixelRatioF();
    const QPointF at = (toView(item->geom.topLeft()) - QPointF(0, item->raised())) * ratio;
    return QRectF(QPointF(std::round(at.x()), std::round(at.y())) / ratio, item->geom.size() * zoom_);
}

void
ChartPage::refresh(PageItem *item)
{
    // What it was is good enough while something else moves, as long as nothing on it did
    if (item->picture && !item->stale && item->size == item->geom.size() && item->zoom == zoom_ * devicePixelRatioF()) return;

    const double ratio = devicePixelRatioF(), scale = zoom_ * ratio;
    const QSize pixels(qMax(1, qRound(item->geom.width() * scale)), qMax(1, qRound(item->geom.height() * scale)));
    QImage image(pixels, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        painter.setFont(font());
        painter.scale(scale, scale);
        item->stale = false; // first, so that it can ask to be painted again
        item->paintAll(&painter);
    }
    image.convertTo(QImage::Format_RGBA8888_Premultiplied); // which is what the GPU takes
    item->picture = std::make_shared<const QImage>(std::move(image));
    item->size = item->geom.size();
    item->zoom = scale;
    painted_++;
    if (item->before && item->before->size() != item->picture->size()) item->before.reset();
}

void
ChartPage::drawCharts(DrawList &list, const PageItem *item, Layer layer) const
{
    const size_t first = list.size();
    if (layer == Base) {
        foreach (const PageItem *part, item->parts) {
            if (!part->visible || !part->draws()) continue;
            list.push_back(Clip { QRectF(QPointF(0, 0), item->geom.size()) });
            part->draw(list);
        }
        if (list.size() != first) {
            list.push_back(Clip {});
            ChartEngine::place(list, first, place(item).topLeft(), zoom_);
        }
    }
    if (item->charts && item->chartsShown) drawScenes(list, item, layer);
}

void
ChartPage::drawScenes(DrawList &list, const PageItem *item, Layer layer) const
{
    const size_t first = list.size();
    const QRectF all(QPointF(0, 0), item->chartsAt.size());
    list.push_back(Clip { all });
    if (layer == Base) item->charts->draw(list, all);
    else if (layer == Words) item->charts->drawWords(list, all);
    else {
        item->charts->drawOverlay(list, all);
        if (ringed && item == keyed) ChartEngine::drawFocus(list, all);
    }
    if (list.size() == first + 1) { list.pop_back(); return; }
    ChartEngine::place(list, first, place(item).topLeft() + item->chartsAt.topLeft() * zoom_, zoom_);
    list.push_back(Clip {});
}

Surface::Frame
ChartPage::frame()
{
    // after a rest the clock starts again, so that nothing jumps
    const double ms = more && clock.isValid() ? qMin(100.0, clock.nsecsElapsed() / 1e6) : 0;
    clock.start();
    if (more) dirty |= ChartScene::Everything; // even if this is the last of it
    more = false;
    const QRectF all(QPointF(0, 0), QSizeF(view.size()));
    foreach (PageItem *item, tiles) {
        more |= item->advance(ms);
        if (item->before) {
            if (item->faded.advance(ms)) more = true;
            else item->before.reset();
        }
        if (!item->charts || !item->visible || !item->charts->moving() || !place(item).intersects(all)) continue;
        more |= item->charts->advance(ms);
        dirty |= ChartScene::Everything;
    }
    if (more) dirty |= ChartScene::Everything;

    const int what = dirty;
    dirty = 0; // first, as a tile may ask to be painted again while it is
    if ((what & ChartScene::Everything) == ChartScene::Everything) {
        base.clear();
        drawUnder(base);
        bool between = false;
        foreach (PageItem *item, tiles) {
            if (!item->visible || item->geom.isEmpty()) continue;
            const QRectF at = place(item);
            if (item->z >= Front && !between) { drawBetween(base); between = true; }
            if (at.adjusted(-gl_shade, -gl_shade, gl_shade, gl_shade).intersects(all)) item->drawBelow(base, at);
            if (!at.intersects(all)) {
                // it is painted again when it comes back, unless that is likely to be soon
                if (!at.intersects(all.adjusted(0, -all.height(), 0, all.height()))) item->picture.reset();
                item->before.reset();
                continue;
            }
            refresh(item);
            const QRectF to(at.topLeft(), QSizeF(item->picture->size()) / devicePixelRatioF());
            if (item->before) base.push_back(Picture { item->before, to }); // under it, so that what is the same in both stays as it is
            base.push_back(Picture { item->picture, to, item->before ? item->faded.now() : 1 });
            drawCharts(base, item, Base);
            item->drawAbove(base, at);
        }
        if (!between) drawBetween(base);
        revision++;
    }
    if (what) {
        overlay.clear();
        foreach (PageItem *item, tiles) if (item->visible && place(item).intersects(all)) drawCharts(overlay, item, Overlay);
    }
    frames_++;
    return { base, revision, overlay, background };
}

void
ChartPage::drawn()
{
    if (more || dirty) canvas.widget()->update();
}

void
ChartPage::paintTo(QPainter &p)
{
    p.save();
    p.setClipRect(view);
    p.fillRect(view, background);
    foreach (PageItem *item, tiles) {
        const QRectF at = place(item);
        if (!item->visible || !at.intersects(QRectF(view))) continue;
        DrawList under;
        item->drawBelow(under, at);
        ChartEngine::paint(p, under, 1, true);
        p.save();
        p.translate(at.topLeft());
        p.scale(zoom_, zoom_);
        p.setClipRect(QRectF(QPointF(0, 0), item->geom.size()), Qt::IntersectClip);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        item->paintAll(&p);
        p.restore();
        DrawList list;
        drawCharts(list, item, Base);
        drawCharts(list, item, Words);
        ChartEngine::paint(p, list, 1, true);
    }
    p.restore();
}

//
// The mouse
//
PageItem *
ChartPage::tileAt(QPointF at) const
{
    for (int i=tiles.count()-1; i>=0; i--) if (tiles[i]->visible && tiles[i]->geom.contains(at)) return tiles[i];
    return NULL;
}

ChartPage::Under
ChartPage::under(QPointF at) const
{
    Under found;
    found.tile = tileAt(at);
    if (!found.tile) return found;
    const QPointF on = at - found.tile->geom.topLeft();
    foreach (PageItem *part, found.tile->parts)
        if (part->visible && part->geom.contains(on) && (!found.part || part->z >= found.part->z)) found.part = part;
    found.chart = !found.part && found.tile->charts && found.tile->chartsShown && found.tile->chartsAt.contains(on);
    return found;
}

bool
ChartPage::answered(QPointF at) const
{
    const Under now = under(at);
    return (now.part && now.part->answers()) || (now.chart && now.tile->chartsAnswer);
}

void
ChartPage::hover()
{
    hover(mouse == nowhere ? Under() : under(pointer()));
}

void
ChartPage::hover(const Under &now)
{
    const PageMouse enter { PageMouse::Enter }, move { PageMouse::Move }, leave { PageMouse::Leave };

    // anything told of this may delete a tile, so look before each one
    const QPointer<PageItem> tile = now.tile, part = now.part && now.part->answers() ? now.part : NULL,
                             chart = now.chart && now.tile->chartsAnswer ? now.tile : NULL;
    if (overChart && overChart != chart) {
        QPointer<PageItem> was = overChart;
        overChart = NULL;
        if (was->charts) was->charts->leave();
        if (was) was->chartHovered();
    }
    if (overPart && overPart != part) { PageItem *was = overPart; overPart = NULL; was->mouse(leave); }
    if (overTile && overTile != tile) { PageItem *was = overTile; overTile = NULL; was->mouse(leave); }

    if (tile && overTile != tile) { overTile = tile; tile->mouse(enter); }
    if (part && overPart != part) { overPart = part; part->mouse(enter); }
    if (tile) tile->mouse(move);
    if (part) part->mouse(move);
    if (chart) {
        overChart = chart;
        chart->charts->move(onCharts(chart, pointer()));
        if (chart) chart->chartHovered();
    }
    hovered(tile && !now.part && !now.chart ? tile.data() : NULL);
}

void
ChartPage::releaseMouse()
{
    foreach (PageItem *item, tiles) if (item->charts) item->charts->forget();
    pressed = pressedChart = NULL;
    hover(Under());
}

bool
ChartPage::event(QEvent *event)
{
    if (event->type() == QEvent::Enter) mouse = static_cast<QEnterEvent*>(event)->globalPosition().toPoint();
    else if (event->type() == QEvent::Leave) {
        mouse = nowhere;
        if (!grabbed() && !pressed && !pressedChart) hover();
    }
    return QWidget::event(event);
}

void
ChartPage::hideEvent(QHideEvent *)
{
    mouse = nowhere;
    if (!grabbed()) releaseMouse();
}

void
ChartPage::mouseMoveEvent(QMouseEvent *event)
{
    mouse = event->globalPosition().toPoint();
    if (!grabbed() && (pressed || pressedChart) && !(event->buttons() & Qt::LeftButton)) releaseMouse(); // it was let go of somewhere else
    if (grabbed()) grabMoved(event);
    else if (pressedChart) pressedChart->charts->move(onCharts(pressedChart, pointer()));
    else if (pressed) pressed->mouse(PageMouse { PageMouse::Drag });
    else hover();
}

void
ChartPage::mousePressEvent(QMouseEvent *event)
{
    mouse = event->globalPosition().toPoint();
    if (event->button() != Qt::LeftButton || grabbed() || pressed || pressedChart) return;

    hover(); // it may have come here without moving
    if (grabEdge(event)) return;
    const Under now = under(pointer());
    if (keyed && (!now.chart || now.tile != keyed)) letKeysGo();
    if (now.chart) {
        if (now.tile->chartsAnswer && now.tile->charts->press(onCharts(now.tile, pointer()))) { pressedChart = keyed = now.tile; ringed = false; }
    } else if (now.part) {
        if (!now.part->answers()) return;
        pressed = now.part;
        now.part->mouse(PageMouse { PageMouse::Press });
    } else if (now.tile && !grabPressed(now.tile, event)) {
        // which may have deleted it
        if (!tiles.contains(now.tile) || grabbed()) return;
        pressed = now.tile;
        now.tile->mouse(PageMouse { PageMouse::Press });
    }
}

void
ChartPage::mouseReleaseEvent(QMouseEvent *event)
{
    mouse = event->globalPosition().toPoint();
    if (event->button() != Qt::LeftButton) return;

    // a click may go to another activity, or close this
    QPointer<ChartPage> here(this);
    if (grabbed()) grabReleased(event);
    else if (pressedChart) {
        QPointer<PageItem> was = pressedChart;
        pressedChart = NULL;
        was->charts->release(onCharts(was, pointer()));
    } else if (pressed) {
        QPointer<PageItem> was = pressed;
        pressed = NULL;
        was->mouse(PageMouse { PageMouse::Release });
    }
    if (here && isVisible() && !grabbed()) hover();
}

void
ChartPage::mouseDoubleClickEvent(QMouseEvent *event)
{
    mouse = event->globalPosition().toPoint();
    const Under now = under(pointer());
    if (now.chart && now.tile->chartsAnswer && !grabbed()) now.tile->charts->doubleClick(onCharts(now.tile, pointer()));
    else if (now.tile && !now.chart && !now.part && !grabbed()) doubleClicked(now.tile);
}

void
ChartPage::wheelEvent(QWheelEvent *event)
{
    mouse = event->globalPosition().toPoint();
    event->accept();
    const QPoint turned = event->angleDelta();
    const int delta = turned.y() ? turned.y() : turned.x(); // some systems turn it with a modifier
    const Under now = under(pointer());

    // whoever is under the mouse may have a use for it, or it scrolls the page
    if (!grabbed()) {
        if (now.chart && now.tile->chartsAnswer && now.tile->charts->wheel(onCharts(now.tile, pointer()), delta / 120.0, event->modifiers() & Qt::ControlModifier)) return;
        if (now.tile && !now.chart && now.tile->mouse(PageMouse { PageMouse::Wheel, delta })) return;
    }
    scrollTo(viewY - delta * gl_wheelscale);
}

// the arrows are for the page again
void
ChartPage::letKeysGo()
{
    keyed = NULL;
    ringed = false;
    redraw();
}

void
ChartPage::sayKeyed()
{
    ChartEngine::say(this, keyed->called() + ". " + keyed->charts->sentence());
}

bool
ChartPage::chartKey(QKeyEvent *event)
{
    if (!keyed || !keyed->visible || !keyed->charts || !keyed->chartsAnswer) return false;
    if (!ChartEngine::key(*keyed->charts, event)) {
        // with nothing left to let go of, the keys are for the page again
        if (event->key() == Qt::Key_Escape) letKeysGo();
        return false;
    }
    sayKeyed();
    return true;
}

bool
ChartPage::keyTo(bool next)
{
    // in the order that they are read
    QList<PageItem*> can;
    foreach (PageItem *item, tiles) if (item->visible && item->charts && item->chartsShown && item->chartsAnswer && item->charts->count()) can << item;
    std::stable_sort(can.begin(), can.end(), [](PageItem *a, PageItem *b) { return a->geom.top() != b->geom.top() ? a->geom.top() < b->geom.top() : a->geom.left() < b->geom.left(); });
    const int at = can.indexOf(keyed), to = at < 0 ? (next ? 0 : can.count() - 1) : at + (next ? 1 : -1);
    if (to < 0 || to >= can.count()) { letKeysGo(); return false; }
    keyed = can[to];
    ringed = true;
    const QRectF where = keyed->geom;
    if (where.top() < viewY || where.bottom() > viewY + view.height() / zoom_) scrollTo(int(where.top()) - gl_step / 2);
    sayKeyed();
    redraw();
    return true;
}

bool
ChartPage::focusNextPrevChild(bool next)
{
    return keyTo(next) || QWidget::focusNextPrevChild(next);
}

void
ChartPage::focusInEvent(QFocusEvent *event)
{
    if (event->reason() != Qt::TabFocusReason && event->reason() != Qt::BacktabFocusReason) return;
    keyed = NULL;
    keyTo(event->reason() == Qt::TabFocusReason);
}

void
ChartPage::focusOutEvent(QFocusEvent *)
{
    ringed = false;
    redraw();
}

void
ChartPage::keyPressEvent(QKeyEvent *event)
{
    if (chartKey(event)) return;
    const int screen = view.height() / zoom_;
    switch (event->key()) {
    case Qt::Key_Home: scrollTo(0); break;
    case Qt::Key_End: scrollTo(tall); break;
    case Qt::Key_PageDown: scrollTo(viewY + screen); break;
    case Qt::Key_PageUp: scrollTo(viewY - screen); break;
    case Qt::Key_Down: scrollTo(viewY + gl_step); break;
    case Qt::Key_Up: scrollTo(viewY - gl_step); break;
    default: QWidget::keyPressEvent(event);
    }
}

void ChartPage::dragEnterEvent(QDragEnterEvent *event) { mainWindow->dragEnterEvent(event); }
void ChartPage::dragLeaveEvent(QDragLeaveEvent *event) { mainWindow->dragLeaveEvent(event); }
void ChartPage::dragMoveEvent(QDragMoveEvent *event) { mainWindow->dragMoveEvent(event); }
void ChartPage::dropEvent(QDropEvent *event) { mainWindow->dropEvent(event); }
