/*
 * SPDX-FileCopyrightText: 2011-13 Damien Grauser (Damien.Grauser@pev-geneve.ch)
 * SPDX-FileCopyrightText: 2014 Mark Liversedge (liversedge@gmail.com)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef _GC_RideMergeAlign_h
#define _GC_RideMergeAlign_h

#include <QVector>
#include <QList>

// The arithmetic that aligns two activities for RideMerge, on plain values so
// that it can be tested without RideFile. Offsets are in samples.
class RideMergeAlign
{
    public:
        // minimum R-squared fit for the Shared strategy
        static const double MINIMUM_R2_FIT;

        // the best R-squared fit of fit against base, shifted by no more than a
        // third of base backwards or forwards; sets bestOffset, the shift of the
        // best fit (the lowest shift of equal fits), 0 if no fit is above 0
        static double fitSeries(const QVector<double> &base, const QVector<double> &fit, int &bestOffset);

        // fitSeries for each pair of series in order, returns the best fit and sets
        // offsetFit to its shift; a later series replaces only a strictly higher fit
        static double fitShared(const QList<QVector<double> > &base, const QList<QVector<double> > &fit, int &offsetFit);

        // the offsets of ride1 and ride2 for the best shared fit, both 0 if the fit
        // is not above MINIMUM_R2_FIT; ride2IsBase when ride2 has more samples
        static void sharedOffsets(double bestFit, int offsetFit, bool ride2IsBase, int &offset1, int &offset2);

        // the offsets of ride1 and ride2 for the difference of their start times,
        // both 0 if an offset is longer than its activity (count1, count2 samples)
        static void clockOffsets(double diffMSecs, double recIntSecs, int count1, int count2, int &offset1, int &offset2);

        // the offsets that align the ends of ride1 and ride2 (count1, count2 samples)
        static void endOffsets(int count1, int count2, int &offset1, int &offset2);

        // index of the sample in secs (ascending) within half a recording interval
        // of secs[0] + at, -1 if there is none
        static int sourceIndex(const QVector<double> &secs, double recIntSecs, double at);
};

#endif // _GC_RideMergeAlign_h
