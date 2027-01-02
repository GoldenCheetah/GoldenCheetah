// SPDX-License-Identifier: GPL-2.0-or-later

#include "RetiredCharts.h"
#include "LTMConvert.h"
#include "RideMetric.h"
#include "SearchFilterBox.h"

#include <cmath>

QString
RetiredScatter::symbol(int at)
{
    // of left and right there is only the left. The two that are empty are not data series
    static const QStringList symbols { "POWER", "CADENCE", "HEARTRATE", "SPEED", "ALTITUDE", "TORQUE", "", "", "SECS", "DISTANCE", "HEADWIND", "SLOPE",
                                       "TEMPERATURE", "BALANCE", "LEFTEFFECTIVENESS", "LEFTSMOOTHNESS", "RUNVERT", "RUNCADENCE", "RUNCONTACT", "GEARRATIO", "SMO2", "THB", "HHB", "O2HB" };
    return symbols.value(at, "POWER");
}

void
RetiredScatter::convert()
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

UserChart::Instead
RetiredScatter::pedal(const QString &axis, bool force)
{
    const QString velocity = "samples(CADENCE)*(config(cranklength)*2*const(pi)/60);", p = "p" + axis,
                  name = force ? tr("Pedal Force") : tr("Pedal Velocity");
    return { "$" + axis, QString("p%1 <- samples($%1)*conversion($%1);").arg(axis),
             force ? QString("w <- %1 %2 <- samples(POWER)*bool(w<>0)/(w+bool(w=0)); %2 <- bool(%2<=2500)*(%2+255)-255;").arg(velocity, p) : p + " <- " + velocity,
             name, name + (force ? " (N)" : " (m/s)") };
}

void
RetiredHistogram::convert()
{
    // the place each had in the list there was
    static const QStringList symbols { "POWER", "WATTSKG", "HEARTRATE", "SPEED", "CADENCE", "TORQUE", "APOWER", "GEARRATIO", "SMO2", "WBAL" };
    static const QHash<QString, int> zones { { "POWER", 0 }, { "WATTSKG", 0 }, { "HEARTRATE", 1 }, { "SPEED", 2 }, { "WBAL", 3 } };
    const QString symbol = symbols.value(series_, "POWER");
    const int show = percent_ ? 1 : 0, zeros = zeros_ ? 1 : 0;
    QHash<QString, QVariant> values { { "$show", show } };
    if (zoned_ && zones.contains(symbol)) {
        values.insert("$of", zones[symbol]);
        values.insert("$three", three_ ? 1 : 0);
        values.insert("$limits", limits_ ? 1 : 0);
        if (!rangemode || three_) values.insert("$zeros", zeros); // or they are always there
        become("zones", values, {}, { GC_CHART_BAR, false, QString(), false });
        return;
    }
    // of a range of dates none were ever shaded, though it is ticked in most
    become("histogram", { { "$series", symbol }, { "$bin", bin_ }, { "$show", show }, { "$zeros", zeros }, { "$shade", shade_ && !rangemode ? 1 : 0 } }, {}, { 0, log_, QString(), false });
}

void
RetiredDistribution::convert()
{
    const RideMetricFactory &factory = RideMetricFactory::instance();
    const RideMetric *x = factory.rideMetric(x_), *y = factory.rideMetric(y_);
    if (data_ || !x || !y) {
        RetiredHistogram::convert();
        return;
    }
    // it was a number of the smallest steps, of at most two decimals
    const double least = 1 / pow(10, std::min(x->precision(), 2)), bin = std::max(1.0, round(bin_/least)) * least;
    become("distribution", { { "$x", DataFilter::nameOf(x) }, { "$y", DataFilter::nameOf(y) }, { "$bin", bin }, { "$zeros", 0 } }, {}, { 0, false, color_, false });
}

LTMSettings
RetiredLTM::asNew()
{
    LTMSettings none;
    none.groupBy = LTM_DAY;
    none.legend = true;
    none.events = none.stack = false;
    return none;
}

void
RetiredLTM::setCurves(LTMSettings x)
{
    x.groupBy = curves_.groupBy;
    x.legend = curves_.legend;
    x.events = curves_.events;
    x.stack = curves_.stack;
    curves_ = x;
    known_ = true;
    convert();
}

void
RetiredLTM::convert()
{
    if (!known_) return; // it is not there yet
    GenericChartInfo info;
    QList<GenericSeriesInfo> series;
    QList<GenericAxisInfo> axes;
    LTMConvert::chart(context, curves_, info, series, axes);
    info.preset = preset_;
    info.stack = curves_.stack;
    info.zones = shade_;
    info.table = data_;
    info.dates = dates_;
    info.filter = SearchFilterBox::isNull(filter_) ? QString() : filter_;
    applySettings(UserChart::write(info, series, axes));
}
