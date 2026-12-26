// SPDX-License-Identifier: GPL-2.0-or-later

#include "Trend.h"

#include "RideFile.h"
#include "RideItem.h"
#include "Settings.h"

#include <cmath>

static int weekStarts = 0; // it is asked for every activity

Qt::DayOfWeek
Periods::firstDayOfWeek()
{
    if (!weekStarts) weekStarts = qBound(1, appsettings->value(NULL, GC_FIRSTDAYOFWEEK, int(Qt::Monday)).toInt(), 7);
    return static_cast<Qt::DayOfWeek>(weekStarts);
}

void
Periods::setFirstDayOfWeek(Qt::DayOfWeek day)
{
    appsettings->setValue(GC_FIRSTDAYOFWEEK, int(day));
    weekStarts = day;
}

// the first Julian day was a Monday
long
Periods::group(Kind kind, QDate date)
{
    switch (kind) {
    case Week:      return (date.toJulianDay() - (firstDayOfWeek() - 1)) / 7;
    case Month:     return (date.year()*12) + (date.month()-1);
    case Year:      return date.year();
    case All:
    case TimeOfDay: return 0;
    default:        return date.toJulianDay();
    }
}

QDate
Periods::groupStart(Kind kind, long group)
{
    switch (kind) {
    case Week:      return QDate::fromJulianDay(group*7 + (firstDayOfWeek() - 1));
    case Month:     return QDate(group/12, group%12 + 1, 1);
    case Year:      return QDate(group, 1, 1);
    default:        return QDate::fromJulianDay(group);
    }
}

Periods::Periods(Kind kind, QDate from, QDate to) : kind(kind), from(from), to(to), first(0), count_(0)
{
    if (!from.isValid() || !to.isValid() || to < from) return;
    first = group(kind, from);
    count_ = kind == TimeOfDay ? 24 : group(kind, to) - first + 1;
}

int
Periods::index(const QDateTime &when) const
{
    return index(when.date(), when.time().hour());
}

int
Periods::index(QDate date, int hour) const
{
    if (!count_ || date < from || date > to) return -1;
    return kind == TimeOfDay ? hour : group(kind, date) - first;
}

QDate
Periods::start(int index) const
{
    return kind == All || kind == TimeOfDay ? from : groupStart(kind, first + index);
}

QStringList
Trend::rules()
{
    return { "sum", "average", "peak", "low", "runningtotal", "meansquareroot", "stddev" };
}

Trend::Trend(int periods, RideMetric::MetricType rule, bool aggregateZero) :
    rule(rule), aggregateZero(aggregateZero), y(periods, 0), seconds(periods, 0), means(periods, 0), any(periods, false) {}

void
Trend::add(int period, double value, double n, double mean)
{
    if (period < 0 || period >= y.count()) return;
    if (!std::isfinite(value)) value = 0;
    if (static_cast<int>(value) == RideFile::NA) return;
    if (!value && !aggregateZero) return;

    double &was = y[period], &before = seconds[period];
    if (!any[period]) {
        any[period] = true;
        was = value;
        before = n;
        means[period] = mean;
        return;
    }

    const double all = before + n;
    switch (rule) {
    case RideMetric::Total:
    case RideMetric::RunningTotal:
        was += value;
        break;
    case RideMetric::Average:
        if (all > 0) was = (was*before + value*n) / all;
        break;
    case RideMetric::Low:
        was = qMin(was, value);
        break;
    case RideMetric::Peak:
        was = qMax(was, value);
        break;
    case RideMetric::MeanSquareRoot:
        if (all > 0) was = sqrt((was*was*before + value*value*n) / all);
        break;
    case RideMetric::StdDev:
        if (all > 0) {
            const double m = (means[period]*before + mean*n) / all;
            was = sqrt((was*was*(before-1) + value*value*(n-1) + pow(means[period]-m, 2)*before + pow(mean-m, 2)*n) / all);
            means[period] = m;
        }
        break;
    }
    before = all;
}

void
Trend::add(int period, const RideItem *ride, const RideMetric *metric, bool useMetricUnits)
{
    RideItem *item = const_cast<RideItem*>(ride);

    // before it is converted, or it can't be recognised
    if (static_cast<int>(item->getForSymbol(metric->symbol(), true)) == RideFile::NA) return;

    const double count = item->getCountForSymbol(metric->symbol());
    add(period, item->getForSymbol(metric->symbol(), useMetricUnits), count > 0 ? count : 1, item->getStdMeanForSymbol(metric->symbol()));
}
