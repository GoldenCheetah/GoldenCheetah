/*
 * Copyright (c) 2020 Mark Liversedge (liversedge@gmail.com)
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

#include "UserChart.h"
#include "LTMConvert.h"
#include "LTMPopup.h"
#include "Zones.h"
#include "Seasons.h"
#include "ChartKinds.h"

#include "Colors.h"
#include "AbstractView.h"
#include "ActionButtonBox.h"
#include "RideFileCommand.h"
#include "Utils.h"
#include "AthleteTab.h"
#include "Views.h"
#include "AnalysisSidebar.h"
#include "DataFilterEdit.h"
#include "RideNavigator.h"
#include "ColorButton.h"
#include "MainWindow.h"
#include "ChartHost.h"
#include "Perspective.h"
#include "SearchFilterBox.h"
#include "UserChartData.h"
#include "TimeUtils.h"
#include "HelpWhatsThis.h"
#include "RideItem.h"
#include "RideFileCache.h"
#include "SpecialFields.h"
#include "Trend.h"

#include <limits>
#include <list>
#include <QScrollArea>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QTimer>

// what the curves are grouped by, when the chart says
static QString
periodOf(const FormulaParameters &shared)
{
    const FormulaParameter *by = shared.grouping();
    return by ? by->name : "week";
}

UserChart::UserChart(QWidget *parent, Context *context, bool rangemode, QString bg)
    : QWidget(parent), context(context), rangemode(rangemode), stale(true), last(NULL), ride(NULL), intervals(0), host(NULL), compared_(false)
{
    HelpWhatsThis *helpContents = new HelpWhatsThis(this);
    this->setWhatsThis(helpContents->getWhatsThisText(HelpWhatsThis::Chart_User));

    // set the default before the settings dialog creates its color button
    if (bg != "") chartinfo.bgcolor = bg;
    else if (rangemode) chartinfo.bgcolor = StandardColor(CTRENDPLOTBACKGROUND).name();
    else chartinfo.bgcolor = StandardColor(CPLOTBACKGROUND).name();

    // the config
    settingsTool_ = new UserChartSettings(context, rangemode, chartinfo, seriesinfo, axisinfo);
    settingsTool_->hide();

    // layout
    QVBoxLayout *main=new QVBoxLayout();
    setLayout(main);
    main->setSpacing(0);
    main->setContentsMargins(0,0,0,0);

    // we don't know our perspective yet...
    setPerspective(NULL);

    // the chart
    chart = new GenericChart(this, context);
    main->addWidget(chart);
    if (rangemode) connect(chart, &GenericChart::pointClicked, this, &UserChart::showActivities);

    // or the same as numbers
    table = new ChartTable(this);
    table->hide();
    main->addWidget(table);

    // when a ride is selected, etc we get notified by our parent
    // which is a UserChartWindow or a UserChartOverviewItem

    // but we do need to refresh when chart settings change
    connect(settingsTool_, SIGNAL(chartConfigChanged()), this, SLOT(chartConfigChanged()));
    connect(settingsTool_, &UserChartSettings::kindChosen, this, &UserChart::setKind);
    connect(settingsTool_, &UserChartSettings::undoWanted, this, &UserChart::undoKind);
    connect(context, SIGNAL(configChanged(qint32)), this, SLOT(configChanged(qint32)));
    connect(context, SIGNAL(intervalSelected()), this, SLOT(intervalRefresh()));
    connect(context, SIGNAL(intervalsChanged()), this, SLOT(intervalRefresh()));

    // set default background color
    configChanged(0);
}

UserChart::~UserChart()
{
    // others don't show what one that is gone had selected
    if (host) {
        disconnect(host, NULL, this, NULL);
        if (!rangemode) host->link(this, ChartEngine::ChartScene::Linked());
    }
    qDeleteAll(kept);
}

void
UserChart::setHost(ChartHost *x)
{
    host = x;
    if (rangemode || !host) return;
    connect(host, &ChartHost::linkChanged, this, &UserChart::relink);
    connect(chart, &GenericChart::linked, this, [this](const ChartEngine::ChartScene::Linked &what) { if (host && !compared_) host->link(this, what); });
    connect(chart, &GenericChart::acted, this, [this](QString action) {
        if (action != "keep" || compared_ || !host || !host->keep(this)) return;
        chart->deselect();
    });
}

void
UserChart::relink()
{
    if (rangemode || !host) return;
    if (!shown()) { unlinked = true; return; }
    unlinked = false;
    const ChartEngine::ChartScene::Linked linked = compared_ ? ChartEngine::ChartScene::Linked() : host->linked(this);
    chart->setLinked(linked);

    // one that has no time in it to show a stretch or an interval on has the curves of it, as if it was a selected interval
    IntervalItem *now = compared_ || chart->timed() ? NULL : host->pointedAt();
    if (!now && linked.stretch && ride && !chart->timed()) now = asInterval(*linked.stretch);
    if (now == pointed) return;
    pointed = now;
    chart->setOver(now ? curvesOf(now) : QList<GenericSeriesInfo>());
}

// Its metrics are only worked out if a program asks for one, see intervals() in DataFilter.cpp
IntervalItem *
UserChart::asInterval(const ChartEngine::Range &stretch)
{
    if (selection && selection->rideItem() == ride && selection->start == stretch.from && selection->stop == stretch.to) return selection.get();
    std::unique_ptr<IntervalItem> made = std::make_unique<IntervalItem>(ride, tr("Selection"), stretch.from, stretch.to, 0, 0, 0, QColor(1,1,1,1), false, RideFileInterval::USER);
    made->metrics().clear();
    made->stretch = true; // see stretchMetric()
    traced.remove(selection.get());
    selection = std::move(made); // the one before is there until now, so this is never at the same place
    return selection.get();
}

static Specification
ofInterval(IntervalItem *interval, RideItem *ride)
{
    return Specification(interval, ride->ride() ? ride->ride()->recIntSecs() : 1);
}

// what the series that are of the selected intervals have for this one
QList<GenericSeriesInfo>
UserChart::curvesOf(IntervalItem *interval)
{
    if (const auto had = traced.constFind(interval); had != traced.constEnd() && had->start == interval->start && had->stop == interval->stop) return had->curves;
    QList<GenericSeriesInfo> list;
    std::list<FilterSet> filters;
    const QVector<Subject> subjects = this->subjects(filters);
    const int kind = this->kind();
    if (subjects.count() == 1 && subjects[0].ride && !GenericChart::barred(kind) && kind != GC_CHART_PIE && kind != GC_CHART_SCATTER) {
        tracing = interval;
        for (const GenericSeriesInfo &from : std::as_const(seriesinfo)) {
            if (!from.eachinterval && !(from.user1 && static_cast<UserChartData*>(from.user1)->program->choosesIntervals())) continue;
            GenericSeriesInfo series = from;
            series.user1 = NULL;
            compute(series, subjects[0], from.eachinterval ? ofInterval(interval, subjects[0].ride) : Specification());
            delete static_cast<UserChartData*>(series.user1);
            series.user1 = NULL;
            series.draw = drawnAs(series);
            skipZeros(series);
            if (series.draw != GC_CHART_SCATTER) list << series;
        }
        tracing = NULL;
    }
    matched.clear();
    traced.insert(interval, Traced { interval->start, interval->stop, list });
    return list;
}

void
UserChart::configChanged(qint32)
{
    setUpdatesEnabled(false);

    // tinted palette for headings etc
    QPalette palette;
    palette.setBrush(QPalette::Window, RGBColor(chartinfo.bgcolor));
    palette.setColor(QPalette::WindowText, GColor(CPLOTMARKER));
    palette.setColor(QPalette::Text, GColor(CPLOTMARKER));
    palette.setColor(QPalette::Base, RGBColor(chartinfo.bgcolor) /*GCColor::alternateColor(bgcolor)*/);
    setPalette(palette);

    setAutoFillBackground(true);

    // the units may have changed
    settingsTool_->relabel();
    settingsTool_->refreshSeriesTab();

    // redraw
    chartConfigChanged();

    setUpdatesEnabled(true);
}

void
UserChart::setTile(ChartEngine::ChartGroup *group, std::function<bool()> seen)
{
    this->seen = seen;
    chart->setTile(group, seen);
    settingsTool_->setTiled();
}

void
UserChart::chartConfigChanged()
{
    emit userChartConfigChanged();

    if (!ride && !comparing()) return;

    stale = true;

    if (rangemode) setDateRange(context->currentDateRange());
    else  setRide(ride);
}

//
// Ride selected
//
void
UserChart::setRide(const RideItem *item)
{
    // not being shown so just ignore
    if (!shown()) { stale=missed=true; return; }

    // what is compared stays the same whichever is selected
    if (comparing()) {
        if (stale || !compared_) refresh();
        return;
    }

    // make sure its not NULL etc
    if (item == NULL || const_cast<RideItem*>(item)->ride() == NULL) {
        if (compared_) { ride = last = NULL; refresh(); } // nothing to show in its place
        return;
    }

    // have we already seen it?
    if (last == item && !stale) return;

    // for when there is something to plot
    ride = item;

    // do we have any series to plot?!
    if (seriesinfo.count() == 0) return;

    last = item;
    stale = false;

    //dr=DateRange(); // always set to no range

    refresh();
 }

 void
 UserChart::setDateRange(DateRange d)
 {
    if (!shown()) { missed=true; return; }

    // we don't really need to worry too much
    // about not refreshing as it doesn't get
    // called so often in trends view.
    selected = d;
    if (comparing() && compared_ && !stale) return; // it has dates of its own

    refresh();
 }

bool
UserChart::comparing() const
{
    return host && host->comparing(rangemode);
}

// all that a program can ask of them, as their metrics follow from that
QStringList
UserChart::intervalsNow() const
{
    QStringList all;
    if (RideItem *item = const_cast<RideItem*>(context->currentRideItem()))
        for (const IntervalItem *p : item->intervals())
            all << QString("%1 %2 %3 %4 %5 %6 %7 %8").arg(quintptr(p)).arg(p->start, 0, 'g', 17).arg(p->stop, 0, 'g', 17).arg(p->selected).arg(p->test).arg(int(p->type)).arg(p->color.name(), p->name);
    return all;
}

void
UserChart::intervalRefresh()
{
    // refresh on intervals change is user configurable
    if (!rangemode && chartinfo.intervalrefresh && context->currentRideItem() && !comparing()) {

        // are there any intervals selected?
        int ints = 0;
        foreach (IntervalItem*p, const_cast<RideItem*>(context->currentRideItem())->intervals()) {
            if (p != NULL && p->selected == true) ints++;
        }

        // if the number of intervals is selected is 0 and
        // when we last refreshed it was also 0 then just ignore
        // this signal (on ride change the ride changed signal
        // will trigger a refresh, lets not duplicate it)
        if ((ints !=0 || intervals !=0) && intervalsNow() != intervalsThen) { // two signals may tell of the same change
            refresh();
        }
    }
}

// What to run the programs for, which are none when nothing is compared or there is no activity. The filters are those that they refer to
QVector<UserChart::Subject>
UserChart::subjects(std::list<FilterSet> &filters)
{
    QVector<Subject> subjects;
    const bool crop = rangemode && shared.grouping();
    if (comparing()) {
        const SubjectSet set = host->subjects(rangemode);
        for (const ChartSubject &s : set.subjects) {
            Subject subject { s.athlete, s.ride, DateRange(), NULL, s.id, s.name, s.color };
            if (rangemode) {
                subject.range = DateRange(s.from, s.to, s.label);
                if (crop) subject.range = cropped(subject.range, s.athlete);
                subject.ride = DataFilter::activityFor(s.athlete, subject.range);
                subject.only = &filters.emplace_back(Specification(s.specification).filterSet());
            }
            subjects << subject;
        }
    } else if (rangemode ? ride != NULL : context->currentRideItem() != NULL)
        subjects << Subject { context, const_cast<RideItem*>(ride), dr, NULL, QString(), QString(), QColor() };

    // the activities the chart itself is limited to, once for all of its series
    if (rangemode && (chartinfo.pagefilter || !SearchFilterBox::isNull(chartinfo.filter)))
        for (Subject &subject : subjects) subject.only = &filters.emplace_back(this->filters(subject.only ? *subject.only : DataFilter::filtersOf(context), subject.context));
    return subjects;
}

void
UserChart::refresh()
{
    if (!shown()) { stale=missed=true; return; }

    // the same for every series
    shared.declared = FormulaParameters::in(chartinfo.parameters);
    shared.values = chartinfo.values;

    // those selected, unless it has dates of its own, which are not the same every day
    if (rangemode) dr = chartinfo.dates.range(selected, QDate::currentDate(), GlobalContext::context()->firstDayOfWeek);

    // those grouped by date have a place for each, whether or not there is anything
    if (rangemode && shared.grouping()) dr = cropped(dr, context);

    // it may have been deleted since the dates were chosen
    if (rangemode) ride = DataFilter::activityFor(context, dr);

    // the rides and filters are only used until the end of this
    std::list<FilterSet> filters;
    const QVector<Subject> subjects = this->subjects(filters);
    if (subjects.isEmpty() && !comparing() && !compared_) return; // or what was compared would still be there
    stale = false;

    // remember how many interval were selected when we refreshed
    intervals = 0;
    if (context->currentRideItem()) {
        foreach (IntervalItem*p, const_cast<RideItem*>(context->currentRideItem())->intervals()) {
            if (p != NULL && p->selected == true) intervals++;
        }
    }
    intervalsThen = intervalsNow();

    // ok, we've run out of excuses, looks like we need to plot
    chart->setBackgroundColor(RGBColor(chartinfo.bgcolor));
    chart->initialiseChart(chartinfo.title, kind(), chartinfo.animate, chartinfo.legendpos, chartinfo.stack, chartinfo.orientation, chartinfo.scale);
    chart->setRows(chartinfo.rows);

    compared_ = comparing();
    chart->setActions(rangemode || compared_ ? QVector<ChartEngine::ChartScene::Action>() : QVector<ChartEngine::ChartScene::Action>{ { "keep", tr("Keep as interval"), Qt::Key_K } });
    zoneLabels.clear();
    if (subjects.count() == 1) draw(subjects[0]);
    else draw(subjects);

    matched.clear();

    // all done
    chart->finaliseChart();

    // it has nothing selected now, and nothing of what others have
    traced.clear();
    pointed = NULL;
    selection.reset();
    if (host && !rangemode) host->link(this, ChartEngine::ChartScene::Linked());
    relink();

    // several are not compared in a table
    const bool numbers = chartinfo.table && !compared_ && !seen;
    if (numbers) fillTable(drawn_);
    table->setVisible(numbers);
    chart->setVisible(!numbers);
}

// As LTM did, no more than a year before the first activity or after the last: all dates are from 50 years ago to 100 from now
DateRange
UserChart::cropped(DateRange range, const Context *of)
{
    const QVector<RideItem*> &rides = of->athlete->rideCache->rides();
    if (rides.isEmpty()) return range;
    const QDate first = rides.first()->dateTime.date(), last = rides.last()->dateTime.date();
    if ((range.to.isValid() && range.to < first) || (range.from.isValid() && range.from > last)) return range; // there is nothing in it
    if (!range.from.isValid() || range.from < first.addDays(-365)) range.from = first;
    if (!range.to.isValid() || range.to > last.addDays(365)) range.to = last;
    return range;
}

FilterSet
UserChart::filters(const FilterSet &from, Context *of) const
{
    FilterSet fs = from;
    if (!SearchFilterBox::isNull(chartinfo.filter)) fs.addFilter(true, SearchFilterBox::matches(of, chartinfo.filter));
    if (chartinfo.pagefilter && perspective_ && perspective_->isFiltered()) fs.addFilter(true, perspective_->filterlist(DateRange(), false, QStringList(), of)); // of all dates, which a PMC needs
    return fs;
}

// Every series, whether or not it leaves out zeros or is hidden
void
UserChart::fillTable(const QList<GenericSeriesInfo> &series)
{
    const QDate epoch(1900,1,1);
    const FormulaParameter *by = rangemode ? shared.grouping() : NULL;
    const QString period = by ? by->allowed(shared.values.value(by->name)).toString() : QString();
    const QList<ChartCurve> kinds = rangemode ? ChartCurve::all(context, periodOf(shared)) : QList<ChartCurve>();
    const auto typeOf = [&](const QString &name) {
        const int at = GenericAxisInfo::findAxis(axisinfo, name);
        return at < 0 ? int(GenericAxisInfo::CONTINUOUS) : int(axisinfo[at].type);
    };

    QList<int> types; // of the x axes there are rows for
    QStringList names;
    QList<ChartTableModel::Series> columns;
    for (const GenericSeriesInfo &s : series) {
        ChartTableModel::Series column;
        column.name = s.who.isEmpty() ? s.name : QString("%1, %2").arg(s.name, s.who);
        column.color = RGBColor(QColor(s.color));
        column.type = typeOf(s.yname);
        if (column.type != GenericAxisInfo::TIME && column.type != GenericAxisInfo::MINUTES) column.unit = s.yname;
        // axes of dates go together, and any other has rows of its own
        const int along = typeOf(s.xname);
        column.along = 0;
        while (column.along < types.count() && !(along == GenericAxisInfo::DATERANGE ? types[column.along] == along : names[column.along] == s.xname)) column.along++;
        if (column.along == types.count()) {
            types << along;
            names << s.xname;
        }
        column.x = s.xseries;
        column.y = s.yseries;
        // as many decimals as its metric has
        const FormulaParameters own { FormulaParameters::in(s.string1), s.values };
        const FormulaParameter *of = ChartNames::subject(own);
        if (of && of->kind == FormulaParameter::Metric && (s.yis.contains(of->name + ".") || ChartCurve::find(kinds, s.string1) == ChartCurve::Metric))
            if (const RideMetric *metric = DataFilter::metricNamed(of->allowed(s.values.value(of->name)).toString())) column.decimals = metric->precision();
        for (int i : GenericChart::extremes(s, s.yseries)) column.marked << i;
        columns << column;
    }

    // The one that is grouped, which has hours when that is by time of day. Its type may be either, so it is that of the first curve that uses it
    int grouped = -1;
    for (int i=0; by && i<series.count() && grouped < 0; i++) if (series[i].string1.contains(by->name)) grouped = columns[i].along;
    if (grouped >= 0 && period == "timeofday") names[grouped] = FormulaParameter::periodName(period);

    const DateRange range = dr;
    table->setColors(RGBColor(chartinfo.bgcolor));
    table->numbers()->set(names.join(" / "), columns, [=](int along, double x, bool file) {
        if (along == grouped && period == "timeofday") return QTime(qBound(0, int(x), 23), 0).toString("hh:mm");
        if (types[along] == GenericAxisInfo::TIME) return time_to_string(x, true);
        if (types[along] != GenericAxisInfo::DATERANGE) return QString::number(x, 'g', 10);
        const QDate day = epoch.addDays(x);
        if (file) return day.toString(Qt::ISODate);
        if (period == "all" && range.from.isValid() && range.to.isValid()) return tr("%1 to %2").arg(range.from.toString(tr("dd MMM yyyy")), range.to.toString(tr("dd MMM yyyy")));
        return day.toString(period == "year" ? "yyyy" : period == "month" ? tr("MMM yyyy") : tr("dd MMM yyyy"));
    }, period == "day" ? grouped : -1); // there are too many of those
}

// what a program left is not for the next one
static void
forget(GenericSeriesInfo &series)
{
    series.xseries = series.yseries = series.moments = series.pointcolors = QVector<double>();
    series.annotations.clear();
    delete static_cast<UserChartData*>(series.user1);
    series.user1 = NULL;
}

QList<QStringList>
UserChart::rows()
{
    if (!compared_) {
        fillTable(drawn_);
        return table->numbers()->rows();
    }

    // what is drawn counts from the start of each, so they are worked out again with their dates
    QList<GenericSeriesInfo> all;
    std::list<FilterSet> filters;
    for (const Subject &subject : subjects(filters)) {
        for (GenericSeriesInfo &series : seriesinfo) forget(series);
        for (GenericSeriesInfo &series : seriesinfo) {
            if (series.eachinterval) continue; // nor is it drawn
            compute(series, subject);
            all << series;
            all.last().user1 = NULL;
            all.last().who = subject.name;
        }
    }
    matched.clear();
    fillTable(all);
    return table->numbers()->rows();
}

// as LTM did, for a curve that is grouped by an option of the chart
void
UserChart::showActivities(QString name, int, double x)
{
    const FormulaParameter *by = shared.grouping();
    if (!by || compared_ || seen) return;
    const QString period = by->allowed(shared.values.value(by->name)).toString();
    const Periods::Kind kind = FormulaParameter::period(period);

    const auto clicked = std::find_if(seriesinfo.constBegin(), seriesinfo.constEnd(), [&](const GenericSeriesInfo &s) { return s.name == name; });
    if (clicked == seriesinfo.constEnd()) return;
    if (GenericChart::barred(this->kind())) { // which has the places of the bars
        const QVector<double> all = places(clicked->xname);
        if (x < 0 || x >= all.count()) return;
        x = all[int(x)];
    }

    LTMSettings settings;
    settings.groupBy = LTMConvert::groupBy(period);
    settings.start = QDateTime(dr.from, QTime(0,0,0));
    settings.end = QDateTime(dr.to, QTime(0,0,0));
    settings.specification.setDateRange(dr);
    settings.specification.setFilterSet(filters(DataFilter::filtersOf(context), context));

    // the columns are the curves that an activity has a value for
    const QList<ChartCurve> kinds = ChartCurve::all(context, by->name);
    for (const GenericSeriesInfo &s : std::as_const(seriesinfo)) {
        const FormulaParameters own { FormulaParameters::in(s.string1), s.values };
        const auto value = [&](const QString &of) { const FormulaParameter *p = own.find(of); return p ? p->allowed(s.values.value(of)) : QVariant(); };
        MetricDetail m;
        m.type = METRIC_FORMULA;
        m.uname = s.name;
        const int is = ChartCurve::find(kinds, s.string1);
        if (is == ChartCurve::Metric) {
            const RideMetric *metric = DataFilter::metricNamed(value("$metric").toString());
            if (metric) { m.type = METRIC_DB; m.symbol = metric->symbol(); }
        } else if (is == ChartCurve::Best) {
            m.type = METRIC_BEST;
            m.series = DataFilter::bestSeries(value("$series").toString());
            m.duration = value("$duration").toDouble();
            m.duration_units = value("$per").toDouble();
            m.bestSymbol = QString(s.name).replace(" ", "_");
        }
        settings.metrics << m;
    }
    QDate from = QDate(1900,1,1).addDays(x), to = dr.to;
    const QTime hour(kind == Periods::TimeOfDay ? qBound(0, int(x), 23) : 0, 0);
    Specification those = settings.specification; // the bests of the others are not looked for
    if (kind != Periods::All && kind != Periods::TimeOfDay) {
        to = Periods::groupStart(kind, Periods::group(kind, from) + 1).addDays(-1);
        those.setDateRange(DateRange(qMax(from, dr.from), qMin(to, dr.to)));
    }
    QList<RideBest> bests = RideFileCache::getAllBestsFor(context, settings.metrics, those);
    settings.bests = &bests;
    popup.popup(context)->setData(settings, from, to, hour);
    popup.show();
}

// those that pass the filter of a series, which several may have
const QStringList &
UserChart::matching(Context *athlete, const QString &filter)
{
    const auto key = qMakePair(athlete, filter);
    auto known = matched.find(key);
    if (known == matched.end()) known = matched.insert(key, SearchFilterBox::matches(athlete, filter));
    return *known;
}

static Periods::Kind
periodOf(int groupby)
{
    switch (groupby) {
    case GenericAxisInfo::WEEK: return Periods::Week;
    case GenericAxisInfo::MONTH: return Periods::Month;
    case GenericAxisInfo::YEAR: return Periods::Year;
    default: return Periods::Day;
    }
}

// The day of the last activity up to the end of a range, or 1900 when there is none. A period after it that has 0 is one that
// nothing is in yet, or no longer
static QDate
lastDay(const Context *of, const DateRange &range)
{
    const QVector<RideItem*> &rides = of->athlete->rideCache->rides();
    for (int i=rides.count()-1; i>=0; i--) {
        const QDate date = rides[i]->dateTime.date();
        if (!rides[i]->planned && (!range.to.isValid() || date <= range.to)) return date;
    }
    return QDate(1900,1,1);
}

// Has it a time axis, and a value for each sample of the ride? A program that means something else by the same numbers,
// as one of durations does, says so by having a moments { } with nothing in it
bool
UserChart::isTime(const GenericSeriesInfo &series, RideItem *item) const
{
    const int ax = GenericAxisInfo::findAxis(axisinfo, series.xname);
    if (ax == -1 || axisinfo[ax].type != GenericAxisInfo::TIME || series.xseries.isEmpty()) return false; // before it is opened
    const RideFile *ride = item ? item->ride() : NULL;
    if (!ride || ride->dataPoints().isEmpty() || ride->dataPoints().count() != series.xseries.count()) return false;
    const auto &points = ride->dataPoints();
    for (int i=0; i<points.count(); i++) if (points[i]->secs != series.xseries[i]) return false;
    return true;
}

// run the program of a series for a ride or dates, and prepare what it returns
void
UserChart::compute(GenericSeriesInfo &series, const Subject &subject, const Specification &spec)
{
    // clear old annotations for this series
    series.annotations.clear();

    // re-create program (may be edited)
    if (series.user1 != NULL) delete static_cast<UserChartData*>(series.user1);
    series.user1 = new UserChartData(subject.context, this, series.string1, rangemode, shared, series.values);
    connect(static_cast<UserChartData*>(series.user1)->program, SIGNAL(annotate(GenericAnnotationInfo&)), this, SLOT(annotate(GenericAnnotationInfo&)));

    // cast so we can work with it
    UserChartData *ucd = static_cast<UserChartData*>(series.user1);
    // NOTE: specification is blank so doesn't honor perspective or filters, use activity {} in program for that (!!)
    if (subject.only) ucd->rt->only = *subject.only;
    if (rangemode && !SearchFilterBox::isNull(series.filter)) {
        if (!ucd->rt->only) ucd->rt->only = DataFilter::filtersOf(subject.context);
        ucd->rt->only->addFilter(true, matching(subject.context, series.filter));
    }
    if (compared_) ucd->rt->zoneLabels = &zoneLabels;
    ucd->rt->comparing = compared_;
    ucd->rt->pointed = tracing;
    if (rangemode && !chartinfo.pagefilter && ucd->factivity && perspective_ && perspective_->isFiltered())
        ucd->page = FilterSet(true, perspective_->filterlist(subject.range, false, QStringList(), subject.context));
    ucd->compute(subject.ride, spec, subject.range);
    series.xseries = ucd->x.asNumeric();
    series.yseries = ucd->y.asNumeric();
    series.fseries = ucd->f.asString();
    series.moments = ucd->moments.asNumeric();
    series.durations = rangemode || (ucd->fmoments && series.moments.isEmpty() && !series.xseries.isEmpty()); // nothing goes by along those of many activities
    if (!rangemode && !ucd->fmoments && isTime(series, subject.ride)) series.moments = series.xseries;
    series.texts.clear();
    if (const int n = qMin(series.xseries.count(), series.yseries.count()); n && ucd->ftexts && !ucd->texts.isNumber && ucd->texts.asString().count() % n == 0) {
        const QVector<QString> &said = ucd->texts.asString();
        for (int i=0; i<n && !said.isEmpty(); i++) {
            QStringList all;
            for (int k=i; k<said.count(); k+=n) if (!said[k].isEmpty()) all << said[k];
            series.texts << all.join('\n'); // each on a line of its own, where there is room
        }
    }
    series.tinted = ucd->fz != NULL;
    series.pointcolors = ucd->z.isVector() && ucd->z.isNumber ? ucd->z.asNumeric() : QVector<double>();

    // lookup axis info to get groupby or smoothing
    // we need to preprocess data as axis management
    // resolves for the series data
    //
    // this means group and smooth applies to user data
    // charts but not R and Python where it will need
    // to be managed within the script by the user
    int ay=GenericAxisInfo::findAxis(axisinfo, series.yname);
    int ax=GenericAxisInfo::findAxis(axisinfo, series.xname);

    // TIME smoothing (applies to y axis)
    double xsmooth=0, ysmooth=0;
    if (ax != -1 && axisinfo[ax].smooth != 0 && axisinfo[ax].type == GenericAxisInfo::TIME) ysmooth=axisinfo[ax].smooth;
    if (ay != -1 && axisinfo[ay].smooth != 0 && axisinfo[ay].type == GenericAxisInfo::TIME) xsmooth=axisinfo[ay].smooth;

    // lets pre-process the data- and might as well use sampling if losing resolution- some performance benefits here
    const auto sampleLabels = [&]() {
        for (GenericAnnotationInfo &note : series.annotations) {
            if (note.type != GenericAnnotationInfo::Points) continue;
            QStringList some;
            for (int i=0; i<note.labels.count(); i+=3) some << note.labels[i];
            note.labels = some;
        }
    };
    if (xsmooth >= 2) {
        sampleLabels();
        series.xseries = Utils::smooth_sma(series.xseries, GC_SMOOTH_CENTERED, xsmooth, 3);
        series.moments = Utils::sample(series.moments, 3);
        series.yseries = Utils::sample(series.yseries, 3);
    }
    if (ysmooth >= 2) {
        sampleLabels();
        series.yseries = Utils::smooth_sma(series.yseries, GC_SMOOTH_CENTERED, ysmooth, 3);
        series.moments = Utils::sample(series.moments, 3);
        series.xseries = Utils::sample(series.xseries, 3);
    }

    // DATE groupby (applies to date axis)
    int xgroupby=0, ygroupby=0;
    if (ax != -1 && axisinfo[ax].groupby != 0 && axisinfo[ax].type == GenericAxisInfo::DATERANGE) xgroupby=axisinfo[ax].groupby;
    if (ay != -1 && axisinfo[ay].groupby != 0 && axisinfo[ay].type == GenericAxisInfo::DATERANGE) ygroupby=axisinfo[ay].groupby;


    // byDate uses pass by reference and will update what is passed
    // we update the ucd result as its used elsewhere
    if (xgroupby > 0) Trend::byDate(periodOf(xgroupby), series.aggregateby, series.xseries, series.yseries, GenericChart::barred(kind()));
    if (ygroupby > 0) Trend::byDate(periodOf(ygroupby), series.aggregateby, series.yseries, series.xseries, GenericChart::barred(kind()));

    // this is a bit of a hack, but later processing references ucd->x and y, so we
    // update them since they have been smoothed/aggregated.
    if (xsmooth >= 2 || ysmooth >= 2 || ygroupby > 0 || xgroupby > 0) {
        ucd->x.asNumeric() = series.xseries;
        ucd->y.asNumeric() = series.yseries;
        series.texts.clear(); // they were of other samples
    }

    // pie charts need labels
    if (chartinfo.type == GC_CHART_PIE) {
        series.labels.clear();
        foreach (GenericAxisInfo axis, axisinfo) {
            if (series.xname == axis.name) {
                // DATERANGE values are days from 01-01-1900
                QDateTime earliest(QDate(1900,01,01), QTime(0,0,0), QTimeZone::LocalTime);
                switch (axis.type) {
                    case GenericAxisInfo::TIME:
                        for(int i=0; i<ucd->x.asNumeric().count(); i++) series.labels << time_to_string(ucd->x.asNumeric()[i], true);
                        break;
                    case GenericAxisInfo::DATERANGE:
                        for(int i=0; i<ucd->x.asNumeric().count(); i++) series.labels << earliest.addDays(ucd->x.asNumeric()[i]).toString("dd MMM yy");
                        break;
                    default:
                        for(int i=0; i<ucd->x.asString().count(); i++) series.labels << ucd->x.asString()[i];
                        break;
                }
                break;
            }
        }
        series.colors.clear();
        for(int i=0; i<series.labels.count(); i++) {
            const double own = series.pointcolors.value(i, -1); // less than 0 if it has none
            if (own >= 0) {
                series.colors << QColor(QRgb(own)).name();
                continue;
            }
            series.colors << sliceColor(series, i, series.labels.count());
        }
    }
}

// each slice of a pie, from the colour of the series to that of text
QString
UserChart::sliceColor(const GenericSeriesInfo &series, int i, int count) const
{
    const QColor low = RGBColor(QColor(series.color)), high = GCColor::invertColor(RGBColor(chartinfo.bgcolor));
    const double part = i / double(count);
    return QColor(low.red() + (high.red()-low.red()) * part, low.green() + (high.green()-low.green()) * part, low.blue() + (high.blue()-low.blue()) * part).name();
}

// Each value of a series goes to a place along the axis, of which there are so many. What none goes to is empty: nothing
// is not the same as zero, unless it is a part of something
void
UserChart::place(GenericSeriesInfo &series, const QVector<int> &at, int count, bool part)
{
    QVector<double> y(count, part ? 0.0 : std::numeric_limits<double>::quiet_NaN());
    QVector<QString> from(series.fseries.isEmpty() ? 0 : count);
    for (int i=0; i<at.count(); i++) {
        y[at[i]] = series.yseries[i];
        if (i < series.fseries.count()) from[at[i]] = series.fseries[i];
    }
    series.yseries = y;
    series.fseries = from;
}

// how the dates of a series are grouped: as its axis says, or by the program itself
int
UserChart::grouped(const GenericSeriesInfo &series, int groupby)
{
    if (groupby != GenericAxisInfo::NONE) return groupby;
    const QVector<double> dates = static_cast<UserChartData*>(series.user1)->x.asNumeric();
    if (dates.count() < 2) return groupby;
    const auto all = [&](auto is) { return std::all_of(dates.constBegin(), dates.constEnd(), [&](double x) { return is(QDate(1900,1,1).addDays(x)); }); };
    if (all([](const QDate &day) { return day.dayOfYear() == 1; })) return GenericAxisInfo::YEAR;
    return all([](const QDate &day) { return day.day() == 1; }) ? int(GenericAxisInfo::MONTH) : groupby;
}

// names for the x values of a series, along the axis of a bar chart
QStringList
UserChart::categories(const GenericSeriesInfo &series, const GenericAxisInfo &axis) const
{
    QStringList names;

    // DATERANGE values are days from 01-01-1900. Not times, as finding each in the local time zone is slow
    const QDate earliest(1900,01,01);

    UserChartData *ucd = static_cast<UserChartData*>(series.user1);
    switch (axis.type) {
        case GenericAxisInfo::TIME:
            for (double x : ucd->x.asNumeric()) names << time_to_string(x, true);
            break;
        case GenericAxisInfo::DATERANGE: {

                // date labels, date, week #, month name, year
                QString dateformat= "dd MMM yy";
                int ax=GenericAxisInfo::findAxis(axisinfo, series.xname); // lookup axisinfo

                // date format depends on how data was grouped
                switch(grouped(series, ax != -1 && axisinfo[ax].type == GenericAxisInfo::DATERANGE ? axisinfo[ax].groupby : GenericAxisInfo::NONE)) {
                default:
                case GenericAxisInfo::DAY:
                    dateformat= "dd MMM yy";
                    break;

                case GenericAxisInfo::WEEK:
                    dateformat = "d/M"; // week commencing

                    break;
                case GenericAxisInfo::MONTH:
                    dateformat = "MMM yy";
                    break;

                case GenericAxisInfo::YEAR:
                    dateformat = "yyyy";
                    break;
                }
                // create the labels
                for (double x : ucd->x.asNumeric()) names << earliest.addDays(x).toString(dateformat);
            }
            break;
        default:
            names = QStringList(ucd->x.asString());
            break;
    }
    return names;
}

// When there are lines and bars on a chart they go by the same places along the x axis: those of all the
// series on it, in order, or as they come if they are names. Says what the places of each such axis are called
QHash<QString, QStringList>
UserChart::lineUp(QList<GenericSeriesInfo> &all)
{
    lined.clear();
    QHash<QString, QStringList> named;
    QStringList axes;
    if (!GenericChart::barred(kind())) return named;
    foreach (const GenericSeriesInfo &series, all)
        if (!GenericChart::barred(series.draw) && !axes.contains(series.xname)) axes << series.xname;

    foreach (const QString &name, axes) {
        const int ax = GenericAxisInfo::findAxis(axisinfo, name);
        const GenericAxisInfo axis = ax == -1 ? GenericAxisInfo() : axisinfo[ax];

        typedef QPair<double, int> Place;       // the second to be at the same one goes with the second
        QMap<Place, QString> known;
        QHash<QString, int> order;              // of names
        QVector<QVector<Place>> at(all.count());
        for (int i=0; i<all.count(); i++) {
            if (all[i].xname != name) continue;
            const bool number = static_cast<UserChartData*>(drawn_[i].user1)->x.isNumber;
            QStringList names = categories(drawn_[i], axis);
            if (all[i].yseries.count() < drawn_[i].yseries.count()) { // zeros were left out
                QStringList kept;
                for (int k=0; k<names.count(); k++) if (k >= drawn_[i].yseries.count() || drawn_[i].yseries[k] != 0) kept << names[k];
                names = kept;
            }
            QHash<double, int> times;
            for (int k=0; k<all[i].yseries.count() && k<names.count(); k++) {
                double x = number ? all[i].xseries.value(k) : order.value(names[k], -1);
                if (!number && x < 0) order[names[k]] = x = order.count();
                const Place place(x, times[x]++);
                if (!known.contains(place)) known[place] = names[k];
                at[i] << place;
            }
        }
        named[name] = known.values();
        const QList<Place> places = known.keys();
        QMap<Place, int> number;
        for (int k=0; k<places.count(); k++) {
            number[places[k]] = k;
            lined[name] << places[k].first;
        }

        for (int i=0; i<all.count(); i++) {
            GenericSeriesInfo &series = all[i];
            if (series.xname != name) continue;
            QVector<int> here;
            for (const Place &place : at[i]) here << number[place];
            if (GenericChart::barred(series.draw)) place(series, here, places.count(), kind() != GC_CHART_BAR);
            else series.xseries = QVector<double>(here.cbegin(), here.cend());
        }
    }
    return named;
}

// a line goes from one to the next there is, where bars leave a gap
void
UserChart::skipZeros(GenericSeriesInfo &series)
{
    if (!series.skipzeros || GenericChart::barred(series.draw)) return;
    int n = 0;
    for (int i=0; i<series.yseries.count() && i<series.xseries.count(); i++) {
        if (series.yseries[i] == 0) {
            if (!series.gaps) continue;
            series.yseries[i] = std::numeric_limits<double>::quiet_NaN();
        }
        series.xseries[n] = series.xseries[i];
        if (i < series.pointcolors.count()) series.pointcolors[n] = series.pointcolors[i];
        if (i < series.moments.count()) series.moments[n] = series.moments[i];
        if (i < series.texts.count()) series.texts[n] = series.texts[i];
        for (GenericAnnotationInfo &note : series.annotations) if (note.type == GenericAnnotationInfo::Points && i < note.labels.count()) note.labels[n] = note.labels[i];
        if (i < series.fseries.count()) series.fseries[n] = series.fseries[i];
        series.yseries[n++] = series.yseries[i];
    }
    series.xseries.resize(n);
    series.yseries.resize(n);
    if (series.fseries.count() > n) series.fseries.resize(n);
    if (series.texts.count() > n) series.texts.resize(n);
    if (series.pointcolors.count() > n) series.pointcolors.resize(n);
    if (series.moments.count() > n) series.moments.resize(n);
    for (GenericAnnotationInfo &note : series.annotations) if (note.type == GenericAnnotationInfo::Points && note.labels.count() > n) note.labels.resize(n);
}

// how a series is drawn, which it may say itself unless the chart is a pie
int
UserChart::drawnAs(const GenericSeriesInfo &series) const
{
    if (series.draw == 0 || chartinfo.type == GC_CHART_PIE) return chartinfo.type;
    return series.draw == GC_CHART_BAR && GenericChart::barred(chartinfo.type) ? chartinfo.type : series.draw; // stacked, or not
}

// the type of the chart once each series has had its say
int
UserChart::kind() const
{
    if (chartinfo.type == GC_CHART_PIE || seriesinfo.isEmpty()) return chartinfo.type;
    bool any = false;
    foreach (const GenericSeriesInfo &series, seriesinfo) any |= GenericChart::barred(drawnAs(series));
    return any == GenericChart::barred(chartinfo.type) ? chartinfo.type : any ? GC_CHART_BAR : GC_CHART_LINE;
}

// where seasons start, the events in them, and today
QVector<double>
UserChart::places(const QString &xname) const
{
    return lined.contains(xname) ? lined.value(xname) : places(seriesinfo, xname);
}

QVector<double>
UserChart::places(const QList<GenericSeriesInfo> &series, const QString &xname)
{
    QVector<double> all;
    for (const GenericSeriesInfo &s : series) if (s.xname == xname) std::copy_if(s.xseries.constBegin(), s.xseries.constEnd(), std::back_inserter(all), [](double x) { return std::isfinite(x); });
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return all;
}

int
UserChart::before(const QVector<double> &places, const QDate &date)
{
    return std::upper_bound(places.constBegin(), places.constEnd(), double(QDate(1900,1,1).daysTo(date))) - places.constBegin() - 1;
}

void
UserChart::addLines(const DateRange &range, bool bars)
{
    if (!chartinfo.events && !chartinfo.today) return;
    const QDate epoch(1900,1,1), today = QDate::currentDate();
    for (const GenericAxisInfo &axis : std::as_const(axisinfo)) {
        if (axis.orientation != Qt::Horizontal || axis.type != GenericAxisInfo::DATERANGE) continue;

        // bars have a place for each period, which starts on one of these
        const QVector<double> starts = places(axis.name);
        if (starts.isEmpty()) return;
        const auto add = [&](const QDate &date, const QString &text, Qt::PenStyle style, const QColor &color) {
            if (!date.isValid() || (range.from.isValid() && date < range.from) || (range.to.isValid() && date > range.to)) return;
            const double at = bars ? before(starts, date) : epoch.daysTo(date);
            if (at >= 0) chart->addLine({ axis.name, at, text, style, color });
        };
        if (chartinfo.events) for (const Season &season : std::as_const(context->athlete->seasons->seasons)) {
            if (season.getType() != Season::temporary && season.getName() != range.name) add(season.getStart(), season.getName(), Qt::DashLine, QColor());
            for (const SeasonEvent &event : season.events) add(event.date, event.name, Qt::SolidLine, Qt::red);
        }
        // when there is something after it
        if (chartinfo.today && (!range.to.isValid() ? starts.last() : epoch.daysTo(range.to)) > epoch.daysTo(today)) add(today, tr("Today"), Qt::DotLine, Qt::red);
        return;
    }
}

// The power zones, each from when they start until there are others. The names are those of the middle of what is shown
void
UserChart::addZones(const DateRange &range, bool bars)
{
    const Zones *zones = context->athlete->zones("Bike");
    if (!chartinfo.zones || !zones || !zones->getRangeSize()) return;
    const QDate epoch(1900,1,1);
    for (const GenericSeriesInfo &s : std::as_const(seriesinfo)) {
        const int x = GenericAxisInfo::findAxis(axisinfo, s.xname);
        if (x < 0 || axisinfo[x].type != GenericAxisInfo::DATERANGE || s.xseries.isEmpty()) continue;
        if (s.yname != "watts" && s.yname != RideFile::unitName(RideFile::watts, NULL)) continue;

        // on the first day of the period that they start in
        const QVector<double> starts = places(s.xname);
        const auto at = [&](const QDate &date) {
            const int i = date.isValid() ? before(starts, date) : -1;
            if (i < 0) return -std::numeric_limits<double>::infinity();
            return bars ? double(i) : starts[i];
        };
        const auto low = [](const QList<int> &lows, int z) { return z < lows.count() ? double(lows[z]) : std::numeric_limits<double>::infinity(); };
        const double last = std::numeric_limits<double>::infinity();
        for (int i=0; i<zones->getRangeSize(); i++) {
            const QList<int> lows = zones->getZoneLows(i);
            const double from = at(zones->getStartDate(i)), to = i+1 < zones->getRangeSize() ? at(zones->getStartDate(i+1)) : last;
            if (from == to) continue;
            for (int z=0; z<lows.count(); z++) {
                chart->addBand({ s.yname, low(lows, z), low(lows, z+1), s.xname, from, to, zoneShade(z, lows.count()), QString() });
            }
        }
        const int middle = zones->whichRange(range.from.addDays(range.from.daysTo(range.to) / 2));
        if (middle < 0) return;
        const QList<int> lows = zones->getZoneLows(middle);
        const QList<QString> names = zones->getZoneNames(middle);
        for (int z=0; z<lows.count() && z<names.count(); z++) {
            QColor color = zoneColor(z, lows.count());
            color.setAlpha(64);
            chart->addBand({ s.yname, low(lows, z), low(lows, z+1), s.xname, -last, last, color, names[z] });
        }
        return;
    }
}

// one ride, or one range of dates
void
UserChart::draw(const Subject &subject)
{
    // now generate the series data
    QList<GenericSeriesInfo> all;
    drawn_.clear();
    qDeleteAll(kept);
    kept.clear();
    for (int ii=0; ii<seriesinfo.count(); ii++) {

        // get a reference to it as we update it
        GenericSeriesInfo &series = seriesinfo[ii];
        const auto add = [&](const QString &name, const QString &color) {
            GenericSeriesInfo add = series;
            add.name = name;
            add.color = color;
            drawn_ << add;
            add.user1 = NULL;
            add.size = int(series.size);
            add.draw = drawnAs(series);
            skipZeros(add);
            all << add;
        };
        if (!series.eachinterval) {
            compute(series, subject);
            add(series.name, series.color);
            continue;
        }

        // each has a color of its own, by its place among them all, and one with the name of another says so
        // and curve() has the last of them, or nothing
        forget(series);
        if (rangemode || !subject.ride) continue;
        const QList<IntervalItem*> intervals = subject.ride->intervals();
        QStringList names;
        for (const GenericSeriesInfo &one : std::as_const(seriesinfo)) names << one.name;
        for (int i=0; i<intervals.count(); i++) {
            if (!intervals[i] || !intervals[i]->selected) continue;
            if (series.user1) kept << static_cast<UserChartData*>(series.user1); // of the one before
            series.user1 = NULL;
            compute(series, subject, ofInterval(intervals[i], subject.ride));
            names << Utils::nameApart(intervals[i]->name, [&](const QString &name) { return names.contains(name); });
            add(names.last(), QColor::fromHsv(i * qMax(qsizetype(1), 255 / intervals.count()) % 360, 255, 255).name());
        }
    }

    // data now generated so can add curves
    const QHash<QString, QStringList> named = lineUp(all);
    if (rangemode) {
        addLines(subject.range, GenericChart::barred(kind()));
        addZones(subject.range, GenericChart::barred(kind()));
    }
    if (rangemode) {
        const QDate day = lastDay(subject.context, subject.range);
        for (GenericSeriesInfo &series : all) {
            const int ax = GenericAxisInfo::findAxis(axisinfo, series.xname);
            if (ax == -1 || axisinfo[ax].type != GenericAxisInfo::DATERANGE) continue;
            series.until = GenericChart::barred(kind()) ? before(lined.contains(series.xname) ? lined.value(series.xname) : series.xseries, day) : QDate(1900,1,1).daysTo(day);
        }
    }
    foreach (const GenericSeriesInfo &series, all) chart->addCurve(series);

    foreach (GenericAxisInfo axis, axisinfo) {

        double min=-1,max=-1;
        if (axis.fixed) {
            min = axis.min();
            max = axis.max() > min ? axis.max() : -1; // or it fits the data
        } else if (rangemode && axis.type == GenericAxisInfo::DATERANGE && axis.orientation == Qt::Horizontal) {
            // leaving out zeros does not leave out their dates
            for (const GenericSeriesInfo &series : std::as_const(seriesinfo)) {
                if (series.xname != axis.name || !series.skipzeros || series.xseries.isEmpty()) continue;
                const auto [low, high] = std::minmax_element(series.xseries.constBegin(), series.xseries.constEnd());
                if (*low == *high) continue;
                min = min == -1 ? *low : qMin(min, *low);
                max = qMax(max, *high);
            }
        }

        // force plot marker color for x-axis, helps to refresh after
        // config has changed. might be a better way to handle this but
        // it works for now.
        if (axis.orientation == Qt::Horizontal || axis.plain) axis.labelcolor = axis.axiscolor = GColor(CPLOTMARKER);

        ChartEngine::AxisSpec::Dated dated = ChartEngine::AxisSpec::Undated; // before it is names
        if (axis.type == GenericAxisInfo::DATERANGE) {
            const auto first = std::find_if(seriesinfo.constBegin(), seriesinfo.constEnd(), [&](const GenericSeriesInfo &s) { return s.xname == axis.name && s.user1; });
            const int groupby = first == seriesinfo.constEnd() ? axis.groupby : grouped(*first, axis.groupby);
            dated = groupby == GenericAxisInfo::NONE || groupby == GenericAxisInfo::DAY ? ChartEngine::AxisSpec::Days : ChartEngine::AxisSpec::Periods;
        }

        // on a user chart the series sets the categories for a bar chart
        // find the first series for this axis and set the categories
        // to the x series values.
        if ((GenericChart::barred(kind())) && axis.orientation == Qt::Horizontal) {
            // find the first series for axis.name
            foreach(GenericSeriesInfo s, seriesinfo) {
                if (s.xname == axis.name && s.user1) {

                    axis.categories = named.contains(axis.name) ? named[axis.name] : categories(s, axis);
                    axis.type =  GenericAxisInfo::CATEGORY;
                    break;
                }
            }
        }

        // we do NOT set align, this is managed in generic plot on our behalf
        chart->configureAxis(axis.name, axis.visible, -1, min, max, axis.type,
                             axis.labelcolor.name(), axis.axiscolor.name(), axis.log, axis.categories);
        chart->setAxisZero(axis.zero);
        chart->setAxisDated(dated);
    }
}

// Several, from the compare pane. Every program is run for each of them, and what they return
// is lined up: dates count from the start of each range, and bars with the same name go together
void
UserChart::draw(const QVector<Subject> &subjects)
{
    const int kind = this->kind();
    const bool bars = GenericChart::barred(kind);
    const bool pie = chartinfo.type == GC_CHART_PIE;
    const QDate epoch(1900,1,1);

    // is this axis of dates, and how are they grouped?
    auto dated = [&](const QString &name) {
        const int ax = GenericAxisInfo::findAxis(axisinfo, name);
        return rangemode && ax != -1 && axisinfo[ax].type == GenericAxisInfo::DATERANGE;
    };
    auto grouping = [&](const QString &name) { return static_cast<int>(axisinfo[GenericAxisInfo::findAxis(axisinfo, name)].groupby); };

    QHash<QString, QString> marked; // the slices with a color of their own, as the first subject that has any gives them
    // A program may refer to curves before it, so it is one subject at a time
    QList<GenericSeriesInfo> all;
    QList<int> which; // of the series each is, as there may be some that are not compared
    QSet<int> used; // a series that has nothing for any of them is left out
    foreach (const Subject &subject, subjects) {
        for (GenericSeriesInfo &series : seriesinfo) forget(series);
        const int first = all.count();
        for (int i=0; i<seriesinfo.count(); i++) {
            if (seriesinfo[i].eachinterval) continue; // it is not of what is compared
            compute(seriesinfo[i], subject);

            GenericSeriesInfo series = seriesinfo[i];
            series.who = subject.name;
            if (!series.yseries.isEmpty() || !series.annotations.isEmpty()) used << i;
            series.user1 = NULL;
            series.subject = subject.id;
            series.draw = drawnAs(series);
            skipZeros(series);
            if (!pie && kind != GC_CHART_STACK && kind != GC_CHART_PERCENT) series.color = subject.color.name();
            const QVector<double> own = series.pointcolors;
            series.pointcolors.clear(); // they are the color of whose they are
            if (subject.context != context) series.fseries.clear(); // can't go to a ride of someone else
            if (bars) {
                const int ax = GenericAxisInfo::findAxis(axisinfo, series.xname);
                series.labels = categories(seriesinfo[i], ax == -1 ? GenericAxisInfo() : axisinfo[ax]);
            }
            if (pie && marked.isEmpty()) for (int k=0; k<own.count() && k<series.labels.count(); k++) if (own[k] >= 0) marked.insert(series.labels[k], QColor(QRgb(own[k])).name());
            which << i;
            all << series;
        }
        if (pie) continue;

        // From the start of the range. One that starts long before there is anything to show, as that for
        // all dates does, is counted from the first there is
        double earliest = 0;
        bool any = false;
        for (int i=first; i<all.count(); i++) {
            if (!dated(all[i].xname) || all[i].xseries.isEmpty()) continue;
            const double least = *std::min_element(all[i].xseries.constBegin(), all[i].xseries.constEnd());
            earliest = any ? qMin(earliest, least) : least;
            any = true;
        }
        QDate start = subject.range.from;
        if (any && (!start.isValid() || epoch.daysTo(start) < earliest - 366)) start = epoch.addDays(earliest);

        const QDate day = lastDay(subject.context, subject.range);
        for (int i=first; i<all.count(); i++) {
            GenericSeriesInfo &series = all[i];
            if (!dated(series.xname)) continue;
            if (bars) series.until = before(series.xseries, day); // the place that has comes later
            const int groupby = grouping(series.xname);
            if (bars && groupby == GenericAxisInfo::NONE) continue;
            auto counted = [&](double x) { return double(groupForDate(groupby, epoch.addDays(x)) - groupForDate(groupby, start)); };
            if (!bars) series.until = counted(epoch.daysTo(day));
            series.dates = series.xseries;
            for (double &x : series.xseries) x = counted(x);
            for (GenericAnnotationInfo &note : series.annotations) {
                if (note.type == GenericAnnotationInfo::VLine) note.value = counted(note.value);
                if (note.type == GenericAnnotationInfo::Voronoi) for (double &x : note.vx) x = counted(x);
                if (note.type == GenericAnnotationInfo::VBands) for (double &x : note.starts) x = counted(x);
            }
        }
    }

    // Zones that do not have the same limits for all are called by their name alone. Which is only known now
    for (const DataFilterRuntime::ZoneLabels &zones : std::as_const(zoneLabels)) {
        if (!zones.differ) continue;
        for (GenericSeriesInfo &series : all) for (QString &label : series.labels) {
            const int n = zones.labels.indexOf(label);
            if (n >= 0) label = zones.names[n];
        }
    }

    // the places along each axis of a bar chart, and the slices of a pie
    QMap<QString, QStringList> places;
    QMap<QString, double> totals;
    if (bars || pie) {
        QSet<QString> axes;
        foreach (const GenericSeriesInfo &series, all) axes << series.xname;
        foreach (const QString &axis, axes) {
            const bool dates = !pie && dated(axis);
            const int groupby = dates ? grouping(axis) : 0;

            // Dates go by how long after the start they are, or in the order they come when they are not grouped.
            // All else goes by name, and when one is there twice the second goes with the second
            QVector<QVector<int>> at;
            QStringList &names = places[axis];
            QHash<QString, int> known;
            int least = 0, count = 0;
            foreach (const GenericSeriesInfo &series, all) {
                if (series.xname != axis) continue;
                QVector<int> here;
                QHash<QString, int> times;
                for (int i=0; i<series.yseries.count(); i++) {
                    int place = i;
                    if (dates && groupby != GenericAxisInfo::NONE) place = i < series.xseries.count() ? int(series.xseries[i]) : i;
                    else if (!dates) {
                        const QString name = series.labels.value(i, QString("%1").arg(i)), key = QString("%1 %2").arg(times[name]++).arg(name);
                        if (!known.contains(key)) {
                            known[key] = names.count();
                            names << name;
                        }
                        place = known[key];
                    }
                    least = qMin(least, place);
                    count = qMax(count, place + 1);
                    here << place;
                }
                at << here;
            }
            count -= least; // there may be some from before the start
            if (dates) for (int i=0; i<count; i++) names << QString("%1").arg(i + least + (groupby == GenericAxisInfo::NONE ? 1 : 0)); // the first, or none after the start

            int n = 0;
            for (GenericSeriesInfo &series : all) {
                if (series.xname != axis) continue;
                QVector<int> &here = at[n++];
                for (int &x : here) x -= least;
                if (dates && series.until >= 0) series.until = here.value(int(series.until), count);
                const bool bar = pie || GenericChart::barred(series.draw);
                QStringList labels, colors;
                for (int i=0; i<count; i++) labels << (dates ? QString(" ") : names[i]); // one that is empty is said to be blank
                if (dates) for (int i=0; i<here.count(); i++) labels[here[i]] = series.labels.value(i);
                place(series, here, count, bar && kind != GC_CHART_BAR);
                if (pie) {
                    for (int i=0; i<count; i++) colors << (marked.contains(names[i]) ? marked[names[i]] : sliceColor(series, i, count));
                    series.colors = colors;
                }
                series.labels = labels;
                if (!bar) { // a line goes from one to the next there is
                    const QVector<double> y = series.yseries;
                    const QVector<QString> from = series.fseries;
                    series.xseries.clear();
                    series.yseries.clear();
                    series.fseries.clear();
                    series.dates.clear();
                    for (int i=0; i<count; i++) {
                        if (std::isnan(y[i]) && !series.gaps) continue;
                        series.xseries << i;
                        series.yseries << y[i];
                        if (!from.isEmpty()) series.fseries << from[i];
                    }
                }
            }
        }
    }

    // stacks are only worth comparing on the same scale
    if (kind == GC_CHART_STACK) {
        QMap<QString, QVector<double>> stacks;
        foreach (const GenericSeriesInfo &series, all) {
            if (!GenericChart::barred(series.draw)) continue;
            QVector<double> &sum = stacks[QString("%1/%2/%3").arg(series.subject, series.xname, chartinfo.stack ? series.name : QString())];
            if (sum.count() < series.yseries.count()) sum.resize(series.yseries.count());
            for (int i=0; i<series.yseries.count(); i++) if (series.yseries[i] > 0) sum[i] += series.yseries[i];
        }
        double highest = 0;
        foreach (const QVector<double> &sum, stacks) foreach (double y, sum) highest = qMax(highest, y);
        foreach (const GenericSeriesInfo &series, all) if (GenericChart::barred(series.draw)) totals[series.yname] = highest;
    }

    for (int i=0; i<all.count(); i++) if (used.isEmpty() || used.contains(which[i])) chart->addCurve(all[i]);

    foreach (GenericAxisInfo axis, axisinfo) {

        const bool across = axis.orientation == Qt::Horizontal, dates = across && dated(axis.name);
        double min=-1, max=-1;
        // one end of a year can't be the end of another
        if (axis.fixed && !dates) {
            min = axis.min();
            max = axis.max() > min ? axis.max() : -1; // or it fits the data
        } else if (!across && totals.value(axis.name) > 0) max = totals[axis.name];

        // the colors of the series are not used, so neither are those that go with them
        const QString color = GColor(CPLOTMARKER).name();
        int type = axis.type;
        QStringList names;
        if (bars && across) {
            type = GenericAxisInfo::CATEGORY;
            // where there is a plot for each subject it has its own dates
            if (!dates || kind == GC_CHART_BAR) names = places.value(axis.name);
        } else if (dates) type = GenericAxisInfo::CONTINUOUS;
        chart->configureAxis(axis.name, axis.visible, -1, min, max, type, color, color, axis.log, names);
        chart->setAxisZero(axis.zero);
        chart->setAxisDated(dates ? ChartEngine::AxisSpec::Periods : ChartEngine::AxisSpec::Undated); // how many since the start

        if (dates && !pie && !(bars && axis.groupby == GenericAxisInfo::NONE)) {
            switch (axis.groupby) {
            case GenericAxisInfo::WEEK: chart->setAxisTitle(tr("Weeks")); break;
            case GenericAxisInfo::MONTH: chart->setAxisTitle(tr("Months")); break;
            case GenericAxisInfo::YEAR: chart->setAxisTitle(tr("Years")); break;
            default: chart->setAxisTitle(tr("Days")); break;
            }
        }
    }
}


long
UserChart::groupForDate(int groupby, QDate date)
{
    return Periods::group(periodOf(groupby), date);
}

QDate
UserChart::dateForGroup(int groupby, long group)
{
    return Periods::groupStart(periodOf(groupby), group);
}

void
UserChart::annotate(GenericAnnotationInfo &annotation)
{
    QObject *from = sender();

    for(int i=0; i<seriesinfo.count(); i++) {
        if (seriesinfo[i].user1) {
            UserChartData *ucd = static_cast<UserChartData*>(seriesinfo[i].user1);
            if (ucd->program == from) {
                seriesinfo[i].annotations << annotation;
            }
        }
    }
}

//
// Read amd Write settings from a JSON document
//
static QString
datesToJson(const DateSetting &x)
{
    QJsonObject obj;
    obj["mode"] = x.mode;
    switch (x.mode) {
    case DateSetting::From: obj["start"] = x.start.toString(Qt::ISODate); break;
    case DateSetting::Between: obj["from"] = x.from.toString(Qt::ISODate); obj["to"] = x.to.toString(Qt::ISODate); break;
    case DateSetting::Last: obj["last"] = x.lastN; obj["unit"] = x.lastNX; break;
    case DateSetting::This: obj["period"] = x.thisN; obj["prior"] = x.prevN; break;
    }
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

static DateSetting
datesFromJson(const QJsonObject &obj)
{
    DateSetting x;
    x.mode = obj["mode"].toInt();
    x.start = QDate::fromString(obj["start"].toString(), Qt::ISODate);
    x.from = QDate::fromString(obj["from"].toString(), Qt::ISODate);
    x.to = QDate::fromString(obj["to"].toString(), Qt::ISODate);
    x.lastN = obj["last"].toInt(x.lastN);
    x.lastNX = obj["unit"].toInt();
    x.thisN = obj["period"].toInt();
    x.prevN = obj["prior"].toInt();
    return x;
}

static QString
valuesToJson(const QHash<QString, QVariant> &values)
{
    QJsonObject obj;
    for (auto i = values.begin(); i != values.end(); ++i) {
        if (i.value().typeId() == QMetaType::QString) obj[i.key()] = Utils::jsonprotect2(i.value().toString());
        else obj[i.key()] = i.value().toDouble();
    }
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

static QHash<QString, QVariant>
valuesFromJson(const QJsonObject &obj)
{
    QHash<QString, QVariant> values;
    for (auto i = obj.begin(); i != obj.end(); ++i) {
        if (i.value().isString()) values.insert(i.key(), Utils::jsonunprotect2(i.value().toString()));
        else if (i.value().isDouble()) values.insert(i.key(), i.value().toDouble());
    }
    return values;
}

QString
UserChart::write(const GenericChartInfo &chartinfo, const QList<GenericSeriesInfo> &seriesinfo, const QList<GenericAxisInfo> &axisinfo)
{
    QString returning;

    QTextStream out(&returning);

    out << "{ ";

    // chartinfo
    out << "\"title\": \""       << Utils::jsonprotect2(chartinfo.title) << "\",\n";
    out << "\"description\": \"" << Utils::jsonprotect2(chartinfo.description) << "\",\n";
    out << "\"type\": "          << chartinfo.type << ",\n";
    out << "\"animate\": "       << (chartinfo.animate ? "true" : "false") << ",\n";
    out << "\"intervalrefresh\": "  << (chartinfo.intervalrefresh ? "true" : "false") << ",\n";
    out << "\"legendpos\": "     << chartinfo.legendpos << ",\n";
    out << "\"stack\": "         << (chartinfo.stack ? "true" : "false") << ",\n";
    if (chartinfo.rows) out << "\"rows\": " << chartinfo.rows << ",\n";
    out << "\"orientation\": "   << chartinfo.orientation << ",\n";
    out << "\"bgcolor\": \""       << chartinfo.bgcolor.name() << "\", \n";
    if (chartinfo.kind != "") out << "\"kind\": \"" << chartinfo.kind << "\",\n";
    if (chartinfo.parameters != "") out << "\"parameters\": \"" << Utils::jsonprotect2(chartinfo.parameters) << "\",\n";
    if (chartinfo.values.count()) out << "\"values\": " << valuesToJson(chartinfo.values) << ",\n";
    if (chartinfo.filter != "") out << "\"filter\": \"" << Utils::jsonprotect2(chartinfo.filter) << "\",\n";
    if (chartinfo.pagefilter) out << "\"pagefilter\": true,\n";
    if (chartinfo.preset) out << "\"preset\": true,\n";
    if (chartinfo.events) out << "\"events\": true,\n";
    if (chartinfo.today) out << "\"today\": true,\n";
    if (chartinfo.zones) out << "\"zones\": true,\n";
    if (chartinfo.table) out << "\"table\": true,\n";
    if (chartinfo.dates.mode != DateSetting::Selected) out << "\"dates\": " << datesToJson(chartinfo.dates) << ",\n";
    out << "\"scale\": "         << QString("%1").arg(chartinfo.scale); // note no trailing comma

    // seriesinfos
    if (seriesinfo.count()) out << ",\n\"SERIES\": [\n"; // that trailing comma
    bool first=true;
    foreach(GenericSeriesInfo series, seriesinfo) {

        // commas from last, before next one, not
        // needed for first item of course.
        if (!first) out << ",\n";
        first=false;

        // out as a json object in the "SERIES" array
        out << "{ ";
        out << "\"name\": \""    << Utils::jsonprotect2(series.name) << "\", ";
        out << "\"group\": \""   << Utils::jsonprotect2(series.group) << "\", ";
        out << "\"xname\": \""   << Utils::jsonprotect2(series.xname) << "\", ";
        out << "\"yname\": \""   << Utils::jsonprotect2(series.yname) << "\", ";
        out << "\"program\": \"" << Utils::jsonprotect2(series.string1) << "\", ";
        if (series.values.count()) out << "\"values\": " << valuesToJson(series.values) << ", ";
        if (series.filter != "") out << "\"filter\": \"" << Utils::jsonprotect2(series.filter) << "\", ";
        if (series.nameis != "") out << "\"nameis\": \"" << Utils::jsonprotect2(series.nameis) << "\", ";
        if (series.xis != "") out << "\"xis\": \"" << Utils::jsonprotect2(series.xis) << "\", ";
        if (series.yis != "") out << "\"yis\": \"" << Utils::jsonprotect2(series.yis) << "\", ";
        if (series.colorfollows) out << "\"colorfollows\": true, ";
        if (series.drawfollows) out << "\"drawfollows\": true, ";
        if (series.skipzeros) out << "\"skipzeros\": true, ";
        if (series.gaps) out << "\"gaps\": true, ";
        if (series.shaded) out << "\"shaded\": true, ";
        if (series.smooth) out << "\"smooth\": true, ";
        if (series.base != 0) out << "\"base\": " << series.base << ", ";
        if (series.hidden) out << "\"hidden\": true, ";
        if (series.trendline) out << "\"trendline\": " << series.trendline << ", ";
        if (series.highest) out << "\"highest\": " << series.highest << ", ";
        if (series.lowest) out << "\"lowest\": " << series.lowest << ", ";
        if (series.outliers) out << "\"outliers\": " << series.outliers << ", ";
        if (series.peaks) out << "\"peaks\": true, ";
        if (series.barlabels) out << "\"barlabels\": true, ";
        if (series.eachinterval) out << "\"eachinterval\": true, ";
        if (series.draw) out << "\"draw\": " << series.draw << ", ";
        out << "\"line\": "      << series.line << ", ";
        out << "\"symbol\": "    << series.symbol << ", ";
        out << "\"size\": "      << series.size << ", ";
        out << "\"color\": \""   << series.color << "\", ";
        out << "\"opacity\": "   << series.opacity << ", ";
        out << "\"legend\": "    << (series.legend ? "true" : "false") << ", ";
        out << "\"datalabels\": "    << (series.datalabels ? "true" : "false") << ", ";
        out << "\"aggregate\": " << static_cast<int>(series.aggregateby) << ", ";
        out << "\"fill\": "    << (series.fill ? "true" : "false"); // NOTE: no trailing comma- when adding something new
        out << "}"; // note no trailing comman
    }
    if (seriesinfo.count()) out << " ]\n"; // end of array

    // axesinfos
    if (axisinfo.count()) out << ",\n\"AXES\": [\n"; // that trailing comma
    first=true;
    foreach(GenericAxisInfo axis, axisinfo) {

        // commas from last, before next one, not
        // needed for first item of course.
        if (!first) out << ",\n";
        first=false;

        // out as a json object in the AXES array
        out << "{ ";

        out << "\"name\": \""       << Utils::jsonprotect2(axis.name) << "\", ";
        out << "\"type\": "         << axis.type << ", ";
        out << "\"orientation\": "  << axis.orientation << ", ";
        out << "\"align\": "        << axis.align << ", ";
        out << "\"minx\": "         << axis.minx << ", ";
        out << "\"maxx\": "         << axis.maxx << ", ";
        out << "\"miny\": "         << axis.miny << ", ";
        out << "\"maxy\": "         << axis.maxy << ", ";
        out << "\"smooth\": "       << axis.smooth << ", ";
        out << "\"groupby\": "      << static_cast<int>(axis.groupby) << ", ";
        out << "\"visible\": "      << (axis.visible ? "true" : "false") << ", ";
        out << "\"fixed\": "        << (axis.fixed ? "true" : "false") << ", ";
        if (axis.zero) out << "\"zero\": true, ";
        if (axis.plain) out << "\"plain\": true, ";
        out << "\"log\": "          << (axis.log ? "true" : "false") << ", ";
        out << "\"minorgrid\": "    << (axis.minorgrid ? "true" : "false") << ", ";
        out << "\"majorgrid\": "    << (axis.majorgrid ? "true" : "false") << ", ";
        out << "\"labelcolor\": \"" << axis.labelcolor.name() << "\", ";
        out << "\"axiscolor\": \""  << axis.axiscolor.name() << "\""; // note no trailing comma
        out << "}"; // note not trailing comma
    }
    if (axisinfo.count()) out << " ]\n"; // end of array

    // all done
    out << "}";
    out.flush();

    return returning;
}

void
UserChart::read(const QString &x, GenericChartInfo &chartinfo, QList<GenericSeriesInfo> &seriesinfo, QList<GenericAxisInfo> &axisinfo)
{
    // parse into a JSON
    QJsonDocument doc = QJsonDocument::fromJson(x.toUtf8());
    QJsonObject obj = doc.object();

    // chartinfo
    chartinfo.title = Utils::jsonunprotect2(obj["title"].toString());
    chartinfo.description = Utils::jsonunprotect2(obj["description"].toString());
    chartinfo.type = obj["type"].toInt();
    chartinfo.animate = obj["animate"].toBool();
    chartinfo.legendpos = obj["legendpos"].toInt();
    chartinfo.stack = obj["stack"].toBool();
    chartinfo.rows = qBound(0, obj["rows"].toInt(), 1440); // not there when there are none
    chartinfo.orientation = obj["orientation"].toInt();
    if (obj.contains("bgcolor")) chartinfo.bgcolor = obj["bgcolor"].toString();
    if (obj.contains("scale")) chartinfo.scale = obj["scale"].toDouble();
    else chartinfo.scale = 1.0f;
    if (obj.contains("intervalrefresh")) chartinfo.intervalrefresh = obj["intervalrefresh"].toBool();
    else chartinfo.intervalrefresh = false;

    chartinfo.kind = obj["kind"].toString();
    chartinfo.parameters = Utils::jsonunprotect2(obj["parameters"].toString());
    chartinfo.values = valuesFromJson(obj["values"].toObject());
    chartinfo.dates = datesFromJson(obj["dates"].toObject());
    chartinfo.filter = Utils::jsonunprotect2(obj["filter"].toString());
    chartinfo.pagefilter = obj["pagefilter"].toBool();
    chartinfo.preset = obj["preset"].toBool();
    chartinfo.events = obj["events"].toBool();
    chartinfo.today = obj["today"].toBool();
    chartinfo.zones = obj["zones"].toBool();
    chartinfo.table = obj["table"].toBool();

    // array of series
    seriesinfo.clear();
    for(const QJsonValue &it : obj["SERIES"].toArray()) {

        // should be an array of objects
        QJsonObject series=it.toObject();

        GenericSeriesInfo add;
        add.name = Utils::jsonunprotect2(series["name"].toString());
        add.group = Utils::jsonunprotect2(series["group"].toString());
        add.xname = Utils::jsonunprotect2(series["xname"].toString());
        add.yname = Utils::jsonunprotect2(series["yname"].toString());
        add.string1 = Utils::jsonunprotect2(series["program"].toString());
        add.values = valuesFromJson(series["values"].toObject());
        add.filter = Utils::jsonunprotect2(series["filter"].toString());
        add.draw = series["draw"].toInt();
        add.nameis = Utils::jsonunprotect2(series["nameis"].toString());
        add.xis = Utils::jsonunprotect2(series["xis"].toString());
        add.yis = Utils::jsonunprotect2(series["yis"].toString());
        add.colorfollows = series["colorfollows"].toBool();
        add.drawfollows = series["drawfollows"].toBool();
        add.barlabels = series["barlabels"].toBool();
        add.eachinterval = series["eachinterval"].toBool();
        add.skipzeros = series["skipzeros"].toBool();
        add.gaps = series["gaps"].toBool();
        add.shaded = series["shaded"].toBool();
        add.smooth = series["smooth"].toBool();
        add.base = series["base"].toDouble();
        add.hidden = series["hidden"].toBool();
        add.trendline = series["trendline"].toInt();
        add.highest = qBound(0, series["highest"].toInt(), 100);
        add.lowest = qBound(0, series["lowest"].toInt(), 100);
        add.outliers = qBound(0, series["outliers"].toInt(), 100);
        add.peaks = series["peaks"].toBool();
        add.line = series["line"].toInt();
        add.symbol = series["symbol"].toInt();
        add.size = series["size"].toDouble();
        add.color = series["color"].toString();
        add.opacity = series["opacity"].toDouble();
        if (series.contains("opengl") && add.opacity == 1) add.opacity = 100; // from before that was no longer saved, when OpenGL drew it solid
        add.legend = series["legend"].toBool();
        add.opengl = series["opengl"].toBool();
        if (series.contains("aggregate")) add.aggregateby = static_cast<RideMetric::MetricType>(series["aggregate"].toInt());
        else add.aggregateby = RideMetric::Average;

        // added later, may be null, if so, unset
        if (!series["datalabels"].isNull())  add.datalabels = series["datalabels"].toBool();
        else add.datalabels = false;
        if (!series["fill"].isNull())  add.fill = series["fill"].toBool();
        else add.fill = false;

        seriesinfo.append(add);
    }

    // array of axes
    axisinfo.clear();
    for(const QJsonValue &it : obj["AXES"].toArray()) {

        // should be an array of objects
        QJsonObject axis=it.toObject();

        GenericAxisInfo add;
        add.name = Utils::jsonunprotect2(axis["name"].toString());
        add.type = static_cast<GenericAxisInfo::AxisInfoType>(axis["type"].toInt());
        add.orientation = static_cast<Qt::Orientation>(axis["orientation"].toInt());
        add.align = static_cast<Qt::AlignmentFlag>(axis["align"].toInt());
        add.minx = axis["minx"].toDouble();
        add.maxx = axis["maxx"].toDouble();
        add.miny = axis["miny"].toDouble();
        add.maxy = axis["maxy"].toDouble();
        add.visible = !axis.contains("visible") || axis["visible"].toBool();
        add.fixed = axis["fixed"].toBool();
        add.zero = axis["zero"].toBool();
        add.plain = axis["plain"].toBool();
        add.log = axis["log"].toBool();
        add.minorgrid = axis["minorgrid"].toBool();
        add.majorgrid = axis["majorgrid"].toBool();
        if (axis.contains("labelcolor")) add.labelcolor = QColor(axis["labelcolor"].toString());
        if (axis.contains("axiscolor")) add.axiscolor = QColor(axis["axiscolor"].toString());
        if (axis.contains("smooth")) add.smooth = axis["smooth"].toDouble();
        else add.smooth = 0;
        if (axis.contains("groupby")) add.groupby = static_cast<GenericAxisInfo::AxisGroupBy>(axis["groupby"].toInt());
        else add.groupby = GenericAxisInfo::NONE;

        axisinfo.append(add);
    }
}

void
UserChart::applySettings(QString x)
{
    // userchartdata needs to be deleted
    foreach(GenericSeriesInfo series, seriesinfo)
        if (series.user1 != NULL)
            delete static_cast<UserChartData*>(series.user1);

    read(x, chartinfo, seriesinfo, axisinfo);

    // The charts of our layouts may say which kind they are and what is chosen, and nothing of what that kind has
    if (seriesinfo.isEmpty() && chartinfo.parameters == "" && chartinfo.kind != "") {
        const ChartMade made = ChartKind::find(chartinfo.kind, rangemode).make();
        const QList<GenericAxisInfo> own = axisinfo;
        take(made);
        for (int i=0; i<qMin(own.count(), axisinfo.count()); i++) { // in order, as their names are translated
            const QString name = axisinfo[i].name;
            axisinfo[i] = own[i];
            axisinfo[i].name = name;
        }
    }
    chart->becomeAnother();
    settingsTool_->relabel();

    // update configuration widgets to reflect new settings loaded
    settingsTool_->setSaid(QString());
    settingsTool_->refreshChartInfo();
    settingsTool_->refreshSeriesTab();
    settingsTool_->refreshAxesTab();

    // config changed...
    chartConfigChanged();
}

// what a kind has, besides the values of its parameters
void
UserChart::take(const ChartMade &made)
{
    chartinfo.type = made.type;
    chartinfo.intervalrefresh = made.intervals;
    chartinfo.parameters = made.parameters;
    seriesinfo = made.series;
    axisinfo = made.axes;
}

// Its name, dates and look stay, and the data that the user chose if the other kind has a use for it
void
UserChart::setKind(const QString &id)
{
    const ChartKind was = ChartKind::find(chartinfo.kind, rangemode), kind = ChartKind::find(id, rangemode);
    const bool empty = seriesinfo.isEmpty() && chartinfo.parameters == "";
    const ChartMade now { chartinfo.type, chartinfo.parameters, chartinfo.values, seriesinfo, axisinfo };
    const QString before = settings();

    ChartMade made = kind.make();
    const QStringList kept = empty ? QStringList() : kind.use(made, was.chosen(now));

    foreach(const GenericSeriesInfo &series, seriesinfo) if (series.user1 != NULL) delete static_cast<UserChartData*>(series.user1);
    chartinfo.kind = kind.id;
    if (empty) chartinfo.pagefilter = rangemode;
    take(made);
    chartinfo.orientation = Qt::Vertical;
    chartinfo.stack = false;
    chartinfo.values = made.values;

    settingsTool_->refreshChartInfo();
    settingsTool_->refreshSeriesTab();
    undo = empty ? QString() : before;
    if (!empty) settingsTool_->setSaid(tr("Changed from %1 to %2.").arg(was.name, kind.name) + " " +
                                       (kept.isEmpty() ? tr("No data was kept.") : tr("Kept %1.").arg(kept.join(", "))));
    if (empty && kind.id == "") settingsTool_->showFormulas();
    chartConfigChanged();
    emit kindChanged(empty ? QString() : was.name, kind.name);
}

void
UserChart::showPreset(int index)
{
    if (!chartinfo.preset || index < 0 || index >= context->athlete->presets.count()) return;
    LTMSettings from = context->athlete->presets.at(index);
    const QVariant group = chartinfo.values.value("$group", "week");
    from.groupBy = LTMConvert::groupBy(group.toString());

    // what is this chart's own stays, and that is how it is grouped too
    GenericChartInfo to;
    QList<GenericSeriesInfo> series;
    QList<GenericAxisInfo> axes;
    read(LTMConvert::settings(context, from), to, series, axes);
    GenericChartInfo now = chartinfo;
    now.kind = to.kind;
    now.parameters = to.parameters;
    now.values = to.values;
    now.values.insert("$group", group);
    now.type = to.type;
    now.orientation = to.orientation;
    now.title = from.name;
    now.description = to.description;
    applySettings(write(now, series, axes));
}

void
UserChart::limit(const DateSetting &dates, const QString &filter)
{
    chartinfo.dates = dates;
    chartinfo.filter = SearchFilterBox::isNull(filter) ? QString() : filter;
    settingsTool_->refreshChartInfo();
}

void
UserChart::become(const QString &id, const QHash<QString, QVariant> &values, const QList<Instead> &instead, const Look &look)
{
    if (chartinfo.kind != id || seriesinfo.isEmpty() || instead_ != instead) {
        foreach(const GenericSeriesInfo &series, seriesinfo) if (series.user1 != NULL) delete static_cast<UserChartData*>(series.user1);
        seriesinfo.clear();
        axisinfo.clear();
        chartinfo.parameters = "";
        setKind(id);
        for (const Instead &one : instead) {
            static const QString declared("[^\n]*%1 *<-[^\n]*\n");
            chartinfo.parameters.remove(QRegularExpression(declared.arg(QRegularExpression::escape(one.parameter))));
            for (GenericSeriesInfo &series : seriesinfo) {
                series.string1.replace(one.get, one.set);
                series.nameis.replace(one.parameter, one.name);
                series.xis.replace(one.parameter + ".axis", one.axis);
                series.yis.replace(one.parameter + ".axis", one.axis);
            }
        }
        instead_ = instead;
    }
    chartinfo.values = values;
    if (look.type) chartinfo.type = look.type;
    if (look.plain) chartinfo.legendpos = ChartEngine::ChartSpec::Nowhere;
    settingsTool_->refreshChartInfo(); // or the next change to any of it puts back what there was
    if (look.color != "" && seriesinfo.count()) {
        seriesinfo[0].color = look.color;
        seriesinfo[0].colorfollows = false;
    }
    settingsTool_->valuesChanged();
    for (GenericAxisInfo &axis : axisinfo) {
        if (axis.orientation != Qt::Vertical) continue;
        axis.log = look.log;
        axis.visible = !look.plain;
    }
    chartConfigChanged();
}

void
UserChart::undoKind()
{
    if (undo == "") return;
    const QString is = ChartKind::find(chartinfo.kind, rangemode).name, to = undo;
    undo = "";
    applySettings(to);
    emit kindChanged(is, ChartKind::find(chartinfo.kind, rangemode).name);
}

//
// core user chart settings
//
// the wheel scrolls the page, and does not change what it happens to pass over
bool
UserChartSettings::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() != QEvent::Wheel) return QWidget::eventFilter(object, event);
    event->ignore();
    return true;
}

// a page of settings that scrolls when there is more on it than there is room for
static QScrollArea *
scrolled(QWidget *page)
{
    QScrollArea *scroller = new QScrollArea;
    scroller->setWidgetResizable(true);
    scroller->setFrameStyle(QFrame::NoFrame);
    scroller->setWidget(page);
    return scroller;
}

UserChartSettings::UserChartSettings(Context *context, bool rangemode, GenericChartInfo &chart, QList<GenericSeriesInfo> &series, QList<GenericAxisInfo> &axes) :
  QWidget(NULL), context(context), rangemode(rangemode), chartinfo(chart), seriesinfo(series), axisinfo(axes), updating(false), blocked(false)
{
    HelpWhatsThis *helpConfig = new HelpWhatsThis(this);
    this->setWhatsThis(helpConfig->getWhatsThisText(HelpWhatsThis::Chart_User));

    setMinimumHeight(500*dpiYFactor);
    setMinimumWidth(600*dpiXFactor); // or some of the tabs have no room

    QVBoxLayout *whole = new QVBoxLayout(this);
    whole->setContentsMargins(0,0,0,0);
    pages = new QWidget(this);
    whole->addWidget(pages);
    layout = new QVBoxLayout(pages);
    tabs = new QTabWidget(pages);
    layout->addWidget(tabs);

    // a new chart has only its kind to choose, on a page with nothing else on it
    chooser = new QWidget(this);
    QVBoxLayout *chooserLayout = new QVBoxLayout(chooser);
    chooserLayout->addWidget(new QLabel("<big><b>" + tr("What kind of chart is it?") + "</b></big>", chooser));
    ChartKindPicker *first = new ChartKindPicker(rangemode, chooser);
    chooserLayout->addWidget(first);
    chooserLayout->addStretch();
    whole->addWidget(chooser);

    // Chart Type tab: the same pictures, with the one it is now marked
    QWidget *kindPage = new QWidget(this);
    QVBoxLayout *kindLayout = new QVBoxLayout(kindPage);
    saidRow = new QWidget(kindPage);
    QHBoxLayout *saidLayout = new QHBoxLayout(saidRow);
    saidLayout->setContentsMargins(0,0,0,0);
    said = new QLabel(saidRow);
    said->setWordWrap(true);
    saidLayout->addWidget(said, 1);
    QPushButton *undoButton = new QPushButton(tr("Undo"), saidRow);
    saidLayout->addWidget(undoButton, 0, Qt::AlignTop);
    kindLayout->addWidget(saidRow);
    saidRow->hide();
    warning = new QLabel(tr("The formulas you wrote or changed are replaced if you choose another. You can undo it."), kindPage);
    warning->setWordWrap(true);
    kindLayout->addWidget(warning);
    kinds = new ChartKindPicker(rangemode, kindPage);
    kinds->setObjectName("kinds");
    kindLayout->addWidget(kinds);
    kindLayout->addStretch();
    tabs->addTab(scrolled(kindPage), tr("Chart Type"));

    connect(undoButton, &QPushButton::clicked, this, &UserChartSettings::undoWanted);
    connect(this, &UserChartSettings::chartConfigChanged, this, [this]() { setSaid(QString()); }); // or it would undo that too
    connect(first, &ChartKindPicker::chosen, this, [this](const QString &id) {
        tabs->setCurrentIndex(1); // what it is of comes next
        emit kindChosen(id);
    });
    connect(kinds, &ChartKindPicker::chosen, this, [this](const QString &id) {
        if (id == chartinfo.kind) kinds->setCurrent(id); // it is that already
        else emit kindChosen(id);
    });

    // Data tab: what the chart is of. The curves are listed when they have options of their own
    QWidget *dataPage = new QWidget(this);
    QVBoxLayout *dataLayout = new QVBoxLayout(dataPage);
    curves = new UserChartSeriesList(false, dataPage);
    curves->setObjectName("curves");
    dataLayout->addWidget(curves);
    options = new ChartOptions(dataPage);
    dataLayout->addWidget(options);
    nothing = new QLabel(tr("There is nothing to choose. What this chart shows is written in its formula."), dataPage);
    nothing->setWordWrap(true);
    dataLayout->addWidget(nothing);
    dataLayout->addStretch();
    tabs->addTab(scrolled(dataPage), tr("Data"));
    connect(options, &ChartOptions::changed, this, &UserChartSettings::optionsChanged);

    // Axes & Layout tab, which is added after the dates
    QWidget *cs= new QWidget(this);
    QVBoxLayout *vf = new QVBoxLayout(cs);
    QFormLayout *cf = new QFormLayout();
    vf->addLayout(cf);
    vf->addStretch();
    layoutForm = cf;

    // laying out the chart tab
    cf->addRow("  ", (QWidget*)NULL);
    title = new QLineEdit(this);
    cf->addRow(tr("Sub-title"), title);
    description = new QTextEdit(this);
    description->setAcceptRichText(false);
    description->setFixedHeight(60 *dpiYFactor);
    cf->addRow(tr("Description"), description);

    cf->addRow("  ", (QWidget*)NULL);

    QHBoxLayout *zz = new QHBoxLayout();
    type=new QComboBox(this);
    type->addItem(tr("Line Chart"), GC_CHART_LINE);
    type->addItem(tr("Scatter Chart"), GC_CHART_SCATTER);
    type->addItem(tr("Bar Chart"), GC_CHART_BAR);
    type->addItem(tr("Stacked Bar Chart"), GC_CHART_STACK);
    type->addItem(tr("Stacked Percent Chart"), GC_CHART_PERCENT);
    type->addItem(tr("Pie Chart"), GC_CHART_PIE);
    type->setSizePolicy(QSizePolicy::Minimum,QSizePolicy::Preferred);
    zz->addWidget(type);
    zz->addStretch();
    cf->addRow(tr("Draw as"), zz);

    zz = new QHBoxLayout();
    orientation = new QComboBox(this);
    orientation->addItem(tr("Vertical"), Qt::Vertical);
    orientation->addItem(tr("Horizontal"), Qt::Horizontal);
    zz->addWidget(orientation);
    zz->addStretch();
    cf->addRow(tr("Layout"), zz);

    zz = new QHBoxLayout();
    legpos = new QComboBox(this);
    legpos->addItem(tr("Off"), int(ChartEngine::ChartSpec::Nowhere));
    legpos->addItem(tr("On"), int(ChartEngine::ChartSpec::Top)); // as is any other place that was saved
    legpos->setCurrentIndex(1);
    zz->addWidget(legpos);
    zz->addStretch();
    cf->addRow(tr("Legend"), zz);

    scale = new QSlider(Qt::Horizontal, this);
    scale->setTickInterval(1);
    scale->setMinimum(1);
    scale->setMaximum(18);
    scale->setSingleStep(1);
    scale->setValue(1 + ((chart.scale-1)*2)); // scale is in increments of 0.5
    cf->addRow("  ", (QWidget*)NULL);
    cf->addRow(tr("Font scaling"), scale);

    bgcolor = new ColorButton(this, tr("Background"), QColor(chartinfo.bgcolor), true);
    bgcolor->setSelectAll(true);
    cf->addRow(tr("Background"), bgcolor);
    cf->addRow("  ", (QWidget*)NULL);

    animate = new QCheckBox(tr("Animate"));
    cf->addRow(" ", animate);
    stack = new QCheckBox(tr("Single series per plot"));
    cf->addRow(" ", stack);

    // the widths that the ride plot has
    rows = new QComboBox(this);
    rows->addItem(tr("None"), 0);
    for (int minutes : { 5, 10, 15, 20, 30, 45, 60, 120 }) rows->addItem(tr("%1 minutes").arg(minutes), minutes);
    rows->setToolTip(tr("Cuts a chart along time into rows, one under the other"));
    cf->addRow(tr("Rows"), rows);
    cf->setRowVisible(rows, !rangemode);

    intervalrefresh = new QCheckBox(tr("Refresh for intervals"), this);
    intervalrefresh->setChecked(chart.intervalrefresh);
    cf->addRow(" ", intervalrefresh);

    events = new QCheckBox(tr("Show seasons and events"), this);
    cf->addRow(" ", events);
    today = new QCheckBox(tr("Show today"), this);
    cf->addRow(" ", today);
    zones = new QCheckBox(tr("Shade power zones"), this);
    zones->setToolTip(tr("Where there is an axis of watts"));
    cf->addRow(" ", zones);
    asTable = new QCheckBox(tr("Show as a table"), this);
    cf->addRow(" ", asTable);
    preset = new QCheckBox(tr("Show the chart selected in the sidebar"), this);
    cf->addRow(" ", preset);
    cf->setRowVisible(preset, rangemode);
    connect(preset, SIGNAL(toggled(bool)), this, SLOT(updateChartInfo()));
    cf->setRowVisible(events, rangemode);
    cf->setRowVisible(today, rangemode);
    cf->setRowVisible(zones, rangemode);
    connect(zones, SIGNAL(toggled(bool)), this, SLOT(updateChartInfo()));
    connect(asTable, SIGNAL(toggled(bool)), this, SLOT(updateChartInfo()));
    connect(events, SIGNAL(toggled(bool)), this, SLOT(updateChartInfo()));
    connect(today, SIGNAL(toggled(bool)), this, SLOT(updateChartInfo()));

    // a date range of its own
    dates = NULL;
    filter = NULL;
    if (rangemode) {
        QWidget *datesPage = new QWidget(this);
        QVBoxLayout *datesLayout = new QVBoxLayout(datesPage);
        dates = new DateSettingsEdit(this);
        datesLayout->addWidget(dates);

        // and which of the activities on them
        QFormLayout *filterLayout = new QFormLayout;
        filterLayout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
        filter = new SearchFilterBox(this, context);
        HelpWhatsThis *searchHelp = new HelpWhatsThis(filter);
        filter->setWhatsThis(searchHelp->getWhatsThisText(HelpWhatsThis::SearchFilterBox));
        filterLayout->addRow(tr("Filter"), filter);
        datesLayout->addSpacing(10 *dpiYFactor);
        datesLayout->addLayout(filterLayout);
        datesLayout->addStretch();
        const auto filtered = [this]() {
            const QString now = SearchFilterBox::isNull(filter->filter()) ? QString() : filter->filter();
            if (updating || chartinfo.filter == now) return;
            chartinfo.filter = now;
            emit chartConfigChanged();
        };
        connect(filter, &SearchFilterBox::searchResults, this, filtered);
        connect(filter, &SearchFilterBox::searchClear, this, filtered);
        tabs->addTab(datesPage, tr("Dates && Filter"));
        connect(dates, &DateSettingsEdit::changed, this, [this]() {
            if (chartinfo.dates == dates->setting()) return; // one choice replaces another, which is told twice
            chartinfo.dates = dates->setting();
            emit chartConfigChanged();
        });
    }

    tabs->addTab(scrolled(cs), tr("Axes && Layout"));
    for (QWidget *w : QList<QWidget*> { type, orientation, legpos, scale, rows }) w->installEventFilter(this);

    // Formula tab, with all that the chart draws
    QWidget *formulaPage = new QWidget(this);
    QVBoxLayout *formulaLayout = new QVBoxLayout(formulaPage);
    all = new UserChartSeriesList(true, formulaPage);
    formulaLayout->addWidget(all);
    QPushButton *sharedButton = new QPushButton(tr("Shared Options..."), this);
    sharedButton->setToolTip(tr("Declare options that the formulas of every series can use"));
    connect(sharedButton, &QPushButton::clicked, this, &UserChartSettings::editShared);
    formulaLayout->addWidget(sharedButton, 0, Qt::AlignLeft);
    tabs->addTab(formulaPage, tr("Formula"));

    connect(curves, &UserChartSeriesList::added, this, &UserChartSettings::addCurve);
    connect(all, &UserChartSeriesList::added, this, &UserChartSettings::addSeries);
    for (UserChartSeriesList *list : { curves, all }) {
        connect(list, &UserChartSeriesList::edited, this, &UserChartSettings::editSeries);
        connect(list, &UserChartSeriesList::removed, this, &UserChartSettings::deleteSeries);
        connect(list, &UserChartSeriesList::moved, this, &UserChartSettings::moveSeries);
        connect(list, &UserChartSeriesList::duplicated, this, &UserChartSettings::duplicateSeries);
    }

    // the axes are on the layout tab. They come from the units of the series
    QWidget *axisWidget = new QWidget(this);
    QVBoxLayout *axisLayout = new QVBoxLayout(axisWidget);
    axisLayout->setContentsMargins(0,0,0,0);
    axisLayout->addWidget(new QLabel(tr("Axes"), axisWidget));
    vf->insertWidget(1, axisWidget);

    axisTable = new QTableWidget(this);
#ifdef Q_OS_MAX
    axisTable->setAttribute(Qt::WA_MacShowFocusRect, 0);
#endif
    axisTable->setColumnCount(2);
    axisTable->horizontalHeader()->setStretchLastSection(true);
    axisTable->setSortingEnabled(false);
    axisTable->verticalHeader()->hide();
    axisTable->setShowGrid(false);
    axisTable->setSelectionMode(QAbstractItemView::SingleSelection);
    axisTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    axisTable->setMinimumHeight(120 *dpiYFactor);
    axisLayout->addWidget(axisTable);
    QStringList header;
    header << tr("Name") << tr("Type");
    axisTable->setHorizontalHeaderLabels(header);

    connect(axisTable, SIGNAL(cellDoubleClicked(int, int)), this, SLOT(axisClicked(int, int)));

    // custom buttons
    ActionButtonBox *axisActionButtons = new ActionButtonBox(ActionButtonBox::EditGroup);
    axisActionButtons->defaultConnect(axisTable);
    connect(axisActionButtons, &ActionButtonBox::editRequested, this, &UserChartSettings::editAxis);

    // we don't allow axes to be created, since they are
    // implied by the data series that we add
    // this might change in the future

    axisLayout->addWidget(axisActionButtons);

    // watch for chartinfo edits (the series/axis stuff is managed by separate dialogs)
    connect(title, SIGNAL(textChanged(QString)), this, SLOT(updateChartInfo()));
    connect(description, SIGNAL(textChanged()), this, SLOT(updateChartInfo()));
    connect(type, SIGNAL(currentIndexChanged(int)), this, SLOT(updateChartInfo()));
    connect(animate, SIGNAL(stateChanged(int)), this, SLOT(updateChartInfo()));
    connect(legpos, SIGNAL(currentIndexChanged(int)), this, SLOT(updateChartInfo()));
    connect(stack, SIGNAL(stateChanged(int)), this, SLOT(updateChartInfo()));
    connect(rows, SIGNAL(currentIndexChanged(int)), this, SLOT(updateChartInfo()));
    connect(intervalrefresh, SIGNAL(stateChanged(int)), this, SLOT(updateChartInfo()));
    connect(orientation, SIGNAL(currentIndexChanged(int)), this, SLOT(updateChartInfo()));
    connect(scale, SIGNAL(valueChanged(int)), this, SLOT(updateChartInfo()));
    connect(bgcolor, SIGNAL(colorChosen(QColor)), this, SLOT(updateChartInfo()));
}

void
UserChartSettings::insertLayout(QLayout *p)
{
    // e.g. UserChartOverviewItem adds a layout for editing
    //      the chart name
    layout->insertLayout(0, p);
}

void
UserChartSettings::refreshChartInfo()
{
    updating=true;

    title->setText(chartinfo.title);
    description->setText(chartinfo.description);
    int index=type->findData(chartinfo.type);
    if (index >=0) type->setCurrentIndex(index);
    else type->setCurrentIndex(0);
    animate->setChecked(chartinfo.animate);
    index=legpos->findData(chartinfo.legendpos);
    if (index >=0) legpos->setCurrentIndex(index);
    else legpos->setCurrentIndex(1);
    stack->setChecked(chartinfo.stack);
    if (rows->findData(chartinfo.rows) < 0) rows->addItem(tr("%1 minutes").arg(chartinfo.rows), chartinfo.rows);
    rows->setCurrentIndex(rows->findData(chartinfo.rows));
    index=orientation->findData(chartinfo.orientation);
    if (index >= 0) orientation->setCurrentIndex(index);
    else orientation->setCurrentIndex(0);
    scale->setValue(1 + ((chartinfo.scale-1)*2)); // 1-5 mapped to 1-7, where scale is 1,1.5,2,2.5,3,3.5,4,4.5,5
    intervalrefresh->setChecked(chartinfo.intervalrefresh);
    preset->setChecked(chartinfo.preset);
    events->setChecked(chartinfo.events);
    today->setChecked(chartinfo.today);
    zones->setChecked(chartinfo.zones);
    asTable->setChecked(chartinfo.table);
    bgcolor->setColor(QColor(chartinfo.bgcolor));
    if (dates) dates->setSetting(chartinfo.dates);
    if (filter && filter->filter() != chartinfo.filter && !(chartinfo.filter == "" && SearchFilterBox::isNull(filter->filter()))) filter->setFilter(chartinfo.filter);
    updating=false;
}

void
UserChartSettings::updateChartInfo()
{
    // if refresh chart info is updating, just ignore for now...
    if (blocked || updating) return;

    // don't interrupt as charts get zapped too soon...
    blocked = true;

    bool refresh=true;

    // keep the chart info data up to date as gui edits take place
    chartinfo.title = title->text();
    if (chartinfo.description != description->toPlainText()) refresh=false;
    chartinfo.description = description->toPlainText();
    chartinfo.type = type->itemData(type->currentIndex()).toInt();
    chartinfo.animate = animate->isChecked();
    chartinfo.legendpos = legpos->itemData(legpos->currentIndex()).toInt();
    chartinfo.stack = stack->isChecked();
    chartinfo.rows = rows->currentData().toInt();
    chartinfo.orientation = orientation->itemData(orientation->currentIndex()).toInt();
    if (scale->value() != int(1 + (chartinfo.scale-1)*2)) chartinfo.scale = 1 + ((scale->value() - 1) * 0.5); // it may be between two of them
    chartinfo.intervalrefresh = intervalrefresh->isChecked();
    chartinfo.preset = preset->isChecked();
    chartinfo.events = events->isChecked();
    chartinfo.today = today->isChecked();
    chartinfo.zones = zones->isChecked();
    chartinfo.table = asTable->isChecked();
    chartinfo.bgcolor = bgcolor->getColor().name();

    // we need to refresh whenever stuff changes....
    if (refresh) emit chartConfigChanged();

    blocked = false; // now we can process another...
}

// the first of these names that no other series has. Those after it that were not typed make way for it
void
UserChartSettings::nameApart(GenericSeriesInfo &series, int index) const
{
    const auto taken = [&](const QString &name) {
        for (int i=0; i<seriesinfo.count(); i++)
            if (i != index && (index < 0 || i < index || seriesinfo[i].nameis == "") && seriesinfo[i].name == name) return true;
        return false;
    };
    series.name = series.nameis != "" ? Utils::nameApart(series.name, taken) : Utils::nameApart(series.name, taken, "%1_%2", 1);
}

FormulaParameters
UserChartSettings::shared() const
{
    return FormulaParameters { FormulaParameters::in(chartinfo.parameters), chartinfo.values };
}

// those that were not typed say what the series is of now
void
UserChartSettings::nameSeries()
{
    const FormulaParameters shared = this->shared();
    for (int i=0; i<seriesinfo.count(); i++) {
        GenericSeriesInfo &series = seriesinfo[i];
        if (series.nameis == "" && series.xis == "" && series.yis == "") continue;
        const FormulaParameters own { FormulaParameters::in(series.string1), series.values };
        const FormulaParameter *of = ChartNames::subject(own) ? NULL : ChartNames::subject(shared); // those with their own are set by its dialog
        if (series.colorfollows && of) series.color = ChartNames::color(of->kind, of->allowed(shared.values.value(of->name)).toString(), QStringList());
        if (series.xis != "") series.xname = ChartNames::resolve(series.xis, own, shared);
        if (series.yis != "") series.yname = ChartNames::resolve(series.yis, own, shared);
        if (series.xis != "" && series.yis != "" && series.xname == series.yname) series.yname += " "; // axes are told apart by name
        if (series.nameis != "") {
            series.name = ChartNames::resolve(series.nameis, own, shared);
            nameApart(series, i);
        }
    }
}

// What each curve is of stays, and is called as it is in the units and the language of now. An axis that has
// another name by that is still the same one, and keeps its settings
void
UserChartSettings::relabel()
{
    if (rangemode) ChartCurve::relabel(seriesinfo, context, periodOf(shared()));

    const auto axes = [&]() {
        QStringList names;
        for (const GenericSeriesInfo &series : std::as_const(seriesinfo)) names << series.xname << series.yname;
        return names;
    };
    const QStringList were = axes();
    nameSeries();
    const QStringList are = axes();
    if (were == are) return;

    // Curves that shared one may not any more, and then each has it as it was. Of two that become one, it is the one that
    // had the name already, or the first
    const QList<GenericAxisInfo> had = axisinfo;
    axisinfo.clear();
    for (bool same : { true, false }) for (int i=0; i<were.count(); i++) {
        if ((were[i] == are[i]) != same || GenericAxisInfo::findAxis(axisinfo, are[i]) >= 0) continue;
        const int axis = GenericAxisInfo::findAxis(had, were[i]);
        if (axis < 0) continue;
        axisinfo << had[axis];
        axisinfo.last().name = are[i];
    }
}

bool
UserChartSettings::edit(GenericSeriesInfo &series, int index)
{
    QStringList colors;
    for (int i=0; i<seriesinfo.count(); i++) if (i != index) colors << seriesinfo[i].color;
    bool grouped = false; // by its axis, as was done before trend()
    foreach (const GenericAxisInfo &axis, axisinfo) grouped |= axis.groupby != GenericAxisInfo::NONE;

    EditUserSeriesDialog dialog(context, rangemode, series, shared(), colors, grouped);
    if (!dialog.exec()) return false;
    series.user1 = index < 0 ? NULL : seriesinfo[index].user1; // the chart may have been drawn meanwhile, which makes another
    nameApart(series, index);
    if (index < 0) seriesinfo.append(series);
    else seriesinfo[index] = series;
    refreshSeriesTab();
    emit chartConfigChanged();
    return true;
}

// with a formula to be written
void
UserChartSettings::addSeries()
{
    GenericSeriesInfo add;
    edit(add, -1);
}

void
UserChartSettings::setTiled()
{
    asTable->hide();
    layoutForm->setRowVisible(rows, false); // there is no room for them
}

// One more like those that are there, of something else
void
UserChartSettings::addCurve()
{
    GenericSeriesInfo add;
    const FormulaParameters shared = this->shared();
    FormulaParameters own;

    const int index = qBound(-1, curves->current(), int(seriesinfo.count()) - 1);
    QList<int> order;
    if (index >= 0) order << index;
    for (int i=seriesinfo.count()-1; i>=0; i--) order << i;
    const QList<ChartCurve> kinds = rangemode ? ChartCurve::all(context, periodOf(shared)) : QList<ChartCurve>();
    for (int i : order) {
        if (ChartCurve::find(kinds, seriesinfo[i].string1) > 0) continue; // a metric is what most are of
        own = FormulaParameters { FormulaParameters::in(seriesinfo[i].string1), seriesinfo[i].values };
        if (!ChartNames::subject(own) || seriesinfo[i].nameis == "") continue;
        add = seriesinfo[i];
        add.user1 = add.user2 = add.user3 = add.user4 = NULL;
        break;
    }
    if (add.string1 == "") {
        add = ChartKind::curve(rangemode, rangemode ? "Distance" : "POWER", periodOf(shared), QStringList());
        own = FormulaParameters { FormulaParameters::in(add.string1), add.values };
    }
    add.colorfollows = add.drawfollows = true;

    // the first that is not shown already
    const FormulaParameter *of = ChartNames::subject(own);
    const auto value = [&](const GenericSeriesInfo &series) { return of->allowed(series.values.value(of->name)).toString(); };
    QStringList taken, colors;
    foreach (const GenericSeriesInfo &series, seriesinfo) {
        colors << series.color;
        const FormulaParameters theirs { FormulaParameters::in(series.string1), series.values };
        if (const FormulaParameter *p = ChartNames::subject(theirs)) taken << p->allowed(series.values.value(p->name)).toString();
    }
    const QStringList common = of->kind == FormulaParameter::Metric ? QStringList { "Distance", "Duration", "Average_Power", "Average_Heart_Rate", "BikeStress", "IsoPower", "Work", "Elevation_Gain" }
                                                                    : QStringList { "POWER", "HEARTRATE", "CADENCE", "SPEED", "ALTITUDE", "TORQUE" };
    if (taken.contains(value(add)))
        for (const QString &x : common) if (!taken.contains(x)) { add.values.insert(of->name, x); break; }
    add.draw = rangemode ? ChartNames::draw(of->kind, value(add)) : GC_CHART_LINE;
    add.color = ChartNames::color(of->kind, value(add), colors);
    edit(add, -1);
}

void
UserChartSettings::editSeries(int index)
{
    if (index < 0 || index >= seriesinfo.count()) return;
    GenericSeriesInfo series = seriesinfo[index];
    edit(series, index);
}

void
UserChartSettings::duplicateSeries(int index)
{
    if (index < 0 || index >= seriesinfo.count()) return;
    GenericSeriesInfo add = seriesinfo[index];
    nameApart(add, -1);
    add.user1 = add.user2 = add.user3 = add.user4 = nullptr;
    seriesinfo.append(add);
    refreshSeriesTab();
    emit chartConfigChanged();
}

void
UserChartSettings::deleteSeries(int index)
{
    if (index < 0 || index >= seriesinfo.count()) return;
    delete static_cast<UserChartData*>(seriesinfo[index].user1);
    seriesinfo.removeAt(index);
    refreshSeriesTab();
    emit chartConfigChanged();
}

void
UserChartSettings::moveSeries(int from, int to)
{
    if (from < 0 || to < 0 || from >= seriesinfo.count() || to >= seriesinfo.count()) return;
    seriesinfo.move(from, to);
    refreshSeriesTab();
    curves->select(to);
    all->select(to);
    emit chartConfigChanged();
}

void
UserChartSettings::valuesChanged()
{
    behind = true;
    nameSeries();
    refreshAxesTab(); // the chart needs the axes
    if (isVisible()) refreshSeriesTab();
}

void
UserChartSettings::showEvent(QShowEvent *event)
{
    if (behind) refreshSeriesTab();
    QWidget::showEvent(event);
}

void
UserChartSettings::refreshSeriesTab()
{
    behind = false;
    nameSeries();
    curves->refresh(seriesinfo, chartinfo.type);
    all->refresh(seriesinfo, chartinfo.type);

    // axes are implied from series setup
    refreshAxesTab();

    // and options from the programs
    refreshOptionsTab();
}

// Made from what the programs declare. There is a list of curves when they have options of their own, or there are
// none yet. Otherwise they are parts of one picture, and are on the formula tab
void
UserChartSettings::refreshOptionsTab()
{
    bool own = seriesinfo.isEmpty();
    for (int i=0; i<seriesinfo.count() && !own; i++) own = !FormulaParameters::in(seriesinfo[i].string1).isEmpty();
    curves->setHidden(!own);

    const QList<FormulaParameter> declared = FormulaParameters::in(chartinfo.parameters);
    options->setDeclared(declared, &chartinfo.values);

    // a new chart has only the kinds to choose from
    const bool blank = isBlank();
    if (pages->isHidden() != blank) {
        pages->setHidden(blank);
        chooser->setHidden(!blank);
        emit choosingKind(blank);
    }
    kinds->setCurrent(chartinfo.kind.isNull() ? QString("") : chartinfo.kind);
    warning->setVisible(ChartKind::find(chartinfo.kind, rangemode).written(ChartMade { chartinfo.type, chartinfo.parameters, chartinfo.values, seriesinfo, axisinfo }));
    options->setHidden(declared.isEmpty());
    nothing->setHidden(own || !declared.isEmpty());
}

bool
UserChartSettings::isBlank() const
{
    return chartinfo.kind == "" && seriesinfo.isEmpty() && chartinfo.parameters == "";
}

// what became of the last change of kind, which can be undone until something else changes
void
UserChartSettings::setSaid(const QString &text)
{
    said->setText(text);
    saidRow->setHidden(text == "");
}

void
UserChartSettings::showFormulas()
{
    tabs->setCurrentIndex(tabs->count() - 1);
}

void
UserChartSettings::optionsChanged()
{
    // but not the options, which may be what is telling us
    nameSeries();
    curves->refresh(seriesinfo, chartinfo.type);
    all->refresh(seriesinfo, chartinfo.type);
    refreshAxesTab();
    emit chartConfigChanged();
}

void
UserChartSettings::editShared()
{
    EditSharedParametersDialog dialog(context, chartinfo.parameters);
    if (dialog.exec()) {
        refreshSeriesTab();
        emit chartConfigChanged();
    }
}

EditSharedParametersDialog::EditSharedParametersDialog(Context *context, QString &parameters)
    : QDialog(context->mainWindow, Qt::Dialog), original(parameters)
{
    setWindowTitle(tr("Shared Options"));
    setMinimumSize(600 *dpiXFactor, 350 *dpiYFactor);

    QVBoxLayout *main = new QVBoxLayout(this);
    main->addWidget(new QLabel(tr("Options declared here are for the whole chart, and the formula of any series can use them."), this));
    program = new DataFilterEdit(this, context);
    main->addWidget(program);
    errors = new QLabel(this);
    errors->setWordWrap(true);
    errors->setStyleSheet("color: red;");
    main->addWidget(errors);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    main->addWidget(buttons);

    connect(program, &DataFilterEdit::syntaxErrors, this, [this](QStringList &list) {
        errors->setText(program->toPlainText().trimmed().isEmpty() ? QString() : list.join("; "));
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        original = program->toPlainText().trimmed();
        accept();
    });

    program->setText(original != "" ? original :
        "{\n"
        "    parameters {\n"
        "        $group <- period(\"Group by\", week);\n"
        "    }\n"
        "}\n");
}

void
UserChartSettings::addAxis()
{
    GenericAxisInfo add;
    EditUserAxisDialog dialog(context, add);

    if (dialog.exec()) {

        // apply
        axisinfo.append(add);

        // refresh
        refreshAxesTab();
        emit chartConfigChanged();
    }
}

void
UserChartSettings::axisClicked(int row,int)
{

    GenericAxisInfo edit = axisinfo[row];
    EditUserAxisDialog dialog(context, edit);

    if (dialog.exec()) {

        // apply!
        axisinfo[row] = edit;

        // update
        refreshAxesTab();
        emit chartConfigChanged();
    }
}

void
UserChartSettings::editAxis()
{
    // make sure something is selected
    QList<QTableWidgetItem*> items = axisTable->selectedItems();
    if (items.count() < 1) return;
    int index = axisTable->row(items.first());

    GenericAxisInfo edit = axisinfo[index];
    EditUserAxisDialog dialog(context, edit);

    if (dialog.exec()) {

        // apply!
        axisinfo[index] = edit;

        // update
        refreshAxesTab();
        emit chartConfigChanged();
    }
}
void
UserChartSettings::deleteAxis()
{
// might want to check if this is sensible..... XXX todo

    QList<QTableWidgetItem*> items = axisTable->selectedItems();
    if (items.count() < 1) return;

    int index = axisTable->row(items.first());
    axisinfo.removeAt(index);
    refreshAxesTab();
    emit chartConfigChanged();
}

// the axes that the series need, as those are that there are already
QList<GenericAxisInfo>
UserChart::axesOf(const QList<GenericSeriesInfo> &seriesinfo, const QList<GenericAxisInfo> &axisinfo, bool rangemode)
{
    QList<GenericAxisInfo> want;
    QStringList have;
    foreach(GenericSeriesInfo series, seriesinfo) {

        // xaxis
        if (!have.contains(series.xname)) {
            GenericAxisInfo found;
            found.name = series.xname;
            found.orientation = Qt::Horizontal;
            if (series.nameis != "" && series.xis == "") found.type = rangemode ? GenericAxisInfo::DATERANGE : GenericAxisInfo::TIME;
            foreach(GenericAxisInfo axis, axisinfo) {
                if (axis.name == series.xname) {
                    found = axis;
                    break;
                }
            }
            found.axiscolor = GColor(CPLOTMARKER);
            found.labelcolor = GColor(CPLOTMARKER);
            want << found;
            have << series.xname;
        }

        // yaxis
        if (!have.contains(series.yname)) {
            GenericAxisInfo found;
            found.name = series.yname;
            found.orientation = Qt::Vertical;
            if (series.yis != "") { // or it would be in seconds
                const FormulaParameters own { FormulaParameters::in(series.string1), series.values };
                const FormulaParameter *of = ChartNames::subject(own);
                if (of && !series.yis.contains(of->name + ".")) of = NULL; // it is of something made from it, as stress is
                const QString what = of ? of->allowed(series.values.value(of->name)).toString() : QString();
                if (of && ChartNames::isTime(of->kind, what)) found.type = GenericAxisInfo::TIME;
                if (of && ChartNames::isMinutes(of->kind, what)) found.type = GenericAxisInfo::MINUTES;
            }
            // one on each side
            int vertical = 0;
            foreach (const GenericAxisInfo &axis, want) vertical += axis.orientation == Qt::Vertical;
            if (vertical % 2) found.align = Qt::AlignRight;
            foreach(GenericAxisInfo axis, axisinfo) {
                if (axis.name == series.yname) {
                    found = axis;
                    break;
                }
            }
            found.axiscolor = found.labelcolor = QColor(series.color);
            want << found;
            have << series.yname;
        }
    }
    return want;
}

void
UserChartSettings::refreshAxesTab()
{
    // first lets create a list of what we think we need
    axisinfo = UserChart::axesOf(seriesinfo, axisinfo, rangemode);

    // just refresh based upon axisinfo
    axisTable->clear();

    // get headers back
    QStringList header;
    header << tr("Name") << tr("Type");
    axisTable->setHorizontalHeaderLabels(header);

    //QTableWidgetItem *selected = NULL;

    // now lets add a row for each metric
    axisTable->setRowCount(axisinfo.count());
    int i=0;
    foreach (GenericAxisInfo axis, axisinfo) {

        QTableWidgetItem *t = new QTableWidgetItem();
        t->setText(axis.name);
        t->setFlags(t->flags() & (~Qt::ItemIsEditable));
        axisTable->setItem(i,0,t);

        t = new QTableWidgetItem();
        t->setText(GenericAxisInfo::axisTypeDescription(axis.type));
        t->setFlags(t->flags() & (~Qt::ItemIsEditable));
        axisTable->setItem(i,1,t);

        // keep the selected item from previous step (relevant for moving up/down)
        //if (indexSelectedItem == i) {
        //    selected = t;
        //}

        i++;
    }

    //if (selected) seriesTable->setCurrentItem(selected);
}

//
// The list of series, on the data tab and on the formula tab
//
UserChartSeriesList::UserChartSeriesList(bool formulas, QWidget *parent) : QWidget(parent), formulas(formulas)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);

    table = new QTableWidget(this);
#ifdef Q_OS_MACOS
    table->setAttribute(Qt::WA_MacShowFocusRect, 0);
#endif
    table->setColumnCount(2);
    table->setHorizontalHeaderLabels(QStringList() << tr("Name") << (formulas ? tr("Y Formula") : tr("Details")));
    table->horizontalHeader()->setStretchLastSection(true);
    table->setSortingEnabled(false);
    table->verticalHeader()->hide();
    table->setShowGrid(false);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setMinimumHeight(140 *dpiYFactor);
    layout->addWidget(table);
    connect(table, &QTableWidget::cellDoubleClicked, this, [this](int row) { emit edited(row); });

    ActionButtonBox *buttons = new ActionButtonBox(ActionButtonBox::UpDownGroup | ActionButtonBox::EditGroup | ActionButtonBox::AddDeleteGroup);
    buttons->defaultConnect(table);
    layout->addWidget(buttons);
    connect(buttons, &ActionButtonBox::editRequested, this, [this]() { emit edited(current()); });
    connect(buttons, &ActionButtonBox::addRequested, this, [this]() { emit added(); });
    connect(buttons, &ActionButtonBox::deleteRequested, this, [this]() { emit removed(current()); });
    connect(buttons, &ActionButtonBox::upRequested, this, [this]() { emit moved(current(), current() - 1); });
    connect(buttons, &ActionButtonBox::downRequested, this, [this]() { emit moved(current(), current() + 1); });
    if (formulas) {
        QPushButton *duplicate = new QPushButton(tr("Duplicate"), this);
        layout->addWidget(duplicate, 0, Qt::AlignLeft);
        duplicate->setEnabled(false);
        connect(table->selectionModel(), &QItemSelectionModel::currentChanged, this, [this, duplicate]() { duplicate->setEnabled(current() >= 0); });
        connect(duplicate, &QPushButton::clicked, this, [this]() { emit duplicated(current()); });
    }
}

int UserChartSeriesList::current() const { return table->currentRow(); }
void UserChartSeriesList::select(int index) { table->setCurrentCell(index, 0); }

void
UserChartSeriesList::refresh(const QList<GenericSeriesInfo> &series, int type)
{
    const int was = current();
    table->setRowCount(series.count());
    for (int i=0; i<series.count(); i++) {
        const GenericSeriesInfo &info = series[i];
        QPixmap colour(14 *dpiXFactor, 14 *dpiXFactor);
        colour.fill(RGBColor(QColor(info.color)));
        table->setItem(i, 0, new QTableWidgetItem(QIcon(colour), info.name));

        QString about = info.string1.simplified();
        if (!formulas) {
            QStringList says;
            if (info.yname != "" && info.yname != info.name) says << info.yname;
            switch (info.draw ? info.draw : type) {
            case GC_CHART_LINE: says << tr("line"); break;
            case GC_CHART_STEPS: says << tr("steps"); break;
            case GC_CHART_SCATTER: says << tr("points"); break;
            case GC_CHART_PIE: break;
            default: says << tr("bars"); break;
            }
            about = says.join(", ");
        }
        table->setItem(i, 1, new QTableWidgetItem(about));
    }
    table->resizeColumnToContents(0);
    if (was >= 0 && was < series.count()) select(was);
}

//
// A series: what it is of, how it looks, and the formula when that is wanted
//
EditUserSeriesDialog::EditUserSeriesDialog(Context *context, bool rangemode, GenericSeriesInfo &info, const FormulaParameters &shared, const QStringList &taken, bool grouped)
    : QDialog(context->mainWindow, Qt::Dialog), context(context), rangemode(rangemode), original(info), series(info), shared(shared), taken(taken)
{
    setWindowTitle(tr("Edit Data Series"));

    QVBoxLayout *main = new QVBoxLayout(this);
    main->setContentsMargins(10*dpiXFactor,10*dpiXFactor,10*dpiXFactor,10*dpiXFactor);
    QHBoxLayout *sides = new QHBoxLayout();
    main->addLayout(sides, 1);

    // the formula, on the left when it is shown
    formula = new QWidget(this);
    formula->setMinimumWidth(480 *dpiXFactor);
    QVBoxLayout *pl = new QVBoxLayout(formula);
    pl->setContentsMargins(0,0,0,0);
    program = new DataFilterEdit(this, context);
    program->setMinimumHeight(250 * dpiXFactor); // give me some space!
    DataFilterCompleter *completer = new DataFilterCompleter(DataFilter::completerList(context, !rangemode), this);
    program->setCompleter(completer);
    pl->addWidget(program);
    errors = new QLabel(this);
    errors->setWordWrap(true);
    errors->setStyleSheet("color: red;");
    pl->addWidget(errors);
    sides->addWidget(formula, 2);

    QScrollArea *scroller = new QScrollArea(this);
    scroller->setWidgetResizable(true);
    scroller->setFrameStyle(QFrame::NoFrame);
    scroller->setMinimumWidth(400 *dpiXFactor);
    QWidget *page = new QWidget(this);
    QVBoxLayout *side = new QVBoxLayout(page);
    scroller->setWidget(page);
    sides->addWidget(scroller, 1);

    kindRow = new QWidget(page);
    QFormLayout *kf = new QFormLayout(kindRow);
    kf->setContentsMargins(0,0,0,0);
    kf->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    kind = new QComboBox(this);
    kf->addRow(tr("Curve of"), kind);
    side->addWidget(kindRow);
    if (rangemode) kinds = ChartCurve::all(context, periodOf(shared), taken);
    for (const ChartCurve &one : std::as_const(kinds)) kind->addItem(one.name);
    connect(kind, &QComboBox::activated, this, &EditUserSeriesDialog::setKind);

    options = new ChartOptions(page);
    side->addWidget(options);

    QFormLayout *cf = new QFormLayout();
    cf->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    side->addLayout(cf);
    name = new QLineEdit(this);
    cf->addRow(tr("Name"), name);
    yname = new QLineEdit(this);
    cf->addRow(tr("Y units"), yname);
    draw = new QComboBox(this);
    draw->addItem(tr("As the chart"), 0);
    draw->addItem(tr("Line"), GC_CHART_LINE);
    draw->addItem(tr("Steps"), GC_CHART_STEPS);
    draw->addItem(tr("Points"), GC_CHART_SCATTER);
    draw->addItem(tr("Bars"), GC_CHART_BAR);
    cf->addRow(tr("Draw as"), draw);
    // we allow colors using the GC palette and default to power colors
    color = new ColorButton(this, "Color", QColor(1,1,CPOWER), true, false);
    cf->addRow(tr("Color"), color);
    filter = NULL;
    if (rangemode) {
        filter = new SearchFilterBox(this, context);
        HelpWhatsThis *searchHelp = new HelpWhatsThis(filter);
        filter->setWhatsThis(searchHelp->getWhatsThisText(HelpWhatsThis::SearchFilterBox));
        filter->setFilter(series.filter);
        cf->addRow(tr("Filter"), filter);
    }

    // the rest is not often wanted
    more = new QWidget(page);
    QFormLayout *mf = new QFormLayout(more);
    mf->setContentsMargins(0,0,0,0);
    mf->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    line = new QComboBox(this);
    line->addItem(tr("None"), static_cast<int>(Qt::PenStyle::NoPen));
    line->addItem(tr("Solid"), static_cast<int>(Qt::PenStyle::SolidLine));
    line->addItem(tr("Dashed"), static_cast<int>(Qt::PenStyle::DashLine));
    line->addItem(tr("Dot"), static_cast<int>(Qt::PenStyle::DotLine));
    line->addItem(tr("Dash Dot"), static_cast<int>(Qt::PenStyle::DashDotLine));
    mf->addRow(tr("Line Style"), line);
    symbol = new QComboBox(this);
    symbol->addItem(tr("None"), 0);
    symbol->addItem(tr("Circle"), 1);
    symbol->addItem(tr("Rectangle"), 2);
    symbol->addItem(tr("Triangle"), 3);
    symbol->addItem(tr("Diamond"), 4);
    symbol->addItem(tr("Cross"), 5);
    mf->addRow(tr("Symbol"), symbol);
    size = new QDoubleSpinBox(this);
    mf->addRow(tr("Size/Width"), size);
    opacity = new QSpinBox(this);
    opacity->setRange(1,100);
    mf->addRow(tr("Opacity (%)"), opacity);
    fill = new QCheckBox(tr("Fill curve"), this);
    mf->addRow("", fill);
    skipzeros = new QCheckBox(tr("Leave out zeros"), this);
    skipzeros->setToolTip(tr("When it is drawn as a line"));
    mf->addRow("", skipzeros);
    gaps = new QCheckBox(tr("With a gap in the line"), this);
    mf->addRow("", gaps);
    shaded = new QCheckBox(tr("Shade bars"), this);
    shaded->setToolTip(tr("When they are not stacked"));
    mf->addRow("", shaded);
    smooth = new QCheckBox(tr("Smooth the line"), this);
    smooth->setToolTip(tr("A curve through the points"));
    mf->addRow("", smooth);
    base = new QDoubleSpinBox(this);
    base->setRange(-999999, 999999);
    base->setToolTip(tr("Where bars that are not stacked start, and what fills a line"));
    mf->addRow(tr("Baseline"), base);
    trendline = new QComboBox(this);
    trendline->addItem(tr("None"), GenericSeriesInfo::NoTrend);
    trendline->addItem(tr("Linear"), GenericSeriesInfo::Linear);
    trendline->addItem(tr("Quadratic"), GenericSeriesInfo::Quadratic);
    trendline->addItem(tr("Moving Average"), GenericSeriesInfo::Moving);
    trendline->addItem(tr("Average"), GenericSeriesInfo::Mean);
    mf->addRow(tr("Trend Line"), trendline);
    const auto many = [&](const QString &label) {
        QSpinBox *box = new QSpinBox(this);
        box->setRange(0, 100);
        mf->addRow(label, box);
        return box;
    };
    highest = many(tr("Mark Highest"));
    lowest = many(tr("Mark Lowest"));
    peaks = new QCheckBox(tr("Only peaks and troughs"), this);
    mf->addRow("", peaks);
    outliers = many(tr("Mark Outliers"));
    datalabels = new QCheckBox(tr("Show Data Labels"), this);
    mf->addRow("", datalabels);
    legend = new QCheckBox(tr("Show on Legend"), this);
    mf->addRow("", legend);
    hidden = new QCheckBox(tr("Hidden until clicked there"), this);
    mf->addRow("", hidden);
    eachinterval = new QCheckBox(tr("One for each selected interval"), this);
    eachinterval->setToolTip(tr("The formula is of the samples in that interval"));
    mf->addRow("", eachinterval);
    mf->setRowVisible(eachinterval, !rangemode);
    xname = new QLineEdit(this);
    mf->addRow(tr("X units"), xname);
    groupname = new QLineEdit(this);
    mf->addRow(tr("Group"), groupname);
    aggregate = new QComboBox(this);
    aggregate->addItem(tr("Sum"));
    aggregate->addItem(tr("Average"));
    aggregate->addItem(tr("Peak"));
    aggregate->addItem(tr("Low"));
    aggregate->addItem(tr("Running Total"));
    aggregate->addItem(tr("Mean Square Root"));
    aggregate->addItem(tr("Std Deviation"));
    mf->addRow(tr("Aggregate"), aggregate);
    mf->setRowVisible(aggregate, grouped); // trend() does this
    side->addWidget(more);

    QHBoxLayout *shows = new QHBoxLayout();
    moreButton = new QPushButton(tr("More Style"), this);
    moreButton->setCheckable(true);
    formulaButton = new QPushButton(tr("Formula"), this);
    formulaButton->setCheckable(true);
    ownButton = new QPushButton(tr("Undo My Style"), this);
    ownButton->setToolTip(tr("Name, units, drawing and color go back to those of what is shown"));
    shows->addWidget(moreButton);
    shows->addWidget(formulaButton);
    shows->addWidget(ownButton);
    shows->addStretch();
    side->addLayout(shows);
    side->addStretch();

    QHBoxLayout *buttonLayout = new QHBoxLayout;
    buttonLayout->addStretch();
    okButton = new QPushButton(tr("&OK"), this);
    okButton->setDefault(true);
    cancelButton = new QPushButton(tr("&Cancel"), this);
    buttonLayout->addWidget(cancelButton);
    buttonLayout->addWidget(okButton);
    main->addLayout(buttonLayout);

    // lets put a sensible default in to guide the user
    if (series.string1 == "") series.string1 = ChartKind::program(rangemode);
    program->setShared(shared);
    program->setText(series.string1);

    // update gui items from series info
    groupname->setText(series.group);
    xname->setText(series.xname);
    style();
    connect(skipzeros, &QCheckBox::toggled, gaps, &QWidget::setEnabled);
    connect(legend, &QCheckBox::toggled, hidden, &QWidget::setEnabled);

    declared(true);
    look();
    // there is nothing else to change when it has no options
    show(more, moreButton, false);
    show(formula, formulaButton, options->isEmpty());

    // what is typed is the user's
    connect(name, &QLineEdit::textEdited, this, [this](const QString &text) { series.nameis = ""; series.name = text; look(); });
    connect(yname, &QLineEdit::textEdited, this, [this](const QString &text) { series.yis = ""; series.yname = text; look(); });
    connect(xname, &QLineEdit::textEdited, this, [this](const QString &text) { series.xis = ""; series.xname = text; });
    connect(draw, &QComboBox::activated, this, [this]() { series.drawfollows = false; series.draw = draw->currentData().toInt(); look(); });
    connect(color, &ColorButton::colorChosen, this, [this](QColor x) { series.colorfollows = false; series.color = x.name(); look(); });
    connect(options, &ChartOptions::changed, this, &EditUserSeriesDialog::follow);
    connect(ownButton, &QPushButton::clicked, this, [this]() {
        const GenericSeriesInfo own = usual();
        series.nameis = own.nameis;
        series.yis = own.yis;
        series.colorfollows = own.colorfollows;
        series.drawfollows = own.drawfollows;
        if (!own.colorfollows) series.color = own.color;
        if (!own.drawfollows) series.draw = own.draw;
        shown = "";
        follow();
    });
    connect(moreButton, &QPushButton::toggled, this, [this](bool on) { show(more, moreButton, on); });
    connect(formulaButton, &QPushButton::toggled, this, [this](bool on) { show(formula, formulaButton, on); });

    // the options are those of the formula as it is typed
    QTimer *typed = new QTimer(this);
    typed->setSingleShot(true);
    typed->setInterval(400);
    connect(program, &QTextEdit::textChanged, typed, qOverload<>(&QTimer::start));
    connect(typed, &QTimer::timeout, this, [this]() { declared(false); });

    // connect up slots
    connect(okButton, SIGNAL(clicked()), this, SLOT(okClicked()));
    connect(cancelButton, SIGNAL(clicked()), this, SLOT(cancelClicked()));
    connect(program, SIGNAL(syntaxErrors(QStringList&)), this, SLOT(setErrors(QStringList&)));
}

void
EditUserSeriesDialog::show(QWidget *what, QPushButton *button, bool on)
{
    what->setVisible(on);
    button->setChecked(on);
    resize(on && what == formula ? qMax(width(), int(960 *dpiXFactor)) : what == formula ? int(460 *dpiXFactor) : width(), qMax(height(), int(620 *dpiYFactor)));
}

// what the formula declares, when that has changed
void
EditUserSeriesDialog::declared(bool first)
{
    if (!first && program->toPlainText() == series.string1) return;
    series.string1 = program->toPlainText();
    QStringList wrong;
    const QList<FormulaParameter> now = FormulaParameters::in(series.string1, &wrong);
    if (!first && wrong.count()) return; // it is half typed
    declares = now;
    options->setDeclared(declares, &series.values, first);
    options->setHidden(declares.isEmpty());
    const FormulaParameter *of = first && series.color != "" ? ChartNames::subject(FormulaParameters { declares, series.values }) : NULL;
    if (of) shown = of->allowed(series.values.value(of->name)).toString();
    follow();
}

// something else was chosen
void
EditUserSeriesDialog::follow()
{
    const FormulaParameters own { declares, series.values };
    if (series.nameis != "") series.name = ChartNames::resolve(series.nameis, own, shared);
    if (series.yis != "") series.yname = ChartNames::resolve(series.yis, own, shared);
    if (series.xis != "") xname->setText(series.xname = ChartNames::resolve(series.xis, own, shared));
    if (const FormulaParameter *of = ChartNames::subject(own)) {
        const QString value = of->allowed(series.values.value(of->name)).toString(), was = shown;
        shown = value;
        if (value == was) { // so it looks the same
            look();
            return;
        }
        if (series.drawfollows) series.draw = rangemode ? ChartNames::draw(of->kind, value) : GC_CHART_LINE;
        if (series.colorfollows) series.color = ChartNames::color(of->kind, value, taken);
    }
    look();
}

// Something else, with nothing but its filter kept
void
EditUserSeriesDialog::setKind(int index)
{
    if (index < 0 || index >= kinds.count() || kinds[index].series.string1 == series.string1) return;
    const GenericSeriesInfo &to = kinds[index].series;
    GenericSeriesInfo now = to;
    now.string1 = series.string1; // until it is told that this has changed
    now.group = series.group;
    now.legend = series.legend;
    now.user1 = series.user1;
    now.user2 = series.user2;
    now.user3 = series.user3;
    now.user4 = series.user4;
    series = now;
    shown = "";
    style();
    program->setPlainText(to.string1);
    declared(false);
    xname->setText(series.xname);
}

GenericSeriesInfo
EditUserSeriesDialog::usual() const
{
    const int index = ChartCurve::find(kinds, series.string1);
    GenericSeriesInfo own;
    if (index >= 0) return kinds[index].series;
    if (const FormulaParameter *of = ChartNames::subject(FormulaParameters { declares, series.values })) {
        own.nameis = of->name;
        own.yis = of->name + ".unit";
        own.colorfollows = own.drawfollows = true;
    }
    return own;
}

void
EditUserSeriesDialog::style()
{
    line->setCurrentIndex(qMax(0, line->findData(series.line)));
    const int index = symbol->findData(series.symbol);
    symbol->setCurrentIndex(index >= 0 ? index : 1); // circle if not set
    size->setValue(series.size);
    legend->setChecked(series.legend);
    datalabels->setChecked(series.datalabels);
    opacity->setValue(series.opacity);
    fill->setChecked(series.fill);
    skipzeros->setChecked(series.skipzeros);
    gaps->setChecked(series.gaps);
    shaded->setChecked(series.shaded);
    smooth->setChecked(series.smooth);
    base->setValue(series.base);
    gaps->setEnabled(series.skipzeros);
    trendline->setCurrentIndex(qMax(0, trendline->findData(series.trendline)));
    highest->setValue(series.highest);
    lowest->setValue(series.lowest);
    peaks->setChecked(series.peaks);
    outliers->setValue(series.outliers);
    hidden->setChecked(series.hidden);
    hidden->setEnabled(series.legend);
    eachinterval->setChecked(series.eachinterval);
    aggregate->setCurrentIndex(series.aggregateby);
}

void
EditUserSeriesDialog::look()
{
    const int index = ChartCurve::find(kinds, series.string1);
    kindRow->setVisible(index >= 0);
    if (index >= 0) kind->setCurrentIndex(index);
    if (name->text() != series.name) name->setText(series.name);
    if (yname->text() != series.yname) yname->setText(series.yname);
    draw->setCurrentIndex(qMax(0, draw->findData(series.draw)));
    color->setColor(QColor(series.color));
    const GenericSeriesInfo own = usual();
    ownButton->setVisible(own.nameis != "" && (series.nameis == "" || series.yis == "" || (own.colorfollows && !series.colorfollows) || (own.drawfollows ? !series.drawfollows : series.draw != own.draw)));
}

void
EditUserSeriesDialog::setErrors(QStringList &list)
{
    errors->setText(list.join(";"));

}

void
EditUserSeriesDialog::cancelClicked()
{
    reject();
}

void
EditUserSeriesDialog::okClicked()
{
    // the name, units, drawing, color and values are there already
    series.string1 = program->toPlainText();
    if (filter) series.filter = SearchFilterBox::isNull(filter->filter()) ? QString() : filter->filter();
    series.group = groupname->text();
    series.line = line->currentData().toInt();
    series.symbol = symbol->currentData().toInt();
    series.size = size->value();
    series.opacity = opacity->value();
    series.legend = legend->isChecked();
    if (datalabels->isChecked() != series.datalabels) series.barlabels = datalabels->isChecked();
    series.datalabels = datalabels->isChecked();
    series.fill = fill->isChecked();
    series.skipzeros = skipzeros->isChecked();
    series.gaps = gaps->isChecked();
    series.shaded = shaded->isChecked();
    series.smooth = smooth->isChecked();
    series.base = base->value();
    series.trendline = trendline->currentData().toInt();
    series.highest = highest->value();
    series.lowest = lowest->value();
    series.peaks = peaks->isChecked();
    series.outliers = outliers->value();
    series.hidden = hidden->isChecked();
    series.eachinterval = eachinterval->isChecked();
    series.aggregateby = static_cast<RideMetric::MetricType>(aggregate->currentIndex());
    original = series;

    accept();
}

//
// Axis settings
//
EditUserAxisDialog::EditUserAxisDialog(Context *context, GenericAxisInfo &info)
    : QDialog(context->mainWindow, Qt::Dialog), context(context), original(info)
{
    setWindowTitle(tr("Edit Axis"));

    // set the dialog
    QVBoxLayout *main = new QVBoxLayout(this);
    main->setContentsMargins(10*dpiXFactor,10*dpiXFactor,10*dpiXFactor,10*dpiXFactor);
    QFormLayout *cf = new QFormLayout();
    main->addLayout(cf);
    main->addStretch();
    QHBoxLayout *buttonLayout = new QHBoxLayout;
    buttonLayout->addStretch();
    okButton = new QPushButton(tr("&OK"), this);
    cancelButton = new QPushButton(tr("&Cancel"), this);
    buttonLayout->addWidget(cancelButton);
    buttonLayout->addWidget(okButton);
    main->addLayout(buttonLayout);

    cf->addRow(" ", (QWidget *)NULL);
    axisname = new QLineEdit(this);
    axisname->setEnabled(false); // can't edit- these come from the series!
    cf->addRow(tr("Units"), axisname);
    axistype = new QComboBox();
    for(int i=0; i< GenericAxisInfo::LAST; i++)
        axistype->addItem(GenericAxisInfo::axisTypeDescription(static_cast<GenericAxisInfo::AxisInfoType>(i)), i);
    axistype->addItem(GenericAxisInfo::axisTypeDescription(GenericAxisInfo::MINUTES), GenericAxisInfo::MINUTES);
    QHBoxLayout *zz=new QHBoxLayout();
    zz->addWidget(axistype);
    zz->addStretch();
    cf->addRow(tr("Type"), zz);
    visible = new QCheckBox(tr("Show the axis"));
    cf->addRow(tr(" "), visible);

    // log scale with a continous axis - otherwise not shown
    log = new QCheckBox(tr("Logarithmic Scale"));
    cf->addRow(tr(" "), log);

    fixed = new QCheckBox(tr("Fixed"));
    min = new QDoubleSpinBox();
    min->setDecimals(2);
    min->setMinimum(-99999);
    min->setMaximum(99999);
    max = new QDoubleSpinBox();
    max->setDecimals(2);
    max->setMinimum(-99999);
    max->setMaximum(99999);
    zz=new QHBoxLayout();
    zz->addWidget(fixed);
    zz->addWidget(new QLabel(tr(" from ")));
    zz->addWidget(min);
    zz->addWidget(new QLabel(tr(" to ")));
    max->setToolTip(tr("Fits the data when it is no more than where the range starts"));
    zz->addWidget(max);
    zz->addStretch();
    cf->addRow(tr("Range"),zz);
    zero = new QCheckBox(tr("Always show zero"));
    zero->setChecked(original.zero);
    zero->setEnabled(!original.fixed);
    connect(fixed, &QCheckBox::toggled, zero, &QWidget::setDisabled);
    cf->addRow(tr(" "), zero);
    plain = new QCheckBox(tr("Not in the color of the curve"));
    plain->setChecked(original.plain);
    plain->setEnabled(original.orientation == Qt::Vertical);
    cf->addRow(tr(" "), plain);
    cf->addRow(tr(" "), new QWidget(this));

    // smoothing of series with a time axis - otherwise not shown
    smooth = new QSlider(this);
    smooth->setRange(0,60); // 0-60s smoothing
    smooth->setSingleStep(1);
    smooth->setOrientation(Qt::Horizontal);
    smoothlabel = new QLabel(tr("Smoothing"), this);
    cf->addRow(smoothlabel, smooth);

    // group by of series with a date axis - otherwise not shown
    groupby = new QComboBox(this);
    groupby->addItem(tr("None"));
    groupby->addItem(tr("Day"));
    groupby->addItem(tr("Week"));
    groupby->addItem(tr("Month"));
    groupby->addItem(tr("Year"));
    groupby->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    groupbylabel = new QLabel(tr("Group By"), this);
    cf->addRow(groupbylabel, groupby);
    hadGroups = original.groupby != GenericAxisInfo::NONE; // trend() does this now

    // make it wide enough
    setMinimumWidth(350 *dpiXFactor);
    setMinimumHeight(250 *dpiXFactor);

    // update gui items from Axis info
    int index=axistype->findData(original.type);
    if (index >=0) axistype->setCurrentIndex(index);
    else axistype->setCurrentIndex(0);

    // show / hide widgets on current config, setting defaults
    setWidgets();

    axisname->setText(original.name);
    log->setChecked(original.log);
    visible->setChecked(original.visible);
    fixed->setChecked(original.fixed);
    min->setValue(original.min());
    max->setValue(original.max());
    smooth->setValue(original.smooth);
    groupby->setCurrentIndex(original.groupby);

    // connect axis type selection to widget selector
    connect(axistype, SIGNAL(currentIndexChanged(int)), this, SLOT(setWidgets()));

    // connect up slots
    connect(okButton, SIGNAL(clicked()), this, SLOT(okClicked()));
    connect(cancelButton, SIGNAL(clicked()), this, SLOT(cancelClicked()));

}

void
EditUserAxisDialog::setWidgets()
{
    // set widgets shown/hidden on the basis of controlling config

    // first- axistype determines the use of smoothing or groupby
    switch(axistype->currentData().toInt()) {
        case GenericAxisInfo::DATERANGE:
            log->hide();
            groupby->setVisible(hadGroups);
            groupbylabel->setVisible(hadGroups);
            smooth->setValue(0);
            smooth->hide();
            smoothlabel->hide();
            break;

        case GenericAxisInfo::TIME:
            log->hide();
            smooth->setValue(5); // default to 5 seconds smoothing user can override
            smooth->show();
            smoothlabel->show();
            groupby->setCurrentIndex(0);
            groupby->hide();
            groupbylabel->hide();
            break;

        default:
            log->show();
            groupby->setCurrentIndex(0);
            smooth->setValue(0);
            smooth->hide();
            smoothlabel->hide();
            groupby->hide();
            groupbylabel->hide();
            break; // do nothing
    }
}

void
EditUserAxisDialog::cancelClicked()
{
    reject();
}

void
EditUserAxisDialog::okClicked()
{
    // update Axisinfo from gui components
    original.type= static_cast<GenericAxisInfo::AxisInfoType>(axistype->itemData(axistype->currentIndex()).toInt());
    original.log= log->isChecked();
    original.visible = visible->isChecked();
    original.fixed = fixed->isChecked();
    original.zero = zero->isChecked();
    original.plain = plain->isChecked();
    if (original.orientation==Qt::Horizontal){
        original.minx= min->value();
        original.maxx= max->value();
    } else {
        original.miny= min->value();
        original.maxy= max->value();
    }
    original.smooth = smooth->value();
    original.groupby = static_cast<GenericAxisInfo::AxisGroupBy>(groupby->currentIndex());

    accept();
}
