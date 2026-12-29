// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef GC_RetiredCharts_h
#define GC_RetiredCharts_h

#include "LTMSettings.h"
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

        static QString symbol(int at);
        void convert();

        // Worked out from power and cadence, as few rides have torque. Above 2500 newtons it is left out, as one not recorded is
        enum { Force = 6, Velocity = 7 };
        static UserChart::Instead pedal(const QString &axis, bool force);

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

class RetiredHistogram : public UserChartWindow
{
    Q_OBJECT

    // those that are not here are for ranges of dates
    Q_PROPERTY(int series READ series WRITE setSeries USER false)
    Q_PROPERTY(int percent READ percent WRITE setPercent USER false)
    Q_PROPERTY(bool logY READ logY WRITE setLogY USER false)
    Q_PROPERTY(bool zeroes READ zeroes WRITE setZeroes USER false)
    Q_PROPERTY(bool shade READ shade WRITE setShade USER false)
    Q_PROPERTY(bool zoned READ zoned WRITE setZoned USER false)
    Q_PROPERTY(bool cpZoned READ cpZoned WRITE setCPZoned USER false)
    Q_PROPERTY(bool zoneLimited READ zoneLimited WRITE setZoneLimited USER false)
    Q_PROPERTY(double bin READ bin WRITE setBin USER false)

    public:

        RetiredHistogram(Context *context, bool rangemode = false) : UserChartWindow(context, rangemode), rangemode(rangemode) { convert(); }

        int series() const { return series_; }
        void setSeries(int x) { series_ = x; convert(); }
        int percent() const { return percent_; }
        void setPercent(int x) { percent_ = x; convert(); }
        bool logY() const { return log_; }
        void setLogY(bool x) { log_ = x; convert(); }
        bool zeroes() const { return zeros_; }
        void setZeroes(bool x) { zeros_ = x; convert(); }
        bool shade() const { return shade_; }
        void setShade(bool x) { shade_ = x; convert(); }
        bool zoned() const { return zoned_; }
        void setZoned(bool x) { zoned_ = x; convert(); }
        bool cpZoned() const { return three_; }
        void setCPZoned(bool x) { three_ = x; convert(); }
        bool zoneLimited() const { return limits_; }
        void setZoneLimited(bool x) { limits_ = x; convert(); }
        double bin() const { return bin_; }
        void setBin(double x) { bin_ = x; convert(); }

    protected:

        // and for each of the settings
        virtual void convert();
        int series_ = 0, percent_ = 0; // as a new one was
        bool log_ = false, zeros_ = true, shade_ = true, zoned_ = false, three_ = false, limits_ = true;
        double bin_ = 5;
        bool rangemode;
};

// Histogram in Trends and Plan, of a data series or of a metric
class RetiredDistribution : public RetiredHistogram
{
    Q_OBJECT

    // which period "this" was of was never saved, so it was a week when loaded
    Q_PROPERTY(QString filter READ filter WRITE setFilter USER false)
    Q_PROPERTY(QDate fromDate READ fromDate WRITE setFromDate USER false)
    Q_PROPERTY(QDate toDate READ toDate WRITE setToDate USER false)
    Q_PROPERTY(QDate startDate READ startDate WRITE setStartDate USER false)
    Q_PROPERTY(int lastN READ lastN WRITE setLastN USER false)
    Q_PROPERTY(int lastNX READ lastNX WRITE setLastNX USER false)
    Q_PROPERTY(int prevN READ prevN WRITE setPrevN USER false)
    Q_PROPERTY(int useSelected READ useSelected WRITE setUseSelected USER false)
    Q_PROPERTY(QString plotColor READ plotColor WRITE setPlotColor USER false)
    Q_PROPERTY(QString distmetric READ distMetric WRITE setDistMetric USER false)
    Q_PROPERTY(QString totalmetric READ totalMetric WRITE setTotalMetric USER false)
    Q_PROPERTY(bool dataMode READ dataMode WRITE setDataMode USER false)

    public:

        RetiredDistribution(Context *context) : RetiredHistogram(context, true) {}

        QString filter() const { return filter_; }
        void setFilter(QString x) { filter_ = x; limit(dates_, filter_); }
        QDate fromDate() const { return dates_.from; }
        void setFromDate(QDate x) { dates_.from = x; limit(dates_, filter_); }
        QDate toDate() const { return dates_.to; }
        void setToDate(QDate x) { dates_.to = x; limit(dates_, filter_); }
        QDate startDate() const { return dates_.start; }
        void setStartDate(QDate x) { dates_.start = x; limit(dates_, filter_); }
        int lastN() const { return dates_.lastN; }
        void setLastN(int x) { dates_.lastN = x; limit(dates_, filter_); }
        int lastNX() const { return dates_.lastNX; }
        void setLastNX(int x) { dates_.lastNX = x; limit(dates_, filter_); }
        int prevN() const { return dates_.prevN; }
        void setPrevN(int x) { dates_.prevN = x; limit(dates_, filter_); }
        int useSelected() const { return dates_.mode; }
        void setUseSelected(int x) { dates_.mode = x; limit(dates_, filter_); }
        QString plotColor() const { return color_; }
        void setPlotColor(QString x) { color_ = x; convert(); }
        QString distMetric() const { return x_; }
        void setDistMetric(QString x) { x_ = x; convert(); }
        QString totalMetric() const { return y_; }
        void setTotalMetric(QString x) { y_ = x; convert(); }
        bool dataMode() const { return data_; }
        void setDataMode(bool x) { data_ = x; convert(); }

    private:

        void convert() override;
        DateSetting dates_;
        QString filter_, color_ = "#0000ff", x_ = "workout_time", y_ = "ride_count"; // as a new one was
        bool data_ = true;
};

// Trends, and the Performance Manager before that. See LTMConvert
class RetiredLTM : public UserChartWindow
{
    Q_OBJECT

    // the sliders for Banister were never of the chart, and there is room for a stack without saying how much
    Q_PROPERTY(bool preset READ followsSidebar WRITE setPreset USER false)
    Q_PROPERTY(int bin READ bin WRITE setBin USER false)
    Q_PROPERTY(bool shade READ shade WRITE setShade USER false)
    Q_PROPERTY(bool data READ data WRITE setData USER false)
    Q_PROPERTY(bool stack READ stack WRITE setStack USER false)
    Q_PROPERTY(int stackWidth READ stackWidth WRITE setStackWidth USER false)
    Q_PROPERTY(bool legend READ legend WRITE setLegend USER false)
    Q_PROPERTY(bool events READ events WRITE setEvents USER false)
    Q_PROPERTY(bool banister READ banister WRITE setBanister USER false)
    Q_PROPERTY(QString filter READ filter WRITE setFilter USER false)
    Q_PROPERTY(QDate fromDate READ fromDate WRITE setFromDate USER false)
    Q_PROPERTY(QDate toDate READ toDate WRITE setToDate USER false)
    Q_PROPERTY(QDate startDate READ startDate WRITE setStartDate USER false)
    Q_PROPERTY(int lastN READ lastN WRITE setLastN USER false)
    Q_PROPERTY(int lastNX READ lastNX WRITE setLastNX USER false)
    Q_PROPERTY(int prevN READ prevN WRITE setPrevN USER false)
    Q_PROPERTY(LTMSettings settings READ curves WRITE setCurves USER false)
    Q_PROPERTY(int useSelected READ useSelected WRITE setUseSelected USER false)

    public:

        RetiredLTM(Context *context) : UserChartWindow(context, true), context(context) { become("trend", {}); }

        bool followsSidebar() const { return known_ ? preset() : preset_; }
        void setPreset(bool x) { preset_ = x; convert(); }
        int bin() const { return curves_.groupBy - 1; }
        void setBin(int x) { curves_.groupBy = x + 1; convert(); }
        bool shade() const { return shade_; }
        void setShade(bool x) { shade_ = x; convert(); }
        bool data() const { return data_; }
        void setData(bool x) { data_ = x; convert(); }
        bool stack() const { return curves_.stack; }
        void setStack(bool x) { curves_.stack = x; convert(); }
        int stackWidth() const { return stackWidth_; }
        void setStackWidth(int x) { stackWidth_ = x; }
        bool legend() const { return curves_.legend; }
        void setLegend(bool x) { curves_.legend = x; convert(); }
        bool events() const { return curves_.events; }
        void setEvents(bool x) { curves_.events = x; convert(); }
        bool banister() const { return banister_; }
        void setBanister(bool x) { banister_ = x; }
        QString filter() const { return filter_; }
        void setFilter(QString x) { filter_ = x; limit(dates_, filter_); }
        QDate fromDate() const { return dates_.from; }
        void setFromDate(QDate x) { dates_.from = x; limit(dates_, filter_); }
        QDate toDate() const { return dates_.to; }
        void setToDate(QDate x) { dates_.to = x; limit(dates_, filter_); }
        QDate startDate() const { return dates_.start; }
        void setStartDate(QDate x) { dates_.start = x; limit(dates_, filter_); }
        int lastN() const { return dates_.lastN; }
        void setLastN(int x) { dates_.lastN = x; limit(dates_, filter_); }
        int lastNX() const { return dates_.lastNX; }
        void setLastNX(int x) { dates_.lastNX = x; limit(dates_, filter_); }
        int prevN() const { return dates_.prevN; }
        void setPrevN(int x) { dates_.prevN = x; limit(dates_, filter_); }
        int useSelected() const { return dates_.mode; }
        void setUseSelected(int x) { dates_.mode = x; limit(dates_, filter_); }

        // the window is what says how they are grouped, and all else that is not of the curves
        LTMSettings curves() const { return curves_; }
        void setCurves(LTMSettings x);

    private:

        static LTMSettings asNew();
        void convert();

        Context *context;
        LTMSettings curves_ = asNew();
        bool known_ = false; // which may be that there are none
        DateSetting dates_;
        QString filter_;
        bool preset_ = false, shade_ = false, data_ = false, banister_ = true;
        int stackWidth_ = 3;
};

#endif
