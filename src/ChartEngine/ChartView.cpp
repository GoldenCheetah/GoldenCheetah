// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartView.h"
#include "PainterRenderer.h"
#include "rhi/RhiCanvas.h"

#include <QMouseEvent>
#include <QPainter>
#include <QSvgGenerator>

namespace ChartEngine {

namespace {

class PainterCanvas : public QWidget
{
public:
    explicit PainterCanvas(ChartView *view) : QWidget(view), view_(view) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        const ChartView::Frame f = view_->frame();
        QPainter p(this);
        p.fillRect(rect(), f.background);
        paint(p, f.base, devicePixelRatioF());
        paint(p, f.overlay, devicePixelRatioF());
        view_->drawn();
    }

private:
    ChartView *view_;
};

}

ChartView::ChartView(QWidget *parent, Renderer renderer) : QWidget(parent)
{
    setMouseTracking(true);
    hold_.setSingleShot(true);
    hold_.setInterval(400);
    connect(&hold_, &QTimer::timeout, this, [this]() {
        if (!pressed_) return;
        redraw(pressed_->hold());
        setCursor(Qt::ClosedHandCursor);
    });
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
    canvas_ = renderer == Gpu ? newRhiCanvas(this, failed) : renderer == Image ? newImageCanvas(this, failed) : new PainterCanvas(this);
    canvas_->setAttribute(Qt::WA_TransparentForMouseEvents);
    canvas_->setGeometry(rect());
    canvas_->lower(); // below any widgets that share the page
    canvas_->show();
    for (auto &s : scenes_) s->setAnimated(renderer != Painter);
    redraw(ChartScene::Everything);
}

ChartScene *ChartView::add()
{
    scenes_.push_back(std::make_unique<ChartScene>());
    ChartScene *s = scenes_.back().get();
    s->setAnimated(renderer_ != Painter);
    s->setGrain(grain_);
    if (scenes_.size() == 1 && !placed_) s->setRect(QRectF(rect()));
    return s;
}

void ChartView::setCount(int count)
{
    while (this->count() < count) add();
    if (this->count() == count) return;
    // the mouse may be over one of those that go
    hold_.stop();
    over_ = pressed_ = nullptr;
    scenes_.resize(size_t(count));
    redraw(ChartScene::Everything);
}

void ChartView::setGrain(double grain)
{
    grain_ = grain;
    for (auto &s : scenes_) s->setGrain(grain);
}

void ChartView::redraw(ChartScene::Redraw what)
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
    for (auto &s : scenes_) if (s->moving()) {
        dirty_ |= ChartScene::Everything;
        more_ |= s->advance(ms);
    }
    if ((dirty_ & ChartScene::Everything) == ChartScene::Everything) {
        base_.clear();
        for (auto &s : scenes_) if (s->rect().intersects(QRectF(rect()))) s->draw(base_); // not what is scrolled away
        revision_++;
    }
    if (dirty_) {
        overlay_.clear();
        for (auto &s : scenes_) if (s->rect().intersects(QRectF(rect()))) s->drawOverlay(overlay_);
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
    for (auto &s : scenes_) if (s->rect().intersects(QRectF(rect()))) s->draw(list);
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
    if (scenes_.size() == 1 && !placed_) scenes_[0]->setRect(QRectF(rect()));
    redraw(ChartScene::Everything);
}

ChartScene *ChartView::under(QPointF at) const
{
    for (auto s = scenes_.rbegin(); s != scenes_.rend(); ++s) if ((*s)->rect().contains(at)) return s->get();
    return nullptr;
}

void ChartView::mouseMoveEvent(QMouseEvent *e)
{
    // whatever took the press has the mouse until the button is let go
    ChartScene *s = pressed_ ? pressed_ : under(e->position());
    if (over_ && over_ != s) redraw(over_->leave());
    over_ = s;
    if (s) redraw(s->move(e->position()));
    else e->ignore();
}

void ChartView::mousePressEvent(QMouseEvent *e)
{
    ChartScene *s = under(e->position());
    if (e->button() != Qt::LeftButton || !s || !s->press(e->position())) { e->ignore(); return; }
    pressed_ = s;
    hold_.start();
    redraw(ChartScene::Everything);
}

void ChartView::mouseReleaseEvent(QMouseEvent *e)
{
    hold_.stop();
    unsetCursor();
    ChartScene *s = pressed_;
    pressed_ = nullptr;
    if (!s) { e->ignore(); return; }
    redraw(s->release(e->position()));
    const ChartScene::Pick pick = s->clicked();
    // last, because whoever hears it may delete the chart
    if (pick.sample >= 0) emit clicked(s, pick.series, pick.sample);
}

void ChartView::mouseDoubleClickEvent(QMouseEvent *e)
{
    hold_.stop();
    pressed_ = nullptr;
    if (ChartScene *s = under(e->position())) redraw(s->doubleClick(e->position()));
}

void ChartView::wheelEvent(QWheelEvent *e)
{
    ChartScene *s = under(e->position());
    const double steps = (e->angleDelta().y() ? e->angleDelta().y() : e->angleDelta().x()) / 120.0; // some systems turn it with a modifier
    const auto wanted = s ? s->wheel(e->position(), steps, e->modifiers() & Qt::ControlModifier) : std::nullopt;
    if (wanted) redraw(*wanted);
    else e->ignore(); // so that the page scrolls
}

void ChartView::leaveEvent(QEvent *)
{
    if (over_ && !pressed_) { redraw(over_->leave()); over_ = nullptr; }
}

}
