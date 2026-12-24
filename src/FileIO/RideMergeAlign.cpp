/*
 * SPDX-FileCopyrightText: 2011-13 Damien Grauser (Damien.Grauser@pev-geneve.ch)
 * SPDX-FileCopyrightText: 2014 Mark Liversedge (liversedge@gmail.com)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "RideMergeAlign.h"

#include <cmath>
#include <cstdlib>
#include <algorithm>

// minimum R-squared fit when trying to find offsets to
// merge ride files. Lower numbers mean happier to take
// and answer that is less likely to be correct, but then
// its possibly better than nothing !
//
// I have found that with real world data, where no data
// has been resampled then fits >0.8 are usual
// We always use the best fit anyway, this is just to
// decide what to discard as not valuable
const double RideMergeAlign::MINIMUM_R2_FIT = 0.75f;

double
RideMergeAlign::fitSeries(const QVector<double> &base, const QVector<double> &fit, int &bestOffset)
{
    // look for best fit
    double bestR2 = 0.0f;
    bestOffset = 0;

    // no more than shifting by a third of the ride backwards or forwards
    for(int offset=-1 * (base.size()/3);
            offset<base.size()/3;
            offset++) {

        double SStot=0.0f, SSres=0.0f;
        double mean =0.0f;
        int count=0;

        for(int i=0; (i+offset)<base.size(); i++) {
            if ((i+offset)>0) {
                mean += base[i+offset];
            }
            count++;
        }
        mean /= double(count);

        for(int i=0; (i+offset)<base.size() && i<fit.size(); i++) {
            if((i+offset)>0) {
                SSres += pow(base[i+offset] - fit[i], 2);
                SStot += pow(base[i+offset] - mean, 2);
            }
        }

        double R2= 1.0f - (SSres/SStot);
        if (R2 > bestR2) {
            bestR2= R2;
            bestOffset=offset;
        }
    }
    return bestR2;
}

double
RideMergeAlign::fitShared(const QList<QVector<double> > &base, const QList<QVector<double> > &fit, int &offsetFit)
{
    double bestFit=0.0;
    offsetFit=0;

    for(int k=0; k<base.size() && k<fit.size(); k++) {

        // for each shared series look for best fit
        int bestOffset = 0;
        double bestR2 = fitSeries(base[k], fit[k], bestOffset);

        // is this a better fit ?
        if (bestR2 > bestFit) {
            bestFit=bestR2;
            offsetFit=bestOffset;
        }
    }
    return bestFit;
}

void
RideMergeAlign::sharedOffsets(double bestFit, int offsetFit, bool ride2IsBase, int &offset1, int &offset2)
{
    offset1 = offset2 = 0;

    // so lets turn that into an offset for ride1 and ride2
    if (bestFit > MINIMUM_R2_FIT) {
        if (ride2IsBase) { // ride2 was the base
            if (offsetFit<0) {
                offset2=offsetFit * -1;
                offset1=0;
            } else {
                offset1=offsetFit;
                offset2=0;
            }
        } else {
            if (offsetFit<0) {
                offset1=offsetFit * -1;
                offset2=0;
            } else {
                offset2=offsetFit;
                offset1=0;
            }
        }
    }
}

void
RideMergeAlign::clockOffsets(double diffMSecs, double recIntSecs, int count1, int count2, int &offset1, int &offset2)
{
    int samples = (diffMSecs/recIntSecs)/1000.0f;

    if (samples < 0) { // ride2 was later than ride 1
        offset2 = abs(samples);
        offset1 = 0;
    } else { // ride1 was later than ride 2
        offset1 = samples;
        offset2 = 0;
    }

    // but wait, is that too long ?
    if (offset1 > count1 || offset2 > count2) {

        // fallback to align same time
        offset1 = offset2 = 0;
    }
}

void
RideMergeAlign::endOffsets(int count1, int count2, int &offset1, int &offset2)
{
    int offset = count1 - count2;
    if (offset < 0) {
        offset1 = abs(offset);
        offset2 = 0;
    } else {
        offset2 = abs(offset);
        offset1 = 0;
    }
}

int
RideMergeAlign::sourceIndex(const QVector<double> &secs, double recIntSecs, double at)
{
    if (secs.isEmpty()) return -1;

    // the sample nearest to at, within half a recording interval; the first
    // sample at or after the lower limit, the last sample if there is none
    double half = recIntSecs / 2.0;
    double want = secs.first() + at;
    QVector<double>::const_iterator i = std::lower_bound(secs.begin(), secs.end(), want - half);
    int index = (i == secs.end()) ? secs.size() - 1 : int(i - secs.begin());
    double found = secs[index];
    if (found < want - half || found >= want + half) return -1;
    return index;
}
