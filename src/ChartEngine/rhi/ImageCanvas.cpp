// SPDX-License-Identifier: GPL-2.0-or-later
#include "RhiCanvas.h"
#include "RhiRenderer.h"
#include "../ChartView.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QPainter>
#include <QPaintEngine>
#include <QWidget>
#include <cmath>

// For a chart in a QGraphicsScene, where a QRhiWidget is not supported. The GPU draws it
// into an image, as large as it is on the screen and not as it is in the scene, so that
// text is sharp however far the scene is zoomed. The image is painted until something
// changes, since a scene paints its items far more often than that. It goes when the
// Overview has a surface of its own, see doc/agents/CHARTING.md 6.4
namespace ChartEngine {

namespace {

// One for all of them, so that samples are sent to it once however many charts show them
struct Device
{
    std::unique_ptr<QOffscreenSurface> surface;
    std::unique_ptr<QRhi> rhi;

    Device()
    {
#if defined(Q_OS_MACOS)
        QRhiMetalInitParams params;
        rhi.reset(QRhi::create(QRhi::Metal, &params));
#elif defined(Q_OS_WIN)
        QRhiD3D11InitParams params;
        rhi.reset(QRhi::create(QRhi::D3D11, &params));
#elif QT_CONFIG(opengl)
        QRhiGles2InitParams params;
        surface.reset(QRhiGles2InitParams::newFallbackSurface());
        params.fallbackSurface = surface.get();
        rhi.reset(QRhi::create(QRhi::OpenGLES2, &params));
#endif
    }

    static std::shared_ptr<Device> get()
    {
        static std::weak_ptr<Device> shared;
        auto device = shared.lock();
        if (!device) shared = device = std::make_shared<Device>();
        return device;
    }
};

class ImageCanvas : public QWidget
{
public:
    ImageCanvas(ChartView *view, std::function<void()> failed) : QWidget(view), view_(view), failed_(failed) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const QPaintEngine::Type type = p.paintEngine()->type();
        if (type == QPaintEngine::SVG || type == QPaintEngine::Pdf || type == QPaintEngine::Picture) {
            view_->paintTo(p); // exported as lines and text
            return;
        }

        // how large a pixel of ours is on whatever this is painted on
        const QTransform to = p.deviceTransform();
        const double ratio = std::hypot(to.m11(), to.m12());
        if (ratio <= 0 || size().isEmpty()) return;
        view_->setGrain(p.paintEngine()->paintDevice()->devicePixelRatioF() / ratio);

        if (view_->waiting() || image_.isNull() || size() != size_ || ratio != ratio_) {
            if (!draw(ratio)) {
                // not while it is painting, as this will be deleted
                QMetaObject::invokeMethod(view_, failed_, Qt::QueuedConnection);
                return;
            }
            size_ = size();
            ratio_ = ratio;
            view_->drawn();
        }

        // on whole pixels, or it would be blurred
        p.translate((std::round(to.dx()) - to.dx()) / ratio, (std::round(to.dy()) - to.dy()) / ratio);
        p.scale(1 / drawnAt_, 1 / drawnAt_);
        p.drawImage(0, 0, image_);
    }

private:
    bool draw(double ratio);

    ChartView *view_;
    std::function<void()> failed_;
    QSize size_;
    double ratio_ = 0, drawnAt_ = 1; // the same, unless that is more than the GPU can do

    // in this order, as each needs those before it when it is destroyed
    std::shared_ptr<Device> device_;
    std::unique_ptr<QRhiTexture> texture_;
    std::unique_ptr<QRhiTextureRenderTarget> target_;
    std::unique_ptr<QRhiRenderPassDescriptor> pass_;
    std::unique_ptr<RhiRenderer> renderer_;
    QRhiReadbackResult result_; // image_ is of its data, and not a copy
    QImage image_;
};

bool ImageCanvas::draw(double ratio)
{
    if (!device_) device_ = Device::get();
    QRhi *rhi = device_->rhi.get();
    if (!rhi) return false;

    const double most = rhi->resourceLimit(QRhi::TextureSizeMax);
    drawnAt_ = std::min({ ratio, most / width(), most / height() });
    const QSize pixels(std::clamp(int(std::ceil(width() * drawnAt_)), 1, int(most)), std::clamp(int(std::ceil(height() * drawnAt_)), 1, int(most)));

    if (!texture_ || texture_->pixelSize() != pixels) {
        const QRhiTexture::Flags flags = QRhiTexture::RenderTarget | QRhiTexture::UsedAsTransferSource;
        // the order that QPainter likes, if there is a choice
        const QRhiTexture::Format format = rhi->isTextureFormatSupported(QRhiTexture::BGRA8, flags) ? QRhiTexture::BGRA8 : QRhiTexture::RGBA8;
        target_.reset();
        texture_.reset(rhi->newTexture(format, pixels, 1, flags));
        if (!texture_->create()) return false;
        target_.reset(rhi->newTextureRenderTarget({ QRhiColorAttachment(texture_.get()) }));
        if (!pass_) pass_.reset(target_->newCompatibleRenderPassDescriptor());
        target_->setRenderPassDescriptor(pass_.get());
        if (!target_->create()) return false;
    }
    if (!renderer_) {
        renderer_.reset(new RhiRenderer);
        renderer_->initialize(rhi, pass_.get(), 1);
    }

    QRhiCommandBuffer *cb;
    if (rhi->beginOffscreenFrame(&cb) != QRhi::FrameOpSuccess) return false;
    const ChartView::Frame f = view_->frame();
    renderer_->render(cb, target_.get(), drawnAt_, f.background, f.base, f.revision, f.overlay);
    QRhiResourceUpdateBatch *updates = rhi->nextResourceUpdateBatch();
    image_ = QImage();
    updates->readBackTexture({ texture_.get() }, &result_);
    cb->resourceUpdate(updates);
    if (rhi->endOffscreenFrame() != QRhi::FrameOpSuccess || result_.data.isEmpty()) return false; // it waits for the GPU

    image_ = QImage(reinterpret_cast<const uchar*>(result_.data.constData()), result_.pixelSize.width(), result_.pixelSize.height(),
                    result_.format == QRhiTexture::BGRA8 ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGBA8888_Premultiplied);
    if (rhi->isYUpInFramebuffer()) image_ = image_.transformed(QTransform::fromScale(1, -1));
    return true;
}

}

QWidget *newImageCanvas(ChartView *view, std::function<void()> failed) { return new ImageCanvas(view, failed); }

}
