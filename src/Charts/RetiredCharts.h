// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef GC_RetiredCharts_h
#define GC_RetiredCharts_h

#include "UserChartWindow.h"

// Charts that had code of their own, and are now a kind of User Chart, see 4.5 of doc/agents/CHARTING.md.
// Each still takes the settings it was saved with, from a layout or a chart file, and is saved as a User Chart.
// The old settings are not USER properties, so they are never saved again.

class RetiredPfPv : public UserChartWindow
{
    Q_OBJECT

    Q_PROPERTY(bool shade READ shade WRITE setShade USER false)
    Q_PROPERTY(bool gearRatio READ gearRatio WRITE setGearRatio USER false)
    Q_PROPERTY(bool frame READ frame WRITE setFrame USER false)

    public:

        RetiredPfPv(Context *context) : UserChartWindow(context, false) { setKind("pfpv"); }

        // the zones are now the color of the points, instead of shading behind them
        bool shade() const { return shade_; }
        void setShade(bool x) { shade_ = x; color(); }
        bool gearRatio() const { return gears_; }
        void setGearRatio(bool x) { gears_ = x; color(); }

        // are the other points there when intervals are selected
        bool frame() const { return frame_; }
        void setFrame(bool x) { frame_ = x; setValue("$others", x ? 1 : 0); }

    private:

        void color() { setValue("$by", shade_ ? 2 : gears_ ? 1 : 0); }
        bool shade_ = false, gears_ = true, frame_ = true;
};

#endif
