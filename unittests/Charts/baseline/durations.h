// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_durations_h
#define GC_baseline_durations_h

// The bests of an athlete over some dates, and the Power Duration charts, with the athlete of durations.py. Included by baseline.cpp

#include "CompareDateRange.h"

namespace {

void testKeptBests(Context *context, RideItem *ride)
{
    Athlete *athlete = context->athlete;

    // a compared range gives the bests of its activities as they are now
    CompareDateRange range;
    range.context = range.sourceContext = context;
    range.start = range.end = ride->dateTime.date(); // which it is the only one of
    range.specification.setDateRange(DateRange(range.start, range.end));
    const QVector<double> before = range.rideFileCache()->meanMaxArray(RideFile::watts);
    const QString cpx = athlete->home->cache().canonicalPath() + "/" + QFileInfo(ride->fileName).baseName() + ".cpx";
    const bool moved = QFile::rename(cpx, cpx + ".was"); // as if it had been edited, and had no power now
    athlete->checkCPX(ride);
    CompareDateRange copy = range; // they are copied, when one is moved in the pane
    const QVector<double> after = copy.rideFileCache()->meanMaxArray(RideFile::watts);
    QFile::rename(cpx + ".was", cpx);
    athlete->checkCPX(ride);
    const QVector<double> again = range.rideFileCache()->meanMaxArray(RideFile::watts);
    results.check("a compared range has the bests of an activity as it is now", moved && before.count() > 1000 && after.isEmpty() && again == before,
                  QString("%1 of them, then %2, then %3").arg(before.count()).arg(after.count()).arg(again.count()));

    // a program with many durations has them all the second time
    const auto kept = [&](int from, int count) { int n = 0; for (int d=from; d<from+count; d++) n += athlete->bests.contains({ int(RideFile::watts), d }); return n; };
    const DateRange all(QDate(2026, 1, 1), QDate(2026, 12, 31));
    const auto run = [&](int from, int count) { valueOf(context, ride, QString("sapply(seq(%1, %2, 1), max(bests(POWER, x)))").arg(from).arg(from + count - 1), all, true); };
    athlete->bests.clear();
    run(100, 150);
    results.check("the bests of many durations are kept", kept(100, 150) == 150, QString("%1 of 150").arg(kept(100, 150)));

    // and when there are more than can be kept, most of them stay
    const int most = RideFileCache::maxbests;
    RideFileCache::maxbests = 1;
    run(1000, 150);
    const int stayed = kept(100, 150) + kept(1000, 150), last = kept(1149, 1);
    RideFileCache::maxbests = most;
    results.check("only some go when there are too many", stayed >= 98 && stayed <= 151 && last == 1 && kept(1000, 150) > 40 && athlete->bests.contains({ int(RideFile::none), 0 }),
                  QString("%1, %2 of them new").arg(stayed).arg(kept(1000, 150)));
    athlete->bests.clear();
}

void testDurations(Context *context, RideItem *ride)
{
    testKeptBests(context, ride);
}

}
#endif
