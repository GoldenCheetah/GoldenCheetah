// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_ChartHost_h
#define _GC_ChartHost_h 1

#include "ChartScene.h"
#include "ChartSpec.h"
#include "Specification.h"

#include <QDate>
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>

class Context;
class GcChartWindow;
class QLabel;
class RideItem;

class IntervalItem;

// One thing a chart is about: an activity, an interval or a date range
struct ChartSubject
{
    enum Kind { Activity, Interval, DateRange };

    QString id, label;
    QString name;                   // the label, with more to tell it from others that have the same one
    QColor color;
    Kind kind = Activity;
    QPointer<Context> athlete;      // whose it is, and NULL once they have been closed
    QDate from, to;                 // of a date range
    Specification specification;    // of a date range
    RideItem *ride = NULL;          // the activity, or one made of the interval. Not to be kept
    int row = -1;                   // in the list being compared, or -1 for what is selected
};

// What a chart is about. When nothing is being compared that is one subject, so
// a chart need not know the difference. Copy it, but don't keep it: ask again when told
// that something changed.
struct SubjectSet
{
    QVector<ChartSubject> subjects;
    QString baseline;               // the id of the one the others are compared with
    int generation = 0;             // goes up each time what is selected or compared changes
    bool comparing = false;
};

// What the program does for a chart, so that each need not do it for itself.
// Every GcChartWindow has one. See section 10.3 of doc/agents/CHARTING.md
class ChartHost : public QObject
{
    Q_OBJECT

    public:

        // what may change
        enum Change {
            Ride = 0x1,                 // another was selected
            Dates = 0x2,
            Samples = 0x4,              // of the ride that is selected
            Intervals = 0x8,            // others were selected
            CompareIntervals = 0x10,
            CompareDates = 0x20,
            Filters = 0x40,             // the search box and the sidebar
            PerspectiveFilter = 0x80,
            PerspectiveChanged = 0x100,
            Theme = 0x200,
            Units = 0x400,
            Settings = 0x800,           // anything else that can be configured
            Stale = 0x1000,             // it happened while the chart was hidden
            Values = 0x2000             // metrics, estimates, activities, or seasons and their events
        };

        ChartHost(GcChartWindow *window, Context *context);

        // which changes to be told about
        void watch(int changes) { watching = changes; }

        // While metrics are worked out or activities are imported the values change all the time, and a chart
        // is told of the first and then once in so many ms
        void setPause(int ms) { pause = ms; }

        // from the ride or dates selected, or from what is being compared
        SubjectSet subjects(bool dates) const;

        // is this chart to show what is in the compare pane?
        bool comparing(bool dates) const;

        // Charts that show the same thing whether or not compare is on have a notice that says so
        enum Compares { Never, IgnoresIntervals, IgnoresDates, Itself };
        static Compares compares(int type);

        // The charts of an activity show what is pointed at and selected in each other, by when it was. A chart
        // says what it has, and is told with linkChanged() to ask for what the others have. See 10.6 of doc/agents/CHARTING.md
        void link(QObject *chart, const ChartEngine::ChartScene::Linked &has);
        ChartEngine::ChartScene::Linked linked(const QObject *chart, bool intervals = true) const; // and the interval that is pointed at
        bool keep(const QObject *chart);    // as an interval of the activity, the stretch that this one has selected

        // what can be done with that, for a chart to offer, or nothing when it has no use for it. Then, as it is asked for by
        // its id, whether it was done, and so is no longer to be selected
        static QVector<ChartEngine::ChartScene::Action> actions(bool any);
        bool act(const QObject *chart, const QString &action) { return action == "keep" && keep(chart); }
        IntervalItem *pointedAt() const;    // in a list or on another chart, or NULL

    signals:

        // Something being watched has changed, and the chart can be seen. A hidden chart
        // is told when it is next shown, once, whatever happened in the meantime
        void changed(int what);

        // the configuration changed. Sent to hidden charts too, as the tab bar uses their color
        void configChanged(qint32);

        // Something else is pointed at or selected, in this window or another. Only sent when the window can be seen
        void linkChanged();

    protected:

        bool eventFilter(QObject *, QEvent *) override;

    private:

        void tell(int what);
        void valuesChanged(bool last);
        void deliver();
        void showNotice();
        void placeNotice();

        GcChartWindow *window;
        Context *context;
        QLabel *notice = NULL;
        void unlink(const RideItem *ride);
        void tellLink();
        void sendStretch(QObject *chart, const std::optional<ChartEngine::Range> &stretch);

        // what a chart in this window has, and the last that any chart of this activity said
        struct Has { QPointer<QObject> chart; ChartEngine::ChartScene::Linked what; };
        QList<Has> has;
        QPointer<QObject> pointer, selector;
        const RideItem *of = NULL;          // the activity those are of, only to compare it
        std::optional<double> moment;
        std::optional<ChartEngine::Range> stretch;
        IntervalItem *interval = NULL;      // may be gone, see pointedAt()

        int watching = 0, pending = 0, generation = 0, pause = 5000;
        QTimer later;                   // for the values that have changed since
        QTimer edited;                  // for the intervals, unless others are selected at the same time
        QElapsedTimer told;
};

#endif
