// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_RhiCanvas_h
#define GC_ChartEngine_RhiCanvas_h

#include <functional>

class QWidget;

// The only way in from outside this folder, so that nothing else includes QRhi
namespace ChartEngine {
class ChartView;
QWidget *newRhiCanvas(ChartView *view, std::function<void()> failed);
QWidget *newImageCanvas(ChartView *view, std::function<void()> failed); // in a QGraphicsScene
}
#endif
