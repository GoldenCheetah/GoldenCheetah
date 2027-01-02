// SPDX-License-Identifier: GPL-2.0-or-later
#include "RhiCanvas.h"
#include "RhiRenderer.h"
#include "../Surface.h"

#include <QEvent>
#include <QRhiWidget>
#include <QtWidgets/private/qrhiwidget_p.h>

namespace ChartEngine {

namespace {

// It uses whichever graphics API Qt does by default. A window can use only one,
// and web views choose it for the main window
class RhiCanvas : public QRhiWidget
{
public:
    explicit RhiCanvas(Surface *surface) : surface_(surface) {}
    ~RhiCanvas() override { renderer_.reset(); }

protected:
    // On leaving a window, Qt (6.11.3) keeps its pointer to the window's device until
    // the widget is drawn in another. If the window goes first and then the widget,
    // without being drawn again, its destructor uses the pointer and crashes
    bool event(QEvent *e) override
    {
        const bool done = QRhiWidget::event(e);
        if (e->type() == QEvent::WindowAboutToChangeInternal) static_cast<QRhiWidgetPrivate*>(QObjectPrivate::get(this))->rhi = nullptr;
        return done;
    }

    void initialize(QRhiCommandBuffer *) override
    {
        if (renderer_ && rhi_ == rhi()) return; // only the size has changed
        rhi_ = rhi();
        renderer_.reset(new RhiRenderer);
        renderer_->initialize(rhi_, renderTarget()->renderPassDescriptor(), renderTarget()->sampleCount());
    }

    void render(QRhiCommandBuffer *cb) override
    {
        const Surface::Frame f = surface_->frame();
        renderer_->render(cb, renderTarget(), devicePixelRatioF(), f.background, f.base, f.revision, f.overlay);
        surface_->drawn();
    }

    // moved to another window, which has a device of its own
    void releaseResources() override { renderer_.reset(); rhi_ = nullptr; }

private:
    Surface *surface_;
    QRhi *rhi_ = nullptr;
    std::unique_ptr<RhiRenderer> renderer_;
};

}

QWidget *newRhiCanvas(Surface *surface, QWidget *parent, std::function<void()> failed)
{
    // Given its parent once it is made. If its constructor is given it, a window that
    // is already open does not notice that it now has to be drawn by the GPU
    RhiCanvas *canvas = new RhiCanvas(surface);
    canvas->setParent(parent);
    // it is told while it is painting, so it cannot be deleted there and then
    QObject::connect(canvas, &QRhiWidget::renderFailed, parent, failed, Qt::QueuedConnection);
    return canvas;
}

}
