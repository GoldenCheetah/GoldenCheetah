// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_engine_offscreen_h
#define GC_engine_offscreen_h

#include "PainterRenderer.h"
#include "rhi/RhiRenderer.h"

#include <QElapsedTimer>
#include <QImage>
#include <QOffscreenSurface>
#include <QPainter>

// Draws on the GPU with no window, into an image
class Offscreen
{
public:
    Offscreen()
    {
#ifdef Q_OS_MACOS
        QRhiMetalInitParams params;
        rhi.reset(QRhi::create(QRhi::Metal, &params));
#elif defined(Q_OS_WIN)
        QRhiD3D11InitParams params;
        rhi.reset(QRhi::create(QRhi::D3D11, &params));
#else
        QRhiGles2InitParams params;
        surface.reset(QRhiGles2InitParams::newFallbackSurface());
        params.fallbackSurface = surface.get();
        rhi.reset(QRhi::create(QRhi::OpenGLES2, &params));
#endif
        if (!rhi) qFatal("no GPU");
    }

    void size(QSize logical, double ratio)
    {
        this->ratio = ratio;
        const QSize pixels = logical * ratio;
        if (texture && texture->pixelSize() == pixels) return;
        // the renderer stays, as it does when a window is resized
        texture.reset(rhi->newTexture(QRhiTexture::RGBA8, pixels, 1, QRhiTexture::RenderTarget | QRhiTexture::UsedAsTransferSource));
        texture->create();
        target.reset(rhi->newTextureRenderTarget({ QRhiColorAttachment(texture.get()) }));
        if (!pass) pass.reset(target->newCompatibleRenderPassDescriptor());
        target->setRenderPassDescriptor(pass.get());
        target->create();
        if (renderer) return;
        renderer.reset(new ChartEngine::RhiRenderer);
        renderer->initialize(rhi.get(), pass.get(), 1);
    }

    // waits for the GPU to finish
    void draw(const ChartEngine::DrawList &base, const ChartEngine::DrawList &overlay, QColor background, bool changed = true, QImage *image = nullptr, double *waited = nullptr)
    {
        if (changed) revision++;
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        renderer->render(cb, target.get(), ratio, background, base, revision, overlay);
        QRhiReadbackResult result;
        if (image) {
            QRhiResourceUpdateBatch *updates = rhi->nextResourceUpdateBatch();
            updates->readBackTexture({ texture.get() }, &result);
            cb->resourceUpdate(updates);
        }
        QElapsedTimer wait;
        wait.start();
        rhi->endOffscreenFrame();
        if (waited) *waited = wait.nsecsElapsed() / 1e6;
        if (!image) return;
        *image = QImage(reinterpret_cast<const uchar*>(result.data.constData()), result.pixelSize.width(), result.pixelSize.height(), QImage::Format_RGBA8888_Premultiplied).copy();
        if (rhi->isYUpInFramebuffer()) *image = image->transformed(QTransform::fromScale(1, -1));
        image->setDevicePixelRatio(ratio);
    }

    QImage image(const ChartEngine::DrawList &list, QColor background)
    {
        QImage out;
        draw(list, {}, background, true, &out);
        return out;
    }

    QImage reference(const ChartEngine::DrawList &list, QColor background, bool everything = false)
    {
        QImage out(texture->pixelSize(), QImage::Format_RGBA8888_Premultiplied);
        out.fill(background);
        out.setDevicePixelRatio(ratio);
        QPainter p(&out);
        ChartEngine::paint(p, list, ratio, everything);
        return out;
    }

    std::unique_ptr<QRhi> rhi;
    std::unique_ptr<ChartEngine::RhiRenderer> renderer;

private:
    double ratio = 1;
    quint64 revision = 0;
    std::unique_ptr<QOffscreenSurface> surface;
    std::unique_ptr<QRhiTexture> texture;
    std::unique_ptr<QRhiTextureRenderTarget> target;
    std::unique_ptr<QRhiRenderPassDescriptor> pass;
};

struct Difference { double visible = 0, ink = 0; int worst = 0; }; // visible: % of drawn pixels, ink: ratio of all that was drawn

inline Difference difference(const QImage &a, const QImage &b, QColor background)
{
    Difference d;
    qint64 drawn = 0, seen = 0;
    double inkA = 0, inkB = 0;
    const QRgb ground = background.rgb();
    auto apart = [](QRgb p, QRgb q) { return std::max({ std::abs(qRed(p) - qRed(q)), std::abs(qGreen(p) - qGreen(q)), std::abs(qBlue(p) - qBlue(q)) }); };
    for (int y = 0; y < a.height(); y++) for (int x = 0; x < a.width(); x++) {
        const QRgb p = a.pixel(x, y), q = b.pixel(x, y);
        const int from = apart(p, ground), to = apart(q, ground), diff = apart(p, q);
        inkA += from;
        inkB += to;
        if (from || to) drawn++;
        if (diff > 32) seen++;
        d.worst = std::max(d.worst, diff);
    }
    d.visible = drawn ? 100.0 * seen / drawn : 0;
    d.ink = inkA > 0 ? inkB / inkA : 1;
    return d;
}

#endif
