// SPDX-License-Identifier: GPL-2.0-or-later
#include "Canvas.h"
#include "PainterRenderer.h"
#include "rhi/RhiCanvas.h"

#include <QPainter>
#include <QWidget>
#include <utility>

namespace ChartEngine {

namespace {

bool gl_gpu = true;
std::function<void()> gl_failed;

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

void Canvas::setGpu(bool on) { gl_gpu = on; }
void Canvas::setFailed(std::function<void()> failed) { gl_failed = std::move(failed); }

Canvas::Canvas(Surface *surface, QWidget *parent, std::function<void()> changed) : surface_(surface), parent_(parent), changed_(std::move(changed)) {}

void Canvas::use(bool gpu)
{
    const bool first = !widget_;
    const QRect at = first ? parent_->rect() : widget_->geometry();
    if (widget_) widget_->deleteLater();
    gpu_ = gpu && gl_gpu;
    widget_ = gpu_ ? newRhiCanvas(surface_, parent_, [this]() {
        if (!gpu_) return; // it may say so more than once
        use(false);
        if (gl_failed) std::exchange(gl_failed, nullptr)();
    }) : new PainterCanvas(surface_, parent_);
    widget_->setAttribute(Qt::WA_TransparentForMouseEvents);
    widget_->setGeometry(at);
    widget_->lower(); // below any widgets that share the page
    widget_->show();
    if (!first) changed_();
}

}
