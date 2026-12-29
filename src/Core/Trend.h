// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef _GC_Trend_h
#define _GC_Trend_h 1

#include "RideMetric.h"

#include <QDate>
#include <QDateTime>
#include <QStringList>
#include <QVector>

// Values grouped by date, for trend() in a formula and the date axis of a User Chart

// the periods there are in a range of dates, with or without anything in them
class Periods {

    public:

        enum Kind { Day, Week, Month, Year, All, TimeOfDay }; // for their names see FormulaParameter::periods()

        Periods(Kind kind, QDate from, QDate to);

        int count() const { return count_; }
        int index(const QDateTime &when) const;     // which one this is in, or -1
        int index(QDate date, int hour = 0) const; // without a time zone to look up, for many of them
        QDate start(int index) const;               // its first day, which may be before the range starts

        // number the days, weeks, months or years, from any date, and back to the first day of one.
        // Weeks start as GlobalContext says
        static long group(Kind kind, QDate date);
        static QDate groupStart(Kind kind, long group);

        // is this number of days since 1900 a date to group by? They come from a formula, so may be anything
        static bool isDay(double day) { return day >= 0 && day < 200000; } // to the year 2447

    private:

        Kind kind;
        QDate from, to;
        long first;
        int count_;
};

// One value for each period, combined by the rule of a metric. This is the only place that has those rules: whatever needs
// one value of a metric for many activities uses it, or RideCache::aggregate(), which does. An average is weighted by the time each value
// stands for. As in LTM, a zero counts towards it only if the metric says so, and a period without values is 0
class RideItem;
class Trend {

    public:

        Trend(int periods, RideMetric::MetricType rule, bool aggregateZero);

        // the mean is only used to combine standard deviations
        void add(int period, double value, double seconds = 1, double mean = 0);
        void add(int period, const RideItem *ride, const RideMetric *metric, bool useMetricUnits); // what is known of it for an activity
        bool has(int period) const { return any.value(period); }
        const QVector<double> &values() const { return y; }

        // combine values that are not of a metric by date, in any order and all counting the same. Dates are days since 1900, and
        // both are replaced, by the first day of each period and its value. Those without values are only there with fillgaps.
        // Here a running total carries on, and a standard deviation is that of the values, as with stddev() in a formula
        static void byDate(Periods::Kind kind, RideMetric::MetricType rule, QVector<double> &dates, QVector<double> &values, bool fillgaps);

        static QStringList rules();                 // the names for them, as RideMetric::MetricType

    private:

        RideMetric::MetricType rule;
        bool aggregateZero;
        QVector<double> y, seconds, means;
        QVector<bool> any;
};

#endif
