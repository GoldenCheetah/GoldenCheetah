// SPDX-License-Identifier: GPL-2.0-or-later

#include "ActivitySeries.h"
#include "Athlete.h"
#include "Context.h"
#include "PaceZones.h"
#include "RideItem.h"
#include "RollingMean.h"
#include "Units.h"
#include "WPrime.h"

#include <QCoreApplication>
#include <algorithm>
#include <cmath>

using ChartEngine::Column;

namespace {

ActivitySeries::Samples
owned(const QVector<double> &minutes, const QVector<double> &distances, const QVector<double> &joules)
{
    ActivitySeries::Samples own;
    for (double v : minutes) own.times.push_back(v * 60);
    own.distances.assign(distances.begin(), distances.end());
    for (double v : joules) own.values.push_back(v / 1000);
    return own;
}

ActivitySeries::Samples
balance(const RideFile *ride)
{
    WPrime *w = const_cast<RideFile*>(ride)->wprimeData();
    return owned(w->xdata(false), w->xdata(true), w->ydata());
}

ActivitySeries::Samples
matches(const RideFile *ride)
{
    WPrime *w = const_cast<RideFile*>(ride)->wprimeData();
    return owned(w->mxdata(false), w->mxdata(true), w->mydata());
}

// how W' was worked out, what was burnt, and whether it can be right
QString
burnt(const RideFile *ride)
{
    WPrime *w = const_cast<RideFile*>(ride)->wprimeData();
    w->ydata(); // works it out if need be
    if (w->TAU <= 0) return QString();
    double joules = 0;
    int count = 0;
    for (const Match &match : w->matches) if (match.cost > WPrime::leastMatch) { joules += match.cost; count++; }

    const int least = w->minY < 0 ? w->PCP() : 0;
    const QString warn = w->minY >= 0 ? QString() : least ? QCoreApplication::translate("AllPlot", "** Minimum CP=%1 **").arg(least) : QCoreApplication::translate("AllPlot", "** Check W' is set correctly **");
    return (count == 1 ? QCoreApplication::translate("AllPlot", "Tau=%1, CP=%2, W'=%3, %4 match >2kJ (%5 kJ) %6") : QCoreApplication::translate("AllPlot", "Tau=%1, CP=%2, W'=%3, %4 matches >2kJ (%5 kJ) %6"))
           .arg(w->TAU).arg(w->CP).arg(w->WPRIME).arg(count).arg(joules / 1000, 0, 'f', 1).arg(warn).trimmed();
}

// of a run, a swim or a row
ActivitySeries::Says
pace(const RideItem *ride, bool metric)
{
    const auto kph = [metric](double v) { return RideFile::unconverted(v, RideFile::kph, metric); };
    if (ride->sport == "Row") return [=](double v) { return PaceZones::rowingPace(kph(v)); };
    if (!ride->isRun && !ride->isSwim) return {};
    const PaceZones *zones = ride->context->athlete->paceZones(ride->isSwim);
    if (!zones) return {};
    const bool metricPace = zones->metricPace();
    return [kph, metricPace, swim = ride->isSwim, unit = " " + zones->paceUnits(metricPace)](double v) { return kphToPace(kph(v), metricPace, swim) + unit; }; // without the zones, which are the athlete's
}

}

const QList<ActivitySeries> &
ActivitySeries::table()
{
    using R = RideFile;
    using P = RideFileDataPresent;
    constexpr double before = std::numeric_limits<double>::quiet_NaN();

    static const QList<ActivitySeries> all = {
        { .id = "watts", .setting = "showPower", .type = R::watts, .axis = Power, .shown = true, .zoned = true, .lines = Dragged, .pauses = true, .calibrated = true },
        { .id = "wbal", .setting = "showW", .type = R::wprime, .present = &P::watts, .axis = WBal, .unit = "kJ",
          .own = [](const RideFile *ride) { return balance(ride); }, .note = burnt },
        { .id = "matches", .setting = "showW", .type = R::wprime, .present = &P::watts, .axis = WBal, .style = Dots, .label = QT_TRANSLATE_NOOP("AllPlot", "Matches"),
          .lane = "wbal", .unit = "kJ", .chosen = QColor(255, 127, 0), .own = [](const RideFile *ride) { return matches(ride); } },
        { .id = "wattsd", .setting = "showPowerD", .type = R::wattsd, .axis = Speed, .positive = false },
        { .id = "hr", .setting = "showHr", .type = R::hr, .axis = Heart, .shown = true, .lines = Dragged },
        { .id = "tcore", .setting = "showTcore", .type = R::tcore, .present = &P::hr, .axis = Heart, .color = CCORETEMP, .from = 36.5, .to = 39 },
        { .id = "hrd", .setting = "showHrD", .type = R::hrd, .axis = Speed, .positive = false },
        { .id = "smo2", .setting = "showSmO2", .type = R::smo2, .axis = Heart, .shown = true },
        { .id = "thb", .setting = "showtHb", .type = R::thb, .axis = Speed, .shown = true, .fits = true },
        { .id = "o2hb", .setting = "showO2Hb", .type = R::o2hb, .axis = Speed, .shown = true, .fits = true },
        { .id = "hhb", .setting = "showHHb", .type = R::hhb, .axis = Speed, .shown = true, .fits = true },
        { .id = "kph", .setting = "showSpeed", .type = R::kph, .axis = Speed, .shown = true, .also = pace },
        { .id = "headwind", .setting = "", .type = R::headwind, .axis = Speed, .shown = true, .style = Between, .other = "kph", .lane = "kph" },
        { .id = "kphd", .setting = "showAccel", .type = R::kphd, .axis = Speed, .shown = true, .positive = false, .color = CACCELERATION },
        { .id = "cad", .setting = "showCad", .type = R::cad, .axis = Heart, .shown = true, .lines = Drawn },
        { .id = "cadd", .setting = "showCadD", .type = R::cadd, .axis = Speed, .positive = false },
        { .id = "nm", .setting = "showTorque", .type = R::nm, .axis = Speed, .shown = true },
        { .id = "nmd", .setting = "showTorqueD", .type = R::nmd, .axis = Speed, .positive = false },
        { .id = "alt", .setting = "showAlt", .type = R::alt, .axis = Altitude, .shown = true, .positive = false, .style = Area, .nothing = before,
          .under = CALTITUDEBRUSH, .whole = true },
        { .id = "altslope", .setting = "showAltSlope", .type = R::alt, .axis = Altitude, .positive = false, .style = Slopes, .nothing = before,
          .label = QT_TRANSLATE_NOOP("AllPlot", "Alt/Slope"), .whole = true },
        { .id = "slope", .setting = "showSlope", .type = R::slope, .axis = Percent, .shown = true, .positive = false },
        { .id = "temp", .setting = "showTemp", .type = R::temp, .axis = Speed, .shown = true, .positive = false, .missing = Previous },
        { .id = "np", .setting = "showNP", .type = R::IsoPower, .present = &P::np, .axis = Power, .calibrated = true },
        { .id = "rvert", .setting = "showRV", .type = R::rvert, .axis = Power, .shown = true },
        { .id = "rcad", .setting = "showRCad", .type = R::rcad, .axis = Power, .shown = true },
        { .id = "rcontact", .setting = "showRGCT", .type = R::rcontact, .axis = Power, .shown = true },
        { .id = "gear", .setting = "showGear", .type = R::gear, .axis = Power, .shown = true, .style = Steps, .smoothing = Last },
        { .id = "atiss", .setting = "showATISS", .type = R::aTISS, .present = &P::watts, .axis = Stress, .color = CATISS, .calibrated = true },
        { .id = "antiss", .setting = "showANTISS", .type = R::anTISS, .present = &P::watts, .axis = Stress, .color = CANTISS, .calibrated = true },
        { .id = "xp", .setting = "showXP", .type = R::xPower, .present = &P::xp, .axis = Power, .calibrated = true },
        { .id = "apower", .setting = "showAP", .type = R::aPower, .axis = Power, .calibrated = true },

        // one reading, drawn up from the middle when it is to the left and down when it is to the right
        { .id = "balanceleft", .setting = "showBalance", .type = R::lrbalance, .axis = Percent, .shown = true, .positive = false, .style = Area,
          .missing = Nothing, .nothing = 50, .color = CBALANCERIGHT, .base = 50, .side = 1, .label = QT_TRANSLATE_NOOP("AllPlot", "Left Balance"), .from = 0, .to = 100 },
        { .id = "balanceright", .setting = "showBalance", .type = R::lrbalance, .axis = Percent, .shown = true, .positive = false, .style = Area,
          .missing = Nothing, .nothing = 50, .color = CBALANCELEFT, .base = 50, .side = -1, .label = QT_TRANSLATE_NOOP("AllPlot", "Right Balance"), .lane = "balanceleft", .from = 0, .to = 100 },

        { .id = "lte", .setting = "showTE", .type = R::lte, .axis = Percent },
        { .id = "rte", .setting = "showTE", .type = R::rte, .axis = Percent },
        { .id = "lps", .setting = "showPS", .type = R::lps, .axis = Percent },
        { .id = "rps", .setting = "showPS", .type = R::rps, .axis = Percent },
        { .id = "lpco", .setting = "showPCO", .type = R::lpco, .axis = Percent, .positive = false },
        { .id = "rpco", .setting = "showPCO", .type = R::rpco, .axis = Percent, .positive = false, .lane = "lpco" },
        { .id = "lppb", .setting = "showDC", .type = R::lppb, .axis = Percent, .style = Between, .other = "lppe", .from = 0, .to = 360 },
        { .id = "lppe", .setting = "showDC", .type = R::lppe, .axis = Percent, .style = End, .lane = "lppb" },
        { .id = "rppb", .setting = "showDC", .type = R::rppb, .axis = Percent, .style = Between, .other = "rppe", .from = 0, .to = 360 },
        { .id = "rppe", .setting = "showDC", .type = R::rppe, .axis = Percent, .style = End, .lane = "rppb" },
        { .id = "lpppb", .setting = "showPPP", .type = R::lpppb, .axis = Percent, .style = Between, .other = "lpppe", .from = 0, .to = 360 },
        { .id = "lpppe", .setting = "showPPP", .type = R::lpppe, .axis = Percent, .style = End, .lane = "lpppb" },
        { .id = "rpppb", .setting = "showPPP", .type = R::rpppb, .axis = Percent, .style = Between, .other = "rpppe", .from = 0, .to = 360 },
        { .id = "rpppe", .setting = "showPPP", .type = R::rpppe, .axis = Percent, .style = End, .lane = "rpppb" },
    };
    return all;
}

const ActivitySeries *
ActivitySeries::find(const QList<ActivitySeries> &from, const QString &id)
{
    for (const ActivitySeries &s : from) if (s.id == id) return &s;
    return nullptr;
}

QString
ActivitySeries::title() const
{
    return !name.isEmpty() ? name : label ? QCoreApplication::translate("AllPlot", label) : RideFile::seriesName(type);
}

bool
ActivitySeries::in(const RideFile *ride) const
{
    if (!ride || ride->dataPoints().isEmpty()) return false;
    return present ? const_cast<RideFile*>(ride)->areDataPresent()->*present : type == RideFile::none || ride->isDataPresent(type);
}

bool
ActivityData::has(RideFile::SeriesType axis) const
{
    return !ride->dataPoints().isEmpty() && ride->isDataPresent(axis);
}

// Another one that is smoothed takes the place of those smoothed otherwise, as there is one for each step of the slider
Column::Handle &
ActivityData::column(const QString &what, int seconds)
{
    if (seconds > 0) made.removeIf([seconds](const auto &one) { return one.key().second > 0 && one.key().second != seconds; });
    return made[{ what, seconds }];
}

int
ActivityData::applied(int seconds) const
{
    return seconds <= ride->recIntSecs() || !const_cast<RideFile*>(ride)->areDataPresent()->secs ? 0 : seconds;
}

const std::vector<double> &
ActivityData::rounded()
{
    if (times.empty()) {
        times.reserve(size_t(ride->dataPoints().count()));
        for (const RideFilePoint *p : ride->dataPoints()) {
            const double whole = std::floor(p->secs);
            times.push_back(whole + std::round((p->secs - whole) * 100) * 10 / 1000);
        }
    }
    return times;
}

std::vector<double>
ActivityData::read(const ActivitySeries &series, bool smoothing) const
{
    std::vector<double> all;
    const int count = ride->dataPoints().count();
    all.reserve(size_t(count));
    for (int i = 0; i < count; i++) {
        double v = series.read ? series.read(ride, i) : ride->dataPoints()[i]->value(series.type);
        if (series.missing != ActivitySeries::Kept && int(v) == RideFile::NA) {
            v = series.missing == ActivitySeries::Nothing ? series.nothing : !all.empty() ? all.back() : smoothing ? 0 : std::nan("");
        } else v = RideFile::converted(v, series.type, metric);
        all.push_back(smoothing && series.positive ? std::max(0.0, v) : v);
    }
    return all;
}

Column::Handle
ActivityData::along(RideFile::SeriesType axis, int seconds)
{
    const bool smooth = applied(seconds);
    Column::Handle &column = made[{ QString("along %1").arg(int(axis)), smooth ? -1 : 0 }]; // which goes by the second however it is smoothed
    if (column) return column;

    std::vector<double> all;
    if (!ride->dataPoints().isEmpty() && rounded().back() <= longest) {
        const int last = int(std::ceil(times.back()));
        if (smooth && axis == RideFile::secs) for (int s = 0; s <= last; s++) all.push_back(s);
        else {
            all.reserve(size_t(ride->dataPoints().count()));
            for (const RideFilePoint *p : ride->dataPoints()) all.push_back(RideFile::converted(p->value(axis), axis, metric));
            if (smooth) all = lastBySecond(times, all, last);
        }
    }
    return column = Column::make(std::move(all));
}

Column::Handle
ActivityData::values(const ActivitySeries &series, int seconds)
{
    const int smooth = applied(seconds);
    Column::Handle &column = this->column(series.id, smooth);
    if (column) return column;

    std::vector<double> all;
    if (!ride->dataPoints().isEmpty() && rounded().back() <= longest) {
        all = read(series, smooth > 0);
        if (smooth) {
            const int last = int(std::ceil(times.back()));
            all = series.smoothing == ActivitySeries::Last ? lastBySecond(times, all, last) : rollingMean(times, all, smooth, last, series.nothing);
            if (series.pauses) for (size_t i = 1; i < times.size(); i++) if (times[i] - times[i - 1] > pause)
                for (int s = int(std::floor(times[i - 1])) + 1; s < times[i] && s < int(all.size()); s++) all[size_t(s)] = std::nan("");
        }
        if (series.side) for (double &v : all) if (v == v) v = series.side > 0 ? std::max(series.base, v) : std::min(series.base, v);
    }
    return column = Column::make(std::move(all));
}

ChartEngine::Dataset::Handle
ActivityData::samples(const ActivitySeries &series, RideFile::SeriesType axis, int seconds)
{
    if (!series.own) return ChartEngine::Dataset::make({ along(axis, seconds), values(series, seconds), along(RideFile::secs, seconds) });

    const QPair<QString, int> x(series.id + " along", 0), y(series.id + " own", 0), when(series.id + " times", 0);
    if (!made.contains(y)) {
        ActivitySeries::Samples own;
        if (!ride->dataPoints().isEmpty() && rounded().back() <= longest) own = series.own(ride);
        for (double &km : own.distances) km = RideFile::converted(km, RideFile::km, metric);
        made.insert(x, Column::make(std::move(own.distances)));
        made.insert(y, Column::make(std::move(own.values)));
        made.insert(when, Column::make(std::move(own.times)));
    }
    return ChartEngine::Dataset::make({ made.value(axis == RideFile::secs ? when : x), made.value(y), made.value(when) });
}

ChartEngine::Dataset::Handle
ActivityData::drawn(const ActivitySeries &series, RideFile::SeriesType axis, int seconds)
{
    if (!series.pauses || applied(seconds) || ride->dataPoints().isEmpty() || rounded().back() > longest) return nullptr;
    if (std::adjacent_find(times.begin(), times.end(), [](double a, double b) { return b - a > pause; }) == times.end()) return nullptr;

    const QPair<QString, int> x(QString("%1 drawn %2").arg(series.id).arg(int(axis)), 0), y(series.id + " drawn", 0);
    if (!made.contains(x)) {
        const Column::Handle from = along(axis), to = values(series);
        std::vector<double> xs, ys;
        for (size_t i = 0; i < times.size(); i++) {
            if (i && times[i] - times[i - 1] > pause) { xs.push_back(xs.back()); ys.push_back(std::nan("")); }
            xs.push_back((*from)[int(i)]);
            ys.push_back((*to)[int(i)]);
        }
        made.insert(x, Column::make(std::move(xs)));
        made.insert(y, Column::make(std::move(ys)));
    }
    return ChartEngine::Dataset::make({ made.value(x), made.value(y) });
}
