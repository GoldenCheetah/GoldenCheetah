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

#include "OverviewItems.h"

#include "AbstractView.h"
#include "Athlete.h"
#include "RideCache.h"
#include "IntervalItem.h"

#include "Zones.h"
#include "HrZones.h"
#include "PaceZones.h"

#include "PMCData.h"
#include "RideMetadata.h"
#include "SpecialFields.h"

#include "DataFilter.h"
#include "Utils.h"
#include "TimeUtils.h"
#include "AthleteTab.h"
#include "LTMTool.h"
#include "RideNavigator.h"

#include "UserChartOverviewItem.h"

#include <cmath>

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>

bool
OverviewItemConfig::registerItems()
{
    // get the factory
    ChartSpaceItemRegistry &registry = ChartSpaceItemRegistry::instance();

    // Register      TYPE                          SHORT                      DESCRIPTION                                        SCOPE            CREATOR
    registry.addItem(OverviewItemType::USERCHART,  QObject::tr("User Chart"), QObject::tr("User defined interactive chart"),     OverviewScope::ANALYSIS|OverviewScope::TRENDS|OverviewScope::PLAN, UserChartOverviewItem::create);
    registry.addItem(OverviewItemType::METRIC,     QObject::tr("Metric"),     QObject::tr("Metric and Sparkline"),               OverviewScope::ANALYSIS|OverviewScope::TRENDS|OverviewScope::PLAN, MetricOverviewItem::create);
    registry.addItem(OverviewItemType::KPI,        QObject::tr("KPI"),        QObject::tr("KPI calculation and progress bar"),   OverviewScope::ANALYSIS|OverviewScope::TRENDS|OverviewScope::PLAN, KPIOverviewItem::create);
    registry.addItem(OverviewItemType::DATATABLE,  QObject::tr("Table"),      QObject::tr("Table of data"),                      OverviewScope::ANALYSIS|OverviewScope::TRENDS|OverviewScope::PLAN, DataOverviewItem::create);
    registry.addItem(OverviewItemType::TOPN,       QObject::tr("Bests"),      QObject::tr("Ranked list of bests"),               OverviewScope::TRENDS|OverviewScope::PLAN,                         TopNOverviewItem::create);
    registry.addItem(OverviewItemType::META,       QObject::tr("Metadata"),   QObject::tr("Metadata and Sparkline"),             OverviewScope::ANALYSIS,                                           MetaOverviewItem::create);
    registry.addItem(OverviewItemType::ZONE,       QObject::tr("Zones"),      QObject::tr("Zone Histogram"),                     OverviewScope::ANALYSIS|OverviewScope::TRENDS|OverviewScope::PLAN, [](ChartSpace *parent) -> ChartSpaceItem* { return UserChartOverviewItem::zones(parent, ZoneOverviewItem::tr("Power Zones"), RideFile::watts, false); });
    registry.addItem(OverviewItemType::RPE,        QObject::tr("RPE"),        QObject::tr("RPE Widget"),                         OverviewScope::ANALYSIS,                                           RPEOverviewItem::create);
    registry.addItem(OverviewItemType::INTERVAL,   QObject::tr("Intervals"),  QObject::tr("Interval Bubble Chart"),              OverviewScope::ANALYSIS,                                           IntervalOverviewItem::createInterval);
    registry.addItem(OverviewItemType::ACTIVITIES, QObject::tr("Activities"), QObject::tr("Activities Bubble Chart"),            OverviewScope::TRENDS|OverviewScope::PLAN,                         IntervalOverviewItem::createActivities);
    registry.addItem(OverviewItemType::PMC,        QObject::tr("PMC"),        QObject::tr("PMC Status Summary"),                 OverviewScope::ANALYSIS,                                           PMCOverviewItem::create);
    registry.addItem(OverviewItemType::ROUTE,      QObject::tr("Route"),      QObject::tr("Route Summary"),                      OverviewScope::ANALYSIS,                                           RouteOverviewItem::create);
    registry.addItem(OverviewItemType::DONUT,      QObject::tr("Donut"),      QObject::tr("Metric breakdown by category"),       OverviewScope::TRENDS|OverviewScope::PLAN,                         [](ChartSpace *parent) -> ChartSpaceItem* { return UserChartOverviewItem::donut(parent, DonutOverviewItem::tr("Sport"), "ride_count", "Sport"); });

    return true;
}

using namespace ChartEngine;

static void setFilter(ChartSpaceItem *item, Specification &spec)
{
    // trends view filter
    if (item->parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN)) {

        // general filters
        FilterSet fs;
        fs.addFilter(item->parent->context->isfiltered, item->parent->context->filters);
        fs.addFilter(item->parent->context->ishomefiltered, item->parent->context->homeFilters);

        // property gets set after chartspace is initialised, so when we start up its not
        // available, but comes later...
        if (item->parent->window->myPerspective != NULL)
            fs.addFilter(item->parent->window->myPerspective->isFiltered(), item->parent->window->myPerspective->filterlist(item->parent->myDateRange));

        // local filter
        fs.addFilter(item->datafilter != "", SearchFilterBox::matches(item->parent->context, item->datafilter));
        spec.setFilterSet(fs);
    }
    return;
}

RPEOverviewItem::RPEOverviewItem(ChartSpace *parent, QString name) : ChartSpaceItem(parent, name)
{
    // a META widget, "RPE" using the FOSTER modified 0-10 scale
    this->type = OverviewItemType::RPE;

    sparkline = new Sparkline(this, name);
    rperating = new RPErating(this, name);

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();

}

RPEOverviewItem::~RPEOverviewItem()
{
    delete rperating;
    delete sparkline;
}

KPIOverviewItem::KPIOverviewItem(ChartSpace *parent, QString name, double start, double stop, QString program, QString units, bool istime) : ChartSpaceItem(parent, name)
{
    this->type = OverviewItemType::KPI;
    this->start = start;
    this->stop = stop;
    this->program = program;
    this->units = units;
    this->istime = istime;

    value ="";
    progressbar = new ProgressBar(this, start, stop, value.toDouble());

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();
}

KPIOverviewItem::~KPIOverviewItem()
{
    // delete progress bar; //XXX todo
    delete progressbar;
}

DataOverviewItem::DataOverviewItem(ChartSpace *parent, QString name, QString program) : ChartSpaceItem(parent, name)
{
    this->type = OverviewItemType::DATATABLE;
    this->program = program;

    lastsort = -1;
    lastorder = Qt::AscendingOrder;

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();

    scrollbar = new VScrollBar(this, parent);

    // refresh when interval events happen (only on analysis view)
    if (parent->scope == OverviewScope::ANALYSIS) {
        //connect(parent->context, SIGNAL(intervalSelected()), this, SLOT(intervalSelectRefresh()));
        //connect(parent->context, SIGNAL(intervalsChanged()), this, SLOT(intervalSelectRefresh()));
        //connect(parent->context, SIGNAL(intervalsUpdate(RideItem*)), this, SLOT(intervalSelectRefresh()));
        connect(parent->context, SIGNAL(intervalHover(IntervalItem*)), this, SLOT(intervalHover(IntervalItem*)));
        //connect(parent->context, SIGNAL(intervalZoom(IntervalItem*)), this, SLOT(intervalSelectRefresh()));
        //connect(parent->context, SIGNAL(intervalItemSelectionChanged(IntervalItem*)), this, SLOT(intervalSelectRefresh()));
    }
}

DataOverviewItem::~DataOverviewItem()
{
}

#define DATA_TABLE_TOTALS      1
#define DATA_TABLE_AVERAGES    2
#define DATA_TABLE_MAXIMUMS    3
#define DATA_TABLE_METRICS     4
#define DATA_TABLE_ZONES       5
#define DATA_TABLE_INTERVALS   6
#define DATA_TABLE_TRENDS      9

// this is the old metric configuration, now deprecated, we will look it up
// when setting the legacy metrics, as a convenience for users
#define GC_SETTINGS_SUMMARY_METRICS     "<global-general>rideSummaryWindow/summaryMetrics"

QString DataOverviewItem::getLegacyProgram(int type, DataFilterRuntime &rt, bool trends)
{
    QString program;

    // we need to aggregate on trends view
    QString prefix = trends ? "agg" : "";
    bool replace=false;

    switch(type) {

    case DATA_TABLE_TRENDS:
            program =
            "{\n"
            "\n"
            "# column names, if using metrics then best\n"
            "# to use metricname() to get correct name for locale\n"
            "# otherwise it won't translate to other languages\n"
            "names {\n"
            "    metricname(date,\n"
            "         Duration,\n"
            "         Time_Moving,\n"
            "         Distance,\n"
            "         Work,\n"
            "         W'_Work,\n"
            "         30_min_Peak_Power);\n"
            "}\n"
            "\n"
            "# column units, if using metrics then best\n"
            "# to use metricunit() function to get correct string\n"
            "# for locale and metric/imperial\n"
            "units {\n"
            "    metricunit(date,\n"
            "         Duration,\n"
            "         Time_Moving,\n"
            "         Distance,\n"
            "         Work,\n"
            "         W'_Work,\n"
            "         30_min_Peak_Power);\n"
            "}\n"
            "\n"
            "# values to display as doubles or strings\n"
            "# if using metrics always best to use asstring()\n"
            "# to convert correctly with dp, metric/imperial\n"
            "# or specific formats eg. rowing pace xx/500m\n"
            "values { \n"
            "    c(metricstrings(date),\n"
            "      metricstrings(Duration),\n"
            "      metricstrings(Time_Moving),\n"
            "      metricstrings(Distance),\n"
            "      metricstrings(Work),\n"
            "      metricstrings(W'_Work),\n"
            "      metricstrings(30_min_Peak_Power)); \n"
            "} \n"
            "\n"
            "# heat values for coloring the cell\n"
            "# must be between 0 and 1 where the\n"
            "heat { \n"
            "    c(normalize(0,0,metrics(date)),\n"
            "      normalize(0,0,metrics(Duration)),\n"
            "      normalize(0,0,metrics(Time_Moving)),\n"
            "      normalize(0,0,metrics(Distance)),\n"
            "      normalize(0,0,metrics(Work)),\n"
            "      normalize(0,0,metrics(W'_Work)),\n"
            "      normalize(0,300,metrics(30_min_Peak_Power))); \n"
            "} \n"
            "\n"
            "# Click thru for the row, we can set the file\n"
            "# this row represents. In the same way as a user chart.\n"
            "f { \n"
            "    filename();\n"
            "}\n"
            "\n"
            "}";
    break;

    case DATA_TABLE_AVERAGES:
    program =
            "{\n"
            "\n"
            "# column names, if using metrics then best\n"
            "# to use metricname() to get correct name for locale\n"
            "# otherwise it won't translate to other languages\n"
            "names { \n"
            "    metricname(Athlete_Weight,\n"
            "         Average_Speed,\n"
            "         Average_Power,\n"
            "         Average_Heart_Rate,\n"
            "         Average_Cadence);\n"
            "}\n"
            "\n"
            "# column units, if using metrics then best\n"
            "# to use metricunit() function to get correct string\n"
            "# for locale and metric/imperial\n"
            "units { \n"
            "    metricunit(Athlete_Weight,\n"
            "         Average_Speed,\n"
            "         Average_Power,\n"
            "         Average_Heart_Rate,\n"
            "         Average_Cadence);\n"
            "}\n"
            "\n"
            "# values to display as doubles or strings\n"
            "# if using metrics always best to use asstring()\n"
            "# to convert correctly with dp, metric/imperial\n"
            "# or specific formats eg. rowing pace xx/500m\n"
            "values { \n"
            "    as%1string(Athlete_Weight,\n"
            "         Average_Speed,\n"
            "         Average_Power,\n"
            "         Average_Heart_Rate,\n"
            "         Average_Cadence); \n"
            "} \n"
            "\n"
            "}\n";
    replace = true;
    break;

    case DATA_TABLE_MAXIMUMS:
    program =
            "{\n"
            "\n"
            "# column names, if using metrics then best\n"
            "# to use metricname() to get correct name for locale\n"
            "# otherwise it won't translate to other languages\n"
            "names { \n"
            "    metricname(Max_Speed,\n"
            "         Max_Power,\n"
            "         Max_Heartrate,\n"
            "         Max_Cadence,\n"
            "         Max_W'_Expended);\n"
            "}\n"
            "\n"
            "# column units, if using metrics then best\n"
            "# to use metricunit() function to get correct string\n"
            "# for locale and metric/imperial\n"
            "units { \n"
            "    metricunit(Max_Speed,\n"
            "         Max_Power,\n"
            "         Max_Heartrate,\n"
            "         Max_Cadence,\n"
            "         Max_W'_Expended);\n"
            "}\n"
            "\n"
            "# values to display as doubles or strings\n"
            "# if using metrics always best to use asstring()\n"
            "# to convert correctly with dp, metric/imperial\n"
            "# or specific formats eg. rowing pace xx/500m\n"
            "values { \n"
            "    as%1string(Max_Speed,\n"
            "         Max_Power,\n"
            "         Max_Heartrate,\n"
            "         Max_Cadence,\n"
            "         Max_W'_Expended); \n"
            "} \n"
            "\n"
            "}\n";
        replace=true;
    break;

    case DATA_TABLE_METRICS:
    {
        // get a string list of the metrics to show
        QString s;
        if (appsettings->contains(GC_SETTINGS_SUMMARY_METRICS)) s = appsettings->value(NULL, GC_SETTINGS_SUMMARY_METRICS).toString();
        else s = GC_SETTINGS_FAVOURITE_METRICS_DEFAULT;
        QStringList symbols = s.split(",");

        // convert metric symbols to names we can use in the program
        QStringList list;
        QMapIterator<QString, QString> i(rt.lookupMap);
        while (i.hasNext()) {
            i.next();
            if (symbols.contains(i.value())) list << i.key();
        }

        // generate a program
        QString metrics = list.join(",\n              ");

        program =
            "{\n"
            "\n"
            "# column names, if using metrics then best\n"
            "# to use metricname() to get correct name for locale\n"
            "# otherwise it won't translate to other languages\n"
            "names { \n"
            "    metricname(" + metrics + ");\n"
            "}\n"
            "\n"
            "# column units, if using metrics then best\n"
            "# to use metricunit() function to get correct string\n"
            "# for locale and metric/imperial\n"
            "units { \n"
            "    metricunit(" + metrics +  ");\n"
            "}\n"
            "\n"
            "# values to display as doubles or strings\n"
            "# if using metrics always best to use asstring()\n"
            "# to convert correctly with dp, metric/imperial\n"
            "# or specific formats eg. rowing pace xx/500m\n"
            "values { \n"
            "    as%1string(" + metrics + ");\n"
            "} \n"
            "\n"
            "}\n";
            replace = true;
    }
    break;

    case DATA_TABLE_INTERVALS:
    {
        // get a string list of the metrics to show
        QString s;
        if (appsettings->contains(GC_SETTINGS_FAVOURITE_METRICS)) s = appsettings->value(NULL, GC_SETTINGS_FAVOURITE_METRICS).toString();
        else s = GC_SETTINGS_FAVOURITE_METRICS_DEFAULT;
        QStringList symbols = s.split(",");

        // convert metric symbols to names we can use in the program
        QStringList list;
        list << "name";
        QMapIterator<QString, QString> i(rt.lookupMap);
        while (i.hasNext()) {
            i.next();
            if (symbols.contains(i.value())) list << i.key();
        }

        // generate a program
        QString metrics = list.join(",\n              ");

        program =
            "{\n"
            "\n"
            "# column names, if using metrics then best\n"
            "# to use metricname() to get correct name for locale\n"
            "# otherwise it won't translate to other languages\n"
            "names { \n"
            "    metricname(" + metrics + ");\n"
            "}\n"
            "\n"
            "# column units, if using metrics then best\n"
            "# to use metricunit() function to get correct string\n"
            "# for locale and metric/imperial\n"
            "units { \n"
            "    metricunit(" + metrics +  ");\n"
            "}\n"
            "\n"
            "# values to display as doubles or strings\n"
            "# if using metrics always best to use asstring()\n"
            "# to convert correctly with dp, metric/imperial\n"
            "# or specific formats eg. rowing pace xx/500m\n"
            "values { \n"
            "    c(";

            bool first=true;
            foreach(QString metric, list) {

                // commas
                if (first) first = false;
                else program += ",\n      ";

                program += "intervalstrings(" + metric + ")";
            }

            program += ");\n}\n\n";

            program +=
            "# interval names indicate which interval\n"
            "# the row represents so we can select\n"
            "# and hover over them\n"
            "i {\n"
            "    intervalstrings(name);\n"
            "}\n\n";

            program +=
            "# heatmap values are from 0-1 so we use the\n"
            "# normalize() function to calculate it for the metrics\n"
            "# in question. When we use normalize(0,0,metric) we\n"
            "# will always get no heat, you can edit the min\n"
            "# max values to set the range to set the heat color\n"
            "heat { \n"
            "    c(";

            first=true;
            foreach(QString metric, list) {

                // commas
                if (first) first = false;
                else program += ",\n      ";

                program += "normalize(0, 0, intervals(" + metric + "))";
            }

            program += ");\n}\n\n}\n";
    }
    break;

    case DATA_TABLE_ZONES:
    program =
            "{\n"
            "\n"
            "# column names, if using metrics then best\n"
            "# to use metricname() to get correct name for locale\n"
            "# otherwise it won't translate to other languages\n"
            "names { \n"
            "    c(\"Name\",\"Description\",\"Low\",\"High\",\"Time\",\"%\");\n"
            "}\n"
            "\n"
            "# column units, if using metrics then best\n"
            "# to use metricunit() function to get correct string\n"
            "# for locale and metric/imperial\n"
            "units {\n"
            "\n"
            "    c(\"\",\n"
            "      \"\",\n"
            "      zones(power,units),\n"
            "      zones(power,units), \"\", \"\");\n"
            "}\n"
            "\n"
            "# values to display as doubles or strings\n"
            "# if using metrics always best to use asstring()\n"
            "# to convert correctly with dp, metric/imperial\n"
            "# or specific formats eg. rowing pace xx/500m\n"
            "values { \n"
            "\n"
            "   c( zones(power,name),\n"
            "      zones(power,description),\n"
            "      zones(power,low),\n"
            "      zones(power,high),\n"
            "      zones(power,time),\n"
            "      zones(power,percent));\n"
            "} \n"
            "\n"
            "}\n";
    break;

    default:
    case DATA_TABLE_TOTALS:
    program =
            "{\n"
            "\n"
            "# column names, if using metrics then best\n"
            "# to use metricname() to get correct name for locale\n"
            "# otherwise it won't translate to other languages\n"
            "names { \n"
            "    metricname(Duration,\n"
            "         Time_Moving,\n"
            "         Distance,\n"
            "         Work,\n"
            "         W'_Work,\n"
            "         Elevation_Gain);\n"
            "}\n"
            "\n"
            "# column units, if using metrics then best\n"
            "# to use metricunit() function to get correct string\n"
            "# for locale and metric/imperial\n"
            "units { \n"
            "    metricunit(Duration,\n"
            "         Time_Moving,\n"
            "         Distance,\n"
            "         Work,\n"
            "         W'_Work,\n"
            "         Elevation_Gain);\n"
            "}\n"
            "\n"
            "# values to display as doubles or strings\n"
            "# if using metrics always best to use asstring()\n"
            "# to convert correctly with dp, metric/imperial\n"
            "# or specific formats eg. rowing pace xx/500m\n"
            "values { \n"
            "    as%1string(Duration,\n"
            "             Time_Moving,\n"
            "             Distance,\n"
            "             Work,\n"
            "             W'_Work,\n"
            "             Elevation_Gain); \n"
            "} \n"
            "\n"
            "}\n";
            replace = true;
    break;

    }
    return replace ? QString(program).arg(prefix) : program;
}

ChartSpaceItem *
DataOverviewItem::create(ChartSpace *parent) {

    // temporary - bit expensive, but creation is expensive anyway
    DataFilter df(parent, parent->context);

    if (parent->scope == OverviewScope::ANALYSIS) return new DataOverviewItem(parent, "Totals", getLegacyProgram(DATA_TABLE_TOTALS, df.rt, false));
    else return new DataOverviewItem(parent, "Activities", getLegacyProgram(DATA_TABLE_TRENDS, df.rt, true));
}

RouteOverviewItem::RouteOverviewItem(ChartSpace *parent, QString name) : ChartSpaceItem(parent, name)
{
    this->type = OverviewItemType::ROUTE;
    routeline = new Routeline(this, name);

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();
}

RouteOverviewItem::~RouteOverviewItem()
{
    delete routeline;
}

static const QStringList timeInZones = QStringList()
        << "time_in_zone_L1"
        << "time_in_zone_L2"
        << "time_in_zone_L3"
        << "time_in_zone_L4"
        << "time_in_zone_L5"
        << "time_in_zone_L6"
        << "time_in_zone_L7"
        << "time_in_zone_L8"
        << "time_in_zone_L9"
        << "time_in_zone_L10";

static const QStringList timeInZonesPolarized = QStringList()
        << "time_in_zone_LI"
        << "time_in_zone_LII"
        << "time_in_zone_LIII";

static const QStringList paceTimeInZones = QStringList()
        << "time_in_zone_P1"
        << "time_in_zone_P2"
        << "time_in_zone_P3"
        << "time_in_zone_P4"
        << "time_in_zone_P5"
        << "time_in_zone_P6"
        << "time_in_zone_P7"
        << "time_in_zone_P8"
        << "time_in_zone_P9"
        << "time_in_zone_P10";

static const QStringList paceTimeInZonesPolarized = QStringList()
        << "time_in_zone_PI"
        << "time_in_zone_PII"
        << "time_in_zone_PIII";

static const QStringList timeInZonesHR = QStringList()
        << "time_in_zone_H1"
        << "time_in_zone_H2"
        << "time_in_zone_H3"
        << "time_in_zone_H4"
        << "time_in_zone_H5"
        << "time_in_zone_H6"
        << "time_in_zone_H7"
        << "time_in_zone_H8"
        << "time_in_zone_H9"
        << "time_in_zone_H10";

static const QStringList timeInZonesHRPolarized = QStringList()
        << "time_in_zone_HI"
        << "time_in_zone_HII"
        << "time_in_zone_HIII";

static const QStringList timeInZonesWBAL = QStringList()
        << "wtime_in_zone_L1"
        << "wtime_in_zone_L2"
        << "wtime_in_zone_L3"
        << "wtime_in_zone_L4";

ZoneOverviewItem::ZoneOverviewItem(ChartSpace *parent, QString name, RideFile::seriestype series, bool polarized) : ChartSpaceItem(parent, name)
{
    this->type = OverviewItemType::ZONE;
    this->series = series;
    this->polarized = polarized;

    // there is nothing to point at on it
    charts = new ChartEngine::ChartGroup(this);
    charts->add();
    chartsAnswer = false;

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();

    // setup
    configChanged(0);
}

void
ZoneOverviewItem::configChanged(qint32)
{
    categories.clear();

    //
    // HEARTRATE
    //
    if (!polarized && series == RideFile::hr && parent->context->athlete->hrZones("Bike")) {
        // set the zero values
        for(int i=0; i<parent->context->athlete->hrZones("Bike")->getScheme().nzones_default; i++) {
            categories << parent->context->athlete->hrZones("Bike")->getScheme().zone_default_name[i];
        }
    }

    //
    // POWER
    //
    if (!polarized && series == RideFile::watts && parent->context->athlete->zones("Bike")) {
        // set the zero values
        for(int i=0; i<parent->context->athlete->zones("Bike")->getScheme().nzones_default; i++) {
            categories << parent->context->athlete->zones("Bike")->getScheme().zone_default_name[i];
        }
    }

    //
    // PACE
    //
    if (!polarized && series == RideFile::kph && parent->context->athlete->paceZones(false)) {
        // set the zero values
        for(int i=0; i<parent->context->athlete->paceZones(false)->getScheme().nzones_default; i++) {
            categories << parent->context->athlete->paceZones(false)->getScheme().zone_default_name[i];
        }
    }

    //
    // W'BAL and Polarized
    //
    if (series == RideFile::wbal) {
        categories << "Low" << "Med" << "High" << "Sev";
    } else if (polarized) {
        categories << "I" << "II" << "III";
    }

    percents.fill(0, categories.count());
    if (comparing) others.fill(percents);
    draw();
}

void
ZoneOverviewItem::draw()
{
    ChartSpec spec;
    spec.theme.background = Qt::transparent; // drawn on the tile
    spec.theme.labels = spec.theme.legend = parent->midfont;
    spec.legend = ChartSpec::Nowhere;

    AxisSpec zone, percent;
    zone.id = "zone";
    zone.kind = AxisSpec::Category;
    zone.vertical = false;
    zone.color = Qt::transparent;
    zone.labels = QColor(100,100,100);
    zone.categories = categories;
    percent.id = "percent";
    percent.unit = " %";
    percent.decimals = 0;
    percent.from = 0;
    percent.to = 100;
    percent.shown = false;
    spec.axes << zone << percent;

    SeriesSpec bars;
    bars.id = "time in zone";
    bars.type = SeriesSpec::Bar;
    bars.xaxis = zone.id;
    bars.yaxis = percent.id;
    bars.x = bars.y = 0;
    bars.color = series == RideFile::hr ? GColor(CHEARTRATE) : series == RideFile::wbal ? GColor(CWBAL) : series == RideFile::kph ? GColor(CSPEED) : GColor(CPOWER);
    bars.change = SeriesSpec::Morph;
    bars.values = true;
    auto data = [&](const QVector<double> &from) { return Dataset::make({ Column::make(std::vector<double>(from.constBegin(), from.constEnd())) }, categories); };
    valuesShown = valuesFit();
    if (!comparing) {
        bars.data = data(percents);
        spec.series << bars;
    } else for (int i=0; i<others.count(); i++) {
        bars.subject = bars.id = QString("%1").arg(i);
        bars.who = compareNames[i].name;
        bars.color = compareNames[i].color;
        bars.values = valuesShown;
        bars.data = data(others[i]);
        spec.series << bars;
    }

    charts->scene()->setSpec(spec, parent->isVisible());
    update();
}

ZoneOverviewItem::~ZoneOverviewItem() { }

// above the bars, without being on top of each other
bool
ZoneOverviewItem::valuesFit() const
{
    const double bars = categories.count() * (others.count() + 0.5);
    return !comparing || (geometry().width() - 40) / bars > QFontMetricsF(parent->midfont).horizontalAdvance("88 %");
}

DonutOverviewItem::DonutOverviewItem(ChartSpace *parent, QString name, QString symbol, QString meta) : ChartSpaceItem(parent, name)
{
    this->type = OverviewItemType::DONUT;
    this->symbol = symbol;
    this->meta = meta;

    RideMetricFactory &factory = RideMetricFactory::instance();
    this->metric = const_cast<RideMetric*>(factory.rideMetric(symbol));

    charts = new ChartEngine::ChartGroup(this);
    charts->add();

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();

}

DonutOverviewItem::~DonutOverviewItem() { }

MetricOverviewItem::MetricOverviewItem(ChartSpace *parent, QString name, QString symbol) : ChartSpaceItem(parent, name)
{
    // metric
    this->type = OverviewItemType::METRIC;
    this->symbol = symbol;

    // prepare the gold, silver and bronze medal
    gold = colouredPixmapFromPNG(":/images/medal.png", QColor(249,166,2)).scaledToWidth(ROWHEIGHT*2);
    silver = colouredPixmapFromPNG(":/images/medal.png", QColor(192,192,192)).scaledToWidth(ROWHEIGHT*2);
    bronze = colouredPixmapFromPNG(":/images/medal.png", QColor(184,115,51)).scaledToWidth(ROWHEIGHT*2);

    // we may plot the metric sparkline if the tile is big enough
    bool bigdot = parent->scope == OverviewScope::ANALYSIS ? true : false;
    sparkline = new Sparkline(this, name, bigdot);

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();

    configChanged(0);
}

MetricOverviewItem::~MetricOverviewItem()
{
    delete sparkline;
}

void
MetricOverviewItem::configChanged(qint32) {

    RideMetricFactory& factory = RideMetricFactory::instance();
    metric = factory.rideMetric(symbol);

    // Only display the override option for metrics that exist, and those related to specific activities.
    // It doesn't make sense to overide metrics related to multiple activities, date ranges and/or filters.
    setShowEdit((metric != nullptr) && (parent->scope == OverviewScope::ANALYSIS));

    units = (metric) ? metric->units(GlobalContext::context()->useMetricUnits) : "";

    // Update the value and override status
    if (rideItem) {
        value = rideItem->getStringForSymbol(symbol, GlobalContext::context()->useMetricUnits);
        overridden = rideItem->ride() ? (rideItem->ride()->metricOverrides.contains(symbol)) : false;
    }
}

void MetricOverviewItem::displayTileEditMenu(const QPoint& pos) {

    RideMetricFactory& factory = RideMetricFactory::instance();
    metric = factory.rideMetric(symbol);

    // Only display the Metric Override Dialog for metrics that exist.
    if (metric && rideItem) {

        double editValue = rideItem->getForSymbol(symbol, GlobalContext::context()->useMetricUnits);
        MetricOverrideDialog* metricOverrideDialog = new MetricOverrideDialog(parent->context, metric->internalName(), editValue, pos);
        connect(metricOverrideDialog, SIGNAL(finished(int)), this, SLOT(updateTile(int)));
        metricOverrideDialog->show(); // configured for delete on close
    }
}

void MetricOverviewItem::updateTile(int ret) {

    // Ensure tile contents are updated
    if (rideItem && (ret == QDialog::Accepted)) {
        setData(rideItem);
        update();
    }
}

void MetricOverviewItem::metadataChanged() {

    // Ensure when metadata is edited in the details tab it is updated on the tile.
    if (rideItem) {
        setData(rideItem);
        update();
    }
}

TopNOverviewItem::TopNOverviewItem(ChartSpace *parent, QString name, QString symbol) : ChartSpaceItem(parent, name)
{
    // metric
    this->type = OverviewItemType::TOPN;
    this->symbol = symbol;

    animator=new QPropertyAnimation(this, "transition");

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();

    configChanged(0);
}

void
TopNOverviewItem::configChanged(qint32)
{
    RideMetricFactory &factory = RideMetricFactory::instance();
    this->metric = const_cast<RideMetric*>(factory.rideMetric(symbol));
    if (metric) units = metric->units(GlobalContext::context()->useMetricUnits);
}

TopNOverviewItem::~TopNOverviewItem()
{
    animator->stop();
    delete animator;
}

PMCOverviewItem::PMCOverviewItem(ChartSpace *parent, QString symbol) : ChartSpaceItem(parent, "")
{
    // PMC doesn't have a title as we show multiple things
    // metric
    this->type = OverviewItemType::PMC;
    this->symbol = symbol;

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();
}

PMCOverviewItem::~PMCOverviewItem()
{
}

MetaOverviewItem::MetaOverviewItem(ChartSpace *parent, QString name, QString symbol) : ChartSpaceItem(parent, name)
{
    // metric or meta or pmc
    this->type = OverviewItemType::META;
    this->symbol = symbol;
    sparkline = NULL;

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();

    configChanged(0);
}

void
MetaOverviewItem::configChanged(qint32)
{
    SpecialFields& sp = SpecialFields::getInstance();

    //  Get the field type
    fieldtype = GcFieldType::NO_FIELD_SET;
    foreach(FieldDefinition p, GlobalContext::context()->rideMetadata->getFields()) {
        if (p.name == symbol) {
            fieldtype = p.type;

            // display the edit icon for relevant metadata fields
            setShowEdit((p.name != "Interval Goal") && // cannot specify which interval
                        (p.name != "Interval Notes") && // cannot specify which interval
                        sp.isUser(p.name)); // user mutable metadata fields
            break;
         }
    }

    // Update the value
    value = rideItem ? rideItem->getText(symbol, "") : "";

    // sparkline if are we numeric?
    if (fieldtype == GcFieldType::FIELD_INTEGER || fieldtype == GcFieldType::FIELD_DOUBLE) {
        if (sparkline == NULL) sparkline = new Sparkline(this, name);
    } else {
        if (sparkline) {
            delete sparkline;
            sparkline = NULL;
        }
    }
}

void MetaOverviewItem::displayTileEditMenu(const QPoint& pos)
{
    MetadataDialog* metadataDialog = new MetadataDialog(parent->context, symbol, value, pos);
    connect(metadataDialog, SIGNAL(finished(int)), this, SLOT(updateTile(int)));
    metadataDialog->show(); // configured for delete on close
}

void MetaOverviewItem::updateTile(int ret)
{
    // Ensure tile contents are updated
    if (ret == QDialog::Accepted) {
        value = rideItem ? rideItem->getText(symbol, "") : "";
        update();
    }
}

void MetaOverviewItem::metadataChanged()
{
    // Ensure when metadata is edited in the details tab it
    // is updated on the tile.
    if (rideItem) {
        value = rideItem->getText(symbol, "");
        update();
    }
}

MetaOverviewItem::~MetaOverviewItem()
{
    if (sparkline) delete sparkline;
}

IntervalOverviewItem::IntervalOverviewItem(ChartSpace *parent, QString name, QString xsymbol, QString ysymbol, QString zsymbol) : ChartSpaceItem(parent, name)
{
    if (parent->scope & OverviewScope::ANALYSIS) this->type = OverviewItemType::INTERVAL;
    if (parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN)) this->type = OverviewItemType::ACTIVITIES;

    this->xsymbol = xsymbol;
    this->ysymbol = ysymbol;
    this->zsymbol = zsymbol;
    this->item = NULL;
    block=false;

    // we may plot the metric sparkline if the tile is big enough
    bubble = new BubbleViz(this, "intervals");
    bubble->setIntervalHoverSignal(true);

    configwidget = new OverviewItemConfig(this);
    configwidget->hide();

    // refresh when interval events happen (only on analysis view)
    if (parent->scope == OverviewScope::ANALYSIS) {
        connect(parent->context, SIGNAL(intervalSelected()), this, SLOT(intervalSelectRefresh()));
        //connect(parent->context, SIGNAL(intervalsChanged()), this, SLOT(intervalSelectRefresh()));
        connect(parent->context, SIGNAL(intervalsUpdate(RideItem*)), this, SLOT(intervalSelectRefresh()));
        connect(parent->context, SIGNAL(intervalHover(IntervalItem*)), this, SLOT(intervalHover(IntervalItem*)));
        //connect(parent->context, SIGNAL(intervalZoom(IntervalItem*)), this, SLOT(intervalSelectRefresh()));
        //connect(parent->context, SIGNAL(intervalItemSelectionChanged(IntervalItem*)), this, SLOT(intervalSelectRefresh()));
    }
}

IntervalOverviewItem::~IntervalOverviewItem()
{
    delete bubble;
}

// what the program returns, for an activity or a range of dates
QString
KPIOverviewItem::evaluate(Context *context, RideItem *item, const Specification &spec, DateRange dr, const FilterSet *only)
{
    DataFilter parser(this, context, program);
    if (only) parser.rt.only = *only;
    Result res = item ? parser.evaluate(item, NULL) : parser.evaluate(spec, dr);

    // set to zero for daft values
    const QString result = res.string();
    return result == "nan" ? "" : result;
}

void
KPIOverviewItem::setValue(QString result)
{
    // set the progressbar, then convert value to hh:mm:ss when istime
    progressbar->setValue(start, stop, result.toDouble());
    value = istime ? time_to_string(result.toDouble(), true) : result;

    // show/hide widgets on the basis of geometry
    itemGeometryChanged();
}

void
KPIOverviewItem::setData(RideItem *item)
{
    if (item == NULL || item->ride() == NULL) return;
    setValue(evaluate(item->context, item, Specification(), DateRange()));
}

void
KPIOverviewItem::setDateRange(DateRange dr)
{
    Specification spec;
    spec.setDateRange(dr);
    setFilter(this, spec);
    setValue(evaluate(parent->context, NULL, spec, dr));
}

void
KPIOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    const bool dates = !(parent->scope & OverviewScope::ANALYSIS);
    QStringList values;
    foreach (const TileSubject &s, subjects) {
        const QString result = evaluate(s.context, dates ? NULL : s.ride, s.specification(), s.range, dates ? &s.only : NULL);
        values << (istime && result != "" ? time_to_string(result.toDouble(), true) : result);
    }
    compared = ComparedValues::of(subjects, values, units);
}

// run the program for an activity or a range of dates. Blank if it doesn't work
DataOverviewItem::Table
DataOverviewItem::evaluate(Context *context, RideItem *ride, const Specification &spec, DateRange dr, const FilterSet *only)
{
    Table table;
    DataFilter parser(this, context, program);
    if (!parser.root() || !parser.errorList().isEmpty()) return table;
    if (only) parser.rt.only = *only;

    // users may forget or get it wrong ...
    auto call = [&](const char *name) {
        Leaf *function = parser.rt.functions.value(name, NULL);
        return function ? parser.root()->eval(&parser.rt, function, Result(0), 0, ride, NULL, NULL, spec, dr) : Result();
    };
    auto strings = [&](const char *name) { return parser.rt.functions.contains(name) ? call(name).asString() : QVector<QString>(); };
    table.names = strings("names");
    table.units = strings("units");
    table.values = strings("values");
    table.files = strings("f");
    if (parent->scope & OverviewScope::ANALYSIS) table.intervals = strings("i");
    if (parser.rt.functions.contains("heat")) table.heat = call("heat").asNumeric();
    return table;
}

void
DataOverviewItem::setTable(const Table &table)
{
    // reset interval hovering
    hovered = hoversignal = "";

    names = table.names;
    units = table.units;
    values = table.values;
    files = table.files;
    intervals = table.intervals;
    heat = table.heat;
    owners.clear();
}

void
DataOverviewItem::setData(RideItem *item)
{
    setTable(Table());
    if (item == NULL || item->ride() == NULL || !parent->context->currentRideItem()) return;

    setTable(evaluate(item->context, item, Specification(), DateRange()));
    postProcess();
}

// Rows of one table for each of them, if it has several rows, or else a column for each
void
DataOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    const bool dates = !(parent->scope & OverviewScope::ANALYSIS);
    QVector<Table> tables;
    bool rows = false;
    foreach (const TileSubject &s, subjects) {
        tables << (s.ride ? evaluate(s.context, s.ride, s.specification(), s.range, dates ? &s.only : NULL) : Table());
        if (tables.last().names.count() && tables.last().values.count() > tables.last().names.count()) rows = true;
    }

    Table all;
    QVector<QColor> whose;
    compared = ComparedValues();
    foreach (const Table &t, tables) if (t.names.count() > all.names.count()) { all.names = t.names; all.units = t.units; }
    const int columns = all.names.count();

    if (rows) {
        // one column after another, each with the rows of every subject
        QVector<int> counts;
        for (int i=0; i<tables.count(); i++) {
            const Table &t = tables[i];
            counts << (t.names.count() == columns ? t.values.count() / columns : 0);
            for (int row=0; row<counts[i]; row++) {
                whose << subjects[i].color;
                // only what is in this athlete's list can be gone to
                all.files << (subjects[i].context == parent->context ? t.files.value(row) : "");
            }
        }
        for (int column=0; column<columns; column++)
            for (int i=0; i<tables.count(); i++)
                for (int row=0; row<counts[i]; row++) {
                    all.values << tables[i].values.value(column * counts[i] + row);
                    all.heat << tables[i].heat.value(column * counts[i] + row);
                }
    } else {
        for (int row=0; row<columns; row++) {
            ComparedValues::Row add;
            const QString unit = all.units.value(row) == tr("seconds") ? "" : all.units.value(row);
            add.name = all.names[row] + (unit != "" ? " (" + unit + ")" : "");
            foreach (const Table &t, tables) {
                add.values << t.values.value(row);
                add.changes << (add.values.count() > 1 ? valueChange(add.values.last(), add.values.first()) : "");
            }
            compared.rows << add;
        }
        foreach (const TileSubject &s, subjects) {
            compared.headings << s.name;
            compared.colors << s.color;
        }
        all = Table();
    }
    setTable(all);
    owners = whose;
    compareNames = subjects;
    postProcess();
}

void
IntervalOverviewItem::intervalHover(IntervalItem *hover)
{
    this->hover = hover;
    intervalSelectRefresh();
}

void
IntervalOverviewItem::intervalSelectRefresh()
{
    // reset but don't animate
    if (item && !comparing) setData(item, false);
}

void
DataOverviewItem::postProcess()
{
    // we never show units called "seconds" - they generally are time strings
    for(int i=0; i<units.count(); i++)
        if (units[i] == tr("seconds"))
            units[i] = "";

    // if we have some columns and more values than columns then show as rows
    // otherwise its a simple 3 column table; name value unit
    multirow = (names.count() > 0 && values.count() > names.count());

    // what are the max column sizes
    QFontMetrics fm(parent->midfont);

    // lets set the column widths by content
    // when painting the overall geometry is
    // taken into account to center/space this
    // but we set the minimum columns widths
    // based upon the data
    columnWidths.clear();

    if (!multirow) {

        // Just 3 columns - name value unit
        // max name width
        double maxwidth=0;
        foreach(QString name, names) {
            double width = fm.boundingRect(name).width();
            if (width > maxwidth) maxwidth=width;
        }
        columnWidths << maxwidth;

        // max unit width
        maxwidth=0;
        foreach(QString unit, units) {
            double width = fm.boundingRect(unit).width();
            if (width > maxwidth) maxwidth=width;
        }
        columnWidths << maxwidth;

        // max value width
        maxwidth=0;
        foreach(QString value, values) {
            double width = fm.boundingRect(value).width();
            if (width > maxwidth) maxwidth=width;
        }
        columnWidths << maxwidth;

        // tell the scrollbar we don't need scrolling
        scrollbar->setAreaHeight(0);

    } else {

        // One column per series - name1  name2  name3  name4
        //                         unit1  unit2  unit3  unit4
        //                         val1   val4   val7   val10
        //                         val2   val5   val8   val11
        //                         val3   val6   val9   val12
        int rows = values.count() / names.count();
        for(int i=0; i<names.count(); i++) {

            double maxwidth = names.count() > i ? fm.boundingRect(names[i]).width() : 0; // heading row
            double width = units.count() > i ? fm.boundingRect(units[i]).width() : 0;    // units row
            if (width > maxwidth) maxwidth = width;

            // now see if there are any values that are wider
            int offset = rows * i;
            for (int j=0; j<rows && offset+j < values.count(); j++) {
                width = fm.boundingRect(values[offset + j]).width();
                if (width > maxwidth) maxwidth = width;
            }

            columnWidths << maxwidth;
        }

        // tell scrollbar how big the scroll area is
        QFontMetrics fm(multirow ? parent->smallfont : parent->midfont, parent->device());
        double lineheight = fm.boundingRect("XXX").height() * 1.2f;
        scrollbar->setAreaHeight(rows * lineheight); // no scrolling
    }

    // keep the same sorting...
    if (lastsort != -1) sort(lastsort, lastorder);

    // show/hide widgets on the basis of geometry
    itemGeometryChanged();
}

void
DataOverviewItem::sort(int column, Qt::SortOrder order)
{
    if (column >= names.count()) return; // out of bounds

    // step 1: infer the type for column
    int isstring=0;

    int rows = values.count() / names.count();

    // dates in German are weird, a month is "Mai", "Juli" or even "Jan."
    // even when requesting a date in format dd MMM yyyy
    // remember: a dot (.) inside brackets ([]) does NOT need to be escaped
    QRegExp redate(QString::fromWCharArray(L"^[0-9][0-9] [.A-Za-zÀ-ž\u0370-\u03FF\u0400-\u04FF]+ [0-9][0-9]*$"));
    QRegExp retime("^[0-9:]*$");
    QRegExp renumber("^[0-9.-]*$");

    for(int i= rows * column; i<values.count() && i< rows * (column+1) ; i++) {
        QString &val = values[i];

        // check, the order here is important
        if (renumber.exactMatch(val)) continue; // numbers + .
        else if (retime.exactMatch(val)) continue; // numbers + :
        else if (redate.exactMatch(val)) continue; // numbers + date
        else isstring++; // all bets are off
    }
    // step 2: generate an argsort index as strings or numbers
    QVector<int> argsortindex;
    if (isstring) {

        QVector<QString> in;
        for(int i= rows * column; i<values.count() && i< rows * (column+1) ; i++) in<<values[i];
        argsortindex = Utils::argsort(in, order==Qt::AscendingOrder);

    } else {

        const QDate epoch(1970,1,1);
        QVector<double> in;
        for(int i= rows * column; i<values.count() && i< rows * (column+1) ; i++) {

            QString &val = values[i];

            // convert to double based upon type
            if (renumber.exactMatch(val)) in << val.toDouble();
            else if (retime.exactMatch(val)) {

                // time formats are painful- these are formats we use in the code...
                QStringList formats = { "h:mm:ss", "hh:mm:ss", "mm:ss", "s" };
                QTime attempt;

                foreach(QString format, formats) {
                    attempt = QTime::fromString(val, format);
                    if (attempt.isValid()) break;
                }

                in << QTime(0,0,0).secsTo(attempt);

            } else if (redate.exactMatch(val)) {

                // common formats
                QStringList formats = { "dd MMM yyyy", "dd MMM yy" };
                QDate attempt;

                foreach(QString format, formats) {
                    attempt = QDate::fromString(val, format);
                    if (attempt.isValid()) break;
                }
                in <<  epoch.daysTo(attempt);

            } else in << 0; // nope, don't understand
        }
        argsortindex = Utils::argsort(in, order==Qt::AscendingOrder);
    }

    // step 3: reorder values by the argsort index
    QVector<QString> ordered = values;
    for(int i=0; i<names.count(); i++) {
        // resequence column i
        for(int k=0; k<argsortindex.count() && (i*rows)+k < ordered.count(); k++)
            ordered[(i*rows)+k] = values[(i*rows)+argsortindex[k]];
    }

    // phew!
    values = ordered;

    QVector<double> heatordered = heat;
    for(int i=0; i<names.count(); i++) {
        // resequence column i
        for(int k=0; k<argsortindex.count() && (i*rows)+k < heatordered.count(); k++)
            heatordered[(i*rows)+k] = heat[(i*rows)+argsortindex[k]];
    }

    heat = heatordered;

    // don't forget the filenames used in clickthru
    if (files.count()) {
        QVector<QString> newfiles = files;

        // resequence
        for(int k=0; k<argsortindex.count() && k < newfiles.count(); k++)
            newfiles[k] = files[argsortindex[k]];

        files = newfiles;
    }

    // or whose each row is
    if (owners.count()) {
        QVector<QColor> newowners = owners;
        for(int k=0; k<argsortindex.count() && k < newowners.count(); k++)
            newowners[k] = owners[argsortindex[k]];
        owners = newowners;
    }

    // don't forget the intervals used in hover
    if (intervals.count()) {
        QVector<QString> newintervals = intervals;

        // resequence
        for(int k=0; k<argsortindex.count() && k < newintervals.count(); k++)
            newintervals[k] = intervals[argsortindex[k]];

        intervals = newintervals;
    }

    lastsort = column;
    lastorder = order;
}

void
DataOverviewItem::intervalHover(IntervalItem *item)
{
    if (item) hovered = item->name;
    else hovered = "";

    if (intervals.count()) update();
}

void
DataOverviewItem::setDateRange(DateRange dr)
{
    setTable(Table());

    // so long as there is one to run it with
    RideItem *ride = DataFilter::activityFor(parent->context, dr);
    if (!ride) return;

    Specification spec;
    spec.setDateRange(dr);
    setFilter(this, spec);
    setTable(evaluate(parent->context, ride, spec, dr));
    postProcess();
}

void
RPEOverviewItem::setData(RideItem *item)
{
    if (item == NULL || item->ride() == NULL) return;

    // get last 30 days, if they exist
    QList<QPointF> points;

    // get the metadata value
    value = item->getText("RPE", "0");
    rperating->setValue(value);
    double v = value.toDouble();
    if (std::isinf(v) || std::isnan(v)) v=0;
    points << QPointF(SPARKDAYS, value.toDouble());

    // set the chart values with the last 10 rides
    int index = parent->context->athlete->rideCache->rides().indexOf(item);

    int offset = 1;
    double min = v;
    double max = v;
    double sum=0, count=0, avg = 0;
    while(index-offset >=0) { // ultimately go no further back than first ever ride

        // get value from items before me
        RideItem *prior = parent->context->athlete->rideCache->rides().at(index-offset);

        // are we still in range ?
        const qint64 old = prior->dateTime.daysTo(item->dateTime);
        if (old > SPARKDAYS) break;

        // only activities with matching sport
        if (prior->sport == item->sport) {

           double v = prior->getText("RPE", "0").toDouble();
           if (std::isinf(v) || std::isnan(v)) v=0;

           // new no zero value
            if (v) {
                sum += v;
                count++;

                points<<QPointF(SPARKDAYS-old, v);
                if (v < min) min = v;
                if (v > max) max = v;
            }
        }

        offset++;
    }

    if (count) avg = sum / count;
    else avg = 0;

    // which way up should the arrow be?
    up = v > avg ? true : false;

    // add some space, if only one value +/- 10%
    double diff = (max-min)/10.0f;
    showrange=true;
    if (diff==0)  showrange=false;

    // update the sparkline
    sparkline->setPoints(points);

    // set range
    sparkline->setRange(min-diff,max+diff); // add 10% to each direction

    // set the values for upper lower
    upper = QString("%1").arg(max);
    lower = QString("%1").arg(min);
    mean = QString("%1").arg(avg, 0, 'f', 0);
}

void
RPEOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    QStringList values;
    foreach (const TileSubject &s, subjects) values << s.ride->getText("RPE", "");
    compared = ComparedValues::of(subjects, values, "");
}

void
MetricOverviewItem::setData(RideItem *item)
{
    // only disconnect active rides, don't disconnect deleted rides !!
    if (rideItem && !(parent->context->athlete->rideCache->isInDeleteList(rideItem)))
        disconnect(rideItem, SIGNAL(rideMetadataChanged()), this, SLOT(metadataChanged()));
    if (item) connect(item, SIGNAL(rideMetadataChanged()), this, SLOT(metadataChanged()));

    rideItem = item;

    if (item == NULL || item->ride() == NULL) return;

    overridden = (rideItem->ride()->metricOverrides.contains(symbol));

    // get last 30 days, if they exist
    QList<QPointF> points;

    // get the metric value
    value = item->getStringForSymbol(symbol, GlobalContext::context()->useMetricUnits);
    if (value == "nan") value ="";
    double v = item->getForSymbol(symbol, GlobalContext::context()->useMetricUnits);
    if (std::isinf(v) || std::isnan(v)) v=0;

    points << QPointF(SPARKDAYS, v);

    // set the chart values with the last 10 rides
    int index = parent->context->athlete->rideCache->rides().indexOf(item);

    int offset = 1;
    double min = v;
    double max = v;
    double sum=0, count=0, avg = 0;
    while(index-offset >=0) { // ultimately go no further back than first ever ride

        // get value from items before me
        RideItem *prior = parent->context->athlete->rideCache->rides().at(index-offset);

        // are we still in range ?
        const qint64 old = prior->dateTime.daysTo(item->dateTime);
        if (old > SPARKDAYS) break;

        // only activities with matching sport
        if (prior->sport == item->sport) {

            double v = prior->getForSymbol(symbol, GlobalContext::context()->useMetricUnits);
            if (std::isinf(v) || std::isnan(v)) v=0;

            // new no zero value
            if (v) {
                sum += v;
                count++;

                points<<QPointF(SPARKDAYS-old, v);
                if (v < min) min = v;
                if (v > max) max = v;
            }
        }

        offset++;
    }

    if (count) avg = sum / count;
    else avg = 0;

    // which way up should the arrow be?
    up = v > avg ? true : false;
    up = (metric && metric->isLowerBetter()) ? !up : up;

    // add some space, if only one value +/- 10%
    double diff = (max-min)/10.0f;
    showrange=true;
    if (diff==0) {
        showrange=false;
        diff = value.toDouble()/10.0f;
    }

    int rank30=0; // 30d rank
    int rank90=0; // 90d rank
    int rank365=0; // 365d rank
    int alltime=0; // all time
    int career=0; // Career
    bool first=true;
    index = parent->context->athlete->rideCache->rides().count()-1;
    v = item->getForSymbol(symbol, GlobalContext::context()->useMetricUnits);
    while(index >=0) { // ultimately go no further back than first ever ride

        // get value from items before me
        RideItem *prior = parent->context->athlete->rideCache->rides().at(index);
        if (prior == item) {
            index--;
            continue;
        }

        // days ago?
        int daysago = prior->dateTime.date().daysTo(item->dateTime.date());
        double priorv = prior->getForSymbol(symbol);

        // lower or higher
        if (metric && metric->isLowerBetter()) {
            if (daysago >= 0) {
                if (daysago < 30 && priorv <= v) rank30++;
                if (daysago < 90 && priorv <= v) rank90++;
                if (daysago < 365 && priorv <= v) rank365++;
                if (priorv <= v) alltime++;
            }
            if (priorv <= v) career++;

        } else {
            if (daysago >= 0) {
                if (daysago < 30 && priorv >= v) rank30++;
                if (daysago < 90 && priorv >= v) rank90++;
                if (daysago < 365 && priorv >= v) rank365++;
                if (priorv >= v) alltime++;
            }
            if (priorv >= v) career++;
        }

        first=false;
        index--;
    }

    // set rankstring
    rank=99;
    if (first != true) {
        // we get to compare
        if (alltime < 3) {
            beststring = tr("Career");
            rank = career+1;
        } else if (alltime < 3) {
            beststring = tr("So far");
            rank = alltime+1;
        } else if (rank365 < 3) {
            beststring = tr("Year");
            rank = rank365+1;
        } else if (rank90 < 3) {
            beststring = tr("90d");
            rank = rank90+1;
        } else if (rank30 < 3) {
            beststring = tr("30d");
            rank = rank30+1;
        } else {
            beststring = "";
            rank=99;
        }
    }

    // update the sparkline
    sparkline->setPoints(points);

    // set range
    sparkline->setRange(min-diff,max+diff); // add 10% to each direction

    // set the values for upper lower
    const RideMetricFactory &factory = RideMetricFactory::instance();
    const RideMetric *m = factory.rideMetric(symbol);
    if (m) {
        upper = m->toString(max);
        lower = m->toString(min);
        mean = m->toString(avg);
    }
}

// the value of a metric for all the activities that a specification passes
static double
metricFor(const RideMetric *metric, const Context *context, const Specification &spec)
{
    // aggregate sum and count etc
    double v=0; // value
    double c=0; // count
    bool first=true;
    foreach(RideItem *item, context->athlete->rideCache->rides()) {

        if (!spec.pass(item)) continue;

        // get value and count
        double value = item->getForSymbol(metric->symbol(), GlobalContext::context()->useMetricUnits);
        double count = item->getCountForSymbol(metric->symbol());
        if (count <= 0) count = 1;

        // ignore zeroes when aggregating?
        if (metric->aggregateZero() == false && value == 0) continue;

        // what we gonna do with this?
        switch(metric->type()) {
        case RideMetric::StdDev:
        case RideMetric::MeanSquareRoot:
        case RideMetric::Average:
            v += value*count;
            c += count;
            break;
        case RideMetric::Total:
        case RideMetric::RunningTotal:
            v += value;
            break;
        case RideMetric::Peak:
            if (first || value > v) v = value;
            break;
        case RideMetric::Low:
            if (first || value < v) v = value;
            break;
            break;
        }
        first = false;
    }

    // now apply averaging etc
    switch(metric->type()) {
    case RideMetric::StdDev:
    case RideMetric::MeanSquareRoot:
    case RideMetric::Average:
        if (c) v  = v / c;
        else v = 0;
        break;
    default: break;
    }
    return std::isinf(v) || std::isnan(v) ? 0 : v;
}

void
MetricOverviewItem::setDateRange(DateRange dr)
{
    if (!metric) return; // avoid crashes when metric is not available

    // for metrics lets truncate to today
    if (dr.to > QDate::currentDate()) dr.to = QDate::currentDate();

    Specification spec;
    spec.setDateRange(dr);
    setFilter(this, spec);

    double v = metricFor(metric, parent->context, spec);

    // get the metric value
    const RideMetricFactory &factory = RideMetricFactory::instance();
    RideMetric *m = const_cast<RideMetric*>(factory.rideMetric(symbol));
    if (std::isinf(v) || std::isnan(v)) v=0;
    if (m) {
        value = m->toString(v);
    } else {
        value = Utils::removeDP(QString("%1").arg(v));
        if (value == "nan") value ="";
    }

    // metric history
    QList<QPointF> points;

    // how many days
    QDate earliest(1900,01,01);
    sparkline->setDays(earliest.daysTo(dr.to) - earliest.daysTo(dr.from));

    double min=0, max=0;
    double sum=0;
    bool first=true;
    foreach(RideItem *item, parent->context->athlete->rideCache->rides()) {

        if (!spec.pass(item)) continue;

        double v = item->getForSymbol(symbol, GlobalContext::context()->useMetricUnits);

        // no zero values
        if (v == 0) continue;

        // cum sum for Total and RunningTotals
        if (metric->type() == RideMetric::Total || metric->type() == RideMetric::RunningTotal) {
            sum += v;
            v = sum;
        }

        points << QPointF(earliest.daysTo(item->dateTime.date()) - earliest.daysTo(dr.from), v);

        if (v < min) min=v;
        if (first || v > max) max=v;
        first = false;
    }

    // do we want fill?
    sparkline->setFill(metric->type()== RideMetric::Total || metric->type()== RideMetric::RunningTotal);

    // update the sparkline
    sparkline->setPoints(points);

    // set range
    sparkline->setRange(min*1.1,max*1.1); // add 10% to each direction

}

void
MetricOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    const bool metricunits = GlobalContext::context()->useMetricUnits;
    QStringList values;
    foreach (TileSubject s, subjects) {
        if (parent->scope & OverviewScope::ANALYSIS) values << s.ride->getStringForSymbol(symbol, metricunits);
        else if (metric) {
            // for metrics lets truncate to today
            if (s.range.to > QDate::currentDate()) s.range.to = QDate::currentDate();
            values << metric->toString(metricFor(metric, s.context, s.specification()));
        } else values << "";
        if (values.last() == "nan") values.last() = "";
    }
    compared = ComparedValues::of(subjects, values, units == tr("seconds") ? "" : units, metric && !metric->isDate());
}

static bool entrylessthan(struct topnentry &a, const topnentry &b) { return a.v < b.v; }
static bool entrymorethan(struct topnentry &a, const topnentry &b) { return a.v > b.v; }

// those of one athlete that a specification passes
void
TopNOverviewItem::add(Context *context, const Specification &constspec, const TileSubject *subject)
{
    Specification spec = constspec;
    // pmc data
    PMCData stressdata(context, spec, "coggan_tss");
    foreach(RideItem *item, context->athlete->rideCache->rides()) {

        if (!spec.pass(item)) continue;

        // get value and count
        double v = item->getForSymbol(symbol, GlobalContext::context()->useMetricUnits);
        QString value = item->getStringForSymbol(symbol, GlobalContext::context()->useMetricUnits);
        int index = stressdata.indexOf(item->dateTime.date());
        double tsb = 0;
        if (index >= 0 && index < stressdata.sb().count()) tsb = stressdata.sb()[index];

        // add to the list
        QColor color = subject ? subject->color : (item->color.red() == 1 && item->color.green() == 1 && item->color.blue() == 1) ? GColor(CPLOTMARKER) : item->color;
        ranked << topnentry(item->dateTime.date(), v, value, color, tsb, context == parent->context ? item : NULL); // others can't be gone to

        // biggest value?
        if (v > maxv) {
            maxvalue=value;
            maxv = v;
        }

        // minv should be 0 unless it goes negative
        if (v < minv) minv=v;
    }
}

void
TopNOverviewItem::clear()
{
    ranked.clear();
    maxvalue="";
    maxv=0; // must never have -ve max
    minv=0; // always zero minimum
}

void
TopNOverviewItem::setDateRange(DateRange dr)
{
    if (!metric) return; // avoid crashes when metric is not available

    // filtering
    Specification spec;
    spec.setDateRange(dr);
    setFilter(this, spec);

    clear();
    add(parent->context, spec, NULL);
    rank();
}

// all of them in one list, in the color of whose they are
void
TopNOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    if (!metric) return;
    clear();
    foreach (const TileSubject &s, subjects) add(s.context, s.specification(), &s);
    compareNames = subjects;
    rank();
}

void
TopNOverviewItem::rank()
{
    // sort the list
    if (metric->type() == RideMetric::Low || metric->isLowerBetter()) std::sort(ranked.begin(), ranked.end(), entrylessthan);
    else std::sort(ranked.begin(), ranked.end(), entrymorethan);

    // change painting details
    itemGeometryChanged();

    // animate the transition
    animator->stop();
    animator->setStartValue(0);
    animator->setEndValue(100);
    animator->setEasingCurve(QEasingCurve::OutQuad);
    animator->setDuration(400);
    animator->start();
}

void
MetaOverviewItem::setData(RideItem *item)
{
    // only disconnect active rides, don't disconnect deleted rides !!
    if (rideItem && !(parent->context->athlete->rideCache->isInDeleteList(rideItem)))
        disconnect(rideItem, SIGNAL(rideMetadataChanged()), this, SLOT(metadataChanged()));
    if (item) connect(item, SIGNAL(rideMetadataChanged()), this, SLOT(metadataChanged()));

    rideItem = item;

    if (item == NULL || item->ride() == NULL) return;

    // non-numeric META
    if (!sparkline)  value = item->getText(symbol, "");

    // set the sparkline for numeric meta fields
    if (sparkline) {

        // get last 30 days, if they exist
        QList<QPointF> points;

        // include current activity value
        double v;

        // get the metadata value
        value = item->getText(symbol, "0");
        if (fieldtype == GcFieldType::FIELD_DOUBLE) v = value.toDouble();
        else v = value.toInt();
        if (std::isinf(v) || std::isnan(v)) v=0;
        points << QPointF(SPARKDAYS, v);

        // set the chart values with the last 10 rides
        int index = parent->context->athlete->rideCache->rides().indexOf(item);

        int offset = 1;
        double min = v;
        double max = v;
        double sum=0, count=0, avg = 0;
        while(index-offset >=0) { // ultimately go no further back than first ever ride

            // get value from items before me
            RideItem *prior = parent->context->athlete->rideCache->rides().at(index-offset);

            // are we still in range ?
            const qint64 old = prior->dateTime.daysTo(item->dateTime);
            if (old > SPARKDAYS) break;

            // only activities with matching sport
            if (prior->sport == item->sport) {

                double v;

                if (fieldtype == GcFieldType::FIELD_DOUBLE)  v = prior->getText(symbol, "").toDouble();
                else v = prior->getText(symbol, "").toInt();

                if (std::isinf(v) || std::isnan(v)) v=0;

                // new no zero value
                if (v) {
                    sum += v;
                    count++;

                    points<<QPointF(SPARKDAYS-old, v);
                    if (v < min) min = v;
                    if (v > max) max = v;
                }
            }
            offset++;
        }

        if (count) avg = sum / count;
        else avg = 0;

        // which way up should the arrow be?
        up = v > avg ? true : false;

        // add some space, if only one value +/- 10%
        double diff = (max-min)/10.0f;
        showrange=true;
        if (diff==0) {
            showrange=false;
            diff = value.toDouble()/10.0f;
        }

        // update the sparkline
        sparkline->setPoints(points);

        // set range
        sparkline->setRange(min-diff,max+diff); // add 10% to each direction

        // set the values for upper lower
        upper = QString("%1").arg(max);
        lower = QString("%1").arg(min);
        mean = QString("%1").arg(avg, 0, 'f', 0);
    }
}

void
MetaOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    QStringList values;
    foreach (const TileSubject &s, subjects) values << s.ride->getText(symbol, "").simplified();
    compared = ComparedValues::of(subjects, values, "", sparkline != NULL);
}

void
PMCOverviewItem::setData(RideItem *item)
{
    if (item == NULL || item->ride() == NULL) return;

    // get lts, sts, sb, rr for the input metric
    PMCData *pmc = parent->context->athlete->getPMCFor(symbol);

    QDate date = item ? item->dateTime.date() : QDate();
    lts = pmc->lts(date);
    sts = pmc->sts(date);
    stress = pmc->stress(date);
    sb = pmc->sb(date);
    rr = pmc->rr(date);

}

// on the day of each of them
void
PMCOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    compared = ComparedValues();
    compared.headings << tr("Form") << tr("Fitness") << tr("Fatigue") << tr("Risk");
    foreach (const TileSubject &s, subjects) {
        PMCData *pmc = s.context->athlete->getPMCFor(symbol);
        const QDate date = s.ride->dateTime.date();
        ComparedValues::Row row { s.name, s.color, {}, {} };
        for (double v : { double(pmc->sb(date)), double(pmc->lts(date)), double(pmc->sts(date)), double(pmc->rr(date)) }) {
            const int i = row.values.count();
            row.values << QString("%1").arg(round(v));
            row.changes << (compared.rows.isEmpty() ? "" : valueChange(row.values[i], compared.rows[0].values[i]));
        }
        compared.rows << row;
    }
}

static bool lessthan(const aggmeta &a, const aggmeta &b)
{
    return a.value > b.value;
}

// what there was of each category, the largest first
DonutOverviewItem::Breakdown
DonutOverviewItem::breakdown(const Context *context, const Specification &spec) const
{
    struct aggregator {
        aggregator(double v, double c) : value(v), count(c) {}
        double value, count;
    };

    // aggregate sum and count etc
    QMap<QString, aggregator> data;
    foreach(RideItem *item, context->athlete->rideCache->rides()) {

        if (!spec.pass(item)) continue;

        // get meta value
        QString category = item->getText(meta, "");
        aggregator d = data.value(category, aggregator(-1,-1));

        // is this first time we've seen this meta value?
        bool first = false;
        if (d.value == -1 && d.count == -1) {
            first = true;
            d.value=0;
            d.count=0;
        }

        // get metric value and count
        double value = item->getForSymbol(symbol, GlobalContext::context()->useMetricUnits);
        double count = item->getCountForSymbol(symbol);
        if (count <= 0) count = 1;

        // ignore zeroes when aggregating?
        if (metric->aggregateZero() == false && value == 0) continue;

        // what we gonna do with this?
        switch(metric->type()) {
        case RideMetric::StdDev:
        case RideMetric::MeanSquareRoot:
        case RideMetric::Average:
            d.value = (d.value*d.count) + (value * count); // convert to sum
            d.count += count;
            d.value = d.value / d.count; // turn back to average
            break;
        case RideMetric::Total:
        case RideMetric::RunningTotal:
            d.value += value;
            break;
        case RideMetric::Peak:
            if (first || value > d.value) d.value = value;
            break;
        case RideMetric::Low:
            if (first || value < d.value) d.value = value;
            break;
            break;
        }

        // update map
        data.insert(category, d);
    }

    // now create a sorted list of values
    QVector<aggmeta> values;

    double sum=0;
    QMapIterator<QString, aggregator>it(data);
    while (it.hasNext()) {
        it.next();
        values << aggmeta(it.key(), it.value().value, 0, it.value().count);
        sum += it.value().value;
    }

    // calculate as percentages
    for(int i=0; i<values.count(); i++) values[i].percentage = (values[i].value / sum) * 100;

    // sort with highest values first
    std::sort(values.begin(), values.end(), lessthan);

    // the largest have a slice each, and the rest share one called 'other'
    const int maxslices=8;
    Breakdown all;
    for (int i=0; i<values.count() && i<maxslices; i++) {
        all.slices << (values[i].category.trimmed() == "" ? "blank" : values[i].category);
        all.percents << values[i].percentage;
    }
    if (values.count() >= maxslices) {
        double sum=0;
        for(int i=maxslices; i<values.count(); i++) sum += values[i].percentage;
        all.slices << "other";
        all.percents << sum;
    }
    all.values = values;
    return all;
}

void
DonutOverviewItem::setDateRange(DateRange dr)
{
    if (!metric) return; // avoid crashes when metric is not available

    Specification spec;
    spec.setDateRange(dr);
    setFilter(this, spec);
    shown = { breakdown(parent->context, spec) };
    draw();
}

// one for each, with the same color for a category in all of them
void
DonutOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    if (!metric) return;
    shown.clear();
    foreach (const TileSubject &s, subjects) {
        shown << breakdown(s.context, s.specification());
        shown.last().name = s.name;
    }
    draw();
}

void
DonutOverviewItem::draw()
{
    // the colors go by the order they are first seen in
    QStringList all;
    int most = 0;
    foreach (const Breakdown &b, shown) {
        foreach (const QString &slice, b.slices) if (!all.contains(slice)) all << slice;
        most = qMax(most, int(b.values.count()));
    }
    QMap<QString, QColor> colors;
    double i=1;
    QColor min=GColor(CPLOTMARKER);
    QColor max=GCColor::invertColor(GColor(CCARDBACKGROUND));
    bool found=false;
    foreach(const QString &slice, all) {

        // the largest value that isn't duff is red, so it stands out from the rest
        if (!found && slice != "blank" && slice != "other") {
            colors[slice] = QColor(Qt::darkRed);
            found=true;
            continue;
        }

        // gradient color
        const double part = i++ / double(all.count());
        colors[slice] = QColor(min.red() + (double(max.red()-min.red()) * part),
                               min.green() + (double(max.green()-min.green()) * part),
                               min.blue() + (double(max.blue()-min.blue()) * part));
    }

    charts->setCount(shown.count());
    for (int n=0; n<shown.count(); n++) {
        const Breakdown &b = shown[n];
        ChartSpec spec;
        spec.panel = b.name;
        spec.theme.background = Qt::transparent; // drawn on the tile
        spec.theme.text = textColor();
        spec.theme.marker = QColor(150,150,150);
        spec.theme.legend = most <= 5 && shown.count() == 1 ? parent->midfont : parent->tinyfont; // of the names
        spec.legend = ChartSpec::Nowhere;

        SeriesSpec pie;
        pie.id = meta;
        pie.type = SeriesSpec::Pie;
        pie.data = Dataset::make({ Column::make(std::vector<double>(b.percents.constBegin(), b.percents.constEnd())) }, b.slices);
        pie.x = pie.y = 0;
        pie.change = SeriesSpec::Morph;
        foreach (const QString &slice, b.slices) pie.colors << colors[slice];
        spec.series << pie;
        charts->scene(n)->setSpec(spec, parent->isVisible());
    }
    itemGeometryChanged();
    chartHovered();
    update();
}

void
DonutOverviewItem::chartHovered()
{
    QString percent, slice;
    QRectF where;
    for (int n=0; n<charts->count() && n<shown.count(); n++) {
        const Breakdown &b = shown[n];
        const int i = charts->scene(n)->picked().sample;
        if (i < 0 || i >= b.slices.count()) continue;
        double sum=0;
        foreach(double x, b.percents) sum += x;
        percent = QString("%1%").arg(round(b.percents[i] / sum * 100));
        slice = b.slices[i];
        where = charts->scene(n)->plot();
    }
    if (percent == value && slice == valuename && where == valueAt) return;
    value = percent;
    valuename = slice;
    valueAt = where;
    update();
}

// the percentage of the time that was in each zone, for the activities that a specification passes
QVector<double>
ZoneOverviewItem::percentsFor(const Context *context, const Specification &spec) const
{
    QVector<double> percents(categories.count());
    QVector<double> vals(10); // max 10 seems ok
    vals.fill(0);

    // aggregate sum and count etc
    foreach(RideItem *item, context->athlete->rideCache->rides()) {

        if (!spec.pass(item)) continue;

        switch(series) {

            //
            // HEARTRATE
            //
            case RideFile::hr:
            {
                if (polarized) {
                    for(int i=0; i<3; i++) {
                        vals[i] += item->getForSymbol(timeInZonesHRPolarized[i]);
                    }
                } else if (context->athlete->hrZones(item->sport)) {

                    int numhrzones;
                    int hrrange = context->athlete->hrZones(item->sport)->whichRange(item->dateTime.date());

                    if (hrrange > -1) {

                        numhrzones = context->athlete->hrZones(item->sport)->numZones(hrrange);
                        for(int i=0; i<categories.count() && i < numhrzones;i++) {
                            vals[i] += item->getForSymbol(timeInZonesHR[i]);
                        }
                    }
                }
            }
            break;

            //
            // POWER
            //
            default:
            case RideFile::watts:
            {
                if (polarized) {
                    for(int i=0; i<3; i++) {
                        vals[i] += item->getForSymbol(timeInZonesPolarized[i]);
                    }
                } else if (context->athlete->zones(item->sport)) {

                    int numzones;
                    int range = context->athlete->zones(item->sport)->whichRange(item->dateTime.date());

                    if (range > -1) {

                        numzones = context->athlete->zones(item->sport)->numZones(range);
                        for(int i=0; i<categories.count() && i < numzones;i++) {
                            vals[i] += item->getForSymbol(timeInZones[i]);
                        }
                    }
                }
            }
            break;

            //
            // PACE
            //
            case RideFile::kph:
            {
                if (polarized) {
                    for(int i=0; i<3; i++) {
                        vals[i] += item->getForSymbol(paceTimeInZonesPolarized[i]);
                    }
                } else if ((item->isRun || item->isSwim) && context->athlete->paceZones(item->isSwim)) {

                    int numzones;
                    int range = context->athlete->paceZones(item->isSwim)->whichRange(item->dateTime.date());

                    if (range > -1) {

                        numzones = context->athlete->paceZones(item->isSwim)->numZones(range);
                        for(int i=0; i<categories.count() && i < numzones;i++) {
                            vals[i] += item->getForSymbol(paceTimeInZones[i]);
                        }
                    }
                }
            }
            break;

            case RideFile::wbal:
            {
                for(int i=0; i<4; i++) {
                    vals[i] += item->getForSymbol(timeInZonesWBAL[i]);
                }
            }
            break;
        }
    }

    // now convert to percentages
    double sum=0;
    for(int i=0; i<categories.count();i++) sum += vals[i];
    for(int i=0; i<categories.count();i++) {
        if (sum) percents[i] = round(vals[i]/sum * 100);
    }
    return percents;
}

// or for one of them
QVector<double>
ZoneOverviewItem::percentsFor(const Context *context, RideItem *item) const
{
    QVector<double> percents(categories.count());
    auto setPercent = [&](int zone, double percent) { if (zone < percents.count()) percents[zone] = percent; };

    switch(series) {

    //
    // HEARTRATE
    //
    case RideFile::hr:
    {
        if (polarized) {
            // get total time in zones
            double sum=0;
            for(int i=0; i<3; i++) sum += round(item->getForSymbol(timeInZonesHRPolarized[i]));

            // update as percent of total
            for(int i=0; i<3; i++) {
                double time =round(item->getForSymbol(timeInZonesHRPolarized[i]));
                if (time > 0 && sum > 0) setPercent(i, round((time/sum) * 100));
                else setPercent(i, 0);
            }
        } else if (context->athlete->hrZones(item->sport)) {

            int numhrzones;
            int hrrange = context->athlete->hrZones(item->sport)->whichRange(item->dateTime.date());

            if (hrrange > -1) {

                double sum=0;
                numhrzones = context->athlete->hrZones(item->sport)->numZones(hrrange);
                for(int i=0; i<categories.count() && i < numhrzones;i++) {
                    sum += item->getForSymbol(timeInZonesHR[i]);
                }

                // update as percent of total
                for(int i=0; i<categories.count(); i++) {
                    double time =round(item->getForSymbol(timeInZonesHR[i]));
                    if (time > 0 && sum > 0) setPercent(i, round((time/sum) * 100));
                    else setPercent(i, 0);
                }

            } else {

                for(int i=0; i<categories.count(); i++) setPercent(i, 0);
            }

        } else {

            for(int i=0; i<categories.count(); i++) setPercent(i, 0);
        }
    }
    break;

    //
    // POWER
    //
    default:
    case RideFile::watts:
    {
        if (polarized) {
            // get total time in zones
            double sum=0;
            for(int i=0; i<3; i++) sum += round(item->getForSymbol(timeInZonesPolarized[i]));

            // update as percent of total
            for(int i=0; i<3; i++) {
                double time =round(item->getForSymbol(timeInZonesPolarized[i]));
                if (time > 0 && sum > 0) setPercent(i, round((time/sum) * 100));
                else setPercent(i, 0);
            }
        } else if (context->athlete->zones(item->sport)) {

            int numzones;
            int range = context->athlete->zones(item->sport)->whichRange(item->dateTime.date());

            if (range > -1) {

                double sum=0;
                numzones = context->athlete->zones(item->sport)->numZones(range);
                for(int i=0; i<categories.count() && i < numzones;i++) {
                    sum += item->getForSymbol(timeInZones[i]);
                }

                // update as percent of total
                for(int i=0; i<categories.count(); i++) {
                    double time =round(item->getForSymbol(timeInZones[i]));
                    if (time > 0 && sum > 0) setPercent(i, round((time/sum) * 100));
                    else setPercent(i, 0);
                }

            } else {

                for(int i=0; i<categories.count(); i++) setPercent(i, 0);
            }

        } else {

            for(int i=0; i<categories.count(); i++) setPercent(i, 0);
        }
    }
    break;

    //
    // PACE
    //
    case RideFile::kph:
    {
        if (polarized) {
            // get total time in zones
            double sum=0;
            for(int i=0; i<3; i++) sum += round(item->getForSymbol(paceTimeInZonesPolarized[i]));

            // update as percent of total
            for(int i=0; i<3; i++) {
                double time =round(item->getForSymbol(paceTimeInZonesPolarized[i]));
                if (time > 0 && sum > 0) setPercent(i, round((time/sum) * 100));
                else setPercent(i, 0);
            }
        } else if ((item->isRun || item->isSwim) && context->athlete->paceZones(item->isSwim)) {

            int numzones;
            int range = context->athlete->paceZones(item->isSwim)->whichRange(item->dateTime.date());

            if (range > -1) {

                double sum=0;
                numzones = context->athlete->paceZones(item->isSwim)->numZones(range);
                for(int i=0; i<categories.count() && i < numzones;i++) {
                    sum += item->getForSymbol(paceTimeInZones[i]);
                }

                // update as percent of total
                for(int i=0; i<categories.count(); i++) {
                    double time =round(item->getForSymbol(paceTimeInZones[i]));
                    if (time > 0 && sum > 0) setPercent(i, round((time/sum) * 100));
                    else setPercent(i, 0);
                }

            } else {

                for(int i=0; i<categories.count(); i++) setPercent(i, 0);
            }

        } else {

            for(int i=0; i<categories.count(); i++) setPercent(i, 0);
        }
    }
    break;

    case RideFile::wbal:
    {
        // get total time in zones
        double sum=0;
        for(int i=0; i<4; i++) sum += round(item->getForSymbol(timeInZonesWBAL[i]));

        // update as percent of total
        for(int i=0; i<4; i++) {
            double time =round(item->getForSymbol(timeInZonesWBAL[i]));
            if (time > 0 && sum > 0) setPercent(i, round((time/sum) * 100));
            else setPercent(i, 0);
        }
    }
    break;

    } // switch
    return percents;
}

void
ZoneOverviewItem::setDateRange(DateRange dr)
{
    Specification spec;
    spec.setDateRange(dr);
    setFilter(this, spec);
    percents = percentsFor(parent->context, spec);
    draw();
}

void
ZoneOverviewItem::setData(RideItem *item)
{
    if (item == NULL || item->ride() == NULL) return;
    percents = percentsFor(parent->context, item);
    draw();
}

// a bar beside a bar for each
void
ZoneOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    others.clear();
    foreach (const TileSubject &s, subjects)
        others << (parent->scope & OverviewScope::ANALYSIS ? percentsFor(s.context, s.ride) : percentsFor(s.context, s.specification()));
    compareNames = subjects;
    draw();
}

void
RouteOverviewItem::setData(RideItem *item)
{
    if (item == NULL || item->ride() == NULL) return;
    routeline->setTracks({ Routeline::track(item->ride(), QColor(150,150,150)) });
}

void
RouteOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    QVector<Routeline::Track> tracks;
    foreach (const TileSubject &s, subjects) tracks << Routeline::track(s.ride->ride(), s.color);
    compareNames = subjects;
    routeline->setTracks(tracks);
}

// Each activity that a specification passes. When comparing they are one color, and dates count from the start of the range
void
IntervalOverviewItem::add(QList<BPointF> &points, const Context *context, const Specification &constspec, const TileSubject *subject) const
{
    Specification spec = constspec;
    RideMetricFactory &factory = RideMetricFactory::instance();
    const RideMetric *xm = factory.rideMetric(xsymbol);
    const RideMetric *ym = factory.rideMetric(ysymbol);
    double xoff = 0;
    double yoff = 0;
    bool first=true;

    foreach(RideItem *item, context->athlete->rideCache->rides()) {

        if (!spec.pass(item)) continue;

        // get the x and y VALUE
        double x = item->getForSymbol(xsymbol, GlobalContext::context()->useMetricUnits);
        double y = item->getForSymbol(ysymbol, GlobalContext::context()->useMetricUnits);
        double z = item->getForSymbol(zsymbol, GlobalContext::context()->useMetricUnits);

        // truncate dates and use offsets
        const double start = subject ? QDate(1900,01,01).daysTo(subject->range.from) : 0;
        if (first && xm->isDate())  xoff = subject ? start : x;
        if (first && ym->isDate())  yoff = subject ? start : y;
        first = false;

        BPointF add;
        add.x = x - xoff;
        add.xoff = xoff;
        add.y = y - yoff;
        add.yoff = yoff;
        add.z = z;
        add.fill = item->color;
        if (context == parent->context) add.item = item; // for click thru
        if (add.fill.red() == 1 && add.fill.green() == 1 && add.fill.blue() == 1) add.fill = GColor(CPLOTMARKER);
        add.label = item->getText("Workout Code","blank");
        if (subject) {
            add.fill = subject->color;
            add.label = subject->name + ": " + add.label;
        }
        points << add;
    }
}

bool
IntervalOverviewItem::setMetrics()
{
    RideMetricFactory &factory = RideMetricFactory::instance();
    const RideMetric *xm = factory.rideMetric(xsymbol);
    const RideMetric *ym = factory.rideMetric(ysymbol);
    if (!xm || !ym) return false; // avoid crashes when metrics are not available

    xdp = xm->precision();
    ydp = ym->precision();
    bubble->setAxisNames(xm->name(), ym->name());
    return true;
}

// the lowest there is, or a tenth of the way to the highest so that those with next to nothing are left out
static void
lowest(const QList<BPointF> &points, double &minx, double &miny)
{
    double maxx = 0, maxy = 0;
    minx = miny = 0;
    for (int i=0; i<points.count(); i++) {
        const BPointF &p = points[i];
        if (!i || p.x<minx) minx=p.x;
        if (!i || p.y<miny) miny=p.y;
        if (!i || p.x>maxx) maxx=p.x;
        if (!i || p.y>maxy) maxy=p.y;
    }
    const double xdiff = (maxx-minx) / 10.0f, ydiff = (maxy-miny) / 10.0f;
    if (miny >= 0 && ydiff > miny) miny = ydiff;
    if (minx >= 0 && xdiff > minx) minx = xdiff;
    minx = floor(minx);
    miny = floor(miny);
}

// all at one scale, with each leaving out what it does when it is not compared
void
IntervalOverviewItem::setActivities(const QList<QList<BPointF>> &all)
{
    QList<BPointF> points;
    double minx = 0, maxx = 0, miny = 0, maxy = 0;
    bool first = true;
    const RideMetric *xm = RideMetricFactory::instance().rideMetric(xsymbol);
    const bool xdate = xm && xm->isDate();
    foreach (const QList<BPointF> &some, all) {
        double lowx, lowy;
        lowest(some, lowx, lowy);
        if (comparing && xdate) lowx = 0; // the first days are as good as any
        foreach (const BPointF &p, some) {
            if (p.x < lowx || p.y < lowy) continue;
            points << p;
            if (first || lowx<minx) minx=lowx;
            if (first || lowy<miny) miny=lowy;
            if (first || p.x>maxx) maxx=p.x;
            if (first || p.y>maxy) maxy=p.y;
            first = false;
        }
    }
    maxx=ceil(maxx);
    maxy=ceil(maxy);

    // one of them, or all the same, such as when each is a whole ride and x is when they start
    if (comparing && maxx <= minx) maxx = minx + 1;
    if (comparing && maxy <= miny) maxy = miny + 1;

    // set range before points to filter
    bubble->setPoints(points, minx,maxx,miny,maxy, true);
}

void
IntervalOverviewItem::setDateRange(DateRange dr)
{
    if (!setMetrics()) return;

    // for metrics lets truncate to today
    if (dr.to > QDate::currentDate()) dr.to = QDate::currentDate();

    Specification spec;
    spec.setDateRange(dr);
    setFilter(this, spec);

    QList<BPointF> points;
    add(points, parent->context, spec, NULL);
    setActivities({ points });
}

void
IntervalOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    compareNames = subjects;
    if (!setMetrics()) return;

    const bool metricunits = GlobalContext::context()->useMetricUnits;
    QList<QList<BPointF>> all;
    foreach (TileSubject s, subjects) {
        QList<BPointF> points;
        if (parent->scope & OverviewScope::ANALYSIS) {
            // what is compared is an interval already, so there is one for each
            BPointF one;
            one.x = s.ride->getForSymbol(xsymbol, metricunits);
            one.y = s.ride->getForSymbol(ysymbol, metricunits);
            one.z = s.ride->getForSymbol(zsymbol, metricunits);
            one.fill = s.color;
            one.label = s.name;
            points << one;
        } else {
            if (s.range.to > QDate::currentDate()) s.range.to = QDate::currentDate();
            add(points, s.context, s.specification(), &s);
        }
        all << points;
    }
    setActivities(all);
}

void
IntervalOverviewItem::setData(RideItem *item)
{
    this->item = item;

    if (item == NULL || item->ride() == NULL) return;

    setData(item, true);
}

void
IntervalOverviewItem::setData(RideItem *item, bool animate)
{
    if (item == nullptr) {
        return;
    }

    if (block || !setMetrics()) return;
    block = true;

    double minx = 999999999;
    double maxx =-999999999;
    double miny = 999999999;
    double maxy =-999999999;

    //set the x, y series
    QList<BPointF> points;
    foreach(IntervalItem *interval, item->intervals()) {
        // get the x and y VALUE
        double x = interval->getForSymbol(xsymbol, GlobalContext::context()->useMetricUnits);
        double y = interval->getForSymbol(ysymbol, GlobalContext::context()->useMetricUnits);
        double z = interval->getForSymbol(zsymbol, GlobalContext::context()->useMetricUnits);

        BPointF add;
        add.x = x;
        add.y = y;
        add.z = z;

        if (interval == this->hover || interval->selected) add.fill = GColor(CPLOTMARKER);
        else add.fill = interval->color;
        add.label = interval->name;
        points << add;

        if (x<minx) minx=x;
        if (y<miny) miny=y;
        if (x>maxx) maxx=x;
        if (y>maxy) maxy=y;
    }


    // set scale
    maxx=ceil(maxx); minx=floor(minx);
    maxy=ceil(maxy); miny=floor(miny);

    // set range before points to filter
    bubble->setPoints(points, minx,maxx,miny,maxy, animate);

    // avoid reentrancy
    block=false;
}


void
RPEOverviewItem::itemGeometryChanged() {

    QRectF geom = geometry();

    if (sparkline) {

        // make space for the rpe rating widget if needed
        int minh=6;
        if (!comparing && geom.height() > (ROWHEIGHT*5)+20) {
            rperating->show();
            rperating->setGeometry(20+(ROWHEIGHT*2), ROWHEIGHT*3, geom.width()-40-(ROWHEIGHT*4), ROWHEIGHT*2);
        } else { // not set for meta or metric
            rperating->hide();
        }
        minh=7;

        // space enough?
        if (!comparing && geom.height() > (ROWHEIGHT*minh)) {
            sparkline->show();
            sparkline->setGeometry(20, ROWHEIGHT*(minh-2), geom.width()-40, geom.height()-20-(ROWHEIGHT*(minh-2)));
        } else {
            sparkline->hide();
        }
    }
}

void
KPIOverviewItem::itemGeometryChanged() {

    QRectF geom = geometry();

    if (progressbar) {

        // make space for the progress bar
        int minh=6;

        // space enough?
        if (!comparing && geom.height() > (ROWHEIGHT*minh) && (start != 0 || stop != 0)) {
            progressbar->setGeometry(20, ROWHEIGHT*(minh-2), geom.width()-40, geom.height()-20-(ROWHEIGHT*(minh-2)));
            progressbar->show();
        } else {
            progressbar->hide();
        }
    }
}

void
DataOverviewItem::itemGeometryChanged()
{
    if (names.count() > 0) {

        // if we are multirow we need to set the scrollbar
        int rows = values.count() / names.count();

        if (rows > 2) {

            // lets work out the dataarea, bit of a faff and need to keep aligned with paint
            // method - todo: refactor out duplicated code
            QFontMetrics fm(multirow ? parent->smallfont : parent->midfont, parent->device());
            double lineheight = fm.boundingRect("XXX").height() * 1.2f;
            double scrollwidth = fm.boundingRect("X").width();
            QRectF paintarea = QRectF(20,ROWHEIGHT*2, geometry().width()-40, geometry().height()-20-(ROWHEIGHT*2));
            QRectF dataarea = paintarea;
            dataarea.setY(dataarea.y() + (lineheight*2) + (lineheight*0.25f)); // 0.2 is the line spacing

            // set geometry to rhs
            scrollbar->setGeometry(dataarea.right() - scrollwidth, dataarea.top(), scrollwidth, dataarea.height());

        } else {
            // not needed
            scrollbar->setGeometry(0,0,0,0);
        }

    } else {

        // not needed- optimising out just adds another calc
        scrollbar->setGeometry(0,0,0,0);
    }
}

void
MetricOverviewItem::itemGeometryChanged() {

    QRectF geom = geometry();

    if (sparkline) {

        // make space for the rpe rating widget if needed
        int minh=6;

        // space enough?
        if (!comparing && geom.height() > (ROWHEIGHT*minh)) {
            sparkline->show();
            sparkline->setGeometry(20, ROWHEIGHT*(minh-2), geom.width()-40, geom.height()-20-(ROWHEIGHT*(minh-2)));
        } else {
            sparkline->hide();
        }
    }
}

// painter truncates the list depending upon the size of the widget
void TopNOverviewItem::itemGeometryChanged() { }

void
MetaOverviewItem::itemGeometryChanged() {

    QRectF geom = geometry();

    if (sparkline) {

        // make space for the rpe rating widget if needed
        int minh=6;

        // space enough?
        if (!comparing && geom.height() > (ROWHEIGHT*minh)) {
            sparkline->show();
            sparkline->setGeometry(20, ROWHEIGHT*(minh-2), geom.width()-40, geom.height()-20-(ROWHEIGHT*(minh-2)));
        } else {
            sparkline->hide();
        }
    }
}

void
PMCOverviewItem::itemGeometryChanged() { }

void
RouteOverviewItem::itemGeometryChanged() {

    QRectF geom = geometry();

    // route map needs adding to scene etc
    const double names = comparing ? 80 : 0;
    routeline->show();
    routeline->setGeometry(20,ROWHEIGHT+40+names, geom.width()-40, geom.height()-(60+ROWHEIGHT+names));
}

void
IntervalOverviewItem::itemGeometryChanged() {

    QRectF geom = geometry();

    bubble->show();

    // disable animation when changing geometry
    bubble->setGeometry(20,20+(ROWHEIGHT*2), geom.width()-40, geom.height()-(40+(ROWHEIGHT*2)));
}


void
ZoneOverviewItem::itemGeometryChanged() {

    chartsAt = QRectF(20,20+(ROWHEIGHT*2), geometry().width()-40, geometry().height()-(40+(ROWHEIGHT*2)));
    charts->share(QRectF(QPointF(0,0), chartsAt.size()), false);
    if (comparing && valuesShown != valuesFit()) draw();
}

void
DonutOverviewItem::itemGeometryChanged() {

    chartsAt = QRectF(20,20+(ROWHEIGHT*2), geometry().width()-40, geometry().height()-(40+(ROWHEIGHT*2)));
    charts->spread(QRectF(QPointF(0,0), chartsAt.size()));
}

void
KPIOverviewItem::itemPaint(QPainter *painter) {

    if (paintCompared(painter)) return;

    double addy = 0;
    if (units != "") addy = QFontMetrics(parent->smallfont).height();

    // mid is slightly higher to account for space around title, move mid up
    double mid = (ROWHEIGHT*1.5f) + ((geometry().height() - (ROWHEIGHT*2)) / 2.0f) - (addy/2);

    // if we're deep enough to show the sparkline then stop
    if (geometry().height() > (ROWHEIGHT*6)) mid=((ROWHEIGHT*1.5f) + (ROWHEIGHT*3) / 2.0f) - (addy/2);

    // we align centre and mid
    QFontMetrics fm(parent->bigfont);
    QRectF rect = QFontMetrics(parent->bigfont, parent->device()).boundingRect(value);

    painter->setPen(GColor(CPLOTMARKER));
    painter->setFont(parent->bigfont);
    painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                              mid + (fm.ascent() / 3.0f)), value); // divided by 3 to account for "gap" at top of font

    // now units
    if (units != "" && addy > 0) {
        painter->setPen(QColor(100,100,100));
        painter->setFont(parent->smallfont);

        painter->drawText(QPointF((geometry().width() - QFontMetrics(parent->smallfont).horizontalAdvance(units)) / 2.0f,
                              mid + (fm.ascent() / 3.0f) + addy), units); // divided by 3 to account for "gap" at top of font
    }


    // paint the range and mean if the chart is shown
    if (progressbar->isVisible()) {
        //sparkline->paint(painter, option, widget);

        // in small font max min at top bottom right of chart
        double bottom = progressbar->geometry().top() + (ROWHEIGHT*2.5);
        double left = ROWHEIGHT*2;
        double right = geometry().width()-(ROWHEIGHT*2);

        painter->setPen(QColor(100,100,100));
        painter->setFont(parent->smallfont);

        QString stoptext = istime ? time_to_string(stop, true) : Utils::removeDP(QString("%1").arg(stop));
        QString starttext = istime ? time_to_string (start, true) : Utils::removeDP(QString("%1").arg(start));
        painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(stoptext), bottom), stoptext);
        painter->drawText(QPointF(left, bottom), starttext);

        // percentage in mid font...
        if (geometry().height() >= (ROWHEIGHT*8)) {

            double percent = round((progressbar->getCurrentValue()-start)/(stop-start) * 100.0);
            QString percenttext = Utils::removeDP(QString("%1%").arg(percent));

            QFontMetrics mfm(parent->midfont);
            QRectF mrect = QFontMetrics(parent->midfont, parent->device()).boundingRect(percenttext);

            if (!percenttext.startsWith("nan") && !percenttext.startsWith("inf") && percenttext != "0%") {

                // title color, copied code from chartspace.cpp, should really be a cleaner way to get these
                if (GCColor::luminance(GColor(CCARDBACKGROUND)) < 127) painter->setPen(QColor(200,200,200));
                else painter->setPen(QColor(70,70,70));

                painter->setFont(parent->midfont);
                painter->drawText(QPointF((geometry().width() - mrect.width()) / 2.0f, (ROWHEIGHT * 4.5) + mid + (mfm.ascent() / 3.0f)), percenttext); // divided by 3 to account for "gap" at top of font
            }
        }
    }
}

DataOverviewItem::Layout
DataOverviewItem::layoutTable() const
{
    Layout layout;
    QFontMetrics fm(multirow ? parent->smallfont : parent->midfont, parent->device());
    layout.lineheight = fm.boundingRect("XXX").height() * 1.2f;

    // our bounding rectangle
    layout.area = QRectF(20,ROWHEIGHT*2, geometry().width()-40, geometry().height()-20-(ROWHEIGHT*2));

    // rows of data with column headings- will make paged and interactive in v3.7
    //
    // layout like this:  |hvvvsvvvsvvvsvvvsvvvh|
    // where:
    //     h is hmargin
    //     vvv is metric value
    //     s is hspace
    //
    double hmargin = ROWHEIGHT, content = 0;
    foreach(double width, columnWidths) content += width;
    layout.hspace = geometry().width() - (content + hmargin + hmargin);
    layout.hspace = (layout.hspace > 0) ? layout.hspace / (columnWidths.count()-1) : hmargin; // minimum space

    layout.heading = layout.data = layout.area;
    layout.heading.setHeight(layout.lineheight*2);
    layout.data.setY(layout.data.y() + (layout.lineheight*2) + (layout.lineheight*0.25f)); // 0.2 is the line spacing

    // scroll position, only really relevant for multirow
    const double scrolled = scrollbar->pos();
    layout.startrow = scrolled ? scrolled/layout.lineheight + 1 : 0;
    return layout;
}

DataOverviewItem::Hit
DataOverviewItem::hitTest(const Layout &layout, QPointF pos) const
{
    Hit hit;
    if (!multirow || names.count() == 0 || values.count() < names.count() || !QRectF(QPointF(), geometry().size()).contains(pos)) return hit;

    if (layout.heading.contains(pos)) {

        double x = layout.heading.x();
        for (int i=0; i<columnWidths.count(); i++) {
            const QRectF area(x, layout.heading.y(), columnWidths[i]+layout.hspace, layout.lineheight*2.25f);
            if (area.contains(pos)) { hit.column = i; hit.area = area; }
            x += columnWidths[i] + layout.hspace;
        }

    } else if (!scrollbar->isDragging()) {

        const int row = (pos.y()-layout.data.top())/layout.lineheight;
        const QRectF area(layout.data.left(), layout.data.top()+(row*layout.lineheight), layout.data.width(), layout.lineheight);
        if (area.contains(pos)) { hit.row = row + layout.startrow; hit.area = area; }
    }
    return hit;
}

bool
DataOverviewItem::mouse(const PageMouse &event)
{
    ChartSpaceItem::mouse(event);
    const Layout layout = layoutTable();
    const QPointF pos = parent->pointer() - geometry().topLeft();

    switch (event.type) {
    case PageMouse::Enter: enteredat = parent->viewPointer(); break;
    case PageMouse::Wheel:

        // not when it is only here because the page was scrolled
        if (enteredat == parent->viewPointer() || !scrollbar->canscroll()) return false;
        scrollbar->movePos(event.delta);
        return true;

    case PageMouse::Press:

        if (layout.area.contains(pos)) pressed = hitTest(layout, pos);
        break;

    case PageMouse::Release:
    {
        const Hit was = pressed;
        pressed = Hit();

        if (was.column != -1) {

            // sort !!
            if (lastsort == was.column) sort(was.column, lastorder == Qt::DescendingOrder ? Qt::AscendingOrder : Qt::DescendingOrder);
            else sort(was.column, Qt::DescendingOrder);
            update();

        } else if (hasFile(was.row)) {

            // do we need to select?
            RideItem *ride = parent->context->athlete->rideCache->getRide(files[was.row]);
            if (ride) parent->context->notifyRideSelected(ride);
        }
        return false; // that may have led to anything, so do nothing after it
    }
    default: break;
    }

    // what it is over looks different
    const Hit hit = hitTest(layout, pos);
    if (hit.row != over.row || hit.column != over.column) {
        over = hit;
        update();
    }

    // if its an interval we should signal hovering
    if (event.type == PageMouse::Move && hit.row >= 0 && hit.row < intervals.count() && !hasFile(hit.row) && parent->context->currentRideItem() &&
        intervals[hit.row] != "" && intervals[hit.row] != hoversignal) {
        hoversignal = intervals[hit.row];
        foreach(IntervalItem *it, const_cast<RideItem*>(parent->context->currentRideItem())->intervals()) {
            if (it->name == hoversignal) {
                parent->context->notifyIntervalHover(it);
                break;
            }
        }
    }
    return false;
}

QRectF
DataOverviewItem::hotspot()
{
    // use the paint area, regardless of rows as too expensive to compute
    return QRectF(20,ROWHEIGHT*2, geometry().width()-40, geometry().height()-20-(ROWHEIGHT*2));
}

// export the data to a CSV file
void
DataOverviewItem::exportData()
{
    // badly formed or no data to export
    if (names.count() == 0 || values.count() == 0 || values.count() < names.count()) {
        QMessageBox::critical(parent, tr("Export Table Data"), tr("Data malformed or not available."));
        return;
    }

    QString basename = name == "" ? "data" : name;
    QString suffix="csv";

    // get a filename to open
    QString fileName = QFileDialog::getSaveFileName(parent, tr("Export Table Data to CSV"),
                       QDir::homePath()+"/" + basename + ".csv",
                       ("*.csv;;"), &suffix, QFileDialog::DontUseNativeDialog); // native dialog hangs

    if (fileName.isEmpty()) return;

    // open and truncate
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly)) return;
    file.resize(0);

    // stream, output without a BOM, unlikely to be expected (?)
    QTextStream out(&file);
    // unified codepage and BOM for identification on all platforms
    //out.setGenerateByteOrderMark(true);

    // headers- taking care to protect for csv output
    for (int col=0; col<names.count(); col++) {
        out << Utils::csvprotect(names[col], QChar(','));
        if ((col+1) < names.count()) out << ",";
    }
    out << "\n";

    // line items
    int rows = values.count() / names.count();
    for (int row=0; row<rows; row++) {

        // output a row
        for(int j=0; j<names.count(); j++) {
            int offset = (rows * j) + row;
            out << (values.count() > offset ? Utils::csvprotect(values[offset], QChar(',')) : "");
            if ((j+1) < names.count()) out << ",";
        }
        out << "\n";
    }

    // close
    out.flush();
    file.close();

}

void
DataOverviewItem::itemPaint(QPainter *painter) {

    if (comparing && (names.isEmpty() || values.isEmpty())) { paintCompared(painter); return; }
    if (comparing) paintSubjects(painter, compareNames, subjectsArea(), parent->smallfont, textColor());

    // paint nothing if no values - or a mismatch
    if (names.count() == 0 || values.count() == 0 || values.count() < names.count()) return;

    // don't paint on the edges
    QRectF geom = geometry();
    painter->setClipRect(40,40,geom.width()-80,geom.height()-80);

    // step 1: calculate paint metrics, colors, fonts, margins etc etc ...

    // we use the mid font, so lets get some font metrics
    QFontMetrics fm(multirow ? parent->smallfont : parent->midfont, parent->device());
    const Layout layout = layoutTable();
    const double lineheight = layout.lineheight, hspace = layout.hspace;
    const QRectF paintarea = layout.area;
    const int startrow = layout.startrow;

    // default horizontal spacing, no flex here, is what it is
    double hmargin=ROWHEIGHT;

    // fonts and colors for data
    QFont normal = multirow ? parent->smallfont : parent->midfont;
    QFont bold = normal;
    bold.setBold(true);

    // normal just grey, we highlight with plot marker
    QColor cnormal = (GCColor::luminance(GColor(CCARDBACKGROUND)) < 127) ? QColor(200,200,200) : QColor(70,70,70);


    // step 2: where is the mouse hovering, paint a background etc ....

    int hoverrow = -1; // remember if the mouse is over a particular row.

    // a heading, or a row that can be clicked, has a background. Any other row is highlighted
    const Hit hit = hitTest(layout, parent->pointer() - geometry().topLeft());
    if (hit.column != -1 || hasFile(hit.row)) {
        painter->setPen(Qt::NoPen);
        QColor darkgray(120,120,120,120);
        painter->setBrush(darkgray);
        painter->drawRect(hit.area);
    } else hoverrow = hit.row;

    // step 3: paint the table from here ....
    painter->setFont(normal);
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(cnormal, 4, Qt::SolidLine, Qt::RoundCap));

    if (multirow) {

        // heading row
        double xoffset = hmargin;
        double yoffset = paintarea.topLeft().y()+lineheight;
        for(int i=0; i<names.count(); i++) {

            // column name
            painter->drawText(xoffset, yoffset, names[i]); // todo: centering

            // if we are the sort column we need an indicator
            if (lastsort == i) {

                QFontMetrics fm(normal);
                QRectF tb = fm.boundingRect(names[i]);
                QRectF cb = fm.boundingRect("X");

                double direction = lastorder == Qt::AscendingOrder ? +1 : -1;

                // tick
                QPointF start(xoffset+tb.width()+(cb.width()*1.8), yoffset-(cb.height()/5));
                painter->drawLine(start, start-QPointF(cb.width()/2, direction * cb.height()/5));
                painter->drawLine(start-QPointF(cb.width()/2, direction * cb.height()/5), start-QPointF(cb.width(), 0));

                //painter->setPen(cnormal);
            }
            xoffset += columnWidths[i] + hspace;
        }
        yoffset += lineheight;

        // units row
        xoffset = hmargin;
        for(int i=0; i<names.count(); i++) {
            if (units.count() > i) painter->drawText(xoffset, yoffset, units[i]); // todo: centering
            xoffset += columnWidths[i] + hspace;
        }

        // separator for heading from data
        painter->setPen(QPen(cnormal, 4, Qt::SolidLine, Qt::RoundCap));
        painter->drawLine(paintarea.topLeft() + QPointF(0, lineheight * 2.2),
                          paintarea.topRight() + QPointF(0, lineheight * 2.2));

        // data values
        xoffset = hmargin;

        // lets see if there is a hoverrow signalled from another widget
        int hoveredrow=-1;
        if (parent->scope == OverviewScope::ANALYSIS && hovered != "" && intervals.count())  hoveredrow = intervals.indexOf(hovered);

        int rows = values.count() / names.count();
        for(int i=0; i<names.count(); i++) {

            // start at top
            yoffset = paintarea.topLeft().y()+(lineheight*3);

            // paint values in columns
            int offset = rows * i;
            for (int j=startrow; j<rows && offset+j < values.count(); j++) {
                QString value = values[offset+j];
                double heatvalue = heat.count() > (offset+j) ? heat[offset+j] : 0;

                // if no heat then no brush
                if (heatvalue == 0) painter->setBrush(Qt::NoBrush);
                else {
                    // lets use the heat color, but with a little translucency
                    QColor brushcolor = Utils::heatcolor(heatvalue);
                    brushcolor.setAlpha(127);
                    painter->fillRect(xoffset,yoffset-(lineheight*0.8), columnWidths[i]+(hspace/2), lineheight, QBrush(brushcolor));
                }

                // highlight rows when hovering and click thru not available
                if ((j == hoverrow || j == hoveredrow) && !scrollbar->isDragging()) {
                    painter->setFont(bold);
                    painter->setPen(GColor(CPLOTMARKER));
                } else {
                    painter->setFont(normal);
                    painter->setPen(cnormal);
                }

                painter->drawText(xoffset, yoffset, value);

                // whose it is, when comparing
                if (!i && j < owners.count()) painter->fillRect(QRectF(xoffset-(hmargin/2), yoffset-(lineheight*0.7), 12, lineheight*0.8), owners[j]);
                yoffset += lineheight;
            }

            // move across to next column
            xoffset += columnWidths[i] + hspace;
        }

    } else {

        // names (units) - left aligned
        double xoffset = hmargin;
        double yoffset = paintarea.topLeft().y()+lineheight;
        for(int i=0; i<names.count() && i<values.count(); i++) {

            QString text = names[i];
            if (i<units.count() && units[i] != "") text += " (" + units[i] + ")";

            painter->drawText(xoffset, yoffset, text);
            yoffset += lineheight;
        }

        // value - right aligned
        yoffset = paintarea.topLeft().y()+lineheight;
        for(int i=0; i<values.count(); i++) {

            QRectF bound = fm.boundingRect(values[i]);
            xoffset = geometry().width() - (bound.width() + hmargin);

            double heatvalue = heat.count() > i ? heat[i] : 0;

            // if no heat then no brush
            if (heatvalue == 0) painter->setBrush(Qt::NoBrush);
            else {
                // lets use the heat color, but with a little translucency
                QColor brushcolor = Utils::heatcolor(heatvalue);
                brushcolor.setAlpha(127);
                painter->fillRect(xoffset,yoffset-(lineheight*0.8), columnWidths[i]+(hspace/2), lineheight, QBrush(brushcolor));
            }

            painter->drawText(xoffset, yoffset, values[i]);
            yoffset += lineheight;
        }
    }
}

void
RPEOverviewItem::itemPaint(QPainter *painter) {

    if (paintCompared(painter)) return;

    // we need the metric units
    double addy = 0;
    if (rperating->isVisible()) addy=ROWHEIGHT*2; // shift up for rperating

    // mid is slightly higher to account for space around title, move mid up
    double mid = (ROWHEIGHT*1.5f) + ((geometry().height() - (ROWHEIGHT*2)) / 2.0f) - (addy/2);

    // if we're deep enough to show the sparkline then stop
    if (geometry().height() > (ROWHEIGHT*6)) mid=((ROWHEIGHT*1.5f) + (ROWHEIGHT*3) / 2.0f) - (addy/2);

    // we align centre and mid
    QFontMetrics fm(parent->bigfont);
    QRectF rect = QFontMetrics(parent->bigfont, parent->device()).boundingRect(value);

    painter->setPen(GColor(CPLOTMARKER));
    painter->setFont(parent->bigfont);
    painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f, mid + (fm.ascent() / 3.0f)), value); // divided by 3 to account for "gap" at top of font
    painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f, mid + (fm.ascent() / 3.0f)), value); // divided by 3 to account for "gap" at top of font

    // paint the range and mean if the chart is shown
    if (showrange && sparkline && sparkline->isVisible()) {

        // in small font max min at top bottom right of chart
        double top = sparkline->geometry().top();
        double bottom = sparkline->geometry().bottom();
        double right = sparkline->geometry().right();

        painter->setPen(QColor(100,100,100));
        painter->setFont(parent->smallfont);

        painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(upper) - 80,
                              top - 40 + (fm.ascent() / 2.0f)), upper);
        painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(lower) - 80,
                              bottom -40), lower);

        painter->setPen(QColor(50,50,50));
        painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(mean) - 80,
                              ((top+bottom)/2) + (fm.tightBoundingRect(mean).height()/2) - 60), mean);
    }

    // regardless we always show up/down/same
    QPointF bl = QPointF((geometry().width() - rect.width()) / 2.0f, mid + (fm.ascent() / 3.0f));
    QRectF trect = fm.tightBoundingRect(value);
    QRectF trirect(bl.x() + trect.width() + ROWHEIGHT,
                   bl.y() - trect.height(), trect.height()*0.66f, trect.height());

    // trend triangle
    QPainterPath triangle;
    painter->setBrush(QBrush(QColor(up ? Qt::darkGreen : Qt::darkRed)));
    painter->setPen(Qt::NoPen);

    triangle.moveTo(trirect.left(), (trirect.top()+trirect.bottom())/2.0f);
    triangle.lineTo((trirect.left() + trirect.right()) / 2.0f, up ? trirect.top() : trirect.bottom());
    triangle.lineTo(trirect.right(), (trirect.top()+trirect.bottom())/2.0f);
    triangle.lineTo(trirect.left(), (trirect.top()+trirect.bottom())/2.0f);

    painter->drawPath(triangle);
}

void
MetricOverviewItem::itemPaint(QPainter *painter) {

    if (paintCompared(painter)) return;

    // put the medal up so all else paints over it
    if (parent->scope == OverviewScope::ANALYSIS && metric && metric->isDate() == false && rank < 4) {

        // paint a medal
        QPixmap *medal;
        switch(rank) {
        case 1: medal=&gold; break;
        case 2: medal=&silver; break;
        default:
        case 3: medal=&bronze; break;
        }

        // draw unscaled
        painter->setClipRect(0,0,geometry().width(),geometry().height());
        painter->drawPixmap(QPointF(ROWHEIGHT, ROWHEIGHT*2), *medal);

        // rank
        if (beststring == tr("Career"))  painter->setPen(GColor(CPLOTMARKER));
        else painter->setPen(QPen(QColor(150,150,150)));
        painter->setFont(parent->midfont);
        painter->drawText(QRectF(0, (ROWHEIGHT*2)+medal->height()+10, medal->width()+(ROWHEIGHT*2), ROWHEIGHT*2), beststring, Qt::AlignTop|Qt::AlignHCenter);
    }

    double addy = 0;
    if (units != "" && units != tr("seconds")) addy = QFontMetrics(parent->smallfont).height();

    // mid is slightly higher to account for space around title, move mid up
    double mid = (ROWHEIGHT*1.5f) + ((geometry().height() - (ROWHEIGHT*2)) / 2.0f) - (addy/2);

    // if we're deep enough to show the sparkline then stop
    if (geometry().height() > (ROWHEIGHT*6)) mid=((ROWHEIGHT*1.5f) + (ROWHEIGHT*3) / 2.0f) - (addy/2);

    // we align centre and mid
    bool prevItalic = parent->bigfont.italic();
    parent->bigfont.setItalic(overridden);
    QFontMetrics fm(parent->bigfont);
    QRectF rect = QFontMetrics(parent->bigfont, parent->device()).boundingRect(value);

    painter->setPen(GColor(CPLOTMARKER));
    painter->setFont(parent->bigfont);
    painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                              mid + (fm.ascent() / 3.0f)), value); // divided by 3 to account for "gap" at top of font
    parent->bigfont.setItalic(prevItalic);

    // now units
    if (units != "" && addy > 0) {
        painter->setPen(QColor(100,100,100));
        painter->setFont(parent->smallfont);

        painter->drawText(QPointF((geometry().width() - QFontMetrics(parent->smallfont).horizontalAdvance(units)) / 2.0f,
                              mid + (fm.ascent() / 3.0f) + addy), units); // divided by 3 to account for "gap" at top of font
    }

    // paint the range and mean if the chart is shown
    if (showrange && sparkline && sparkline->isVisible()) {
        //sparkline->paint(painter, option, widget);

        // in small font max min at top bottom right of chart
        double top = sparkline->geometry().top();
        double bottom = sparkline->geometry().bottom();
        double right = sparkline->geometry().right();

        painter->setPen(QColor(100,100,100));
        painter->setFont(parent->smallfont);

        painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(upper) - 80,
                              top - 40 + (fm.ascent() / 2.0f)), upper);
        painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(lower) - 80,
                              bottom -40), lower);

        painter->setPen(QColor(50,50,50));
        painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(mean) - 80,
                              ((top+bottom)/2) + (fm.tightBoundingRect(mean).height()/2) - 60), mean);
    }

    // regardless we always show up/down/same
    QPointF bl = QPointF((geometry().width() - rect.width()) / 2.0f, mid + (fm.ascent() / 3.0f));
    QRectF trect = fm.tightBoundingRect(value);
    QRectF trirect(bl.x() + trect.width() + ROWHEIGHT,
                   bl.y() - trect.height(), trect.height()*0.66f, trect.height());

    // activity show if current one is up or down on trend for last 30 days..
    if (parent->scope == OverviewScope::ANALYSIS && metric && !metric->isDate()) {

        // trend triangle
        QPainterPath triangle;
        painter->setBrush(QBrush(QColor(up ? Qt::darkGreen : Qt::darkRed)));
        painter->setPen(Qt::NoPen);

        triangle.moveTo(trirect.left(), (trirect.top()+trirect.bottom())/2.0f);
        triangle.lineTo((trirect.left() + trirect.right()) / 2.0f, up ? trirect.top() : trirect.bottom());
        triangle.lineTo(trirect.right(), (trirect.top()+trirect.bottom())/2.0f);
        triangle.lineTo(trirect.left(), (trirect.top()+trirect.bottom())/2.0f);

        painter->drawPath(triangle);
    }

}

QRectF
TopNOverviewItem::hotspot()
{
    return QRectF(20,ROWHEIGHT*2, geometry().width()-40, geometry().height()-20-(ROWHEIGHT*2));
}

// where each of them is painted, and how many there is room for
static const double gl_bestsmargin = 30;

QRectF
TopNOverviewItem::itemArea(int i) const
{
    const double rowheight = QFontMetrics(parent->smallfont).ascent() + gl_bestsmargin;
    return QRectF(20, (ROWHEIGHT*2)+gl_bestsmargin+(i*rowheight), geometry().width()-40, rowheight);
}

int
TopNOverviewItem::itemAt(QPointF pos) const
{
    const int maxrows = (geometry().height()-20-(ROWHEIGHT*2)-gl_bestsmargin) / itemArea(0).height();
    for (int i=0; i<maxrows && i<ranked.count(); i++) if (itemArea(i).contains(pos)) return i;
    return -1;
}

bool
TopNOverviewItem::mouse(const PageMouse &event)
{
    ChartSpaceItem::mouse(event);
    const int i = itemAt(parent->pointer() - geometry().topLeft());

    if (event.type == PageMouse::Press) pressed = i >= 0 ? ranked[i].item : nullptr;
    else if (event.type == PageMouse::Release) {
        RideItem *was = pressed;
        pressed = nullptr;
        if (was) parent->context->notifyRideSelected(was);
        return false; // that may have led to anything, so do nothing after it
    }

    // what it is over looks different
    if (i != over) {
        over = i;
        update();
    }
    return false;
}

void
TopNOverviewItem::itemPaint(QPainter *painter) {

    if (comparing) paintSubjects(painter, compareNames, subjectsArea(), parent->smallfont, textColor());

    // CALC GEOM / OFFSETS
    QFontMetrics fm(parent->smallfont);
    painter->setFont(parent->smallfont);

    // we paint the table, so lets work out the geometry and count etc
    QRectF paintarea = QRectF(20,ROWHEIGHT*2, geometry().width()-40, geometry().height()-20-(ROWHEIGHT*2));

    // max rows
    double margins = gl_bestsmargin;
    double rowheight = fm.ascent() + margins;
    int maxrows = (paintarea.height()-margins) / rowheight;

    // min and max values for what is being painted
    minv=0;
    maxv=0;
    for (int i=0; i<maxrows && i<ranked.count(); i++) {

        double v = ranked[i].v;

        // biggest value?
        if (v > maxv)  maxv = v;

        // strings for rect sizing (remember neg values are longer strings)
        if (ranked[i].value.length() > maxvalue.length()) maxvalue = ranked[i].value;

        // minv should be 0 unless it goes negative
        if (v < minv) minv=v;
    }

    // number rect
    QRectF numrect = QRectF(0,0, fm.boundingRect(QString(" %1.").arg(maxrows)).width(), fm.boundingRect(QString(" %1.").arg(maxrows)).height());

    // date rect
    QRectF daterect = QRectF(0,0, fm.boundingRect("31 May yy").width(), fm.boundingRect("31 May yy").height());

    // value rect
    QRectF valuerect = QRectF(0,0, fm.boundingRect(maxvalue).width(), fm.boundingRect(maxvalue).height());

    // bar rect
    int width = paintarea.width() - (numrect.width() + daterect.width() + valuerect.width() + (margins * 6));
    QRectF barrect = QRectF(0,10, width, 30);

    // text color
    QColor cnormal = (GCColor::luminance(GColor(CCARDBACKGROUND)) < 127) ? QColor(200,200,200) : QColor(70,70,70);

    // PAINT
    const int under = itemAt(parent->pointer() - geometry().topLeft());
    for (int i=0; i<maxrows && i<ranked.count(); i++) {

        if (i == under) {
            painter->setPen(Qt::NoPen);
            QColor darkgray(120,120,120,120);
            painter->setBrush(darkgray);
            painter->drawRect(itemArea(i));
        }

        // rank
        painter->setPen(cnormal);
        painter->drawText(paintarea.topLeft()+QPointF(margins, margins+(i*rowheight)+fm.ascent()), QString("%1.").arg(i+1));

        // date
        QString datestring = ranked[i].date.toString("d MMM yy");
        painter->drawText(paintarea.topLeft()+numrect.topRight()+QPointF(margins*2, margins+(i*rowheight)+fm.ascent()), datestring);

        // bar width bearing in mind range might start at -ve value
        double width = (ranked[i].v / (maxv-minv)) * barrect.width() * (double(transition)/100.00);

        // 0 width is invisible, always at least 5
        if (width == 0) width = 5;

        // push rect across to account for 0 being in middle of bar when -ve values
        // NOTE: minv must NEV£R be > 0 !
        double offset = (barrect.width() / (maxv-minv)) * fabs(minv);

        // rectangles for full and this value
        QRectF fullbar(paintarea.left()+numrect.width()+daterect.width()+(margins*3), paintarea.top()+margins+(i*rowheight)+fm.ascent()-35, barrect.width(), barrect.height());
        QRectF bar(offset+paintarea.left()+numrect.width()+daterect.width()+(margins*3), paintarea.top()+margins+(i*rowheight)+fm.ascent()-35, width, barrect.height());

        // draw rects
        QBrush brush(QColor(100,100,100,100));
        painter->fillRect(fullbar, brush);
        QBrush markerbrush(ranked[i].color);
        painter->fillRect(bar, markerbrush);

        // value
        painter->drawText(paintarea.topLeft()+QPointF(numrect.width()+daterect.width()+fullbar.width()+(margins*4),0)+QPointF(margins, margins+(i*rowheight)+fm.ascent()), ranked[i].value);

    }
}

void
MetaOverviewItem::itemPaint(QPainter *painter) {

    if (paintCompared(painter)) return;

    if (!sparkline && fieldtype != GcFieldType::NO_FIELD_SET) { // textual metadata field

        // mid is slightly higher to account for space around title, move mid up
        double mid = (ROWHEIGHT*1.5f) + ((geometry().height() - (ROWHEIGHT*2)) / 2.0f);

        // we align centre and mid
        QFontMetrics fm(parent->bigfont);

        if (fieldtype == GcFieldType::FIELD_TEXTBOX) {
            // long texts need to be formatted into a smaller font an word wrapped
            painter->setPen(QColor(150,150,150));
            painter->setFont(parent->smallfont);

            // draw text and wrap / truncate to bounding rectangle
            painter->drawText(QRectF(ROWHEIGHT, ROWHEIGHT*2.5, geometry().width()-(ROWHEIGHT*2),
                                                   geometry().height()-(ROWHEIGHT*4)), value);
        } else {

            // any other kind of metadata just paint it
            painter->setPen(GColor(CPLOTMARKER));
            painter->setFont(parent->bigfont);

            QString displayValue(value);
            if ((fieldtype == GcFieldType::FIELD_DATE) && (symbol == "Start Date")) {
                displayValue = (QDate(1900, 1, 1).addDays(value.toInt())).toString("dd/MM/yyyy");

            } else if ((fieldtype == GcFieldType::FIELD_TIME) && (symbol == "Start Time")) {
                displayValue = (QTime(0, 0).addSecs(value.toInt())).toString("hh:mm:ss");
            }

            QRectF rect = QFontMetrics(parent->bigfont, parent->device()).boundingRect(displayValue);

            painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                    mid + (fm.ascent() / 3.0f)), displayValue); // divided by 3 to account for "gap" at top of font
        }
    }

    if (sparkline) { // if its a numeric metadata field

        double addy = 0;

        // mid is slightly higher to account for space around title, move mid up
        double mid = (ROWHEIGHT*1.5f) + ((geometry().height() - (ROWHEIGHT*2)) / 2.0f) - (addy/2);

        // if we're deep enough to show the sparkline then stop
        if (geometry().height() > (ROWHEIGHT*6)) mid=((ROWHEIGHT*1.5f) + (ROWHEIGHT*3) / 2.0f) - (addy/2);

        // we align centre and mid
        QFontMetrics fm(parent->bigfont);
        QRectF rect = QFontMetrics(parent->bigfont, parent->device()).boundingRect(value);

        painter->setPen(GColor(CPLOTMARKER));
        painter->setFont(parent->bigfont);
        painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                                  mid + (fm.ascent() / 3.0f)), value); // divided by 3 to account for "gap" at top of font
        painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                                  mid + (fm.ascent() / 3.0f)), value); // divided by 3 to account for "gap" at top of font

        // paint the range and mean if the chart is shown
        if (showrange && sparkline) {

            if (sparkline->isVisible()) {
            //sparkline->paint(painter, option, widget);

            // in small font max min at top bottom right of chart
            double top = sparkline->geometry().top();
            double bottom = sparkline->geometry().bottom();
            double right = sparkline->geometry().right();

            painter->setPen(QColor(100,100,100));
            painter->setFont(parent->smallfont);

            painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(upper) - 80,
                                  top - 40 + (fm.ascent() / 2.0f)), upper);
            painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(lower) - 80,
                                  bottom -40), lower);


            painter->setPen(QColor(50,50,50));
            painter->drawText(QPointF(right - QFontMetrics(parent->smallfont).horizontalAdvance(mean) - 80,
                                  ((top+bottom)/2) + (fm.tightBoundingRect(mean).height()/2) - 60), mean);
            }

            // regardless we always show up/down/same
            QPointF bl = QPointF((geometry().width() - rect.width()) / 2.0f, mid + (fm.ascent() / 3.0f));
            QRectF trect = fm.tightBoundingRect(value);
            QRectF trirect(bl.x() + trect.width() + ROWHEIGHT,
                           bl.y() - trect.height(), trect.height()*0.66f, trect.height());


            // trend triangle
            QPainterPath triangle;
            painter->setBrush(QBrush(QColor(up ? Qt::darkGreen : Qt::darkRed)));
            painter->setPen(Qt::NoPen);

            triangle.moveTo(trirect.left(), (trirect.top()+trirect.bottom())/2.0f);
            triangle.lineTo((trirect.left() + trirect.right()) / 2.0f, up ? trirect.top() : trirect.bottom());
            triangle.lineTo(trirect.right(), (trirect.top()+trirect.bottom())/2.0f);
            triangle.lineTo(trirect.left(), (trirect.top()+trirect.bottom())/2.0f);

            painter->drawPath(triangle);

        }
    }
}

void
PMCOverviewItem::itemPaint(QPainter *painter) {

    if (paintCompared(painter)) return;

    // Lets use friendly names for TSB et al, as described on the TrainingPeaks website
    // here: http://home.trainingpeaks.com/blog/article/4-new-mobile-features-you-should-know-about
    // as written by Ben Pryhoda their Senior Director of Product, Device and API Integrations
    // we will make this configurable later anyway, as calling SB 'Form' is rather dodgy.
    QFontMetrics tfm(parent->titlefont, parent->device());
    QFontMetrics bfm(parent->bigfont, parent->device());

    // 4 measures to show, depending upon how much space
    // so prioritise - SB then LTS, STS, RR

    double nexty = ROWHEIGHT;
    //
    // Stress Balance
    //
    painter->setPen(QColor(200,200,200));
    painter->setFont(parent->titlefont);
    QString string = QString(tr("Form"));
    QRectF rect = tfm.boundingRect(string);
    painter->drawText(QPointF(ROWHEIGHT / 2.0f,
                              nexty + (tfm.ascent() / 3.0f)), string); // divided by 3 to account for "gap" at top of font
    nexty += rect.height() + 30;

    painter->setPen(PMCData::sbColor(sb, GColor(CPLOTMARKER)));
    painter->setFont(parent->bigfont);
    string = QString("%1").arg(round(sb));
    rect = bfm.boundingRect(string);
    painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                              nexty + (bfm.ascent() / 3.0f)), string); // divided by 3 to account for "gap" at top of font
    nexty += ROWHEIGHT*2;

    //
    // Long term Stress
    //
    if (deep > 7) {

        painter->setPen(QColor(200,200,200));
        painter->setFont(parent->titlefont);
        QString string = QString(tr("Fitness"));
        QRectF rect = tfm.boundingRect(string);
        painter->drawText(QPointF(ROWHEIGHT / 2.0f,
                                      nexty + (tfm.ascent() / 3.0f)), string); // divided by 3 to account for "gap" at top of font
        nexty += rect.height() + 30;

        painter->setPen(PMCData::ltsColor(lts, GColor(CPLOTMARKER)));
        painter->setFont(parent->bigfont);
        string = QString("%1").arg(round(lts));
        rect = bfm.boundingRect(string);
        painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                                  nexty + (bfm.ascent() / 3.0f)), string); // divided by 3 to account for "gap" at top of font
        nexty += ROWHEIGHT*2;

    }

    //
    // Short term Stress
    //
    if (deep > 11) {

        painter->setPen(QColor(200,200,200));
        painter->setFont(parent->titlefont);
        QString string = QString(tr("Fatigue"));
        QRectF rect = tfm.boundingRect(string);
        painter->drawText(QPointF(ROWHEIGHT / 2.0f,
                                  nexty + (tfm.ascent() / 3.0f)), string); // divided by 3 to account for "gap" at top of font
        nexty += rect.height() + 30;

        painter->setPen(PMCData::stsColor(sts, GColor(CPLOTMARKER)));
        painter->setFont(parent->bigfont);
        string = QString("%1").arg(round(sts));
        rect = bfm.boundingRect(string);
        painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                                  nexty + (bfm.ascent() / 3.0f)), string); // divided by 3 to account for "gap" at top of font
        nexty += ROWHEIGHT*2;

    }

    //
    // Ramp Rate
    //
    if (deep > 14) {

        painter->setPen(QColor(200,200,200));
        painter->setFont(parent->titlefont);
        QString string = QString(tr("Risk"));
        QRectF rect = tfm.boundingRect(string);
        painter->drawText(QPointF(ROWHEIGHT / 2.0f,
                                  nexty + (tfm.ascent() / 3.0f)), string); // divided by 3 to account for "gap" at top of font
        nexty += rect.height() + 30;

        painter->setPen(PMCData::rrColor(rr, GColor(CPLOTMARKER)));
        painter->setFont(parent->bigfont);
        string = QString("%1").arg(round(rr));
        rect = bfm.boundingRect(string);
        painter->drawText(QPointF((geometry().width() - rect.width()) / 2.0f,
                                  nexty + (bfm.ascent() / 3.0f)), string); // divided by 3 to account for "gap" at top of font
        nexty += ROWHEIGHT*2;

    }
}

// no custom painting for these guys, they contain widgets only
void RouteOverviewItem::itemPaint(QPainter *painter) { if (comparing) paintSubjects(painter, compareNames, subjectsArea(), parent->smallfont, textColor()); }
void IntervalOverviewItem::itemPaint(QPainter *painter) { if (comparing) paintSubjects(painter, compareNames, subjectsArea(), parent->smallfont, textColor()); }
void ZoneOverviewItem::itemPaint(QPainter *painter) { if (comparing) paintSubjects(painter, compareNames, subjectsArea(), parent->smallfont, textColor()); }

void DonutOverviewItem::itemPaint(QPainter *painter)
{
    if (comparing && shown.isEmpty()) return;
    painter->setFont(shown.count() > 1 ? parent->midfont : parent->bigfont);
    painter->setPen(GColor(CPLOTMARKER));
    painter->drawText(valueAt.translated(chartsAt.topLeft()), Qt::AlignHCenter | Qt::AlignVCenter, value);
    painter->setPen(QColor(100,100,100));
    QFontMetrics fm(parent->midfont);
    painter->setFont(parent->midfont);
    painter->drawText(QRectF(0,ROWHEIGHT*2, geometry().width(), fm.ascent()+(ROWHEIGHT*2)), Qt::AlignHCenter | Qt::AlignTop, valuename);
}


//
// OverviewItem Configuration Widget
//
OverviewItemConfig::OverviewItemConfig(ChartSpaceItem *item) : QWidget(NULL), item(item), block(false)
{
    QVBoxLayout *main = new QVBoxLayout(this);
    QFormLayout *layout = new QFormLayout();
    main->addLayout(layout);

    if (item->type != OverviewItemType::KPI && item->type != OverviewItemType::DATATABLE) main->addStretch();

    // everyone except PMC
    if (item->type != OverviewItemType::PMC) {
        name = new QLineEdit(this);
        connect(name, SIGNAL(textChanged(QString)), this, SLOT(dataChanged()));
        layout->addRow(tr("Name"), name);
    }

    if (item->type == OverviewItemType::DATATABLE) {
        exp = new QPushButton(tr("Export Data"));
        exp->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        legacySelector = new QComboBox(this);
        legacySelector->addItem(tr("User defined"), 0);
        legacySelector->addItem(tr("Totals"), DATA_TABLE_TOTALS);
        legacySelector->addItem(tr("Averages"), DATA_TABLE_AVERAGES);
        legacySelector->addItem(tr("Maximums"), DATA_TABLE_MAXIMUMS);
        legacySelector->addItem(tr("Metrics"), DATA_TABLE_METRICS);
        legacySelector->addItem(tr("Zones"), DATA_TABLE_ZONES);
        if (item->parent->scope & OverviewScope::ANALYSIS) {
            legacySelector->addItem(tr("Intervals"), DATA_TABLE_INTERVALS);
        } else {
            legacySelector->addItem(tr("Activities"), DATA_TABLE_TRENDS);
        }

        layout->addRow(tr("Legacy"), legacySelector);
        connect(legacySelector, SIGNAL(currentIndexChanged(int)), this, SLOT(setProgram(int)));
        connect(exp, SIGNAL(clicked()), item, SLOT(exportData()));

    }

    // trends view always has a filter
    if (item->parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN)) {
        filterEditor = new SearchFilterBox(this, item->parent->context);
        layout->addRow(tr("Filter"), filterEditor);
        connect(filterEditor->searchbox, SIGNAL(textChanged(QString)), this, SLOT(dataChanged()));
    }

    // single metric names
    if (item->type == OverviewItemType::TOPN || item->type == OverviewItemType::METRIC  ||
        item->type == OverviewItemType::PMC || item->type == OverviewItemType::DONUT) {

        metric1 = new MetricSelect(this, item->parent->context, MetricSelect::Metric);
        layout->addRow(tr("Metric"), metric1);
        connect(metric1, SIGNAL(textChanged(QString)), this, SLOT(dataChanged()));
    }

    // metric1, metric2 and metric3
    if (item->type == OverviewItemType::INTERVAL || item->type == OverviewItemType::ACTIVITIES) {
        metric1 = new MetricSelect(this, item->parent->context, MetricSelect::Metric);
        connect(metric1, SIGNAL(textChanged(QString)), this, SLOT(dataChanged()));
        layout->addRow(tr("X Axis Metric"), metric1);

        metric2 = new MetricSelect(this, item->parent->context, MetricSelect::Metric);
        connect(metric2, SIGNAL(textChanged(QString)), this, SLOT(dataChanged()));
        layout->addRow(tr("Y Axis Metric"), metric2);

        metric3 = new MetricSelect(this, item->parent->context, MetricSelect::Metric);
        connect(metric3, SIGNAL(textChanged(QString)), this, SLOT(dataChanged()));
        layout->addRow(tr("Bubble Size Metric"), metric3);
    }

    if (item->type == OverviewItemType::META || item->type == OverviewItemType::DONUT) {
        meta1 = new MetricSelect(this, item->parent->context, MetricSelect::Meta);
        connect(meta1, SIGNAL(textChanged(QString)), this, SLOT(dataChanged()));
        layout->addRow(tr("Field Name"), meta1);
    }

    if (item->type == OverviewItemType::ZONE) {
        series1 = new SeriesSelect(this, SeriesSelect::Zones);
        connect(series1, SIGNAL(currentIndexChanged(int)), this, SLOT(dataChanged()));
        layout->addRow(tr("Zone Series"), series1);

        // polarized
        cb1 = new QCheckBox(this);
        layout->addRow(tr("Polarized"), cb1);
        connect(cb1, SIGNAL(stateChanged(int)), this, SLOT(dataChanged()));
    }

    if (item->type == OverviewItemType::KPI) {

        double1 = new QDoubleSpinBox(this);
        double2 = new QDoubleSpinBox(this);
        double1->setMinimum(-9999999);
        double1->setMaximum(9999999);
        double2->setMinimum(-9999999);
        double2->setMaximum(9999999);
        layout->addRow(tr("Start"), double1);
        layout->addRow(tr("Stop"), double2);
        connect(double1, SIGNAL(valueChanged(double)), this, SLOT(dataChanged()));
        connect(double2, SIGNAL(valueChanged(double)), this, SLOT(dataChanged()));
    }


    if (item->type == OverviewItemType::KPI || item->type == OverviewItemType::DATATABLE) {

        // program editor
        QVBoxLayout *pl= new QVBoxLayout();
        editor = new DataFilterEdit(this, item->parent->context);
        editor->setMinimumHeight(250 * dpiXFactor); // give me some space!
        editor->setMinimumWidth(450 * dpiXFactor); // give me some space!
        editor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        DataFilterCompleter *completer = new DataFilterCompleter(DataFilter::completerList(item->parent->context, item->parent->scope & OverviewScope::ANALYSIS), this);
        editor->setCompleter(completer);
        errors = new QLabel(this);
        errors->setWordWrap(true);
        errors->setStyleSheet("color: red;");
        pl->addWidget(editor);
        pl->addWidget(errors);
        layout->addRow(tr("Program"), (QWidget*)NULL);
        layout->addRow(pl);

        connect(editor, SIGNAL(syntaxErrors(QStringList&)), this, SLOT(setErrors(QStringList&)));
        connect(editor, SIGNAL(textChanged()), this, SLOT(dataChanged()));

    }


    if (item->type == OverviewItemType::KPI) {
        // istime
        cb1 = new QCheckBox(this);
        layout->addRow(tr("Time"), cb1);
        connect(cb1, SIGNAL(stateChanged(int)), this, SLOT(dataChanged()));

        // units
        string1 = new QLineEdit(this);
        layout->addRow(tr("Units"), string1);
        connect(string1, SIGNAL(textChanged(QString)), this, SLOT(dataChanged()));

    }

    if (item->type != OverviewItemType::USERCHART) {
        // bg color
        bgcolor = new ColorButton(this, tr("Background"), QColor(item->color()), true);
        bgcolor->setSelectAll(true);
        layout->addRow(tr("Color"), bgcolor);
        connect(bgcolor, SIGNAL(colorChosen(QColor)), this, SLOT(dataChanged()));
    }

    // last item to export the data, note in main layout, aligned with bottom buttons
    if (item->type == OverviewItemType::DATATABLE)  {
        main->addWidget(exp);

        // need to align with botton buttons
        QMargins mm = main->contentsMargins();
        mm.setLeft(0);
        main->setContentsMargins(mm);
    }

    // reflect current config
    setWidgets();
}

void
OverviewItemConfig::setProgram(int index)
{
    if (index >= 0) {
        index = legacySelector->itemData(index).toInt();
        // for metric lookup
        DataFilter df(item->parent, item->parent->context);
        editor->setText(DataOverviewItem::getLegacyProgram(index, df.rt, item->parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN)));
    }
}

void
OverviewItemConfig::setErrors(QStringList &list)
{
    errors->setText(list.join(";"));
}

OverviewItemConfig::~OverviewItemConfig() {
#if 0
    // everyone except PMC
    if (item->type != OverviewItemType::PMC)  delete name ;

    // trends view always has a filter
    if (item->parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN))  delete filterEditor;

    // single metric names
    if (item->type == OverviewItemType::TOPN || item->type == OverviewItemType::METRIC  ||
        item->type == OverviewItemType::PMC || item->type == OverviewItemType::DONUT) delete metric1;

    // metric1, metric2 and metric3
    if (item->type == OverviewItemType::INTERVAL || item->type == OverviewItemType::ACTIVITIES) {
        delete metric1;
        delete metric2;
        delete metric3;
    }

    if (item->type == OverviewItemType::META || item->type == OverviewItemType::DONUT)  delete meta1;

    if (item->type == OverviewItemType::ZONE) {
        delete series1;
        delete cb1;
    }

    if (item->type == OverviewItemType::KPI) {

        delete double1;
        delete double2;
    }


    if (item->type == OverviewItemType::KPI || item->type == OverviewItemType::DATATABLE) {

        delete editor;
        delete errors;
    }


    if (item->type == OverviewItemType::KPI) {
        delete cb1;
        delete string1;

    }
#endif
}

void
OverviewItemConfig::setWidgets()
{
    block = true;

    // always have a filter on trends view
    if (item->parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN))  filterEditor->setFilter(item->datafilter);

    // set the widget values from the item
    switch(item->type) {
    case OverviewItemType::RPE:
        {
            RPEOverviewItem *mi = dynamic_cast<RPEOverviewItem*>(item);
            name->setText(mi->name);
        }
        break;

    case OverviewItemType::METRIC:
        {
            MetricOverviewItem *mi = dynamic_cast<MetricOverviewItem*>(item);
            name->setText(mi->name);
            metric1->setSymbol(mi->symbol);
        }
        break;

    case OverviewItemType::DONUT:
        {
            DonutOverviewItem *mi = dynamic_cast<DonutOverviewItem*>(item);
            name->setText(mi->name);
            metric1->setSymbol(mi->symbol);
            meta1->setMeta(mi->meta);
        }
        break;


    case OverviewItemType::TOPN:
        {
            TopNOverviewItem *mi = dynamic_cast<TopNOverviewItem*>(item);
            name->setText(mi->name);
            metric1->setSymbol(mi->symbol);
        }
        break;

    case OverviewItemType::META:
        {
            MetaOverviewItem *mi = dynamic_cast<MetaOverviewItem*>(item);
            name->setText(mi->name);
            meta1->setMeta(mi->symbol);
        }
        break;

    case OverviewItemType::ZONE:
        {
            ZoneOverviewItem *mi = dynamic_cast<ZoneOverviewItem*>(item);
            name->setText(mi->name);
            series1->setSeries(mi->series);
            cb1->setChecked(mi->polarized);
        }
        break;

    case OverviewItemType::INTERVAL:
    case OverviewItemType::ACTIVITIES:
        {
            IntervalOverviewItem *mi = dynamic_cast<IntervalOverviewItem*>(item);
            name->setText(mi->name);
            metric1->setSymbol(mi->xsymbol);
            metric2->setSymbol(mi->ysymbol);
            metric3->setSymbol(mi->zsymbol);
        }
        break;

    case OverviewItemType::ROUTE:
        {
            RouteOverviewItem *mi = dynamic_cast<RouteOverviewItem*>(item);
            name->setText(mi->name);
        }
        break;

    case OverviewItemType::PMC:
        {
            PMCOverviewItem *mi = dynamic_cast<PMCOverviewItem*>(item);
            metric1->setSymbol(mi->symbol);
        }
        break;

    case OverviewItemType::DATATABLE:
        {
            DataOverviewItem *mi = dynamic_cast<DataOverviewItem*>(item);
            name->setText(mi->name);
            editor->setText(mi->program);
        }
        break;

    case OverviewItemType::KPI:
        {
            KPIOverviewItem *mi = dynamic_cast<KPIOverviewItem*>(item);
            name->setText(mi->name);
            editor->setText(mi->program);
            double1->setValue(mi->start);
            double2->setValue(mi->stop);
            cb1->setChecked(mi->istime);
            string1->setText(mi->units);
        }
    }
    block = false;
}

void
OverviewItemConfig::dataChanged()
{
    // user edited or programmatically the data was changed
    // so lets update the item to reflect those changes
    // if they are valid. But block set when the widgets
    // are being initialised
    if (block) return;

    // get filter
    if (item->parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN))  item->datafilter = filterEditor->filter();

    // set the widget values from the item
    switch(item->type) {
    case OverviewItemType::RPE:
        {
            RPEOverviewItem *mi = dynamic_cast<RPEOverviewItem*>(item);
            mi->name = name->text();
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::METRIC:
        {
            MetricOverviewItem *mi = dynamic_cast<MetricOverviewItem*>(item);
            mi->name = name->text();
            if (metric1->isValid()) {
                mi->metric = metric1->rideMetric();
                mi->symbol = metric1->rideMetric()->symbol();
                mi->units = metric1->rideMetric()->units(GlobalContext::context()->useMetricUnits);
            }
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::DONUT:
        {
            DonutOverviewItem *mi = dynamic_cast<DonutOverviewItem*>(item);
            mi->name = name->text();
            if (metric1->isValid()) {
                mi->metric = metric1->rideMetric();
                mi->symbol = metric1->rideMetric()->symbol();
            }
            if (meta1->isValid())  mi->meta = meta1->metaname();
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::TOPN:
        {
            TopNOverviewItem *mi = dynamic_cast<TopNOverviewItem*>(item);
            mi->name = name->text();
            if (metric1->isValid()) {
                mi->metric = metric1->rideMetric();
                mi->symbol = metric1->rideMetric()->symbol();
                mi->units = metric1->rideMetric()->units(GlobalContext::context()->useMetricUnits);
            }
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::META:
        {
            MetaOverviewItem *mi = dynamic_cast<MetaOverviewItem*>(item);
            mi->name = name->text();
            if (meta1->isValid()) mi->symbol = meta1->metaname();
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::ZONE:
        {
            ZoneOverviewItem *mi = dynamic_cast<ZoneOverviewItem*>(item);
            mi->name = name->text();
            if (series1->currentIndex() >= 0) mi->series = static_cast<RideFile::SeriesType>(series1->itemData(series1->currentIndex(), Qt::UserRole).toInt());
            mi->polarized = cb1->isChecked();
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::INTERVAL:
    case OverviewItemType::ACTIVITIES:
        {
            IntervalOverviewItem *mi = dynamic_cast<IntervalOverviewItem*>(item);
            mi->name = name->text();
            if (metric1->isValid()) mi->xsymbol = metric1->rideMetric()->symbol();
            if (metric2->isValid()) mi->ysymbol = metric2->rideMetric()->symbol();
            if (metric3->isValid()) mi->zsymbol = metric3->rideMetric()->symbol();
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::ROUTE:
        {
            RouteOverviewItem *mi = dynamic_cast<RouteOverviewItem*>(item);
            mi->name = name->text();
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::PMC:
        {
            PMCOverviewItem *mi = dynamic_cast<PMCOverviewItem*>(item);
            if (metric1->isValid()) mi->symbol = metric1->rideMetric()->symbol();
        }
        break;

    case OverviewItemType::DATATABLE:
        {
            DataOverviewItem *mi = dynamic_cast<DataOverviewItem*>(item);
            mi->name = name->text();
            mi->program = editor->toPlainText();
            mi->bgcolor = bgcolor->getColor().name();
        }
        break;

    case OverviewItemType::KPI:
        {
            KPIOverviewItem *mi = dynamic_cast<KPIOverviewItem*>(item);
            mi->name = name->text();
            mi->istime = cb1->isChecked();
            mi->units = string1->text();
            mi->program = editor->toPlainText();
            mi->start = double1->value();
            mi->stop = double2->value();
            mi->bgcolor = bgcolor->getColor().name();
        }
    }
    item->update();
}

//
// Below here are all the overviewitem viz
//
RPErating::RPErating(RPEOverviewItem *parent, QString name) : PageItem(parent), parent(parent), name(name), hover(false)
{
    setGeometry(20,20,100,100);
    setZValue(11);
}

static QString FosterDesc[11]={
    QObject::tr("Rest"), // 0
    QObject::tr("Very, very easy"), // 1
    QObject::tr("Easy"), // 2
    QObject::tr("Moderate"), // 3
    QObject::tr("Somewhat hard"), // 4
    QObject::tr("Hard"), // 5
    QObject::tr("Hard+"), // 6
    QObject::tr("Very hard"), // 7
    QObject::tr("Very hard+"), // 8
    QObject::tr("Very hard++"), // 9
    QObject::tr("Maximum")// 10
};

static QColor FosterColors[11]={
    QColor(Qt::lightGray),// 0
    QColor(Qt::lightGray),// 1
    QColor(Qt::darkGreen),// 2
    QColor(Qt::darkGreen),// 3
    QColor(Qt::darkGreen),// 4
    QColor(Qt::darkYellow),// 5
    QColor(Qt::darkYellow),// 6
    QColor(Qt::darkYellow),// 7
    QColor(Qt::darkRed),// 8
    QColor(Qt::darkRed),// 9
    QColor(Qt::red),// 10
};

void
RPErating::setValue(QString value)
{
    // RPE values from other sources are "double"
    this->value = value;
    int v = qRound(value.toDouble());
    if (v <0 || v>10) {
        color = GColor(CPLOTMARKER);
        description = QObject::tr("Invalid");
    } else {
        description = FosterDesc[v];
        color = FosterColors[v];
    }
}

bool
RPErating::mouse(const PageMouse &event)
{
    if (event.type == PageMouse::Enter) {

        // remember what it was
        oldvalue = value;
        hover = true;
        update();

    } else if (event.type == PageMouse::Move && hover) {

        // set value based upon the location of the mouse
        const QPointF cpos = parent->parent->pointer() - parent->geometry().topLeft() - geom.topLeft();
        double width = geom.width() / 13; // always a block each side for a margin

        double x = round((cpos.x() - width)/width);
        if (x >=0 && x<=10 && value != QString("%1").arg(x)) {

            // set to the new value
            setValue(QString("%1").arg(x));
            parent->value = value;
            update();
        }

    } else if (event.type == PageMouse::Press && hover) applyEdit();
    else if (event.type == PageMouse::Leave) cancelEdit();
    return false;
}

void
RPErating::cancelEdit()
{
    if (value != oldvalue || parent->value != oldvalue) {
        parent->value=oldvalue;
        value=oldvalue;
        parent->update();
        setValue(oldvalue);
    }
    hover = false;
    update();

}

void
RPErating::applyEdit()
{
    // update the item - if we have one
    RideItem *item = parent->parent->currentRideItem;

    // did it change?
    if (item && item->ride() && item->getText("RPE","") != value) {

        // change it -- this smells, since it should be abstracted in RideItem XXX
        item->ride()->setTag("RPE", value);
        item->notifyRideMetadataChanged();
        item->setDirty(true);

        // now oldvalue is value!
        oldvalue = value;
    }

    hover = false;
    update();
}

void
RPErating::paint(QPainter*painter)
{
    painter->setPen(Qt::NoPen);

    // hover?
    if (hover) {
        QColor darkgray(120,120,120,120);
        painter->fillRect(geom, QBrush(darkgray));
    }

    painter->setPen(QPen(color));
    QFontMetrics tfm(parent->parent->titlefont);
    QRectF rect = tfm.boundingRect(description);
    painter->setFont(parent->parent->titlefont);
    painter->drawText(QPointF(geom.x()+((geometry().width() - rect.width()) / 2.0f),
                              geom.y()+geom.height()-ROWHEIGHT), description); // divided by 3 to account for "gap" at top of font


    // paint the blocks
    double width = geom.width() / 13; // always a block each side for a margin
    int i=0;
    for(; i<= qRound(value.toDouble()); i++) {

        // draw a rectangle with a 5px gap
        painter->setPen(Qt::NoPen);
        painter->fillRect(geom.x()+(width *(i+1)), geom.y()+ROWHEIGHT*1.5f, width-5, ROWHEIGHT*0.25f, QBrush(FosterColors[i]));
    }

    for(; i<= 10; i++) {

        // draw a rectangle with a 5px gap
        painter->setPen(Qt::NoPen);
        painter->fillRect(geom.x()+(width *(i+1)), geom.y()+ROWHEIGHT*1.5f, width-5, ROWHEIGHT*0.25f, QBrush(GColor(CCARDBACKGROUND).darker(200)));
    }
}

double BPointF::score(BPointF &other)
{
    // match score
    // 100 * n characters that match in label
    // +1000 if color same (class)
    // -(10 * sizediff) size important
    double score = 0;

    // must be the same class
    if (fill != other.fill) return 0;
    else score += 1000;

    // oh, this is a peach
    if (label == other.label) return 10000;

    for(int i=0; i<label.length() && i<other.label.length(); i++) {
        if (label[i] == other.label[i]) score += 100;
        else break;
    }

    // size?
    double diff = fabs(z-other.z);
    if (diff == 0) score += 1000;
    else score += (z/fabs(z - other.z));

    // for now ..
    return score;
}

BubbleViz::BubbleViz(IntervalOverviewItem *parent, QString name) : PageItem(parent), parent(parent), name(name), hover(false)
{
    setGeometry(20,20,100,100);
    setZValue(11);

    intervalsignal=false;
    group = new QSequentialAnimationGroup(this);

    QParallelAnimationGroup *par = new QParallelAnimationGroup(this);
    xaxisAnimation=new QPropertyAnimation(this, "xaxis");
    yaxisAnimation=new QPropertyAnimation(this, "yaxis");
    par->addAnimation(xaxisAnimation);
    par->addAnimation(yaxisAnimation);
    group->addAnimation(par);

    transitionAnimation=new QPropertyAnimation(this, "transition");
    group->addAnimation(transitionAnimation);

    minx=maxx=miny=maxy=-1; // initial values
}

BubbleViz::~BubbleViz()
{
    group->stop();
    delete group;
}

QRectF
BubbleViz::plotArea() const
{
    QRectF canvas= geom;
    return QRectF(canvas.x() + ROWHEIGHT * 2 + 20, canvas.y()+ROWHEIGHT,
                  canvas.width() - ROWHEIGHT * 2 - 20 - ROWHEIGHT,
                  canvas.height() - ROWHEIGHT * 2 - 20 - ROWHEIGHT);
}

double
BubbleViz::bubbleArea() const
{
    // smaller on trends so many to see
    return (parent->parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN)) ? 5000 : 10000;
}

double
BubbleViz::radiusOf(double z, double mean) const
{
    return radiusOf(areaOf(z, mean));
}

double
BubbleViz::areaOf(double z, double mean) const
{
    return qBound(600.0, (z / mean) * bubbleArea(), bubbleArea() * 6);
}

int
BubbleViz::nearest() const
{
    if (!hover || transition != 256) return -1;

    const QRectF plotarea = plotArea();
    const double xratio = plotarea.width() / (maxx*1.03), yratio = plotarea.height() / (maxy*1.03); // boundary space
    int found = -1;
    double nearvalue = 0;
    for (int i=0; i<points.count(); i++) {
        const BPointF &point = points[i];
        if (point.x < minx || point.x > maxx || point.y < miny || point.y > maxy || !std::isfinite(point.z)) continue;

        const QPointF center(plotarea.left() + (xratio * point.x), plotarea.bottom() - (yratio * point.y));
        const double distance = QLineF(center, plotarea.topLeft()+plotpos).length();
        if (distance <= radiusOf(point.z, mean) && (found == -1 || distance < nearvalue)) {
            found = i;
            nearvalue = distance;
        }
    }
    return found;
}

bool
BubbleViz::mouse(const PageMouse &event)
{
    if (event.type == PageMouse::Move || event.type == PageMouse::Press) {
        const QPointF pos = parent->parent->pointer() - parent->geometry().topLeft();
        const QRectF plotarea = plotArea();
        hover = plotarea.contains(pos);
        if (hover) plotpos = pos - plotarea.topLeft();
    } else if (event.type == PageMouse::Leave) hover = false;

    // what it is over looks different
    const int i = nearest();
    if (i != over) {
        over = i;
        moved();
    }

    if (event.type == PageMouse::Press) pressed = i >= 0 ? points[i].item : nullptr;
    if (event.type == PageMouse::Release) {
        RideItem *was = pressed;
        pressed = nullptr;
        if (was) parent->parent->context->notifyRideSelected(was);
        return false; // that may have led to anything, so do nothing after it
    }

    // hoversignal?
    if (intervalsignal && !parent->comparing && event.type == PageMouse::Move && parent->parent->context->currentRideItem() &&
        i >= 0 && points[i].label != "" && points[i].label != lastintervalsignal) {
        lastintervalsignal = points[i].label;
        foreach(IntervalItem *it, const_cast<RideItem*>(parent->parent->context->currentRideItem())->intervals()) {
            if (it->name == lastintervalsignal) {
                parent->parent->context->notifyIntervalHover(it);
                break;
            }
        }
    }
    return false;
}

class BubbleVizTuple {
public:
    double score;
    int newindex, oldindex;

};
bool scoresBiggerThan(const BubbleVizTuple i1, const BubbleVizTuple i2)
{
    return i1.score > i2.score;
}
void
BubbleViz::setPoints(QList<BPointF> p, double minx, double maxx, double miny, double maxy, bool animate)
{
    // initial conditions?
    if (this->miny == -1 && this->maxy == -1 && this->minx == -1 && this->maxx == -1)  {
        this->minx=minx;
        this->miny=miny;
        this->maxy=maxy;
        this->maxx=maxx;
    }

    xaxisAnimation->setStartValue(QPointF(this->minx,this->maxx));
    xaxisAnimation->setEndValue(QPointF(minx,maxx));
    yaxisAnimation->setStartValue(QPointF(this->miny,this->maxy));
    yaxisAnimation->setEndValue(QPointF(miny,maxy));
    xaxisAnimation->setEasingCurve(QEasingCurve::OutQuad);
    xaxisAnimation->setDuration(400);
    yaxisAnimation->setEasingCurve(QEasingCurve::OutQuad);
    yaxisAnimation->setDuration(400);
    transition = -1; // work on axis first

    oldpoints = this->points;
    oldmean = this->mean;

    double sum=0, count=0;
    this->points.clear();
    foreach(BPointF point, p) {

        if (point.x < minx || point.x > maxx || !std::isfinite(point.x) || std::isnan(point.x) ||
            point.y < miny || point.y > maxy || !std::isfinite(point.y) || std::isnan(point.y) ||
            point.z == 0 || !std::isfinite(point.z) || std::isnan(point.z)) continue;

        this->points << point;
        sum += point.z;
        count++;
    }
    mean = sum/count;

    // so now we need to setup a transition
    // we match the oldpoints to the new points by scoring
    QList<BPointF> matches;
    for(int i=0; i<points.count(); i++) matches << BPointF(); // fill with no matches

    QList<BubbleVizTuple> scores;
    QVector<bool> available(oldpoints.count());
    available.fill(true);

    // get all the scores
    for(int newindex =0; newindex < points.count(); newindex++) {
        for (int oldindex =0; oldindex < oldpoints.count(); oldindex++) {
            BubbleVizTuple add;
            add.newindex = newindex;
            add.oldindex = oldindex;
            add.score = points[newindex].score(oldpoints[oldindex]);
            if (add.score > 0) scores << add;
        }
    }

    // sort scores high to low
    std::sort(scores.begin(), scores.end(), scoresBiggerThan);

    // now assign - from best match to worst
    foreach(BubbleVizTuple score, scores){
        if (available[score.oldindex]) {
            available[score.oldindex]=false; // its now taken
            matches[score.newindex]=oldpoints[score.oldindex];
        }
    }

    // add non-matches to the end
    for(int i=0; i<available.count(); i++) {
        if (available[i]) {
            matches << oldpoints[i];
        }
    }
    oldpoints = matches;

    // stop any transition animation currently running
    group->stop();
    if (animate) {
        transitionAnimation->setStartValue(0);
        transitionAnimation->setEndValue(256);
        transitionAnimation->setEasingCurve(QEasingCurve::OutQuad);
        transitionAnimation->setDuration(400);
        group->start();
    } else {
        transition=256;
        oldpoints.clear();
        moved();
    }
}

void
BubbleViz::draw(DrawList &list) const
{
    // blank when no points
    if (points.count() == 0 || miny==maxy || minx==maxx) return;

    const QRectF plotarea = plotArea();
    const QColor grey(150,150,150);
    const QFont small = parent->parent->smallfont, title = parent->parent->titlefont;
    const bool many = parent->parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN);

    // scale values to plot area
    const double xratio = plotarea.width() / (maxx*1.03);
    const double yratio = plotarea.height() / (maxy*1.03); // boundary space
    auto at = [&](const BPointF &p) { return QPointF(plotarea.left() + (xratio * p.x), plotarea.bottom() - (yratio * p.y)); };
    auto within = [&](const BPointF &p) { return p.x >= minx && p.x <= maxx && p.y >= miny && p.y <= maxy && std::isfinite(p.z); };
    auto circle = [&](QPointF center, double radius, QColor color, double alpha, bool edge) {
        const QPointF r(radius, radius);
        color.setAlphaF(qBound(0.0, alpha, 1.0));
        list.push_back(Shape { Shape::Ellipse, center - r, center + r, color, QColor(), 1, {} });
        if (!edge) return;
        Shape ring { Shape::Slice, center - r, center + r, QColor(150,150,150, qBound(0, int(255 * alpha), 255)), QColor(), 0, {} };
        ring.sweep = 2 * M_PI;
        ring.hole = radius - 3;
        list.push_back(ring);
    };
    // text with its baseline here
    auto write = [&](QString text, const QFont &font, QColor color, QPointF base, Qt::Alignment align) {
        list.push_back(Text { text, font, color, base + QPointF(0, QFontMetricsF(font).descent()), align | Qt::AlignBottom });
    };

    // points first so that the axes are over them
    list.push_back(Clip { plotarea });
    const double alpha = many ? 100/255.0 : 200/255.0;
    if (transition < 0) {

        // we are rescaling the axes first
        foreach (const BPointF &p, oldpoints) if (within(p)) circle(at(p), radiusOf(p.z, mean), p.fill, 100/255.0, true);

    } else {

        const double part = qMin(transition, 255) / 255.0;
        for (int i=0; i<points.count(); i++) {
            const BPointF &p = points[i];
            if (!within(p)) continue;
            if (i >= oldpoints.count()) circle(at(p), radiusOf(p.z, mean), p.fill, alpha, true);
            else if (oldpoints[i].x == 0 && oldpoints[i].y == 0) circle(at(p), radiusOf(p.z, mean), p.fill, alpha * part, true); // just make it appear
            else {
                // it moves from where the one most like it was
                const double was = areaOf(oldpoints[i].z, oldmean), now = areaOf(p.z, mean);
                circle(at(oldpoints[i]) + (at(p) - at(oldpoints[i])) * part, radiusOf(was + (now - was) * part), p.fill, alpha, true);
            }
        }
        // those that are not like any fade out
        for (int i=points.count(); i<oldpoints.count(); i++) circle(at(oldpoints[i]), radiusOf(oldpoints[i].z, oldmean), oldpoints[i].fill, alpha * (1 - part), false);
    }
    list.push_back(Clip { geom });

    // from the lowest to the highest (see tufte for 'range' axis on scatter plots
    const double left = plotarea.left() + minx*xratio, right = plotarea.left() + maxx*xratio;
    const double low = plotarea.bottom() - miny*yratio, high = plotarea.bottom() - maxy*yratio;
    list.push_back(Shape { Shape::Line, QPointF(left, plotarea.bottom()), QPointF(right, plotarea.bottom()), grey, QColor(), 5, {} });
    list.push_back(Shape { Shape::Line, QPointF(plotarea.left(), low), QPointF(plotarea.left(), high), grey, QColor(), 5, {} });

    // get xoff and yoff (we assume always the same, except when comparing dates and then they count from 1)
    const double xoff = points[0].xoff, yoff = points[0].yoff;
    RideMetricFactory &factory = RideMetricFactory::instance();
    const RideMetric *xm = factory.rideMetric(parent->xsymbol), *ym = factory.rideMetric(parent->ysymbol);
    const bool days = parent->comparing && many && xm && xm->isDate();
    auto xname = [&](double x) { return days ? tr("Day %1").arg(round(x)+1) : xm ? xm->toString(round(x+xoff)) : QString("%1").arg(round(x+xoff)); };

    const double xbase = plotarea.bottom() + 20 + ROWHEIGHT, yright = plotarea.left() - 20;
    const double digits = QFontMetricsF(small).capHeight() / 2;
    write(xname(minx), small, grey, QPointF(left, xbase), Qt::AlignHCenter);
    write(xname(maxx), small, grey, QPointF(right, xbase), Qt::AlignHCenter);
    list.push_back(Text { xlabel, small, grey, QPointF((left + plotarea.right()) / 2, xbase + ROWHEIGHT/2), Qt::AlignCenter });
    write(QString("%1").arg(round(maxy+yoff)), small, grey, QPointF(yright, high + digits), Qt::AlignRight);
    write(QString("%1").arg(round(miny+yoff)), small, grey, QPointF(yright, low + digits), Qt::AlignRight);

    // hover point?
    const int under = nearest();
    if (under < 0) return;
    const BPointF &point = points[under];
    const QPointF center = at(point);
    const QColor marker = GColor(CPLOTMARKER);
    const QFontMetricsF tfm(title);

    // its values, over those of the range
    auto label = [&](QString text, QPointF base, Qt::Alignment align) {
        const double width = tfm.horizontalAdvance(text), x = align & Qt::AlignRight ? base.x() - width : base.x() - width/2;
        list.push_back(Shape { Shape::Rect, QPointF(x, base.y() - tfm.capHeight()), QPointF(x + width, base.y()), GColor(CCARDBACKGROUND), QColor(), 1, {} });
        write(text, title, marker, base, align);
    };
    label(xm ? xm->toString(point.x+point.xoff) : Utils::removeDP(QString("%1").arg(point.x+point.xoff,0,'f',parent->xdp)), QPointF(center.x(), xbase), Qt::AlignHCenter);
    label(ym ? ym->toString(point.y+point.yoff) : Utils::removeDP(QString("%1").arg(point.y+point.yoff,0,'f',parent->ydp)), QPointF(yright, center.y() + tfm.capHeight()/2), Qt::AlignRight);

    // the one we are near with no alpha
    circle(center, radiusOf(point.z, mean) + 20, marker, 1, false);

    // and what it is at the top, happily over the title
    list.push_back(Clip { QRectF(QPointF(0,0), parent->geometry().size()) });
    write(point.label, title, marker, QPointF(geom.center().x(), geom.top() + tfm.capHeight() - 10), Qt::AlignHCenter);
}

Sparkline::Sparkline(PageItem *parent, QString name, bool bigdot)
    : PageItem(parent), name(name), sparkdays(SPARKDAYS), bigdot(bigdot), fill(false)
{
    min = max = 0.0f;
    setGeometry(20,20,100,100);
    setZValue(11);
}

void
Sparkline::setRange(double min, double max)
{
    this->min = min;
    this->max = max;
}

void
Sparkline::setPoints(QList<QPointF>x)
{
    points = x;

    // the engine draws them from left to right, and the latest activity comes first in an activity's
    const bool backwards = points.count() > 1 && points.first().x() > points.last().x();
    std::vector<double> xs, ys;
    for (int i=0; i<points.count(); i++) {
        const QPointF &p = points[backwards ? points.count()-1-i : i];
        xs.push_back(p.x());
        ys.push_back(p.y());
    }
    this->xs = Column::make(std::move(xs));
    this->ys = Column::make(std::move(ys));
    moved();
}

void
Sparkline::draw(DrawList &list) const
{
    // need more than 1 point !
    if (points.count() < 2 || (max-min)==0 || sparkdays <= 0) return;

    const double left = geom.left()+(ROWHEIGHT*3), width = geom.width()-(ROWHEIGHT*6), bottom = geom.bottom()-ROWHEIGHT/2;
    Curve line;
    line.x = xs;
    line.y = ys;
    line.sx = Scale { 0, width / sparkdays, left };
    line.sy = Scale { min, -(geom.height()-ROWHEIGHT) / (max-min), bottom };
    line.clip = geom;

    if (fill) {
        Curve under = line;
        under.fill = true;
        under.base = bottom;
        under.color = under.bottom = GColor(CPLOTMARKER);
        under.color.setAlpha(64);
        under.bottom.setAlpha(64);
        list.push_back(under);
    }

    // xaxis
    list.push_back(Shape { Shape::Line, QPointF(left, bottom), QPointF(left + width, bottom), QColor(100,100,100,75), QColor(), 4, {} });

    line.width = 8;
    line.color = QColor(150,150,150);
    list.push_back(line);

    if (bigdot) {
        // and the last one is a dot for this value
        const QPointF at(line.sx.map(points.first().x()), line.sy.map(points.first().y()));
        if (std::isfinite(at.x()) && std::isfinite(at.y()))
            list.push_back(Shape { Shape::Ellipse, at - QPointF(25,25), at + QPointF(25,25), GColor(CPLOTMARKER).darker(150), QColor(), 1, {} });
    }
}

Routeline::Routeline(PageItem *parent, QString name) : PageItem(parent), name(name)
{
    setGeometry(20,20,100,100);
    setZValue(11);
    animator=new QPropertyAnimation(this, "transition");
}

Routeline::~Routeline()
{
    animator->stop();
    delete animator;
}

// Spherical pseudo-Mercator projection. Only needs to be applied to the
// latitude of a coordinate.
// See also https://wiki.openstreetmap.org/wiki/Mercator
static inline double mercator_projection(double lat) {
    double y = lat / 90 + 1;
    y = y * M_PI / 4;
    y = log(tan(y));
    return y * 180 / M_PI;
}

Routeline::Track
Routeline::track(RideFile *ride, QColor color)
{
    Track track;
    track.color = color;
    if (!ride || !ride->areDataPresent()->lat) return track;

    // ignore zero values and out of bounds
    QVector<QPointF> all;
    foreach(RideFilePoint *p, ride->dataPoints()) {
        if (p->lat == 0 || p->lon == 0 ||
            p->lon < -180 || p->lon > 180 ||
            p->lat < -90 || p->lat > 90) continue;
        all << QPointF(p->lon, -mercator_projection(p->lat)); // north is up
    }
    if (all.isEmpty()) return track;

    double left=all[0].x(), right=left, top=all[0].y(), bottom=top;
    foreach(const QPointF &p, all) {
        left = qMin(left, p.x());
        right = qMax(right, p.x());
        top = qMin(top, p.y());
        bottom = qMax(bottom, p.y());
    }
    track.bounds = QRectF(QPointF(left, top), QPointF(right, bottom));

    // filter out most of the points so we end up with ROUTEPOINTS points
    const int div = qMax(1, int(ride->dataPoints().count() / ROUTEPOINTS));
    std::vector<double> xs, ys;
    for (int i=0; i<all.count(); i+=div) {
        xs.push_back(all[i].x());
        ys.push_back(all[i].y());
    }
    track.x = Column::make(std::move(xs));
    track.y = Column::make(std::move(ys));
    return track;
}

void
Routeline::setTracks(const QVector<Track> &to)
{
    before = tracks;
    tracks.clear();
    foreach (const Track &t, to) if (t.x) tracks << t;

    // one fades into the other
    animator->stop();
    if (before.count()) {
        animator->setStartValue(0);
        animator->setEndValue(256);
        animator->setEasingCurve(QEasingCurve::OutQuad);
        animator->setDuration(1000);
        animator->start();
    } else {
        transition = 256;
    }
    moved();
}

void
Routeline::draw(DrawList &list, const QVector<Track> &tracks, double opacity) const
{
    if (tracks.isEmpty() || opacity <= 0) return;

    // All at one scale. Where they were if they are near each other, and if not on top of each other
    QRectF all = tracks[0].bounds;
    bool together = true;
    double width=0, height=0;
    foreach (const Track &t, tracks) {
        const QRectF &b = t.bounds;
        together &= b.left() <= all.right() && b.right() >= all.left() && b.top() <= all.bottom() && b.bottom() >= all.top();
        all = QRectF(QPointF(qMin(all.left(), b.left()), qMin(all.top(), b.top())), QPointF(qMax(all.right(), b.right()), qMax(all.bottom(), b.bottom())));
        width = qMax(width, b.width());
        height = qMax(height, b.height());
    }
    if (together) { width = all.width(); height = all.height(); }
    const double thick = 20; // all of the line is to fit
    const double scale = qMin(width > 0 ? (geom.width() - thick) / width : 1e9, height > 0 ? (geom.height() - thick) / height : 1e9);
    if (scale == 1e9) return; // they went nowhere

    foreach (const Track &t, tracks) {
        const QPointF middle = together ? all.center() : t.bounds.center();
        Curve line;
        line.x = t.x;
        line.y = t.y;
        line.sx = Scale { middle.x(), scale, geom.center().x() };
        line.sy = Scale { middle.y(), scale, geom.center().y() };
        line.clip = geom;
        line.width = thick;
        line.color = t.color;
        line.opacity = opacity;
        list.push_back(line);
    }
}

void
Routeline::draw(DrawList &list) const
{
    const double part = qBound(0, transition, 256) / 256.0;
    draw(list, before, 1 - part);
    draw(list, tracks, part);
}

ProgressBar::ProgressBar(PageItem *parent, double start, double stop, double value)
    : PageItem(parent), start(start), stop(stop), value(value)
{
    setGeometry(20,20,100,100);
    setZValue(11);
    animator=new QPropertyAnimation(this, "value");
}

ProgressBar::~ProgressBar()
{
    animator->stop();
    delete animator;
}

void
ProgressBar::setValue(double start, double stop, double newvalue)
{
    this->start=start;
    this->stop = stop;

    animator->stop();
    animator->setStartValue(this->value);
    animator->setEndValue(newvalue);
    animator->setEasingCurve(QEasingCurve::OutQuad);
    animator->setDuration(1000);
    animator->start();
}

void
ProgressBar::paint(QPainter*painter)
{

    QRectF box(geom.left() + (ROWHEIGHT*2), geom.top() + ROWHEIGHT, geom.width()-(ROWHEIGHT*4), ROWHEIGHT/3.0);
    painter->fillRect(box, QBrush(QColor(100,100,100,100)));

    // width of bar
    double factor = (value-start) / (stop-start);
    QString percent = Utils::removeDP(QString("%1").arg(factor * 100.0));

    if (factor > 1) factor = 1;
    if (factor < 0) factor = 0;

    QRectF bar(box.left(), box.top(), box.width() * factor, ROWHEIGHT/3.0);
    painter->fillRect(bar, QBrush(GColor(CPLOTMARKER)));

}

Button::Button(PageItem *parent, QString text) : PageItem(parent), text(text), state(None), bkgdColor(GColor(CCARDBACKGROUND))
{
    // not much really
    setZValue(11);
}

void
Button::paint(QPainter*painter)
{
    static const int gl_border = 2;
    static const int gl_radius = 24;

    // anti aliasing please- none of that sketchy lines
    painter->setRenderHint(QPainter::Antialiasing);

    // button background
    QColor pc = GCColor::invertColor(bkgdColor);
    pc.setAlpha(64);
    QPen line(pc,gl_border, Qt::SolidLine);
    line.setJoinStyle(Qt::RoundJoin);
    painter->setPen(line);
    QPointF pos=geom.topLeft();
    if (isUnderMouse()) {
        QColor hover=GColor(CPLOTMARKER);
        if (state==Clicked) hover.setAlpha(200);
        else hover.setAlpha(100);
        painter->setBrush(QBrush(hover));
    } else painter->setBrush(QBrush(bkgdColor));
    painter->drawRoundedRect(pos.x()+gl_border, pos.y()+gl_border, geom.width()-(gl_border*2), geom.height()-(gl_border*2), gl_radius, gl_radius);

    // text using large font clipped
    if (isUnderMouse()) {
        QColor tc = GCColor::invertColor(CPLOTMARKER);
        tc.setAlpha(200);
        painter->setPen(tc);
    } else {
        QColor tc = GCColor::invertColor(bkgdColor);
        tc.setAlpha(200);
        painter->setPen(tc);
    }
    painter->setFont(font);
    painter->drawText(geom, text, Qt::AlignHCenter | Qt::AlignVCenter);
}

bool
Button::mouse(const PageMouse &event)
{
    if (event.type == PageMouse::Press) state = Clicked;
    if (event.type != PageMouse::Release) {
        if (event.type != PageMouse::Move) update();
        return false;
    }

    // look as it should before doing something that may take a while
    const bool click = isUnderMouse() && state == Clicked;
    QPointer<Button> here(this);
    state = None;
    update();
    QApplication::processEvents();
    if (here && click) emit clicked(); // which may delete this
    return false;
}

VScrollBar::VScrollBar(PageItem *parent, ChartSpace *space) : PageItem(parent), parent(parent), space(space), height(0)
{
    setZValue(11); // slightly higher than host

    // hovering and dragging state set to initial conditions
    origin = QPointF(0,0);
    barhover=hover=false;
    obarpos=barpos=0;
    state=NONE;

}

double
VScrollBar::pos() const
{
    if (geom.height() == 0) return 0;

    // return pos as point in scrollarea thats at the top
    return height * (barpos / geom.height());
}
void
VScrollBar::setGeometry(double x, double y, double width, double height)
{
    barpos = 0;
    PageItem::setGeometry(x, y, width, height);
    fit();
}

void
VScrollBar::setAreaHeight(double n)
{
    height = n;
    barpos = 0;
    fit();
}

void
VScrollBar::setPos(double x)
{
    Q_UNUSED(x);
    // xxx todo
}

void
VScrollBar::movePos(int x)
{
    // just normalise to plus or minus but not natural scrolling
    // which is how the chart space works too
    x = x < 0 ? +1 : -1;

    // move at least .8 of a page down
    double barheight = geom.height() * (geom.height() / height);
    barpos += barheight * 0.8 * x;
    if (barpos < 0) barpos = 0;
    if (barpos + barheight > geom.height()) barpos = geom.height() - barheight;

    parent->update();
    update();
}

// the usual
void
VScrollBar::paint(QPainter*painter)
{
    if (canscroll()) {

        double barheight = geom.height() * (geom.height() / height);
        QColor barcolor(127,127,127,64);
        if (state == DRAG) {
            barcolor = GColor(CPLOTMARKER);
        } else if (hover) {
            if (barhover) barcolor = QColor(127,127,127,255);
            else barcolor = QColor(127,127,127,127);
        }

        painter->setBrush(barcolor);
        painter->setPen(Qt::NoPen);
        painter->drawRoundedRect(QRectF(geom.x(), geom.y()+barpos, geom.width(), barheight), geom.width()/2, geom.width()/2);
    }
}

// spotting mouse events hover, click and move
bool
VScrollBar::mouse(const PageMouse &event)
{
    // on the tile
    const QPointF pos = space->pointer() - parent->geometry().topLeft();
    const double barheight = canscroll() ? geom.height() * (geom.height() / height) : 0;

    if (event.type == PageMouse::Drag && state == DRAG) {

        barpos = qBound(0.0, obarpos + pos.y() - origin.y(), geom.height() - barheight);
        update();
        return false;

    } else if (event.type == PageMouse::Release) {

        state = NONE;
        update();
    }

    // it, and the bar, look different when the mouse is over them
    const bool in = canscroll() && geom.contains(pos), on = in && QRectF(geom.x(), geom.y()+barpos, geom.width(), barheight).contains(pos);
    if (in != hover || on != barhover) {
        hover = in;
        barhover = on;
        update();
    }

    if (event.type == PageMouse::Press && barhover) {

        state = DRAG;
        origin = pos;
        obarpos = barpos;
        update();
    }
    return false;
}
