// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_RhiRenderer_h
#define GC_ChartEngine_RhiRenderer_h

#include "../DrawList.h"

#include <QHash>
#include <QSize>
#include <map>
#include <memory>
#include <rhi/qrhi.h>

// Draws a DrawList on the GPU. Only this folder may use QRhi, which Qt gives no
// promise of compatibility for.
//
// A line is drawn in two steps. Its segments go into one channel of a coverage
// texture, keeping the greatest coverage and not adding it up, so that a line is
// no heavier where its segments overlap. The result is then painted in the
// line's colour. Each texture holds four lines, or many more when they are in
// different parts of the surface.
namespace ChartEngine {

struct GpuCounters
{
    qint64 sampleBytes = 0;     // of samples sent to the GPU
    qint64 textBytes = 0;       // of text sent to it
    qint64 pictureBytes = 0;    // of pictures sent to it
    int textures = 0;           // for lines, each as large as the view
    int pictures = 0;           // that it holds
    int passes = 0, draws = 0;  // in the last frame
};

class GpuStore;

class RhiRenderer
{
public:
    RhiRenderer();
    ~RhiRenderer();

    // for a render target, before the first frame. Calling again does nothing until released
    void initialize(QRhi *rhi, QRhiRenderPassDescriptor *pass, int samples);
    bool ready() const { return rhi_ != nullptr; }

    // Draws base with overlay over it. base is only looked at when revision
    // changes, so that moving the mouse costs no more than its overlay
    void render(QRhiCommandBuffer *cb, QRhiRenderTarget *target, double pixelRatio, QColor background,
                const DrawList &base, quint64 revision, const DrawList &overlay);

    const GpuCounters &counters() const { return counters_; }
    static qint64 sampleBytesSent(); // by every renderer

private:
    struct Step
    {
        enum Kind { Paint, Points, Shapes, Texts, Pictures } kind = Paint;
        quint32 uniforms = 0;
        int texture = 0;
        QRhiBuffer *x = nullptr, *y = nullptr, *colors = nullptr;
        quint32 offset = 0, count = 0;
        QRect scissor;
        QRhiShaderResourceBindings *picture = nullptr;
    };
    struct Cover // one line or area going into a coverage texture
    {
        bool area = false;
        quint32 uniforms = 0;
        int texture = 0;
        QRhiBuffer *x = nullptr, *y = nullptr, *low = nullptr;
        quint32 offset = 0, count = 0;
        QRect scissor;
        qint64 along = -1; // where its lengths are, if it has dashes
    };
    struct Layer // the base, or the overlay
    {
        std::vector<Step> steps;
        std::vector<Cover> covers;
        QByteArray uniforms, shapes, texts, lengths;
        std::unique_ptr<QRhiBuffer> ubuf, sbuf, tbuf, lbuf;
        std::vector<std::unique_ptr<QRhiShaderResourceBindings>> paint;
        std::unique_ptr<QRhiShaderResourceBindings> plain, text;
    };
    struct Shown // a picture that is on the GPU
    {
        std::weak_ptr<const QImage> owner;
        std::unique_ptr<QRhiTexture> texture;
        std::unique_ptr<QRhiShaderResourceBindings> base, overlay;
    };
    struct Glyphs { QRect place; QPointF origin; };

    bool compile(Layer &layer, const DrawList &list, QRhiResourceUpdateBatch *updates);
    qint64 lengths(Layer &layer, const Curve &curve, const CurveSamples &samples);
    void upload(Layer &layer, QRhiResourceUpdateBatch *updates);
    void bind(Layer &layer);
    void draw(QRhiCommandBuffer *cb, Layer &layer);
    const Glyphs *glyphs(const Text &text, QRhiResourceUpdateBatch *updates);
    QRhiShaderResourceBindings *picture(Layer &layer, const Picture &picture, QRhiResourceUpdateBatch *updates);
    std::unique_ptr<QRhiGraphicsPipeline> pipeline(const char *name, QRhiVertexInputLayout inputs, bool textured, bool coverage);

    QRhi *rhi_ = nullptr;
    QRhiRenderPassDescriptor *pass_ = nullptr;
    int samples_ = 1;
    QSize size_;
    double ratio_ = 1;
    quint64 revision_ = 0;
    quint32 align_ = 256;
    GpuCounters counters_;

    std::shared_ptr<GpuStore> store_;
    Layer base_, overlay_;

    struct Coverage { std::unique_ptr<QRhiTexture> texture; std::unique_ptr<QRhiTextureRenderTarget> target; };
    std::vector<Coverage> coverage_;
    std::unique_ptr<QRhiRenderPassDescriptor> coveragePass_;
    std::unique_ptr<QRhiSampler> sampler_, smooth_;
    std::unique_ptr<QRhiGraphicsPipeline> curve_, area_, paint_, points_, shape_, text_, picture_;
    std::map<const QImage*, Shown> pictures_;

    std::unique_ptr<QRhiTexture> atlas_;
    QHash<QString, Glyphs> placed_;
    QPoint shelf_;
    int shelfHeight_ = 0, side_ = 512;  // of the atlas, which grows when it has to
};

}
#endif
