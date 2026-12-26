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
#include "ChartKinds.h"

#include "Colors.h"
#include "AbstractView.h"
#include "ActionButtonBox.h"
#include "RideFileCommand.h"
#include "Utils.h"
#include "AthleteTab.h"
#include "Views.h"
#include "AnalysisSidebar.h"
#include "LTMTool.h"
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
#include "SpecialFields.h"
#include "Trend.h"

#include <limits>
#include <list>
#include <QScrollArea>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QTimer>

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
        if (ints !=0 || intervals !=0) {
            refresh();
        }
    }
}

void
UserChart::refresh()
{
    if (!shown()) { stale=missed=true; return; }

    // those selected, unless it has dates of its own, which are not the same every day
    if (rangemode) dr = chartinfo.dates.range(selected, QDate::currentDate(), Periods::firstDayOfWeek());

    // it may have been deleted since the dates were chosen
    if (rangemode) ride = DataFilter::activityFor(context, dr);

    // what to run the programs for. The rides and filters are only used until the end of this
    QVector<Subject> subjects;
    std::list<FilterSet> filters;
    const SubjectSet set = comparing() ? host->subjects(rangemode) : SubjectSet();
    if (comparing()) {
        for (int i=0; i<set.subjects.count(); i++) {
            const ChartSubject &s = set.subjects[i];
            Subject subject { s.athlete, s.ride, DateRange(), NULL, s.id, s.name, s.color };
            if (rangemode) {
                subject.range = DateRange(s.from, s.to, s.label);
                subject.ride = DataFilter::activityFor(s.athlete, subject.range);
                subject.only = &filters.emplace_back(Specification(s.specification).filterSet());
            }
            subjects << subject;
        }
    } else if (rangemode ? ride != NULL : context->currentRideItem() != NULL) {
        subjects << Subject { context, const_cast<RideItem*>(ride), dr, NULL, QString(), QString(), QColor() };
    } else if (!compared_) return; // or what was compared would still be there

    // the activities the chart itself is limited to, once for all of its series
    const bool ofPage = chartinfo.pagefilter && perspective_ && perspective_->isFiltered();
    if (rangemode && (chartinfo.pagefilter || !SearchFilterBox::isNull(chartinfo.filter))) {
        for (Subject &subject : subjects) {
            FilterSet fs;
            if (subject.only) fs = *subject.only;
            else {
                fs.addFilter(context->isfiltered, context->filters);
                fs.addFilter(context->ishomefiltered, context->homeFilters);
            }
            fs.addFilter(!SearchFilterBox::isNull(chartinfo.filter), SearchFilterBox::matches(subject.context, chartinfo.filter));
            if (ofPage) fs.addFilter(true, perspective_->filterlist(subject.range, false, QStringList(), subject.context));
            subject.only = &filters.emplace_back(fs);
        }
    }
    stale = false;

    // remember how many interval were selected when we refreshed
    intervals = 0;
    if (context->currentRideItem()) {
        foreach (IntervalItem*p, const_cast<RideItem*>(context->currentRideItem())->intervals()) {
            if (p != NULL && p->selected == true) intervals++;
        }
    }

    // the same for every series
    shared.declared = FormulaParameters::in(chartinfo.parameters);
    shared.values = chartinfo.values;

    // ok, we've run out of excuses, looks like we need to plot
    chart->setBackgroundColor(RGBColor(chartinfo.bgcolor));
    chart->initialiseChart(chartinfo.title, kind(), chartinfo.animate, chartinfo.legendpos, chartinfo.stack, chartinfo.orientation, chartinfo.scale);

    compared_ = comparing();
    if (subjects.count() == 1) draw(subjects[0]);
    else draw(subjects);

    // all done
    chart->finaliseChart();
}

// run the program of a series for a ride or dates, and prepare what it returns
void
UserChart::compute(GenericSeriesInfo &series, const Subject &subject)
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
    ucd->compute(subject.ride, Specification(), subject.range);
    series.xseries = ucd->x.asNumeric();
    series.yseries = ucd->y.asNumeric();
    series.fseries = ucd->f.asString();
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
    if (xsmooth >= 2) {
        series.xseries = Utils::smooth_sma(series.xseries, GC_SMOOTH_CENTERED, xsmooth, 3);
        series.yseries = Utils::sample(series.yseries, 3);
    }
    if (ysmooth >= 2) {
        series.yseries = Utils::smooth_sma(series.yseries, GC_SMOOTH_CENTERED, ysmooth, 3);
        series.xseries = Utils::sample(series.xseries, 3);
    }

    // DATE groupby (applies to date axis)
    int xgroupby=0, ygroupby=0;
    if (ax != -1 && axisinfo[ax].groupby != 0 && axisinfo[ax].type == GenericAxisInfo::DATERANGE) xgroupby=axisinfo[ax].groupby;
    if (ay != -1 && axisinfo[ay].groupby != 0 && axisinfo[ay].type == GenericAxisInfo::DATERANGE) ygroupby=axisinfo[ay].groupby;


    // groupBy uses pass by reference and will update what is passed
    // we update the ucd result as its used elsewhere
    if (xgroupby > 0) groupBy(xgroupby, series.aggregateby, series.xseries, series.yseries, barred(kind()));
    if (ygroupby > 0) groupBy(ygroupby, series.aggregateby, series.yseries, series.xseries, barred(kind()));

    // this is a bit of a hack, but later processing references ucd->x and y, so we
    // update them since they have been smoothed/aggregated.
    if (xsmooth >= 2 || ysmooth >= 2 || ygroupby > 0 || xgroupby > 0) {
        ucd->x.asNumeric() = series.xseries;
        ucd->y.asNumeric() = series.yseries;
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
        QColor min=RGBColor(QColor(series.color));
        QColor max=GCColor::invertColor(RGBColor(chartinfo.bgcolor));
        for(int i=0; i<series.labels.count(); i++) {
            const double own = series.pointcolors.value(i, -1); // less than 0 if it has none
            if (own >= 0) {
                series.colors << QColor(QRgb(own)).name();
                continue;
            }
            QColor color = QColor(min.red() + (double(max.red()-min.red()) * (i/double(series.labels.count()))),
                          min.green() + (double(max.green()-min.green()) * (i/double(series.labels.count()))),
                          min.blue() + (double(max.blue()-min.blue()) * (i/double(series.labels.count()))));

            series.colors << color.name();
        }
    }
}

// names for the x values of a series, along the axis of a bar chart
QStringList
UserChart::categories(const GenericSeriesInfo &series, const GenericAxisInfo &axis) const
{
    QStringList names;

    // DATERANGE values are days from 01-01-1900
    QDateTime earliest(QDate(1900,01,01), QTime(0,0,0), QTimeZone::LocalTime);

    UserChartData *ucd = static_cast<UserChartData*>(series.user1);
    switch (axis.type) {
        case GenericAxisInfo::TIME:
            for(int i=0; i<ucd->x.asNumeric().count(); i++) names << time_to_string(ucd->x.asNumeric()[i], true);
            break;
        case GenericAxisInfo::DATERANGE: {

                // date labels, date, week #, month name, year
                QString dateformat= "dd MMM yy";
                int ax=GenericAxisInfo::findAxis(axisinfo, series.xname); // lookup axisinfo
                if (ax != -1 && axisinfo[ax].groupby != 0 && axisinfo[ax].type == GenericAxisInfo::DATERANGE)  {

                    // date format depends on how data was grouped
                    switch(axisinfo[ax].groupby) {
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
                }
                else if (ucd->x.asNumeric().count() > 1) {
                    // the program may have grouped them itself
                    bool months = true, years = true;
                    foreach (double x, ucd->x.asNumeric()) {
                        const QDate day = earliest.date().addDays(x);
                        months &= day.day() == 1;
                        years &= day.dayOfYear() == 1;
                    }
                    if (years || months) dateformat = years ? "yyyy" : "MMM yy";
                }
                // create the labels
                for(int i=0; i<ucd->x.asNumeric().count(); i++)
                    names << earliest.addDays(ucd->x.asNumeric()[i]).toString(dateformat);
            }
            break;
        default:
            for(int i=0; i<ucd->x.asString().count(); i++) names << ucd->x.asString()[i];
            break;
    }
    return names;
}

// When there are lines and bars on a chart they go by the same places along the x axis: those of all the
// series on it, in order, or as they come if they are names. Says what the places of each such axis are called
QHash<QString, QStringList>
UserChart::lineUp(QList<GenericSeriesInfo> &all) const
{
    QHash<QString, QStringList> named;
    QStringList axes;
    if (!barred(kind())) return named;
    foreach (const GenericSeriesInfo &series, all)
        if (!barred(series.draw) && !axes.contains(series.xname)) axes << series.xname;

    foreach (const QString &name, axes) {
        const int ax = GenericAxisInfo::findAxis(axisinfo, name);
        const GenericAxisInfo axis = ax == -1 ? GenericAxisInfo() : axisinfo[ax];

        typedef QPair<double, int> Place;       // the second to be at the same one goes with the second
        QMap<Place, QString> known;
        QHash<QString, int> order;              // of names
        QVector<QVector<Place>> at(all.count());
        for (int i=0; i<all.count(); i++) {
            if (all[i].xname != name) continue;
            const bool number = static_cast<UserChartData*>(seriesinfo[i].user1)->x.isNumber;
            QStringList names = categories(seriesinfo[i], axis);
            if (all[i].yseries.count() < seriesinfo[i].yseries.count()) { // zeros were left out
                for (int k=0, n=0; k<seriesinfo[i].yseries.count() && n<names.count(); k++) {
                    if (seriesinfo[i].yseries[k] == 0) names.removeAt(n);
                    else n++;
                }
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
        for (int k=0; k<places.count(); k++) number[places[k]] = k;

        for (int i=0; i<all.count(); i++) {
            GenericSeriesInfo &series = all[i];
            if (series.xname != name) continue;
            if (!barred(series.draw)) {
                series.xseries.resize(at[i].count());
                for (int k=0; k<at[i].count(); k++) series.xseries[k] = number[at[i][k]];
                continue;
            }
            // nothing is not the same as zero, unless it is a part of something
            QVector<double> y(places.count(), kind() == GC_CHART_BAR ? std::numeric_limits<double>::quiet_NaN() : 0.0);
            QVector<QString> from(series.fseries.isEmpty() ? 0 : places.count());
            for (int k=0; k<at[i].count(); k++) {
                y[number[at[i][k]]] = series.yseries[k];
                if (k < series.fseries.count()) from[number[at[i][k]]] = series.fseries[k];
            }
            series.yseries = y;
            series.fseries = from;
        }
    }
    return named;
}

// a line goes from one to the next there is, where bars leave a gap
void
UserChart::skipZeros(GenericSeriesInfo &series)
{
    if (!series.skipzeros || barred(series.draw)) return;
    int n = 0;
    for (int i=0; i<series.yseries.count() && i<series.xseries.count(); i++) {
        if (series.yseries[i] == 0) continue;
        series.xseries[n] = series.xseries[i];
        if (i < series.pointcolors.count()) series.pointcolors[n] = series.pointcolors[i];
        if (i < series.fseries.count()) series.fseries[n] = series.fseries[i];
        series.yseries[n++] = series.yseries[i];
    }
    series.xseries.resize(n);
    series.yseries.resize(n);
    if (series.fseries.count() > n) series.fseries.resize(n);
    if (series.pointcolors.count() > n) series.pointcolors.resize(n);
}

// how a series is drawn, which it may say itself unless the chart is a pie
int
UserChart::drawnAs(const GenericSeriesInfo &series) const
{
    if (series.draw == 0 || chartinfo.type == GC_CHART_PIE) return chartinfo.type;
    return series.draw == GC_CHART_BAR && barred(chartinfo.type) ? chartinfo.type : series.draw; // stacked, or not
}

// the type of the chart once each series has had its say
int
UserChart::kind() const
{
    if (chartinfo.type == GC_CHART_PIE || seriesinfo.isEmpty()) return chartinfo.type;
    bool any = false;
    foreach (const GenericSeriesInfo &series, seriesinfo) any |= barred(drawnAs(series));
    return any == barred(chartinfo.type) ? chartinfo.type : any ? GC_CHART_BAR : GC_CHART_LINE;
}

// one ride, or one range of dates
void
UserChart::draw(const Subject &subject)
{
    // now generate the series data
    QList<GenericSeriesInfo> all;
    for (int ii=0; ii<seriesinfo.count(); ii++) {

        // get a reference to it as we update it
        GenericSeriesInfo &series = seriesinfo[ii];
        compute(series, subject);

        GenericSeriesInfo add = series;
        add.user1 = NULL;
        add.size = int(series.size);
        add.draw = drawnAs(series);
        skipZeros(add);
        all << add;
    }

    // data now generated so can add curves
    const QHash<QString, QStringList> places = lineUp(all);
    foreach (const GenericSeriesInfo &series, all) chart->addCurve(series);

    foreach (GenericAxisInfo axis, axisinfo) {

        double min=-1,max=-1;
        if (axis.fixed) {
            min = axis.min();
            max = axis.max() > min ? axis.max() : -1; // or it fits the data
        }

        // force plot marker color for x-axis, helps to refresh after
        // config has changed. might be a better way to handle this but
        // it works for now.
        if (axis.orientation == Qt::Horizontal)  axis.labelcolor = axis.axiscolor = GColor(CPLOTMARKER);

        // on a user chart the series sets the categories for a bar chart
        // find the first series for this axis and set the categories
        // to the x series values.
        if ((barred(kind())) && axis.orientation == Qt::Horizontal) {
            // find the first series for axis.name
            foreach(GenericSeriesInfo s, seriesinfo) {
                if (s.xname == axis.name && s.user1) {

                    axis.categories = places.contains(axis.name) ? places[axis.name] : categories(s, axis);
                    axis.type =  GenericAxisInfo::CATEGORY;
                    break;
                }
            }
        }

        // we do NOT set align, this is managed in generic plot on our behalf
        chart->configureAxis(axis.name, axis.visible, -1, min, max, axis.type,
                             axis.labelcolor.name(), axis.axiscolor.name(), axis.log, axis.categories);
    }
}

// Several, from the compare pane. Every program is run for each of them, and what they return
// is lined up: dates count from the start of each range, and bars with the same name go together
void
UserChart::draw(const QVector<Subject> &subjects)
{
    const int kind = this->kind();
    const bool bars = barred(kind);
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
    foreach (const Subject &subject, subjects) {
        for (int i=0; i<seriesinfo.count(); i++) seriesinfo[i].xseries = seriesinfo[i].yseries = QVector<double>(); // of the one before
        const int first = all.count();
        for (int i=0; i<seriesinfo.count(); i++) {
            compute(seriesinfo[i], subject);

            GenericSeriesInfo series = seriesinfo[i];
            series.user1 = NULL;
            series.subject = subject.id;
            series.who = subject.name;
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

        for (int i=first; i<all.count(); i++) {
            GenericSeriesInfo &series = all[i];
            if (!dated(series.xname)) continue;
            const int groupby = grouping(series.xname);
            if (bars && groupby == GenericAxisInfo::NONE) continue;
            auto counted = [&](double x) { return double(groupForDate(groupby, epoch.addDays(x)) - groupForDate(groupby, start)); };
            series.dates = series.xseries;
            for (double &x : series.xseries) x = counted(x);
            for (GenericAnnotationInfo &note : series.annotations) {
                if (note.type == GenericAnnotationInfo::VLine) note.value = counted(note.value);
                if (note.type == GenericAnnotationInfo::Voronoi) for (double &x : note.vx) x = counted(x);
                if (note.type == GenericAnnotationInfo::VBands) for (double &x : note.starts) x = counted(x);
            }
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
                const QVector<int> &here = at[n++];
                // nothing is not the same as zero, unless it is a part of something
                const bool bar = pie || barred(series.draw);
                QVector<double> y(count, kind == GC_CHART_BAR || !bar ? std::numeric_limits<double>::quiet_NaN() : 0.0);
                QVector<QString> from(series.fseries.isEmpty() ? 0 : count);
                QStringList labels, colors;
                for (int i=0; i<count; i++) labels << (dates ? QString(" ") : names[i]); // one that is empty is said to be blank
                for (int i=0; i<here.count(); i++) {
                    y[here[i] - least] = series.yseries[i];
                    if (i < series.fseries.count()) from[here[i] - least] = series.fseries[i];
                    if (dates) labels[here[i] - least] = series.labels.value(i);
                }
                if (pie) {
                    const QColor low = RGBColor(QColor(series.color)), high = GCColor::invertColor(RGBColor(chartinfo.bgcolor));
                    for (int i=0; i<count; i++) {
                        if (marked.contains(names[i])) { colors << marked[names[i]]; continue; }
                        const double part = i / double(count);
                        colors << QColor(low.red() + (high.red()-low.red()) * part, low.green() + (high.green()-low.green()) * part, low.blue() + (high.blue()-low.blue()) * part).name();
                    }
                    series.colors = colors;
                }
                series.yseries = y;
                series.fseries = from;
                series.labels = labels;
                if (!bar) { // a line goes from one to the next there is
                    series.xseries.clear();
                    series.yseries.clear();
                    series.fseries.clear();
                    series.dates.clear();
                    for (int i=0; i<count; i++) {
                        if (std::isnan(y[i])) continue;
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
            if (!barred(series.draw)) continue;
            QVector<double> &sum = stacks[QString("%1/%2/%3").arg(series.subject, series.xname, chartinfo.stack ? series.name : QString())];
            if (sum.count() < series.yseries.count()) sum.resize(series.yseries.count());
            for (int i=0; i<series.yseries.count(); i++) if (series.yseries[i] > 0) sum[i] += series.yseries[i];
        }
        double highest = 0;
        foreach (const QVector<double> &sum, stacks) foreach (double y, sum) highest = qMax(highest, y);
        foreach (const GenericSeriesInfo &series, all) if (barred(series.draw)) totals[series.yname] = highest;
    }

    foreach (const GenericSeriesInfo &series, all) chart->addCurve(series);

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


// dates are always days since 1900,1,1 at this point as they
// were returned by the datafilter. later on (notably after the
// genericchart has intervened) they are converted to MSsincetheEpoch
// but at this point, we have days since Jan 1 1900
void
UserChart::groupBy(int groupby, int aggregateby, QVector<double> &xseries, QVector<double> &yseries, bool fillzero)
{
    // used to aggregate
    double aggregate=0;
    long lastgroup=0;
    long groupcount=0;

    QVector<double> newx, newy;

    QDate epoch(1900,1,1);

    for(int i=0; i<xseries.count() && i <yseries.count(); i++) {

        // value
        double value = yseries[i];

        // date
        QDate date = epoch.addDays(xseries[i]);
        long group=groupForDate(groupby, date);

        // first entry needs to set group
        if (lastgroup == 0) lastgroup = group;

        // when the group changes we save last seen value
        // assumes in date order, we could sort first (?)
        if (group != lastgroup && groupcount > 0) {

            newx << epoch.daysTo(dateForGroup(groupby, lastgroup));
            newy << aggregate;

            if (fillzero) {

                // we fill gaps with zero for some chart types
                // notably category based charts e.g. bar chart
                for(int j=lastgroup+1; j<group;j++) {
                    newx << epoch.daysTo(dateForGroup(groupby, j));
                    newy << 0;
                }
            }

            aggregate = 0;
            lastgroup = group;
            groupcount = 0;
        }

        // lets aggregate for this group
        switch (aggregateby) {
        case RideMetric::Total:
        case RideMetric::RunningTotal:
            aggregate += value;
            break;
        case RideMetric::Average:
            {
            // simple mean, no accounting for duration of ride etc
            aggregate = ((aggregate * groupcount) + value) / (groupcount+1);
            break;
            }
        case RideMetric::Low:
            if (value < aggregate) aggregate = value;
            break;
        case RideMetric::Peak:
            if (value > aggregate) aggregate = value;
            break;
        case RideMetric::MeanSquareRoot:
            if (value) aggregate = sqrt((pow(aggregate,2)*groupcount + pow(value,2)*value)/(groupcount+1));
            break;
        }

        groupcount++;
    }

    if (groupcount >0) {

        // pick up on last one
        newx << epoch.daysTo(dateForGroup(groupby, lastgroup));
        newy << aggregate;
    }

    // replace
    xseries = newx;
    yseries = newy;
}

long
UserChart::groupForDate(int groupby, QDate date)
{
    switch(groupby) {
    case GenericAxisInfo::WEEK:
        {
        return Periods::group(Periods::Week, date);
        }
    case GenericAxisInfo::MONTH: return (date.year()*12) + (date.month()-1);
    case GenericAxisInfo::YEAR:  return date.year();
    case GenericAxisInfo::DAY:
    default:
        return date.toJulianDay();
    }
}

QDate
UserChart::dateForGroup(int groupby, long group)
{
    switch(groupby) {
    case GenericAxisInfo::WEEK:
        {
        return Periods::groupStart(Periods::Week, group);
        }
    case GenericAxisInfo::MONTH:
        {
            int year = group/12;
            int month = group - (year*12);
            return QDate(year, month+1, 1);
        }
    case GenericAxisInfo::YEAR:
        {
            return QDate(group, 1, 1);
        }
    case GenericAxisInfo::DAY:
    default:
        return QDate::fromJulianDay(group);
    }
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
UserChart::settings() const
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
    out << "\"orientation\": "   << chartinfo.orientation << ",\n";
    out << "\"bgcolor\": \""       << chartinfo.bgcolor.name() << "\", \n";
    if (chartinfo.kind != "") out << "\"kind\": \"" << chartinfo.kind << "\",\n";
    if (chartinfo.parameters != "") out << "\"parameters\": \"" << Utils::jsonprotect2(chartinfo.parameters) << "\",\n";
    if (chartinfo.values.count()) out << "\"values\": " << valuesToJson(chartinfo.values) << ",\n";
    if (chartinfo.filter != "") out << "\"filter\": \"" << Utils::jsonprotect2(chartinfo.filter) << "\",\n";
    if (chartinfo.pagefilter) out << "\"pagefilter\": true,\n";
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
        if (series.nameis != "") out << "\"nameis\": \"" << Utils::jsonprotect2(series.nameis) << "\", ";
        if (series.xis != "") out << "\"xis\": \"" << Utils::jsonprotect2(series.xis) << "\", ";
        if (series.yis != "") out << "\"yis\": \"" << Utils::jsonprotect2(series.yis) << "\", ";
        if (series.colorfollows) out << "\"colorfollows\": true, ";
        if (series.drawfollows) out << "\"drawfollows\": true, ";
        if (series.skipzeros) out << "\"skipzeros\": true, ";
        if (series.barlabels) out << "\"barlabels\": true, ";
        if (series.draw) out << "\"draw\": " << series.draw << ", ";
        out << "\"line\": "      << series.line << ", ";
        out << "\"symbol\": "    << series.symbol << ", ";
        out << "\"size\": "      << series.size << ", ";
        out << "\"color\": \""   << series.color << "\", ";
        out << "\"opacity\": "   << series.opacity << ", ";
        out << "\"legend\": "    << (series.legend ? "true" : "false") << ", ";
        out << "\"opengl\": "    << (series.opengl ? "true" : "false") << ", ";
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
UserChart::applySettings(QString x)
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

    // array of series, but userchartdata needs to be deleted
    foreach(GenericSeriesInfo series, seriesinfo)
        if (series.user1 != NULL)
            delete static_cast<UserChartData*>(series.user1);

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
        add.draw = series["draw"].toInt();
        add.nameis = Utils::jsonunprotect2(series["nameis"].toString());
        add.xis = Utils::jsonunprotect2(series["xis"].toString());
        add.yis = Utils::jsonunprotect2(series["yis"].toString());
        add.colorfollows = series["colorfollows"].toBool();
        add.drawfollows = series["drawfollows"].toBool();
        add.barlabels = series["barlabels"].toBool();
        add.skipzeros = series["skipzeros"].toBool();
        add.line = series["line"].toInt();
        add.symbol = series["symbol"].toInt();
        add.size = series["size"].toDouble();
        add.color = series["color"].toString();
        add.opacity = series["opacity"].toDouble();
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
        add.log = axis["log"].toBool();
        add.minorgrid = axis["minorgrid"].toBool();
        add.majorgrid = axis["majorgrid"].toBool();
        add.labelcolor = QColor(axis["labelcolor"].toString());
        add.axiscolor = QColor(axis["axiscolor"].toString());
        if (axis.contains("smooth")) add.smooth = axis["smooth"].toDouble();
        else add.smooth = 0;
        if (axis.contains("groupby")) add.groupby = static_cast<GenericAxisInfo::AxisGroupBy>(axis["groupby"].toInt());
        else add.groupby = GenericAxisInfo::NONE;

        axisinfo.append(add);
    }

    // update configuration widgets to reflect new settings loaded
    settingsTool_->setSaid(QString());
    settingsTool_->refreshChartInfo();
    settingsTool_->refreshSeriesTab();
    settingsTool_->refreshAxesTab();

    // config changed...
    chartConfigChanged();
}

// Its name, dates and look stay, and the data that the user chose if the other kind has a use for it
void
UserChart::setKind(const QString &id)
{
    const ChartKind was = ChartKind::find(chartinfo.kind, rangemode), kind = ChartKind::find(id, rangemode);
    const bool empty = seriesinfo.isEmpty() && chartinfo.parameters == "";
    const ChartMade now { chartinfo.type, chartinfo.parameters, chartinfo.values, seriesinfo, axisinfo };
    const QString before = settings();

    ChartMade made = kind.make(rangemode);
    const QStringList kept = empty ? QStringList() : kind.use(made, ChartKind::chosen(was, now, rangemode), rangemode);

    foreach(const GenericSeriesInfo &series, seriesinfo) if (series.user1 != NULL) delete static_cast<UserChartData*>(series.user1);
    chartinfo.kind = kind.id;
    if (empty) chartinfo.pagefilter = rangemode;
    chartinfo.type = made.type;
    chartinfo.orientation = Qt::Vertical;
    chartinfo.stack = false;
    chartinfo.intervalrefresh = made.intervals;
    chartinfo.parameters = made.parameters;
    chartinfo.values = made.values;
    seriesinfo = made.series;
    axisinfo = made.axes;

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
UserChartSettings::UserChartSettings(Context *context, bool rangemode, GenericChartInfo &chart, QList<GenericSeriesInfo> &series, QList<GenericAxisInfo> &axes) :
  QWidget(NULL), context(context), rangemode(rangemode), chartinfo(chart), seriesinfo(series), axisinfo(axes), updating(false), blocked(false)
{
    HelpWhatsThis *helpConfig = new HelpWhatsThis(this);
    this->setWhatsThis(helpConfig->getWhatsThisText(HelpWhatsThis::Chart_User));

    setMinimumHeight(500*dpiYFactor);
    setMinimumWidth(550*dpiXFactor); // the data tab needs 500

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
    QScrollArea *kindScroller = new QScrollArea(this);
    kindScroller->setWidgetResizable(true);
    kindScroller->setFrameStyle(QFrame::NoFrame);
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
    kindScroller->setWidget(kindPage);
    tabs->addTab(kindScroller, tr("Chart Type"));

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
    QScrollArea *dataScroller = new QScrollArea(this);
    dataScroller->setWidgetResizable(true);
    dataScroller->setFrameStyle(QFrame::NoFrame);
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
    dataScroller->setWidget(dataPage);
    dataScroller->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    dataScroller->setMinimumWidth(500 *dpiXFactor); // or the buttons are cut off
    tabs->addTab(dataScroller, tr("Data"));
    connect(options, &ChartOptions::changed, this, &UserChartSettings::optionsChanged);

    // Axes & Layout tab, which is added after the dates
    QWidget *cs= new QWidget(this);
    QVBoxLayout *vf = new QVBoxLayout(cs);
    QFormLayout *cf = new QFormLayout();
    vf->addLayout(cf);
    vf->addStretch();

    // laying out the chart tab
    cf->addRow("  ", (QWidget*)NULL);
    title = new QLineEdit(this);
    cf->addRow(tr("Sub-title"), title);
    description = new QTextEdit(this);
    description->setAcceptRichText(false);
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
    legpos->addItem(tr("None"), 4);
    legpos->addItem(tr("Top"), 2);
    legpos->addItem(tr("Left"), 1);
    legpos->addItem(tr("Right"), 3);
    legpos->addItem(tr("Bottom"), 0);
    legpos->setCurrentIndex(1); // top is default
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

    intervalrefresh = new QCheckBox(tr("Refresh for intervals"), this);
    intervalrefresh->setChecked(chart.intervalrefresh);
    cf->addRow(" ", intervalrefresh);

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

    tabs->addTab(cs, tr("Axes && Layout"));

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
    axisTable->setMinimumHeight(90 *dpiYFactor);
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
    index=orientation->findData(chartinfo.orientation);
    if (index >= 0) orientation->setCurrentIndex(index);
    else orientation->setCurrentIndex(0);
    scale->setValue(1 + ((chartinfo.scale-1)*2)); // 1-5 mapped to 1-7, where scale is 1,1.5,2,2.5,3,3.5,4,4.5,5
    intervalrefresh->setChecked(chartinfo.intervalrefresh);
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
    chartinfo.orientation = orientation->itemData(orientation->currentIndex()).toInt();
    chartinfo.scale = 1 + ((scale->value() - 1) * 0.5);
    chartinfo.intervalrefresh = intervalrefresh->isChecked();
    chartinfo.bgcolor = bgcolor->getColor().name();

    // we need to refresh whenever stuff changes....
    if (refresh) emit chartConfigChanged();

    blocked = false; // now we can process another...
}

// the first of these names that no other series has. Those after it that were not typed make way for it
void
UserChartSettings::nameApart(GenericSeriesInfo &series, int index) const
{
    const QString name = series.name;
    for (int n=1; ; n++) {
        bool taken = false;
        for (int i=0; i<seriesinfo.count() && !taken; i++)
            taken = i != index && (index < 0 || i < index || seriesinfo[i].nameis == "") && seriesinfo[i].name == series.name;
        if (!taken) return;
        series.name = series.nameis != "" ? QString("%1 (%2)").arg(name).arg(n+1) : QString("%1_%2").arg(name).arg(n);
    }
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

bool
UserChartSettings::edit(GenericSeriesInfo &series, int index)
{
    QStringList colors;
    for (int i=0; i<seriesinfo.count(); i++) if (i != index) colors << seriesinfo[i].color;
    bool grouped = false; // by its axis, as was done before trend()
    foreach (const GenericAxisInfo &axis, axisinfo) grouped |= axis.groupby != GenericAxisInfo::NONE;

    EditUserSeriesDialog dialog(context, rangemode, series, shared(), colors, grouped);
    if (!dialog.exec()) return false;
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
    for (int i : order) {
        own = FormulaParameters { FormulaParameters::in(seriesinfo[i].string1), seriesinfo[i].values };
        if (!ChartNames::subject(own) || seriesinfo[i].nameis == "") continue;
        add = seriesinfo[i];
        add.user1 = add.user2 = add.user3 = add.user4 = NULL;
        break;
    }
    if (add.string1 == "") {
        QString period = "week";
        for (const FormulaParameter &p : shared.declared) if (p.kind == FormulaParameter::Period) period = p.name;
        add = ChartKind::curve(rangemode, rangemode ? "Distance" : "POWER", period, QStringList());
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
    warning->setVisible(ChartKind::written(ChartKind::find(chartinfo.kind, rangemode),
                                           ChartMade { chartinfo.type, chartinfo.parameters, chartinfo.values, seriesinfo, axisinfo }, rangemode));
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

void
UserChartSettings::refreshAxesTab()
{
    // first lets create a list of what we think we need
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
                if (of && ChartNames::isTime(of->kind, of->allowed(series.values.value(of->name)).toString())) found.type = GenericAxisInfo::TIME;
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
            found.axiscolor = QColor(series.color);// string vs qcolor .. but why? xxx fixme
            found.labelcolor = QColor(series.color);// string vs qcolor .. but why? xxx fixme
            want << found;
            have << series.yname;
        }
    }
    axisinfo = want;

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
    datalabels = new QCheckBox(tr("Show Data Labels"), this);
    mf->addRow("", datalabels);
    legend = new QCheckBox(tr("Show on Legend"), this);
    mf->addRow("", legend);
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
    line->setCurrentIndex(qMax(0, line->findData(series.line)));
    const int index = symbol->findData(series.symbol);
    symbol->setCurrentIndex(index >= 0 ? index : 1); // circle if not set
    size->setValue(series.size);
    legend->setChecked(series.legend);
    datalabels->setChecked(series.datalabels);
    opacity->setValue(series.opacity);
    fill->setChecked(series.fill);
    skipzeros->setChecked(series.skipzeros);
    aggregate->setCurrentIndex(series.aggregateby);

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
        const FormulaParameter *of = ChartNames::subject(FormulaParameters { declares, series.values });
        if (!of) return;
        series.nameis = of->name;
        series.yis = of->name + ".unit";
        series.colorfollows = series.drawfollows = true;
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

void
EditUserSeriesDialog::look()
{
    if (name->text() != series.name) name->setText(series.name);
    if (yname->text() != series.yname) yname->setText(series.yname);
    draw->setCurrentIndex(qMax(0, draw->findData(series.draw)));
    color->setColor(QColor(series.color));
    ownButton->setVisible(ChartNames::subject(FormulaParameters { declares, series.values }) && !(series.nameis != "" && series.yis != "" && series.colorfollows && series.drawfollows));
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
    switch(axistype->currentIndex()) {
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
