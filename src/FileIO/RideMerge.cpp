/*
 * SPDX-FileCopyrightText: 2011-13 Damien Grauser (Damien.Grauser@pev-geneve.ch)
 * SPDX-FileCopyrightText: 2014 Mark Liversedge (liversedge@gmail.com)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "RideMerge.h"
#include "RideMergeAlign.h"
#include "LocationInterpolation.h"

RideFile *
RideMerge::workingCopy(RideFile *ride, double recIntSecs)
{
    // set with new resampled / filled
    // you may be tempted to optimise this out
    // but by cloning a working copy like this
    // we start with a clean ride and no derived
    // data to 'pollute' the process
    RideFile *copy = ride->resample(recIntSecs);

    // preserve XData
    if (copy) {
        foreach (XDataSeries *xdata, ride->xdata())
            copy->addXData(xdata->name, new XDataSeries(*xdata));
    }
    return copy;
}

QList<RideFile::SeriesType>
RideMerge::sharedSeries(RideFile *ride1, RideFile *ride2)
{
    QList<RideFile::SeriesType> shared;
    for(int i=0; i < static_cast<int>(RideFile::none); i++) {

        RideFile::SeriesType series = static_cast<RideFile::SeriesType>(i);
        if (series == RideFile::secs || series == RideFile::km) continue;

        if (ride1->isDataPresent(series) && ride2->isDataPresent(series)) shared << series;
    }
    return shared;
}

double
RideMerge::analyse(Strategy strategy, RideFile *ride1, RideFile *ride2, double recIntSecs, int &offset1, int &offset2)
{
    // looking at the parameters determine the offset
    // default to align left if all else fails !
    offset1 = offset2 = 0;
    double bestFit=0.0;

    switch(strategy) {

    case Clock: // align on the time of day
                // assumes the recording devices have
                // a clock that is well synchronised
    {
            double diff = ride1->startTime().toMSecsSinceEpoch() - ride2->startTime().toMSecsSinceEpoch();
            RideMergeAlign::clockOffsets(diff, recIntSecs, ride1->dataPoints().count(), ride2->dataPoints().count(),
                                         offset1, offset2);
            //qDebug()<<"clocks make ride1 offset="<<offset1<<"and ride2 offset="<<offset2;
    }
            break;

    case Shared: // align on shared series
                 // using a shotgun algorithm
    {
            // calculate the R2 fit using the current offset
            // for the first shared series
            RideFile *base = ride1;
            RideFile *fit = ride2;

            // always fit smaller to larger
            int diff = ride1->dataPoints().count() - ride2->dataPoints().count();
            if (diff < 0) { // ride2 has more points
                base=ride2;
                fit= ride1;
            } else { // ride1 has more points
                base=ride1;
                fit=ride2;
            }

            // the values of each shared series, in the same order for both
            QList<QVector<double> > baseValues, fitValues;
            foreach(RideFile::SeriesType shared, sharedSeries(ride1, ride2)) {
                QVector<double> values;
                foreach(RideFilePoint *p, base->dataPoints()) values << p->value(shared);
                baseValues << values;
                values.clear();
                foreach(RideFilePoint *p, fit->dataPoints()) values << p->value(shared);
                fitValues << values;
            }

            int offsetFit=0;
            bestFit = RideMergeAlign::fitShared(baseValues, fitValues, offsetFit);
            //qDebug()<<"THEREFORE: best R2="<<bestFit<<"at best offset"<<offsetFit;

            // so lets turn that into an offset for ride1 and ride2
            RideMergeAlign::sharedOffsets(bestFit, offsetFit, diff < 0, offset1, offset2);
    }
            break;

    case Start: // align begin
            offset1=0;
            offset2=0;
            break;

    case End: // align end
        RideMergeAlign::endOffsets(ride1->dataPoints().count(), ride2->dataPoints().count(), offset1, offset2);
        break;

    case Distance: // merge (and interpolate) on distance
                   // In this case merge iterator will find its own way populating samples with data
                   // from ride2 samples that have overlapped distance.
        offset1 = 0;
        offset2 = 0;
        break;
    }
    return bestFit;
}

// Distance merge:
// Each data point in both rides has a distance. This merge pulls selected properties
// from ride2 data onto ride1, keeping distance in sync and interpolating location
// from ride1's distance and ride2's location data.
static void
mergeRideSamplesByDistance(RideFile *combined, RideFile *ride1, RideFile *ride2, double recIntSecs,
                           int &offset1, int &offset2,
                           QList<RideFile::SeriesType> left, QList<RideFile::SeriesType> right)
{
    offset1 = 0;
    offset2 = 0;

    RideFilePoint last;

    GeoPointInterpolator gpi;

    int j = 0;  // copy index
    int ii = 0; // interpolation index
    int ride1nextdistanceindex = 0;
    double ride1nextdistance = 0.0;

    for (int i = 0; i < ride1->dataPoints().count(); i++) {

        // fresh point
        RideFilePoint add;
        add.secs = i * recIntSecs;
        add.km = last.km; // if not getting copied at least stay in same place!

        // fold in ride 1 values
        if (offset1 <= i && i < ride1->dataPoints().count() + offset1) {

            RideFilePoint source = *(ride1->dataPoints()[i - offset1]);

            // copy across the data we want
            foreach(RideFile::SeriesType series, left) {
                add.setValue(series, source.value(series));
            }
        }

        // maintain ride1 'nextdistance' index and distance (used for interpolating slope.)
        if (add.km >= ride1nextdistance) {
            while (offset1 <= ride1nextdistanceindex && ride1nextdistanceindex < ride1->dataPoints().count() + offset1) {
                RideFilePoint* point = (ride1->dataPoints()[ride1nextdistanceindex - offset1]);
                if (point->km != add.km) {
                    ride1nextdistance = point->km;
                    break;
                }

                ride1nextdistanceindex++;
            }
        }

        // Additional samples to interpolator
        while (gpi.WantsInput(add.km)) {
            if (ii < ride2->dataPoints().count()) {
                const RideFilePoint * pii = (ride2->dataPoints()[ii]);
                geolocation geo(pii->lat, pii->lon, pii->alt);
                gpi.Push(pii->km, geo);

                ii++;
            } else {
                gpi.NotifyInputComplete();
                break;
            }
        }

        // Maintain ride2 copy index
        while ((j < ride2->dataPoints().count()) && (ride2->dataPoints()[j]->km < add.km)) {
            j++;
        }

        // Compute interpolated location from current distance.
        double interpSlope = 0.;
        geolocation interpLoc = gpi.Location(add.km, interpSlope);

        RideFilePoint source = *(ride2->dataPoints()[j]);

        // fold in ride 2 values
        {
            // copy across the data we want
            foreach(RideFile::SeriesType series, right) {
                // For location data substitute interpolated value for ride2 value.
                switch (series) {
                case RideFile::lat:
                    add.setValue(series, interpLoc.Lat());
                    break;
                case RideFile::lon:
                    add.setValue(series, interpLoc.Long());
                    break;
                case RideFile::alt:
                    add.setValue(series, interpLoc.Alt());
                    break;
                case RideFile::slope:
                    add.setValue(series, interpSlope * 100);
                    break;
                default:
                    add.setValue(series, source.value(series));
                    break;
                }
            }
        }

        combined->appendPoint(add);
        last = add;
    }
}

void
RideMerge::combine(RideFile *combined, Mode mode, Strategy strategy, RideFile *ride1, RideFile *ride2,
                   double recIntSecs, int &offset1, int &offset2,
                   QList<RideFile::SeriesType> left, QList<RideFile::SeriesType> right)
{
    // create a combined ride applying the parameters
    // from the wizard for join or merge

    if (mode == Join) { // JOIN

        // easy peasy -- loop through one then the other !
        RideFilePoint *lp = NULL;

        foreach(RideFilePoint *p, ride1->dataPoints()) {
            combined->appendPoint(*p);
            lp = p;
        }

        // preserve XData from first ride
        foreach (XDataSeries *xdata, ride1->xdata())
            combined->addXData(xdata->name, new XDataSeries (*xdata));

        // now add the data from the second one!
        double distanceOffset=0;
        double timeOffset=0;
        bool first=true;

        foreach(RideFilePoint *p, ride2->dataPoints()) {
            if (first) {

                if (lp) {
                    distanceOffset = lp->km + p->km;
                    timeOffset = lp->secs + p->secs + recIntSecs;
                }
                first = false;
            }

            RideFilePoint add = *p;
            add.secs += timeOffset;
            add.km += distanceOffset;

            combined->appendPoint(add);
        }

        // and XData from second ride, append if series already present
        foreach (XDataSeries *xdata, ride2->xdata()) {
            if (combined->xdata().contains(xdata->name)) {

                // Reorder to match the series present in the first activity
                QStringList names = combined->xdata()[xdata->name]->valuename;
                QVector<int> indexMap;
                for (int i=0; i<names.count() && i<XDATA_MAXVALUES; i++)
                    if (xdata->valuename.contains(names[i]))
                        indexMap << xdata->valuename.indexOf(names[i]);

                // Add the remaining ones to the end only if there is space
                for (int i=0; i<xdata->valuename.count(); i++)
                    if (!names.contains(xdata->valuename[i]) && combined->xdata().count()<XDATA_MAXVALUES) {
                        combined->xdata()[xdata->name]->valuename << xdata->valuename[i];
                        indexMap << i;
                    }

                // finally copy the data
                foreach (XDataPoint *point, xdata->datapoints) {
                    XDataPoint *pt = new XDataPoint();
                    pt->secs = point->secs + timeOffset;
                    pt->km = point->km + distanceOffset;
                    for (int i=0; i<indexMap.count(); i++) {
                        pt->number[i] = point->number[indexMap[i]];
                        pt->string[i] = point->string[indexMap[i]];
                    }
                    combined->xdata(xdata->name)->datapoints.append(pt);
                }

            } else {
                XDataSeries *xd = new XDataSeries(*xdata);
                xd->datapoints.clear();
                foreach (XDataPoint *point, xdata->datapoints) {
                    XDataPoint *pt = new XDataPoint(*point);
                    pt->secs = point->secs + timeOffset;
                    pt->km = point->km + distanceOffset;
                    xd->datapoints.append(pt);
                }
                combined->addXData(xd->name, xd);
            }
        }

        // any intervals with a number name? find the last
        int intervalN=0;
        foreach(RideFileInterval *interval, ride1->intervals()) {
            int x = interval->name.toInt();
            if (interval->name == QString("%1").arg(x)) {
                if (x > intervalN) intervalN = x;
            }
        }

        // now run through the intervals for the second ride
        // and add them but renumber any intervals that are just numbers
        foreach(RideFileInterval *interval, ride2->intervals()) {
            int x = interval->name.toInt();
            if (interval->name == QString("%1").arg(x)) {
                interval->name = QString("%1").arg(x+intervalN);
            }
            combined->addInterval(interval->type,
                                  interval->start + timeOffset,
                                  interval->stop + timeOffset,
                                  interval->name);
        }

    }
    else if(strategy == Distance) {
        mergeRideSamplesByDistance(combined, ride1, ride2, recIntSecs, offset1, offset2, left, right);
    }
    else { // MERGE

        RideFilePoint last;

        for (int i=0; i<ride1->dataPoints().count() + offset1 ||
                      i<ride2->dataPoints().count() + offset2; i++) {

            // fresh point
            RideFilePoint add;
            add.secs = i * recIntSecs;
            add.km = last.km; // if not getting copied at least stay in same place!

            // fold in ride 1 values
            if (offset1 <= i && i < ride1->dataPoints().count()+offset1) {

                RideFilePoint source = *(ride1->dataPoints()[i-offset1]);

                // copy across the data we want
                foreach(RideFile::SeriesType series, left) {
                    add.setValue(series, source.value(series));
                }
            }

            // fold in ride 2 values
            if (offset2 <= i && i < ride2->dataPoints().count()+offset2) {

                RideFilePoint source = *(ride2->dataPoints()[i-offset2]);

                // copy across the data we want
                foreach(RideFile::SeriesType series, right) {
                    add.setValue(series, source.value(series));
                }
            }

            combined->appendPoint(add);
            last = add;
        }

        // Just preserve XData from first ride and add XData from the second,
        // if not already present, in the future we could let the user to
        // choose, like for standard series
        foreach (XDataSeries *xdata, ride1->xdata())
            combined->addXData(xdata->name, new XDataSeries (*xdata));
        foreach (XDataSeries *xdata, ride2->xdata()) {
            if (!combined->xdata().contains(xdata->name))
                combined->addXData(xdata->name, new XDataSeries (*xdata));
        }

        // now realign the intervals, first we need to
        // clear what we already have in combined
        combined->clearIntervals();

        // run through what we got then
        foreach(RideFileInterval *interval, ride1->intervals()) {
            combined->addInterval(interval->type,
                                  interval->start + offset1,
                                  interval->stop + offset1,
                                  interval->name);
        }
        // run through what we got then
        foreach(RideFileInterval *interval, ride2->intervals()) {
            combined->addInterval(interval->type,
                                  interval->start + offset2,
                                  interval->stop + offset2,
                                  interval->name);
        }
    }
}
