// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ActivityChart_h
#define GC_ActivityChart_h

#include "ActivitySeries.h"
#include "ChartSpec.h"

#include <QCoreApplication>
#include <QSet>
#include <memory>

class RideItem;
class UserData;

// Describes the samples of an activity, or of several that are compared, as plots for the chart engine. It has no widgets
// and keeps nothing, and is used by the chart in Activities and by the wizards
class ActivityChart
{
    Q_DECLARE_TR_FUNCTIONS(ActivityChart)

public:
    enum Along { Time, Distance, TimeOfDay };                       // as ActivityChartWindow saves it
    enum Layout { Together, Lanes };
    enum Slopes { NoSlopes, ShortSlopes, MediumSlopes, LongSlopes }; // and this

    struct Subject
    {
        std::shared_ptr<ActivityData> data;
        RideItem *ride = nullptr;       // for its intervals, zones and lines. Not to be kept
        QString id, name;               // empty unless it is compared
        QColor color;
        QList<ActivitySeries> own = {}; // what the user has made, which has values for this one only
    };

    struct Options
    {
        QSet<QString> shown;            // ids of entries
        Along along = Time;
        int smoothing = 1;              // in seconds
        Layout layout = Together;
        bool apart = false;             // a plot for each subject, in the colors of the series
        int rows = 0;                   // minutes in each, or a third of that in km or miles. 0 for none
        Slopes slopes = NoSlopes;
        bool metric = true, filled = false, grid = true, zones = true, intervals = true;
        bool lines = false;             // can be dragged from the axes that have some
        ChartEngine::Theme theme;
    };

    struct Plots
    {
        QList<ChartEngine::ChartSpec> specs;
        int rows = 1;
        bool lanes = false;
    };

    // There is nothing when none of them has any time, or distance, to draw along
    static Plots describe(const QList<ActivitySeries> &table, const QList<Subject> &subjects, const Options &options);
    static QList<ChartEngine::ChartSpec> part(QList<ChartEngine::ChartSpec> specs, double from, double to); // of the x axis
    static RideFile::SeriesType alongType(Along along) { return along == Distance ? RideFile::km : RideFile::secs; }

    // What lines on an axis of these plots are of: secs for when the rider was exhausted, watts or hr, or none. In the
    // units of the axis, and as a marker that is on it
    static RideFile::SeriesType lineOf(const QString &axis);
    static double exhausted(const RideFile *ride, double at, const Options &options); // in seconds
    static ChartEngine::MarkerSpec exhaustion(double at);
    static ChartEngine::MarkerSpec reference(const ActivitySeries &entry, double at);

    // an entry for what the user has made, with its values for the activity it was last given
    static ActivitySeries entry(const UserData *data, int number);
    static QString entryId(int number) { return QString("user %1").arg(number); }

private:
    static ChartEngine::ChartSpec plot(const QList<ActivitySeries> &table, const QList<const ActivitySeries*> &lane, const QList<const Subject*> &subjects, const Options &options, double end, bool first, bool overlaid);
    static ChartEngine::SeriesSpec series(const ActivitySeries &entry, const Subject &subject, const Options &options, bool overlaid);
    static void slopes(ChartEngine::SeriesSpec &series, const Options &options);
    static void scale(ChartEngine::ChartSpec &spec, const QList<const ActivitySeries*> &lane, const Options &options);
    static void mark(ChartEngine::ChartSpec &spec, const QList<const ActivitySeries*> &lane, const Subject &subject, const Options &options, bool first);
};

#endif
