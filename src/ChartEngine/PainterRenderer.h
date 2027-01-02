// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_PainterRenderer_h
#define GC_ChartEngine_PainterRenderer_h

#include "DrawList.h"

class QPainter;

// Draws a DrawList with QPainter: to export SVG, to test the GPU's drawing
// against, and on a machine whose GPU cannot be used.
namespace ChartEngine {

// everything draws every sample, for export. Otherwise lines are thinned as on the GPU
void paint(QPainter &painter, const DrawList &list, double pixelRatio, bool everything = false);

// Text where the painter is, at its scale. On a screen, what ends up tiny is filled as a shape: once
// a font has been used at full size, Qt can lose parts of it, such as colons, when it is drawn much smaller
void paintText(QPainter &painter, const Text &text, bool screen = true);

}
#endif
