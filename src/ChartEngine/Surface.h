// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_Surface_h
#define GC_ChartEngine_Surface_h

#include "DrawList.h"

class QPainter;
class QWidget;

// What a canvas draws: one chart, or a whole page of them
namespace ChartEngine {

class Surface
{
public:
    virtual ~Surface() {}

    // the overlay has no curves, as those of the base are kept in textures and it is drawn over them
    struct Frame { const DrawList &base; quint64 revision; const DrawList &overlay; QColor background; };
    virtual Frame frame() = 0;      // moves everything on, and says what to draw
    virtual void drawn() = 0;       // and asks for the next, if there is one

    // to export it, as whatever paints the window it is in only sees a picture
    virtual void paintTo(QPainter &p) = 0;  // every sample, as lines and text
    virtual void showCanvas(bool on) = 0;   // off meanwhile
};

}
#endif
