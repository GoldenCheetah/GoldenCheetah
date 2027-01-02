// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartHost.h"

#include "Athlete.h"
#include "IntervalItem.h"
#include "Colors.h"
#include "Context.h"
#include "GcWindowRegistry.h"
#include "GoldenCheetah.h"
#include "RideItem.h"
#include "Seasons.h"
#include "Settings.h"
#include "Utils.h"

#include <QEvent>
#include <QLabel>

ChartHost::ChartHost(GcChartWindow *window, Context *context) : QObject(window), window(window), context(context)
{
    window->installEventFilter(this);

    // before the chart is drawn, as what was linked is of the ride before
    connect(window, &GcWindow::rideItemChanged, this, [this]() { unlink(this->window->rideItem()); });
    connect(window, &GcWindow::rideItemChanged, this, [this]() { tell(Ride); });
    connect(window, &GcWindow::dateRangeChanged, this, [this]() { tell(Dates); });
    connect(window, &GcWindow::perspectiveFilterChanged, this, [this]() { tell(PerspectiveFilter); });
    connect(window, &GcWindow::perspectiveChanged, this, [this]() { tell(PerspectiveChanged); });

    connect(context, &Context::rideChanged, this, [this]() { tell(Samples); });
    connect(context, &Context::intervalSelected, this, [this]() { edited.stop(); tell(Intervals); });
    edited.setSingleShot(true);
    connect(&edited, &QTimer::timeout, this, [this]() { tell(Intervals); });
    connect(context, &Context::intervalsChanged, this, [this]() { edited.start(0); });
    connect(context, &Context::filterChanged, this, [this]() { tell(Filters); });
    connect(context, &Context::homeFilterChanged, this, [this]() { tell(Filters); });

    connect(context, &Context::compareIntervalsStateChanged, this, [this]() { showNotice(); tell(CompareIntervals); });
    connect(context, &Context::compareIntervalsChanged, this, [this]() { tell(CompareIntervals); });
    connect(context, &Context::compareDateRangesStateChanged, this, [this]() { showNotice(); tell(CompareDates); });
    connect(context, &Context::compareDateRangesChanged, this, [this]() { tell(CompareDates); });

    later.setSingleShot(true);
    connect(&later, &QTimer::timeout, this, [this]() { told.start(); tell(Values); });
    connect(context, &Context::refreshUpdate, this, [this]() { valuesChanged(false); });
    connect(context, &Context::refreshEnd, this, [this]() { valuesChanged(true); });
    connect(context, &Context::estimatesRefreshed, this, [this]() { valuesChanged(true); });
    connect(context, &Context::rideAdded, this, [this]() { valuesChanged(false); });
    connect(context, &Context::rideDeleted, this, [this]() { valuesChanged(false); });
    connect(context, &Context::rideSaved, this, [this]() { valuesChanged(false); });
    if (context->athlete && context->athlete->seasons) connect(context->athlete->seasons, &Seasons::seasonsChanged, this, [this]() { valuesChanged(true); });

    connect(context, &Context::rideSelected, this, [this]() { unlink(this->context->currentRideItem()); });
    connect(context, &Context::intervalHover, this, [this](IntervalItem *item) { if (item == interval) return; interval = item; tellLink(); });
    connect(context, &Context::momentPointed, this, [this](QObject *chart, const RideItem *ride, double at) {
        if (ride != this->context->currentRideItem()) return;
        const std::optional<double> now = std::isfinite(at) ? std::optional(at) : std::nullopt;
        if (!now && pointer != chart) return; // another has it by now
        pointer = chart;
        moment = now;
        tellLink();
    });
    connect(context, &Context::stretchSelected, this, [this](QObject *chart, const RideItem *ride, double start, double stop) {
        if (ride != this->context->currentRideItem()) return;
        const bool none = !std::isfinite(start) || !std::isfinite(stop);
        if (none && selector != chart) return;
        selector = chart;
        stretch = none ? std::nullopt : std::optional(ChartEngine::Range { start, stop });
        tellLink();
    });

    connect(context, &Context::configChanged, this, [this](qint32 state) {
        emit configChanged(state);
        tell((state & CONFIG_APPEARANCE ? Theme : 0) | (state & CONFIG_UNITS ? Units : 0) | (state & ~(CONFIG_APPEARANCE | CONFIG_UNITS) || !state ? Settings : 0));
    });
}

void
ChartHost::tell(int what)
{
    if (what & (Ride | Dates | Samples | CompareIntervals | CompareDates)) generation++;
    if (!(what & watching)) return;

    pending |= what & watching;
    if (window->isVisible()) deliver();
    else pending |= Stale;
}

// Not at once, as what the values are kept in is told of this by the same signals, and maybe after us
void
ChartHost::valuesChanged(bool last)
{
    if (!(watching & Values)) return;
    const int wait = last || !told.isValid() ? 0 : qMax(0, pause - int(told.elapsed()));
    if (!later.isActive() || wait < later.remainingTime()) later.start(wait);
}

void
ChartHost::deliver()
{
    // the chart may well do something that comes back here
    const int what = pending;
    pending = 0;
    if (what) emit changed(what);
}

bool
ChartHost::eventFilter(QObject *object, QEvent *event)
{
    if (object == window && event->type() == QEvent::Show) {
        showNotice();

        // The view is about to tell us which ride or dates to show, which will bring
        // the chart up to date. If it does not then we do.
        if (pending) QTimer::singleShot(0, this, [this]() { if (window->isVisible()) deliver(); });

        // and what is linked, which it was not told of
        QTimer::singleShot(0, this, [this]() {
            for (const Has &one : std::as_const(has)) if (one.chart && one.what.stretch) sendStretch(one.chart, one.what.stretch);
            tellLink();
        });
    }
    // others don't show what can't be seen
    if (object == window && event->type() == QEvent::Hide)
        for (const Has &one : std::as_const(has)) if (one.chart && Context::isValid(context)) {
            context->notifyMomentPointed(one.chart, context->currentRideItem(), std::nan(""));
            sendStretch(one.chart, std::nullopt);
        }
    if (object == window && event->type() == QEvent::Resize) placeNotice();
    return false;
}

void
ChartHost::tellLink()
{
    if (window->isVisible()) emit linkChanged();
}

void
ChartHost::unlink(const RideItem *ride)
{
    if (ride == of) return; // it may be told of the same one again, as when its perspective is
    of = ride;
    has.clear();
    pointer = selector = nullptr;
    moment.reset();
    stretch.reset();
    interval = NULL;
    tellLink();
}

void
ChartHost::sendStretch(QObject *chart, const std::optional<ChartEngine::Range> &what)
{
    if (Context::isValid(context)) context->notifyStretchSelected(chart, context->currentRideItem(), what ? what->from : std::nan(""), what ? what->to : std::nan(""));
}

void
ChartHost::link(QObject *chart, const ChartEngine::ChartScene::Linked &what)
{
    if (!Context::isValid(context)) return; // it is closing
    has.removeIf([](const Has &one) { return !one.chart; });
    auto one = std::find_if(has.begin(), has.end(), [&](const Has &one) { return one.chart == chart; });
    if (one == has.end()) { has << Has { chart, {} }; one = has.end() - 1; }
    const ChartEngine::ChartScene::Linked was = one->what;
    one->what = what;

    // only what is new, as it would take the place of what another has selected since
    if (was.moment != what.moment) context->notifyMomentPointed(chart, context->currentRideItem(), what.moment ? *what.moment : std::nan(""));
    if (was.stretch != what.stretch) sendStretch(chart, what.stretch);
}

ChartEngine::ChartScene::Linked
ChartHost::linked(const QObject *chart, bool intervals) const
{
    ChartEngine::ChartScene::Linked l;
    const bool now = of && of == context->currentRideItem(); // or this is told of another before it is
    if (now && pointer && pointer != chart) l.moment = moment;
    if (now && selector && selector != chart) l.stretch = stretch;
    if (const IntervalItem *item = intervals ? pointedAt() : nullptr) {
        l.stretch = ChartEngine::Range { item->start, item->stop };
        l.pointed = true;
    }
    return l;
}

QVector<ChartEngine::ChartScene::Action>
ChartHost::actions(bool any)
{
    if (!any) return {};
    return { { "keep", tr("Keep as interval"), Qt::Key_K } };
}

bool
ChartHost::keep(const QObject *chart)
{
    const auto one = std::find_if(has.cbegin(), has.cend(), [&](const Has &one) { return one.chart == chart; });
    RideItem *ride = Context::isValid(context) ? const_cast<RideItem*>(context->currentRideItem()) : NULL;
    if (one == has.cend() || !one->what.stretch || !ride || !ride->ride()) return false;
    const ChartEngine::Range s = *one->what.stretch;

    // the first free number
    const QString bare = tr("Interval");
    const QList<IntervalItem*> all = ride->intervals();
    const QString name = Utils::nameApart(bare, [&](const QString &s) { return s == bare || std::any_of(all.cbegin(), all.cend(), [&](const IntervalItem *item) { return item->name == s; }); }, "%1 %2", 1);

    IntervalItem *item = ride->newInterval(name, s.from, s.to, ride->ride()->timeToDistance(s.from), ride->ride()->timeToDistance(s.to), Qt::black, false);
    item->selected = true;
    context->notifyIntervalsUpdate(ride);
    context->notifyIntervalsChanged();
    context->notifyIntervalSelected();
    return true;
}

// it may have been deleted since, or be of another activity
IntervalItem *
ChartHost::pointedAt() const
{
    RideItem *ride = const_cast<RideItem*>(context->currentRideItem());
    return interval && ride && ride->intervals().contains(interval) ? interval : NULL;
}

bool
ChartHost::comparing(bool dates) const
{
    return compares(static_cast<int>(window->type())) == Itself && (dates ? context->isCompareDateRanges : context->isCompareIntervals);
}

SubjectSet
ChartHost::subjects(bool dates) const
{
    SubjectSet set;
    set.generation = generation;
    set.comparing = comparing(dates);

    // the same thing may be in the list more than once
    auto add = [&](ChartSubject subject) {
        subject.id = Utils::nameApart(subject.id, [&](const QString &id) { return std::any_of(set.subjects.cbegin(), set.subjects.cend(), [&](const ChartSubject &s) { return s.id == id; }); }, "%1 #%2");
        set.subjects << subject;
    };
    auto dateRange = [](Context *athlete, QString label, QDate from, QDate to) {
        ChartSubject s;
        s.kind = ChartSubject::DateRange;
        s.athlete = athlete;
        s.id = QString("%1/%2/%3/%4").arg(athlete && athlete->athlete ? athlete->athlete->cyclist : "", from.toString(Qt::ISODate), to.toString(Qt::ISODate), label);
        s.label = label;
        s.from = from;
        s.to = to;
        return s;
    };

    if (set.comparing && dates) {
        for (int i=0; i<context->compareDateRanges.count(); i++) {
            const CompareDateRange &range = context->compareDateRanges[i];
            if (!range.isChecked() || !Context::isValid(range.sourceContext)) continue; // they may have been closed
            ChartSubject s = dateRange(range.sourceContext, range.name, range.start, range.end);
            s.color = range.color;
            s.specification = range.specification;
            s.row = i;
            add(s);
        }
    } else if (set.comparing) {
        for (int i=0; i<context->compareIntervals.count(); i++) {
            const CompareInterval &interval = context->compareIntervals[i];
            if (!interval.isChecked() || !Context::isValid(interval.sourceContext)) continue;
            ChartSubject s;
            s.kind = ChartSubject::Interval;
            s.athlete = interval.sourceContext;
            s.id = QString("%1/%2").arg(s.athlete && s.athlete->athlete ? s.athlete->athlete->cyclist : "", interval.name);
            s.label = interval.name;
            s.color = interval.color;
            s.row = i;
            s.ride = interval.rideItem;
            add(s);
        }
    } else if (dates) {
        const DateRange range = window->dateRange();
        ChartSubject s = dateRange(context, range.name, range.from, range.to);
        s.specification.setDateRange(range);
        add(s);
    } else if (RideItem *ride = window->rideItem()) {
        ChartSubject s;
        s.athlete = context;
        s.id = ride->fileName;
        s.label = ride->dateTime.toString();
        s.color = ride->color;
        s.ride = ride;
        add(s);
    }

    for (ChartSubject &s : set.subjects) {
        s.name = s.label;
        for (const ChartSubject &t : set.subjects) {
            if (t.id == s.id || t.label != s.label) continue;
            if (s.kind == ChartSubject::DateRange) s.name += " " + s.athlete->athlete->cyclist;
            else if (s.ride) s.name += " " + s.ride->dateTime.toString("d MMM yy");
            break;
        }
    }

    // as the charts that compare do now
    if (!set.subjects.isEmpty()) set.baseline = set.subjects[0].id;
    return set;
}

ChartHost::Compares
ChartHost::compares(int type)
{
    switch (type) {

    case GcWindowTypes::MetadataWindow:
    case GcWindowTypes::HrPw:
    case GcWindowTypes::Aerolab:
        return IgnoresIntervals;

    case GcWindowTypes::OverviewPlan: // which has no compare pane
    case GcWindowTypes::UserPlan:
    case GcWindowTypes::ActivityNavigator:
    case GcWindowTypes::Calendar:
    case GcWindowTypes::Agenda:
    case GcWindowTypes::PlanAdherence:
        return IgnoresDates;

    // it is up to the script
    case GcWindowTypes::RConsole:
    case GcWindowTypes::RConsoleSeason:
    case GcWindowTypes::Python:
    case GcWindowTypes::PythonSeason:

    case GcWindowTypes::Overview:
    case GcWindowTypes::OverviewTrends:
    case GcWindowTypes::UserAnalysis:
    case GcWindowTypes::UserTrends:
    case GcWindowTypes::AllPlot:
    case GcWindowTypes::CriticalPower:
    case GcWindowTypes::CriticalPowerSummary:
    case GcWindowTypes::Histogram:
    case GcWindowTypes::Distribution:
    case GcWindowTypes::LTM:
    case GcWindowTypes::PerformanceManager:
    case GcWindowTypes::PfPv:
    case GcWindowTypes::Scatter:
    case GcWindowTypes::RideMapWindow:
        return Itself;

    // web pages and training
    default: return Never;
    }
}

void
ChartHost::showNotice()
{
    const Compares how = compares(static_cast<int>(window->type()));
    const bool show = (how == IgnoresIntervals && context->isCompareIntervals) || (how == IgnoresDates && context->isCompareDateRanges);

    if (!show) {
        if (notice) notice->hide();
        return;
    }
    if (!notice) {
        // it sits on top of the chart, which neither moves nor misses a click because of it
        notice = new QLabel(tr("Compare not applied"), window);
        notice->setObjectName("compareNotice");
        notice->setAttribute(Qt::WA_TransparentForMouseEvents);
        notice->setStyleSheet(QString("QLabel { color: white; background-color: rgba(60, 60, 60, 220); border-radius: %1px; padding: %1px %2px; }")
                              .arg(int(4*dpiXFactor)).arg(int(8*dpiXFactor)));
    }
    placeNotice();
    notice->show();
    notice->raise();
}

void
ChartHost::placeNotice()
{
    if (!notice) return;
    notice->adjustSize();
    const int margin = 16*dpiXFactor;
    notice->move(window->width() - notice->width() - margin, window->height() - notice->height() - margin);
}
