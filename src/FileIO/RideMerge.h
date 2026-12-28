/*
 * SPDX-FileCopyrightText: 2011-13 Damien Grauser (Damien.Grauser@pev-geneve.ch)
 * SPDX-FileCopyrightText: 2014 Mark Liversedge (liversedge@gmail.com)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef _GC_RideMerge_h
#define _GC_RideMerge_h

#include "RideFile.h"

#include <QList>

// Combine two activities, as the Combine Activities wizard does it, without
// any user interface. The functions work on working copies of both activities
// (see workingCopy), offsets are in samples of the combined activity. The
// arithmetic of the alignment is in RideMergeAlign.
class RideMerge
{
    public:
        enum Mode { Merge = 0, Join = 1 };
        enum Strategy { Clock = 0, Shared = 1, Start = 2, End = 3, Distance = 4 };

        // a working copy of ride at recIntSecs: starts at zero seconds, gaps are
        // filled with zero samples and the XData is kept, NULL if too short
        static RideFile *workingCopy(RideFile *ride, double recIntSecs);

        // the series both working copies have, compared by the Shared strategy
        static QList<RideFile::SeriesType> sharedSeries(RideFile *ride1, RideFile *ride2);

        // set the offsets that align ride2 with ride1 using strategy, returns
        // the best R-squared fit for the Shared strategy and 0 for the others
        static double analyse(Strategy strategy, RideFile *ride1, RideFile *ride2, double recIntSecs,
                              int &offset1, int &offset2);

        // fill combined, a new RideFile(ride1), with the samples of ride1 and ride2,
        // merged at the offsets with the series in left from ride1 and in right from
        // ride2, or joined (one after the other). Joining renumbers the numbered
        // intervals of ride2.
        static void combine(RideFile *combined, Mode mode, Strategy strategy, RideFile *ride1, RideFile *ride2,
                            double recIntSecs, int &offset1, int &offset2,
                            QList<RideFile::SeriesType> left, QList<RideFile::SeriesType> right);
};

#endif // _GC_RideMerge_h
