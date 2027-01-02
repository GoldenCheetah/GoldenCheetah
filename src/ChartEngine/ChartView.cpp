// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartView.h"
#include "PainterRenderer.h"

#include <QAccessible>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QPalette>
#include <QPainter>
#include <QPointer>
#include <QSvgGenerator>

namespace ChartEngine {

ChartView::ChartView(QWidget *parent, Renderer renderer) : QWidget(parent), canvas_(this, this, [this]() { canvasChanged(); })
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    connect(&charts_, &ChartGroup::changed, this, &ChartView::redraw);
    connect(&charts_, &ChartGroup::clicked, this, &ChartView::clicked);
    connect(&charts_, &ChartGroup::holding, this, [this](bool on) { if (on) setCursor(Qt::ClosedHandCursor); else unsetCursor(); });
    charts_.setPaced(true);
    canvas_.use(renderer == Gpu);
    canvasChanged();
}

void ChartView::canvasChanged()
{
    charts_.setAnimated(canvas_.usesGpu());
    redraw(ChartScene::Everything);
}

ChartScene *ChartView::add()
{
    ChartScene *s = charts_.add();
    if (charts_.count() == 1 && !placed_) s->setRect(QRectF(rect()));
    return s;
}

void ChartView::redraw(int what)
{
    if (what == ChartScene::Nothing) return;
    dirty_ |= what;
    canvas_.widget()->update();
}

ChartView::Frame ChartView::frame()
{
    // after a rest the clock starts again, so that nothing jumps
    const double ms = more_ && clock_.isValid() ? std::min(100.0, clock_.nsecsElapsed() / 1e6) : 0;
    clock_.start();
    more_ = beforeFrame && beforeFrame(ms);
    if (more_) dirty_ |= ChartScene::Everything;
    if (charts_.moving()) {
        dirty_ |= ChartScene::Everything;
        more_ |= charts_.advance(ms);
    }
    if ((dirty_ & ChartScene::Everything) == ChartScene::Everything) {
        base_.clear();
        charts_.draw(base_, QRectF(rect())); // not what is scrolled away
        revision_++;
    }
    if (dirty_) {
        overlay_.clear();
        charts_.drawOverlay(overlay_, QRectF(rect()));
        if (ringed_) drawFocus(overlay_, QRectF(rect()));
    }
    dirty_ = 0;
    frames_++;
    return { base_, revision_, overlay_, background_ };
}

void ChartView::drawn() { if (more_) canvas_.widget()->update(); }

void ChartView::saveSvg(const QString &file)
{
    QSvgGenerator svg;
    svg.setFileName(file);
    svg.setSize(size());
    svg.setViewBox(rect());
    QPainter p(&svg);
    paintTo(p);
}

void ChartView::paintTo(QPainter &p)
{
    DrawList list;
    charts_.draw(list, QRectF(rect()));
    charts_.drawWords(list, QRectF(rect()));
    p.save();
    p.setClipRect(rect());
    p.fillRect(rect(), background_);
    paint(p, list, 1, true);
    p.restore();
}

void ChartView::showCanvas(bool on) { canvas_.widget()->setVisible(on); }

void ChartView::resizeEvent(QResizeEvent *)
{
    canvas_.widget()->setGeometry(rect());
    if (charts_.count() == 1 && !placed_) charts_.scene()->setRect(QRectF(rect()));
    redraw(ChartScene::Everything);
}

void ChartView::mouseMoveEvent(QMouseEvent *e)
{
    if (charts_.pressed() && !(e->buttons() & Qt::LeftButton)) charts_.forget(); // it was let go of somewhere else
    if (!charts_.move(e->position())) e->ignore();
}

void ChartView::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton || !charts_.press(e->position())) e->ignore();
}

void ChartView::mouseReleaseEvent(QMouseEvent *e)
{
    e->ignore();
    // nothing after it, as this may be deleted by whoever is told of a click
    QPointer<ChartView> here(this);
    if (charts_.release(e->position()) && here) e->accept();
}

void ChartView::mouseDoubleClickEvent(QMouseEvent *e) { charts_.doubleClick(e->position()); }

void ChartView::wheelEvent(QWheelEvent *e)
{
    const double steps = (e->angleDelta().y() ? e->angleDelta().y() : e->angleDelta().x()) / 120.0; // some systems turn it with a modifier
    if (!charts_.wheel(e->position(), steps, e->modifiers() & Qt::ControlModifier)) e->ignore(); // so that the page scrolls
}

void ChartView::leaveEvent(QEvent *) { charts_.leave(); }

void ChartView::hideEvent(QHideEvent *) { charts_.forget(); }

void ChartView::keyPressEvent(QKeyEvent *e)
{
    if (!key(charts_, e)) { e->ignore(); return; }
    e->accept();
    say(this, charts_.sentence());
}

// it shows that it has the keyboard when that is how it was reached
void ChartView::focusInEvent(QFocusEvent *e)
{
    ringed_ = e->reason() == Qt::TabFocusReason || e->reason() == Qt::BacktabFocusReason;
    if (ringed_) say(this, charts_.sentence());
    redraw(ChartScene::Overlay);
}

void ChartView::focusOutEvent(QFocusEvent *)
{
    ringed_ = false;
    redraw(ChartScene::Overlay);
}

bool key(ChartGroup &charts, const QKeyEvent *e)
{
    return !(e->modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier)) && charts.key(e->key(), e->modifiers() & Qt::ShiftModifier);
}

void say(QWidget *who, const QString &what)
{
    if (who->accessibleDescription() == what) return;
    who->setAccessibleDescription(what);
    if (!QAccessible::isActive() || what.isEmpty()) return;
    QAccessibleAnnouncementEvent event(who, what);
    QAccessible::updateAccessibility(&event);
}

void drawFocus(DrawList &list, const QRectF &r)
{
    Shape ring { Shape::Card, r.topLeft(), r.bottomRight(), QGuiApplication::palette().color(QPalette::Highlight), QColor(), 1, {} };
    ring.ring = 2;
    list.push_back(ring);
}

}
