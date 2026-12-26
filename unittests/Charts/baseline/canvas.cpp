// SPDX-License-Identifier: GPL-2.0-or-later
//
// Takes the place of src/ChartEngine/rhi/RhiCanvas.cpp in the baseline program. Qt
// will not draw a QRhiWidget unless there is a real screen, and charts would then be
// drawn by QPainter, which is not what is being tested. This has the same renderer
// draw the same lists on the same GPU, into an image

#include "Surface.h"
#include "rhi/RhiCanvas.h"
#include "../engine/offscreen.h"

#include <QWidget>

double canvasWaited = 0; // ms, for the GPU, by the last chart to be drawn

namespace ChartEngine {

namespace {

class OffscreenCanvas : public QWidget
{
public:
    // or everything behind it is painted first, which is not so for the one in a window
    OffscreenCanvas(Surface *surface, QWidget *parent) : QWidget(parent), surface_(surface) { setAttribute(Qt::WA_OpaquePaintEvent); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        // when timing, wait for the GPU but do not bring the image back, as that is no part of drawing in a window
        static const bool timing = qEnvironmentVariableIsSet("GC_BASELINE_TIMES");
        const Surface::Frame f = surface_->frame();
        if (!gpu_) gpu_.reset(new Offscreen);
        gpu_->size(size(), devicePixelRatioF());
        gpu_->draw(f.base, f.overlay, f.background, f.revision != revision_, timing ? nullptr : &image_, &canvasWaited);
        revision_ = f.revision;
        if (!timing) QPainter(this).drawImage(0, 0, image_);
        surface_->drawn();
    }

private:
    Surface *surface_;
    std::unique_ptr<Offscreen> gpu_;
    quint64 revision_ = ~quint64(0);
    QImage image_;
};

}

QWidget *newRhiCanvas(Surface *surface, QWidget *parent, std::function<void()>) { return new OffscreenCanvas(surface, parent); }

}
