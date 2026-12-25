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

        RetiredPfPv(Context *context) : UserChartWindow(context, false) { become("pfpv", {}); }

        // the zones are now the color of the points, instead of shading behind them
        bool shade() const { return shade_; }
        void setShade(bool x) { shade_ = x; convert(); }
        bool gearRatio() const { return gears_; }
        void setGearRatio(bool x) { gears_ = x; convert(); }

        // are the other points there when intervals are selected
        bool frame() const { return frame_; }
        void setFrame(bool x) { frame_ = x; convert(); }

    private:

        void convert() { become("pfpv", { { "$by", shade_ ? 2 : gears_ ? 1 : 0 }, { "$others", frame_ ? 1 : 0 } }); }
        bool shade_ = false, gears_ = true, frame_ = true;
};

class RetiredScatter : public UserChartWindow
{
    Q_OBJECT

    // the axes are places in the lists there were
    Q_PROPERTY(int xseries READ xseries WRITE setXSeries USER false)
    Q_PROPERTY(int yseries READ yseries WRITE setYSeries USER false)
    Q_PROPERTY(bool ignore READ ignore WRITE setIgnore USER false)
    Q_PROPERTY(bool frame READ frame WRITE setFrame USER false)
    Q_PROPERTY(int trendLine READ trendLine WRITE setTrendLine USER false)
    Q_PROPERTY(int smoothing READ smoothing WRITE setSmoothing USER false)

    public:

        RetiredScatter(Context *context) : UserChartWindow(context, false) { convert(); }

        int xseries() const { return x_; }
        void setXSeries(int x) { x_ = x; convert(); }
        int yseries() const { return y_; }
        void setYSeries(int y) { y_ = y; convert(); }
        bool ignore() const { return ignore_; }
        void setIgnore(bool x) { ignore_ = x; convert(); }
        bool frame() const { return frame_; }
        void setFrame(bool x) { frame_ = x; convert(); }
        int trendLine() const { return trend_; }
        void setTrendLine(int x) { trend_ = x; convert(); }
        int smoothing() const { return smoothing_; }
        void setSmoothing(int x) { smoothing_ = x; convert(); }

    private:

        static QString symbol(int at)
        {
            // of left and right there is only the left. The two that are empty are not data series
            static const QStringList symbols { "POWER", "CADENCE", "HEARTRATE", "SPEED", "ALTITUDE", "TORQUE", "", "", "SECS", "DISTANCE", "HEADWIND", "SLOPE",
                                               "TEMPERATURE", "BALANCE", "LEFTEFFECTIVENESS", "LEFTSMOOTHNESS", "RUNVERT", "RUNCADENCE", "RUNCONTACT", "GEARRATIO", "SMO2", "THB", "HHB", "O2HB" };
            return symbols.value(at, "POWER");
        }
        void convert()
        {
            if (x_ == Velocity && y_ == Force) {
                become("pfpv", { { "$by", 0 }, { "$others", frame_ ? 1 : 0 } });
                return;
            }
            QHash<QString, QVariant> values { { "$ignore", ignore_ ? 1 : 0 }, { "$smooth", qMax(1, smoothing_) }, { "$trend", trend_ > 0 ? 1 : 0 }, { "$others", frame_ ? 1 : 0 } };
            QList<UserChart::Instead> instead;
            for (const auto &axis : { std::make_pair(QString("x"), x_), std::make_pair(QString("y"), y_) }) {
                if (axis.second == Force || axis.second == Velocity) instead << pedal(axis.first, axis.second == Force);
                else values.insert("$" + axis.first, symbol(axis.second));
            }
            become("scatter", values, instead);
        }

        // Worked out from power and cadence, as few rides have torque. Above 2500 newtons it is left out, as one not recorded is
        enum { Force = 6, Velocity = 7 };
        static UserChart::Instead pedal(const QString &axis, bool force)
        {
            const QString velocity = "samples(CADENCE)*(config(cranklength)*2*acos(0-1)/60);", p = "p" + axis,
                          name = force ? tr("Pedal Force") : tr("Pedal Velocity");
            return { "$" + axis, QString("p%1 <- samples($%1)*conversion($%1);").arg(axis),
                     force ? QString("w <- %1 %2 <- samples(POWER)*bool(w<>0)/(w+bool(w=0)); %2 <- bool(%2<=2500)*(%2+255)-255;").arg(velocity, p) : p + " <- " + velocity,
                     name, name + (force ? " (N)" : " (m/s)") };
        }

        int x_ = 0, y_ = 2, trend_ = 0, smoothing_ = 1; // as a new one was
        bool ignore_ = true, frame_ = true;
};

class RetiredHrPw : public UserChartWindow
{
    Q_OBJECT

    // the smoothing and delay were never saved
    Q_PROPERTY(bool shadeZones READ shadeZones WRITE setShadeZones USER false)
    Q_PROPERTY(int joinLine READ joinLine WRITE setJoinLine USER false)

    public:

        RetiredHrPw(Context *context) : UserChartWindow(context, false) { convert(); }

        bool shadeZones() const { return shade_; }
        void setShadeZones(bool x) { shade_ = x; convert(); }
        int joinLine() const { return join_; }
        void setJoinLine(int x) { join_ = x; convert(); }

    private:

        void convert() { become("hrpw", { { "$by", shade_ ? 2 : 1 }, { "$join", join_ ? 1 : 0 } }); } // by zone, or time
        bool shade_ = true; // as a new one was
        int join_ = 0;
};

#endif
