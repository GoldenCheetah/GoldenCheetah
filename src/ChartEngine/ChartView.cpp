// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartView.h"
#include "PainterRenderer.h"
#include "rhi/RhiCanvas.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QSvgGenerator>

namespace ChartEngine {

namespace {

class PainterCanvas : public QWidget
{
public:
    PainterCanvas(Surface *surface, QWidget *parent) : QWidget(parent), surface_(surface) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        const Surface::Frame f = surface_->frame();
        QPainter p(this);
        p.fillRect(rect(), f.background);
        paint(p, f.base, devicePixelRatioF());
        paint(p, f.overlay, devicePixelRatioF());
        surface_->drawn();
    }

private:
    Surface *surface_;
};

}

QWidget *newPainterCanvas(Surface *surface, QWidget *parent) { return new PainterCanvas(surface, parent); }

ChartView::ChartView(QWidget *parent, Renderer renderer) : QWidget(parent)
{
    setMouseTracking(true);
    connect(&charts_, &ChartGroup::changed, this, &ChartView::redraw);
    connect(&charts_, &ChartGroup::clicked, this, &ChartView::clicked);
    connect(&charts_, &ChartGroup::holding, this, [this](bool on) { if (on) setCursor(Qt::ClosedHandCursor); else unsetCursor(); });
    use(renderer);
}

void ChartView::use(Renderer renderer)
{
    renderer_ = renderer;
    if (canvas_) canvas_->deleteLater();
    auto failed = [this]() {
        if (renderer_ == Painter) return; // it may say so more than once
        use(Painter);
        emit rendererFailed();
    };
    canvas_ = renderer == Gpu ? newRhiCanvas(this, this, failed) : newPainterCanvas(this, this);
    canvas_->setAttribute(Qt::WA_TransparentForMouseEvents);
    canvas_->setGeometry(rect());
    canvas_->lower(); // below any widgets that share the page
    canvas_->show();
    charts_.setAnimated(renderer != Painter);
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
    canvas_->update();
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
    }
    dirty_ = 0;
    frames_++;
    return { base_, revision_, overlay_, background_ };
}

void ChartView::drawn() { if (more_) canvas_->update(); }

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
    p.save();
    p.setClipRect(rect());
    p.fillRect(rect(), background_);
    paint(p, list, 1, true);
    p.restore();
}

void ChartView::showCanvas(bool on) { canvas_->setVisible(on); }

void ChartView::resizeEvent(QResizeEvent *)
{
    canvas_->setGeometry(rect());
    if (charts_.count() == 1 && !placed_) charts_.scene()->setRect(QRectF(rect()));
    redraw(ChartScene::Everything);
}

void ChartView::mouseMoveEvent(QMouseEvent *e)
{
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

}
