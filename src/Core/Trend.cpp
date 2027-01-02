// SPDX-License-Identifier: GPL-2.0-or-later

#include "Trend.h"

#include "Context.h"
#include "RideFile.h"
#include "RideItem.h"

#include <cmath>

// the first Julian day was a Monday
long
Periods::group(Kind kind, QDate date)
{
    switch (kind) {
    case Week:      return (date.toJulianDay() - (GlobalContext::context()->firstDayOfWeek - 1)) / 7;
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
    case Week:      return QDate::fromJulianDay(group*7 + (GlobalContext::context()->firstDayOfWeek - 1));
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
    if (value == RideFile::NA) return;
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
    if (item->getForSymbol(metric->symbol(), true) == RideFile::NA) return;

    const double count = item->getCountForSymbol(metric->symbol());
    add(period, item->getForSymbol(metric->symbol(), useMetricUnits), count > 0 ? count : 1, item->getStdMeanForSymbol(metric->symbol()));
}

void
Trend::byDate(Periods::Kind kind, RideMetric::MetricType rule, QVector<double> &dates, QVector<double> &values, bool fillgaps)
{
    const QDate epoch(1900,1,1);
    const int count = qMin(dates.count(), values.count());

    double first = -1, last = -1;
    for (int i=0; i<count; i++) {
        if (!Periods::isDay(dates[i])) continue;
        first = first < 0 ? dates[i] : qMin(first, dates[i]);
        last = qMax(last, dates[i]);
    }
    const Periods periods(kind, first < 0 ? QDate() : epoch.addDays(first), first < 0 ? QDate() : epoch.addDays(last));

    // the rule for the standard deviation combines those of activities, so
    // here it is the mean square root of how far each value is from the average
    const bool deviation = rule == RideMetric::StdDev;
    Trend trend(periods.count(), deviation ? RideMetric::Average : rule, true);
    Trend apart(deviation ? periods.count() : 0, RideMetric::MeanSquareRoot, true);
    for (int i=0; i<count; i++) if (Periods::isDay(dates[i])) trend.add(periods.index(epoch.addDays(dates[i])), values[i]);
    if (deviation) {
        for (int i=0; i<count; i++) {
            if (!Periods::isDay(dates[i]) || values[i] == RideFile::NA) continue;
            const int period = periods.index(epoch.addDays(dates[i]));
            apart.add(period, std::abs((std::isfinite(values[i]) ? values[i] : 0) - trend.y[period]));
        }
    }
    const Trend &result = deviation ? apart : trend;

    dates.clear();
    values.clear();
    double total = 0;
    for (int i=0; i<periods.count(); i++) {
        total += result.y[i];
        if (!result.has(i) && !fillgaps) continue;
        dates << epoch.daysTo(periods.start(i));
        values << (rule == RideMetric::RunningTotal ? total : result.y[i]);
    }
}
