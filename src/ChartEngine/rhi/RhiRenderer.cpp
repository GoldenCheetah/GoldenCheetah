// SPDX-License-Identifier: GPL-2.0-or-later
#include "RhiRenderer.h"
#include "PainterRenderer.h"

#include <QFile>
#include <QImage>
#include <QPainter>
#include <cmath>
#include <cstring>

namespace ChartEngine {

namespace {

constexpr float gl_missing = 1e30f;
constexpr int gl_atlas = 4096; // the most it may grow to

struct Uniforms // as in common.glsl
{
    float proj[16];
    float x[4], y[4], color[4], bottom[4], other[4], selection[4], clip[4], line[4], dash[4], channel[4];
};

void set(float *to, double a, double b, double c, double d) { to[0] = float(a); to[1] = float(b); to[2] = float(c); to[3] = float(d); }
void set(float *to, const QColor &c) { set(to, c.redF(), c.greenF(), c.blueF(), c.alphaF()); }

QShader shader(const QString &name)
{
    QFile f(":/ChartEngine/" + name + ".qsb");
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}

qint64 gl_sent = 0; // drawing is only ever done by the GUI thread

}

// Samples on the GPU, once for each graphics device however many charts show them
class GpuStore
{
public:
    static std::shared_ptr<GpuStore> get(QRhi *rhi)
    {
        static QHash<QRhi*, std::weak_ptr<GpuStore>> all;
        auto store = all.value(rhi).lock();
        if (!store) {
            store = std::make_shared<GpuStore>();
            store->rhi_ = rhi;
            all.insert(rhi, store);
        }
        return store;
    }

    // drop what nothing refers to any more
    void prune()
    {
        for (auto it = buffers_.begin(); it != buffers_.end();)
            if (it->second.owner.expired() || (std::get<int>(it->first) > 1 && it->second.order.expired())) it = buffers_.erase(it);
            else ++it;
    }

    // the values of a column, or those that thinning another one by bucket leaves
    QRhiBuffer *samples(const Column::Handle &column, const Column::Handle &order, int bucket, QRhiResourceUpdateBatch *updates, qint64 &bytes)
    {
        const Key key { column.get(), bucket == 1 ? nullptr : order.get(), bucket };
        auto found = buffers_.find(key);
        if (found != buffers_.end()) {
            // a column may be where one that is gone was
            if (!found->second.owner.expired() && (bucket == 1 || !found->second.order.expired())) return found->second.buffer.get();
            buffers_.erase(found);
        }

        std::span<const double> values = column->values();
        std::span<const uint32_t> keep;
        if (bucket > 1) keep = order->thinned(bucket);
        const size_t n = bucket > 1 ? keep.size() : values.size();
        const quint32 size = quint32(std::max<size_t>(n, 2) * sizeof(float));

        QByteArray staging(size, Qt::Uninitialized);
        float *to = reinterpret_cast<float*>(staging.data());
        const double origin = column->origin();
        for (size_t i = 0; i < n; i++) {
            const double v = values[bucket > 1 ? keep[i] : i];
            to[i] = std::isfinite(v) ? float(v - origin) : gl_missing;
        }
        for (size_t i = n; i < 2; i++) to[i] = gl_missing;

        Entry entry { column, order, std::unique_ptr<QRhiBuffer>(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, size)) };
        if (!entry.buffer->create()) return nullptr;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        updates->uploadStaticBuffer(entry.buffer.get(), std::move(staging));
#else
        updates->uploadStaticBuffer(entry.buffer.get(), staging.constData());
#endif
        bytes += size;
        gl_sent += size;
        return buffers_.emplace(key, std::move(entry)).first->second.buffer.get();
    }

private:
    using Key = std::tuple<const Column*, const Column*, int>;
    struct Entry { std::weak_ptr<const Column> owner, order; std::unique_ptr<QRhiBuffer> buffer; };
    QRhi *rhi_ = nullptr;
    std::map<Key, Entry> buffers_;
};

qint64 RhiRenderer::sampleBytesSent() { return gl_sent; }

RhiRenderer::RhiRenderer() {}
RhiRenderer::~RhiRenderer() {}

std::unique_ptr<QRhiGraphicsPipeline> RhiRenderer::pipeline(const char *name, QRhiVertexInputLayout inputs, bool textured, bool coverage)
{
    std::unique_ptr<QRhiGraphicsPipeline> p(rhi_->newGraphicsPipeline());
    p->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    p->setFlags(QRhiGraphicsPipeline::UsesScissor);
    p->setSampleCount(coverage ? 1 : samples_);
    QRhiGraphicsPipeline::TargetBlend blend; // premultiplied source over
    blend.enable = true;
    if (coverage) {
        blend.srcColor = blend.dstColor = blend.srcAlpha = blend.dstAlpha = QRhiGraphicsPipeline::One;
        blend.opColor = blend.opAlpha = QRhiGraphicsPipeline::Max;
    }
    p->setTargetBlends({ blend });
    p->setShaderStages({ { QRhiShaderStage::Vertex, shader(QString(textured && !strcmp(name, "picture") ? "text" : name) + ".vert") }, { QRhiShaderStage::Fragment, shader(QString(name) + ".frag") } });
    p->setVertexInputLayout(inputs);
    p->setShaderResourceBindings(textured ? base_.text.get() : base_.plain.get());
    p->setRenderPassDescriptor(coverage ? coveragePass_.get() : pass_);
    if (!p->create()) qWarning("chart engine: cannot make the %s pipeline", name);
    return p;
}

void RhiRenderer::bind(Layer &l)
{
    const auto stages = QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage;
    auto uniforms = [&]() { return QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(0, stages, l.ubuf.get(), sizeof(Uniforms)); };
    auto make = [&](QRhiTexture *texture) {
        std::unique_ptr<QRhiShaderResourceBindings> b(rhi_->newShaderResourceBindings());
        if (texture) b->setBindings({ uniforms(), QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, texture, sampler_.get()) });
        else b->setBindings({ uniforms() });
        b->create();
        return b;
    };
    if (!l.plain) {
        l.plain = make(nullptr);
        l.text = make(atlas_.get());
    }
    while (l.paint.size() < coverage_.size()) l.paint.push_back(make(coverage_[l.paint.size()].texture.get()));
}

void RhiRenderer::initialize(QRhi *rhi, QRhiRenderPassDescriptor *pass, int samples)
{
    if (rhi_) return;
    rhi_ = rhi;
    pass_ = pass;
    samples_ = samples;
    align_ = quint32(rhi_->ubufAligned(sizeof(Uniforms)));
    store_ = GpuStore::get(rhi);

    sampler_.reset(rhi_->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    sampler_->create();
    smooth_.reset(rhi_->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    smooth_->create();
    atlas_.reset(rhi_->newTexture(QRhiTexture::RGBA8, QSize(side_, side_)));
    atlas_->create();

    // a coverage target to make pipelines from. render() gives it the right size
    Coverage c;
    c.texture.reset(rhi_->newTexture(QRhiTexture::RGBA8, QSize(16, 16), 1, QRhiTexture::RenderTarget));
    c.texture->create();
    c.target.reset(rhi_->newTextureRenderTarget({ QRhiColorAttachment(c.texture.get()) }));
    coveragePass_.reset(c.target->newCompatibleRenderPassDescriptor());
    c.target->setRenderPassDescriptor(coveragePass_.get());
    c.target->create();
    coverage_.push_back(std::move(c));

    for (Layer *l : { &base_, &overlay_ }) {
        l->ubuf.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, align_ * 16));
        l->sbuf.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer, 4096));
        l->tbuf.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer, 4096));
        l->lbuf.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer, 4096));
        l->ubuf->create();
        l->sbuf->create();
        l->tbuf->create();
        l->lbuf->create();
        bind(*l);
    }

    const auto each = QRhiVertexInputBinding::PerInstance;
    const auto one = QRhiVertexInputAttribute::Float, four = QRhiVertexInputAttribute::Float4;
    auto columns = [&](int n) {
        QRhiVertexInputLayout il;
        QVarLengthArray<QRhiVertexInputBinding, 6> b;
        QVarLengthArray<QRhiVertexInputAttribute, 6> a;
        for (int i = 0; i < n; i++) { b.append(QRhiVertexInputBinding(4, each)); a.append(QRhiVertexInputAttribute(i, i, one, 0)); }
        il.setBindings(b.cbegin(), b.cend());
        il.setAttributes(a.cbegin(), a.cend());
        return il;
    };
    curve_ = pipeline("curve", columns(5), false, true);
    area_ = pipeline("area", columns(6), false, true);
    points_ = pipeline("points", columns(3), false, false);
    paint_ = pipeline("paint", QRhiVertexInputLayout(), true, false);
    QRhiVertexInputLayout shapes, texts;
    shapes.setBindings({ { 64, each } });
    shapes.setAttributes({ { 0, 0, four, 0 }, { 0, 1, four, 16 }, { 0, 2, four, 32 }, { 0, 3, four, 48 } });
    shape_ = pipeline("shape", shapes, false, false);
    texts.setBindings({ { 36, each } });
    texts.setAttributes({ { 0, 0, four, 0 }, { 0, 1, four, 16 }, { 0, 2, one, 32 } });
    text_ = pipeline("text", texts, true, false);
    picture_ = pipeline("picture", texts, true, false);
}

QRhiShaderResourceBindings *RhiRenderer::picture(Layer &l, const Picture &p, QRhiResourceUpdateBatch *updates)
{
    Shown &s = pictures_[p.image.get()];
    if (s.owner.lock() != p.image) { // new, or where one that has gone used to be
        s = Shown();
        QImage image = p.image->convertToFormat(QImage::Format_RGBA8888_Premultiplied);
        const int most = rhi_->resourceLimit(QRhi::TextureSizeMax);
        if (image.width() > most || image.height() > most) image = image.scaled(QSize(most, most), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        s.texture.reset(rhi_->newTexture(QRhiTexture::RGBA8, image.size()));
        if (!s.texture->create()) { pictures_.erase(p.image.get()); return nullptr; }
        s.owner = p.image;
        updates->uploadTexture(s.texture.get(), image);
        counters_.pictureBytes += image.sizeInBytes();
    }
    auto &bindings = &l == &base_ ? s.base : s.overlay;
    if (!bindings) {
        const auto stages = QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage;
        bindings.reset(rhi_->newShaderResourceBindings());
        bindings->setBindings({ QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(0, stages, l.ubuf.get(), sizeof(Uniforms)),
                                QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, s.texture.get(), smooth_.get()) });
        bindings->create();
    }
    return bindings.get();
}

// Text is drawn once by QPainter, for the screen's own pixels, and kept. So it is
// as sharp as QPainter's, and is shaped and spaced as it should be
const RhiRenderer::Glyphs *RhiRenderer::glyphs(const Text &t, QRhiResourceUpdateBatch *updates)
{
    const QString key = t.text + QChar(0) + t.font.key() + QChar(0) + QString::number(t.color.rgba()) + QChar(0) + QString::number(t.angle) + QChar(0) + QString::number(t.scale);
    auto found = placed_.constFind(key);
    if (found != placed_.constEnd()) return &*found;

    QTransform turn;
    turn.rotate(t.angle);
    const QFontMetricsF fm(t.font);
    const QRectF box = fm.boundingRect(t.text).united(QRectF(0, -fm.ascent(), fm.horizontalAdvance(t.text), fm.height())).adjusted(-2, -2, 2, 2);
    QRectF r = QTransform::fromScale(ratio_ * t.scale, ratio_ * t.scale).mapRect(turn.mapRect(box));
    const QRect whole = r.toAlignedRect();
    const QSize size = whole.size().boundedTo(QSize(gl_atlas, gl_atlas));
    if (size.width() > side_) return nullptr;

    if (shelf_.x() + size.width() > side_) { shelf_ = QPoint(0, shelf_.y() + shelfHeight_); shelfHeight_ = 0; }
    if (shelf_.y() + size.height() > side_) return nullptr;

    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    image.setDevicePixelRatio(ratio_);
    {
        QPainter p(&image);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        p.translate(-QPointF(whole.topLeft()) / ratio_);
        p.rotate(t.angle);
        paintText(p, t);
    }
    image.convertTo(QImage::Format_RGBA8888_Premultiplied);
    counters_.textBytes += image.sizeInBytes();
    QRhiTextureSubresourceUploadDescription part(image);
    part.setDestinationTopLeft(shelf_);
    updates->uploadTexture(atlas_.get(), QRhiTextureUploadDescription({ { 0, 0, part } }));

    const Glyphs g { QRect(shelf_, size), QPointF(whole.topLeft()) };
    shelf_.rx() += size.width();
    shelfHeight_ = std::max(shelfHeight_, size.height());
    return &*placed_.insert(key, g);
}

// How far along a line each of its samples is, in pixels. Dashes are measured that way, or
// they would be lost where it is steep. It depends on the scale, so is worked out each time,
// but only for lines that have dashes. From the first sample there is, so that dashes move with it
qint64 RhiRenderer::lengths(Layer &l, const Curve &c, const CurveSamples &some)
{
    std::span<const uint32_t> keep;
    if (some.bucket > 1) keep = c.y->thinned(some.bucket);
    const double kx = c.sx.scale * ratio_, ky = c.sy.scale * ratio_, period = (c.dash.on + c.dash.off) * ratio_;
    const qint64 at = l.lengths.size();
    l.lengths.resize(at + some.count * qint64(sizeof(float)));
    float *to = reinterpret_cast<float*>(l.lengths.data() + at);
    double gone = 0, lastx = std::nan(""), lasty = lastx;
    for (int i = 0; i < some.first + some.count; i++) {
        const int from = some.bucket > 1 ? int(keep[size_t(i)]) : i;
        const double x = (*c.x)[from] * kx, y = (*c.y)[from] * ky, step = std::hypot(x - lastx, y - lasty);
        if (std::isfinite(step)) gone = std::fmod(gone + step, period);
        if (i >= some.first) to[i - some.first] = float(gone);
        lastx = x;
        lasty = y;
    }
    return at;
}

// Turns a list into draws and the data they need. False if the text did not fit
bool RhiRenderer::compile(Layer &l, const DrawList &list, QRhiResourceUpdateBatch *updates)
{
    l.steps.clear();
    l.covers.clear();
    l.uniforms.clear();
    l.shapes.clear();
    l.texts.clear();
    l.lengths.clear();

    const double k = ratio_;
    const QRect everything(QPoint(0, 0), size_);
    QMatrix4x4 proj = rhi_->clipSpaceCorrMatrix();
    proj.ortho(0, size_.width(), size_.height(), 0, -1, 1);
    Uniforms blank;
    memset(&blank, 0, sizeof(blank));
    memcpy(blank.proj, proj.constData(), sizeof(blank.proj));

    auto aligned = [&](const QRectF &r) { return QRectF(r.topLeft() * k, r.size() * k).toAlignedRect(); };
    auto pixels = [&](const QRectF &r) { return aligned(r).intersected(everything); };
    auto keep = [&](const Uniforms &u) {
        const quint32 at = quint32(l.uniforms.size());
        l.uniforms.resize(at + align_);
        memcpy(l.uniforms.data() + at, &u, sizeof(u));
        return at;
    };
    const quint32 plain = keep(blank);

    // which part of each channel is in use
    QVector<QVector<QRect>> used;
    auto channel = [&](const QRect &r) {
        for (int i = 0; i < used.size(); i++) {
            bool free = true;
            for (const QRect &taken : used[i]) if (taken.intersects(r)) { free = false; break; }
            if (free) { used[i] << r; return i; }
        }
        used << QVector<QRect>{ r };
        return int(used.size()) - 1;
    };

    QRect clip = everything;
    auto samples = [&](const Column::Handle &c, const Column::Handle &order, int bucket) { return store_->samples(c, order, bucket, updates, counters_.sampleBytes); };
    auto scale = [&](float *to, const Scale &s, const Column &c) { set(to, s.at - c.origin(), s.scale * k, s.pixel * k, 0); };

    for (const auto &item : list) {
        if (auto c = std::get_if<Curve>(&item)) {
            if (&l == &overlay_) { qWarning("chart engine: a curve in the overlay is not drawn"); continue; } // see Surface::Frame
            const CurveSamples some = curveSamples(*c, k);
            const QRect where = pixels(c->clip).intersected(clip);
            if (some.count < 2 || where.isEmpty() || c->opacity <= 0) continue;
            const int ch = channel(where);
            Uniforms u = blank;
            scale(u.x, c->sx, *c->x);
            scale(u.y, c->sy, *c->y);
            u.channel[ch % 4] = 1;
            QRhiBuffer *x = samples(c->x, c->y, some.bucket), *y = samples(c->y, c->y, some.bucket);
            QRhiBuffer *low = nullptr;
            if (!x || !y) continue;
            const quint32 offset = quint32(some.first) * 4, count = quint32(some.count) - 1;

            if (c->fill) {
                if (c->low) low = samples(c->low, c->low, 1);
                Uniforms f = u;
                set(f.line, 0, c->base * k, 1, low ? 1 : 0);
                if (low) { // both edges use one scale, so allow for their different origins
                    f.selection[0] = float(c->low->origin() - c->y->origin());
                }
                l.covers.push_back({ true, keep(f), ch / 4, x, y, low ? low : y, offset, count, where });
                set(u.line, 0, 0, 1, 1); // soften the edge
                l.covers.push_back({ false, keep(u), ch / 4, x, y, nullptr, offset, count, where });
                if (low) {
                    Uniforms e = u;
                    scale(e.y, c->sy, *c->low);
                    l.covers.push_back({ false, keep(e), ch / 4, x, low, nullptr, offset, count, where });
                }
            } else {
                set(u.line, std::max(c->width * k, 1.0) / 2, 0, 1, 0); // data is never thinner than a pixel, or it would fade on a small tile
                qint64 along = -1;
                if (c->dash.off > 0) {
                    set(u.dash, c->dash.on * k, c->dash.off * k, 0, c->dash.dot * k);
                    along = lengths(l, *c, some);
                }
                l.covers.push_back({ false, keep(u), ch / 4, x, y, nullptr, offset, count, where, along });
            }

            Uniforms p = blank;
            p.channel[ch % 4] = 1;
            set(p.color, c->color);
            set(p.bottom, c->fill && c->bottom.isValid() ? c->bottom : c->color);
            set(p.other, c->unselected);
            set(p.selection, c->from * k, 0, c->to * k, 0);
            // all of it, as a fill fades from top to bottom however much of it can be seen
            const QRect whole = aligned(c->clip);
            set(p.clip, whole.left(), whole.top(), whole.left() + whole.width(), whole.top() + whole.height());
            set(p.line, 0, 0, c->opacity, c->selecting ? 1 : 0);
            Step s;
            s.kind = Step::Paint;
            s.uniforms = keep(p);
            s.texture = ch / 4;
            s.count = 1;
            s.scissor = where;
            l.steps.push_back(s);

        } else if (auto c = std::get_if<Points>(&item)) {
            const QRect where = pixels(c->clip).intersected(clip);
            if (!c->x || !c->y || where.isEmpty() || c->opacity <= 0) continue;
            Uniforms u = blank;
            scale(u.x, c->sx, *c->x);
            scale(u.y, c->sy, *c->y);
            set(u.color, c->color);
            set(u.other, c->unselected);
            set(u.selection, c->selection.left() * k, c->selection.top() * k, c->selection.right() * k, c->selection.bottom() * k);
            set(u.line, c->size * k / 2, 0, c->opacity, c->selecting ? 1 : 0);
            set(u.dash, 0, 0, c->colors ? 1 : 0, int(c->symbol));
            if (c->colors) set(u.bottom, c->colors->origin(), 0, 0, 0);
            Step s;
            s.kind = Step::Points;
            s.uniforms = keep(u);
            s.x = samples(c->x, c->x, 1);
            s.y = samples(c->y, c->y, 1);
            s.colors = c->colors ? samples(c->colors, c->colors, 1) : s.x; // something has to be there
            s.count = quint32(std::min(c->x->count(), c->y->count()));
            if (c->colors) s.count = std::min(s.count, quint32(c->colors->count()));
            s.scissor = where;
            if (s.x && s.y && s.colors) l.steps.push_back(s);

        } else if (auto c = std::get_if<Shape>(&item)) {
            float v[16];
            set(v, c->a.x() * k, c->a.y() * k, c->b.x() * k, c->b.y() * k);
            if (c->kind == Shape::Slice) set(v + 4, int(c->kind), c->hole * k, c->start, c->sweep);
            else if (c->kind == Shape::Card) set(v + 4, int(c->kind), c->radius * k, c->blur * k, c->ring * k);
            else set(v + 4, int(c->kind), c->width * k / 2, c->dash.on * k, c->dash.off * k);
            set(v + 8, c->color);
            if (c->kind == Shape::Line) set(v + 12, c->dash.dot * k, 0, 0, 0);
            else set(v + 12, c->bottom.isValid() ? c->bottom : c->color);
            if (l.steps.empty() || l.steps.back().kind != Step::Shapes || l.steps.back().scissor != clip) {
                Step s;
                s.kind = Step::Shapes;
                s.uniforms = plain;
                s.offset = quint32(l.shapes.size());
                s.scissor = clip;
                l.steps.push_back(s);
            }
            l.shapes.append(reinterpret_cast<const char*>(v), sizeof(v));
            l.steps.back().count++;

        } else if (auto c = std::get_if<Text>(&item)) {
            if (c->text.isEmpty() || c->opacity <= 0) continue;
            const Glyphs *g = glyphs(*c, updates);
            if (!g) return false;
            QTransform turn;
            turn.rotate(c->angle);
            // on a whole pixel, as it was drawn
            const QPointF at = (c->at + turn.map(textOffset(*c))) * k;
            const QPointF to = QPointF(std::round(at.x()), std::round(at.y())) + g->origin;
            float v[9];
            set(v, to.x(), to.y(), to.x() + g->place.width(), to.y() + g->place.height());
            set(v + 4, g->place.x(), g->place.y(), g->place.x() + g->place.width(), g->place.y() + g->place.height());
            v[8] = float(c->opacity);
            if (l.steps.empty() || l.steps.back().kind != Step::Texts || l.steps.back().scissor != clip) {
                Step s;
                s.kind = Step::Texts;
                s.uniforms = plain;
                s.offset = quint32(l.texts.size());
                s.scissor = clip;
                l.steps.push_back(s);
            }
            l.texts.append(reinterpret_cast<const char*>(v), sizeof(v));
            l.steps.back().count++;

        } else if (auto c = std::get_if<Picture>(&item)) {
            if (!c->image || c->image->isNull() || c->opacity <= 0) continue;
            Step s;
            s.kind = Step::Pictures;
            s.picture = picture(l, *c, updates);
            if (!s.picture) continue;
            s.uniforms = plain;
            s.offset = quint32(l.texts.size());
            s.count = 1;
            s.scissor = clip;
            // on whole pixels, or it would be blurred
            float v[9];
            set(v, std::round(c->rect.left() * k), std::round(c->rect.top() * k), std::round(c->rect.right() * k), std::round(c->rect.bottom() * k));
            set(v + 4, 0, 0, 1, 1);
            v[8] = float(c->opacity);
            l.texts.append(reinterpret_cast<const char*>(v), sizeof(v));
            l.steps.push_back(s);

        } else if (auto c = std::get_if<Clip>(&item)) {
            clip = c->rect.isEmpty() ? everything : pixels(c->rect);
        }
    }

    // enough textures for the channels used
    const size_t textures = size_t(used.size() + 3) / 4;
    while (coverage_.size() < textures) {
        Coverage c;
        c.texture.reset(rhi_->newTexture(QRhiTexture::RGBA8, size_, 1, QRhiTexture::RenderTarget));
        c.texture->create();
        c.target.reset(rhi_->newTextureRenderTarget({ QRhiColorAttachment(c.texture.get()) }));
        c.target->setRenderPassDescriptor(coveragePass_.get());
        c.target->create();
        coverage_.push_back(std::move(c));
    }
    bind(l);
    return true;
}

void RhiRenderer::upload(Layer &l, QRhiResourceUpdateBatch *updates)
{
    auto send = [&](QRhiBuffer *b, const QByteArray &data) {
        if (data.isEmpty()) return;
        if (b->size() < quint32(data.size())) {
            b->setSize(quint32(data.size()) * 3 / 2);
            b->create();
        }
        updates->updateDynamicBuffer(b, 0, quint32(data.size()), data.constData());
    };
    send(l.ubuf.get(), l.uniforms);
    send(l.sbuf.get(), l.shapes);
    send(l.tbuf.get(), l.texts);
    send(l.lbuf.get(), l.lengths);
}

void RhiRenderer::draw(QRhiCommandBuffer *cb, Layer &l)
{
    QRhiGraphicsPipeline *last = nullptr;
    for (const Step &s : l.steps) {
        if (s.scissor.isEmpty()) continue;
        QRhiGraphicsPipeline *p = s.kind == Step::Paint ? paint_.get() : s.kind == Step::Points ? points_.get() : s.kind == Step::Shapes ? shape_.get() : s.kind == Step::Pictures ? picture_.get() : text_.get();
        if (p != last) {
            cb->setGraphicsPipeline(p);
            cb->setViewport({ 0, 0, float(size_.width()), float(size_.height()) });
        }
        last = p;
        const QRect &r = s.scissor; // QRhi counts from the bottom
        cb->setScissor({ r.x(), size_.height() - r.y() - r.height(), r.width(), r.height() });
        const QRhiCommandBuffer::DynamicOffset at(0, s.uniforms);
        cb->setShaderResources(s.kind == Step::Paint ? l.paint[size_t(s.texture)].get() : s.kind == Step::Texts ? l.text.get() : s.kind == Step::Pictures ? s.picture : l.plain.get(), 1, &at);
        if (s.kind == Step::Points) {
            const QRhiCommandBuffer::VertexInput in[] = { { s.x, 0 }, { s.y, 0 }, { s.colors, 0 } };
            cb->setVertexInput(0, 3, in);
        } else if (s.kind != Step::Paint) {
            const QRhiCommandBuffer::VertexInput in(s.kind == Step::Shapes ? l.sbuf.get() : l.tbuf.get(), s.offset);
            cb->setVertexInput(0, 1, &in);
        }
        cb->draw(4, s.count);
        counters_.draws++;
    }
}

void RhiRenderer::render(QRhiCommandBuffer *cb, QRhiRenderTarget *target, double ratio, QColor background,
                         const DrawList &base, quint64 revision, const DrawList &overlay)
{
    QRhiResourceUpdateBatch *updates = rhi_->nextResourceUpdateBatch();
    counters_.passes = counters_.draws = 0;
    bool changed = revision != revision_ || base_.steps.empty();
    revision_ = revision;

    if (size_ != target->pixelSize()) {
        size_ = target->pixelSize();
        for (Coverage &c : coverage_) {
            c.texture->setPixelSize(size_);
            c.texture->create();
            c.target->create();
        }
        changed = true;
    }
    auto emptyAtlas = [&]() { placed_.clear(); shelf_ = QPoint(); shelfHeight_ = 0; };
    if (ratio_ != ratio) { ratio_ = ratio; emptyAtlas(); changed = true; }
    if (changed) store_->prune();
    // every time, as what follows the mouse is only in the overlay. That is always compiled again,
    // and the base either will be or is the list it was compiled from, which holds its pictures
    for (auto it = pictures_.begin(); it != pictures_.end();) it = it->second.owner.expired() ? pictures_.erase(it) : std::next(it);

    // when the text does not fit, start again with more room, up to a point, and with
    // only what is needed now. Samples already sent are not sent again
    bool fits = (!changed || compile(base_, base, updates)) && compile(overlay_, overlay, updates);
    for (bool again = false; !fits; again = true) {
        if (side_ < gl_atlas / 2 || (again && side_ < gl_atlas)) {
            side_ *= 2;
            atlas_->setPixelSize(QSize(side_, side_));
            atlas_->create();
        } else if (again) { // what was not finished can't be drawn
            qWarning("chart engine: too much text");
            for (Layer *l : { &base_, &overlay_ }) { l->steps.clear(); l->covers.clear(); }
            break;
        }
        emptyAtlas();
        changed = true;
        fits = compile(base_, base, updates) && compile(overlay_, overlay, updates);
    }
    // each is as large as the view, so those that nothing uses now are let go. One or two may be needed again soon
    if (changed) {
        size_t needed = 1;
        for (const Layer *l : { &base_, &overlay_ }) for (const Cover &c : l->covers) needed = std::max(needed, size_t(c.texture) + 1);
        if (coverage_.size() > needed + 2) {
            for (Layer *l : { &base_, &overlay_ }) if (l->paint.size() > needed) l->paint.resize(needed);
            coverage_.resize(needed);
        }
        counters_.textures = int(coverage_.size());
    }
    if (changed) upload(base_, updates);
    upload(overlay_, updates);

    // lines, a texture at a time. They are still there if only the overlay changed
    if (changed) for (size_t i = 0; i < coverage_.size(); i++) {
        bool any = false;
        for (const Cover &c : base_.covers) any |= c.texture == int(i);
        if (!any) continue;
        cb->beginPass(coverage_[i].target.get(), Qt::transparent, { 1.0f, 0 }, updates);
        updates = nullptr;
        counters_.passes++;
        QRhiGraphicsPipeline *last = nullptr;
        for (const Cover &c : base_.covers) {
            if (c.texture != int(i)) continue;
            QRhiGraphicsPipeline *p = c.area ? area_.get() : curve_.get();
            if (p != last) {
                cb->setGraphicsPipeline(p);
                cb->setViewport({ 0, 0, float(size_.width()), float(size_.height()) });
            }
            last = p;
            cb->setScissor({ c.scissor.x(), size_.height() - c.scissor.y() - c.scissor.height(), c.scissor.width(), c.scissor.height() });
            const QRhiCommandBuffer::DynamicOffset at(0, c.uniforms);
            cb->setShaderResources(base_.plain.get(), 1, &at);
            const QRhiCommandBuffer::VertexInput in[] = { { c.x, c.offset }, { c.x, c.offset + 4 }, { c.y, c.offset }, { c.y, c.offset + 4 },
                                                          { c.low, c.offset }, { c.low, c.offset + 4 } };
            if (c.area) cb->setVertexInput(0, 6, in);
            else {
                cb->setVertexInput(0, 4, in);
                const QRhiCommandBuffer::VertexInput along(c.along < 0 ? c.y : base_.lbuf.get(), c.along < 0 ? c.offset : quint32(c.along));
                cb->setVertexInput(4, 1, &along);
            }
            cb->draw(4, c.count);
            counters_.draws++;
        }
        cb->endPass();
    }

    cb->beginPass(target, background, { 1.0f, 0 }, updates);
    counters_.passes++;
    draw(cb, base_);
    draw(cb, overlay_);
    cb->endPass();
    counters_.pictures = int(pictures_.size());
}

}
