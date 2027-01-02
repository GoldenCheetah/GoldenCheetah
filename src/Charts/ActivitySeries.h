// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ActivitySeries_h
#define GC_ActivitySeries_h

#include "Colors.h"
#include "Dataset.h"
#include "RideFile.h"
#include "Units.h"

#include <QHash>
#include <QPair>
#include <cmath>
#include <functional>
#include <optional>
#include <vector>

class RideItem;

// A series that a chart of an activity can show. To add one, add an entry to the table in ActivitySeries.cpp: charts have
// no code for any one of them. See section 4.4 of doc/agents/CHARTING.md. What it is called, its unit, decimals and limits
// are those RideFile has for its type, and so is its color unless the entry has another.
struct ActivitySeries
{
    enum Axis { Power, Heart, Speed, Altitude, Percent, WBal, Stress, Own };    // those with the same one share it
    enum Style { Line, Steps, Area, Between, Dots, Slopes, End };               // Between is from this to the other, which is an End when it is nothing else
    enum Missing { Kept, Previous, Nothing };                                   // what there is for a sample that is RideFile::NA
    enum Smoothing { Mean, Last };
    enum Lines { NoLines, Drawn, Dragged };                                     // those of what the user wants to refer to

    QString id;                     // never translated, and never changed
    QString setting;                // the property of ActivityChartWindow that shows it, or several. Empty when that is not saved
    RideFile::SeriesType type = RideFile::none;
    bool RideFileDataPresent::*present = nullptr;   // what the activity needs to have, when that isn't its type
    Axis axis = Power;
    bool shown = false;             // when nothing was saved
    bool positive = true;           // when smoothed, what is below zero counts as zero
    Style style = Line;
    QString other = QString();      // the entry that one that is Between goes to
    Missing missing = Kept;
    Smoothing smoothing = Mean;
    double nothing = 0;             // for a second with no samples to smooth, or NaN for the value before
    std::optional<int> color = {};  // in GCColor, when it is not that of its type
    double base = 0;                // where its area starts
    int side = 0;                   // 1 is only what is over the base, and -1 only what is under it
    std::function<double(const RideFile *, int)> read = {}; // when it is not what a sample has of its type
    const char *label = nullptr;    // when it is not called what its type is, to be translated as AllPlot
    QString name = QString();       // or what the user calls it
    QString lane = QString();       // the entry whose lane this is in, when that is not its own
    QString unit = QString();       // when it is not that of its type
    QColor chosen = QColor();       // by the user, before any other
    std::vector<std::pair<double, QColor>> zones = {};  // the color of what is under each limit

    // One that isn't a value for each sample, and is never smoothed. In seconds and km
    struct Samples { std::vector<double> times, distances, values; };
    std::function<Samples(const RideFile *)> own = {};

    std::optional<int> under = {};  // in GCColor, of its area, when that is not the color of its line
    bool whole = false;             // its area goes down to the end of its axis, and not to its base
    bool fits = false;              // its axis starts where it does, when only those that do are on it
    double from = std::nan(""), to = std::nan(""); // as far as its axis goes at least, when only its type is on it
    bool zoned = false;             // the power zones are those of its axis
    Lines lines = NoLines;
    bool pauses = false;            // no line goes across a pause, see ActivityData::pause
    using Says = std::function<QString(double value)>;
    std::function<Says(const RideItem *, bool metric)> also = {}; // what is said with a value, which is as the user has it. Or nothing for this activity
    std::function<QString(const RideFile *)> note = {}; // and with the chart
    bool calibrated = false;        // its lane has lines where the power meter was calibrated

    // in the order of the lanes
    static const QList<ActivitySeries> &table();
    static const ActivitySeries *find(const QList<ActivitySeries> &from, const QString &id);

    QString title() const;
    QString unitName(bool metric) const { return unit.isEmpty() && type != RideFile::none ? RideFile::convertedUnit(type, metric) : unit; }
    QColor drawn() const { return chosen.isValid() ? chosen : color ? GColor(*color) : RideFile::colorFor(type); }
    QColor filled() const { return under ? GColor(*under) : drawn(); }
    bool in(const RideFile *ride) const;
};

// The samples of an activity as columns, each made once, when it is first wanted. Charts that show the same activity
// share them. Times are in seconds, and the rest is in the units that the user has chosen
class ActivityData
{
public:
    // the activity has to outlive this, and another is needed once it is edited or the units change
    ActivityData(const RideFile *ride, bool metric) : ride(ride), metric(metric) {}

    // Smoothed over no more than there is between samples is not smoothed at all
    int applied(int seconds) const;

    // along is secs or km
    ChartEngine::Column::Handle along(RideFile::SeriesType axis, int seconds = 0);
    ChartEngine::Column::Handle values(const ActivitySeries &series, int seconds = 0);

    // along, the values, and when each was
    ChartEngine::Dataset::Handle samples(const ActivitySeries &series, RideFile::SeriesType axis, int seconds = 0);

    // What the line goes through, when that isn't the samples because it stops at each pause
    ChartEngine::Dataset::Handle drawn(const ActivitySeries &series, RideFile::SeriesType axis, int seconds = 0);

    bool has(RideFile::SeriesType axis) const; // or there is nothing to draw along it
    const RideFile *activity() const { return ride; }

    static constexpr int longest = SECONDS_IN_A_WEEK; // what is longer is not drawn
    static constexpr int pause = 180;

private:
    std::vector<double> read(const ActivitySeries &series, bool smoothing) const;
    const std::vector<double> &rounded();

    const RideFile *const ride;
    const bool metric;
    ChartEngine::Column::Handle &column(const QString &what, int seconds);

    std::vector<double> times; // to 1/100 s, as the editor has them
    QHash<QPair<QString, int>, ChartEngine::Column::Handle> made; // by how they are smoothed, of which only the last is kept
};

#endif
