// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_Canvas_h
#define GC_ChartEngine_Canvas_h

#include "Surface.h"

#include <functional>

// The widget that a surface is drawn on. The GPU draws it, or QPainter where the GPU can't be used or is turned off
namespace ChartEngine {

class Canvas
{
public:
    // changed is called each time there is another widget, and not for the first
    Canvas(Surface *surface, QWidget *parent, std::function<void()> changed);

    void use(bool gpu);
    bool usesGpu() const { return gpu_; }
    QWidget *widget() const { return widget_; }

    // For the whole application, and set before there are any charts. What to do when the GPU fails
    // is called once, however many charts there are, and not when it was turned off
    static void setGpu(bool on);
    static void setFailed(std::function<void()> failed);

private:
    Surface *surface_;
    QWidget *parent_, *widget_ = nullptr;
    std::function<void()> changed_;
    bool gpu_ = false;
};

}
#endif
