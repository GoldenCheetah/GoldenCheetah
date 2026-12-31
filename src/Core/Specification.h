/*
 * Copyright (c) 2014 Mark Liversedge (liversedge@gmail.com)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc., 51
 * Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#ifndef _GC_Specification_h
#define _GC_Specification_h

#include <QString>
#include <QStringList>
#include <QSet>
#include "TimeUtils.h"

//
// A 'specification' can be passed around to use as a filter.
// It can be used om collections of ride items, or on ride samples.
//
// The same object it used, can be set with filters for either
// but the pass() function should be passed either a ride item
// or a ride point.
//
class RideItem;
class RideFile;
class IntervalItem;
struct RideFilePoint;

class FilterSet
{

    // used to collect filters and apply if needed
    QVector<QSet<QString>> filters_;
    QVector<bool> chooses_; // for each, whether it says which are planned

    public:

        // create one with a set
        FilterSet(bool on, QStringList list) { addFilter(on, list); }

        // create an empty set
        FilterSet() {}

        // add a new filter
        void addFilter(bool on, QStringList list) {
            if (!on) return;
            filters_ << QSet<QString>(list.begin(), list.end());
            chooses_ << choosesPlanned(list);
        }

        // and all of those in another
        void addFilters(const FilterSet &other) { filters_ << other.filters_; chooses_ << other.chooses_; }

        // clear the filter set
        void clear() {
            filters_.clear();
            chooses_.clear();
        }

        // does the activity in question pass the filter set ?
        bool pass(const RideItem *item) const;

        int count() const { return filters_.count(); }

        // the names that are in all of them, for what takes one list
        QStringList names() const;

        // Only the names of the activities are left of a filter. One that is planned can have the same name as one that
        // was done, so a filter that says which are planned lists each with its folder too, which is how it is known to be one.
        // All that make such a list use add(), and both() for what is in two of them
        bool choosesPlanned() const { return chooses_.contains(true); }
        static bool choosesPlanned(const QStringList &list);
        static void add(QStringList &list, const RideItem *item, bool choosesPlanned);
        static QStringList both(const QStringList &one, const QStringList &other);

        bool operator==(const FilterSet &other) const { return filters_ == other.filters_; }
};

enum class PlanFilterType {
    IncludeAll,
    IncludeIfUpcomingOrMissed,
    IncludeIfUpcoming,
    IncludeNone,
    IncludeIfChosen // by a filter that says which are planned, and otherwise none. What is worked out for many activities has this
};
Q_DECLARE_METATYPE(PlanFilterType)

class PlanFilter
{
    public:
        PlanFilter(PlanFilterType type = PlanFilterType::IncludeAll);

        void setType(PlanFilterType type);
        PlanFilterType getType() const;
        bool pass(RideItem const * const rideItem, bool chosen = false) const; // chosen, by a filter

    private:
        PlanFilterType type = PlanFilterType::IncludeAll;
};

class RideFileIterator;
class Specification
{
    friend class ::RideFileIterator;
    public:
        Specification(DateRange dr, FilterSet fs, PlanFilter pf = PlanFilter());
        Specification(IntervalItem *it, double recintsecs);
        Specification();

        // does the date pass the specification ?
        bool pass(QDate) const;

        // does the rideitem pass the specification ?
        bool pass(RideItem*) const;

        // does the ridepoint pass the specification ?
        bool pass(RideFilePoint *p) const;

        // would it yield no data points for this ride ?
        bool isEmpty(RideFile *) const;

        // non-null if exists
        IntervalItem *interval() const { return it; }

        // set criteria
        void setDateRange(DateRange dr);
        void setFilterSet(FilterSet fs);
        void setPlanFilter(PlanFilter pf);
        void setIntervalItem(IntervalItem *it, double recintsecs);
        void setRideItem(RideItem *ri);

        void addMatches(QStringList matches);

        DateRange dateRange() { return dr; }
        FilterSet filterSet() const { return fs; }
        bool isFiltered() { return (fs.count() > 0); }

        // just start/stop and item for now
        // when working with samples
        void print();

        // when working with intervals secs start and end
        // if no interval is set then they return -1 to indicate
        // that the entire ride is in scope
        double secsStart() const;
        double secsEnd() const;

    private:
        DateRange dr;
        FilterSet fs;
        PlanFilter pf;
        IntervalItem *it;
        double recintsecs;
        RideItem *ri;
};
#endif
