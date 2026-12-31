/*
 * Copyright (c) 2010 Mark Liversedge (liversedge@gmail.com)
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

#include "GoldenCheetah.h"
#include "GcWindowRegistry.h"
#include "Athlete.h"

// all the windows we have defined
#include "AerolabWindow.h"
#include "AllPlotWindow.h"
#include "CriticalPowerWindow.h"
#include "LTMSettings.h"
#include "VideoWindow.h"
#include "RideEditor.h"
#include "RideNavigator.h"
#include "RideMapWindow.h"
#include "MetadataWindow.h"
#include "TreeMapWindow.h"
#include "DialWindow.h"
#include "ElevationChartWindow.h"
#include "RealtimePlotWindow.h"
#include "SpinScanPlotWindow.h"
#include "WorkoutPlotWindow.h"
#include "WorkoutWindow.h"
#include "WebPageWindow.h"
#include "LiveMapWebPageWindow.h"
#include "CalendarWindow.h"
#include "AgendaWindow.h"
#include "PlanAdherenceWindow.h"
#ifdef GC_WANT_R
#include "RChart.h"
#endif
#ifdef GC_WANT_PYTHON
#include "PythonChart.h"
#endif
#include "PlanningWindow.h"
#ifdef GC_HAVE_OVERVIEW
#include "Overview.h"
#endif
#include "UserChartWindow.h"
#include "RetiredCharts.h"
#include "HtmlChart.h"
#include "VideoHtmlWindow.h"

// GcWindows initialization is done in initialize method to enable translations
GcWindowRegistry* GcWindows;

void
GcWindowRegistry::initialize()
{
  static GcWindowRegistry GcWindowsInit[] = {
    // name                     GcWinID
    // the menu to add a chart is in this order, and finds the chart by name, so each has to differ
    { VIEW_TRENDS, tr("Chart..."),GcWindowTypes::UserTrends },
    { VIEW_ANALYSIS, tr("Chart... "),GcWindowTypes::UserAnalysis },
    { VIEW_PLAN, tr("Chart...  "),GcWindowTypes::UserPlan },
    { VIEW_TRENDS, tr("Season Overview"),GcWindowTypes::OverviewTrends },
    { VIEW_TRENDS, tr("Blank Overview "),GcWindowTypes::OverviewTrendsBlank },
    { VIEW_PLAN, tr("Plan Overview"),GcWindowTypes::OverviewPlan },
    { VIEW_PLAN, tr("Blank Overview "),GcWindowTypes::OverviewPlanBlank },
    { VIEW_TRENDS|VIEW_PLAN, tr("Trends"),GcWindowTypes::LTM },
    { VIEW_TRENDS|VIEW_PLAN, tr("TreeMap"),GcWindowTypes::TreeMap },
    //{ VIEW_TRENDS, tr("Weekly Summary"),GcWindowTypes::WeeklySummary },// DEPRECATED
    { VIEW_TRENDS|VIEW_PLAN,  tr("Power Duration "),GcWindowTypes::CriticalPowerSummary },
    //{ VIEW_TRENDS,  tr("Training Plan"),GcWindowTypes::SeasonPlan },
    //{ VIEW_TRENDS|VIEW_DIARY,  tr("Performance Manager"),GcWindowTypes::PerformanceManager },
    { VIEW_ANALYSIS, tr("Activity Overview"),GcWindowTypes::Overview },
    { VIEW_ANALYSIS, tr("Blank Overview"),GcWindowTypes::OverviewAnalysisBlank },
    //{ VIEW_ANALYSIS, tr("Summary"),GcWindowTypes::RideSummary }, // DEPRECATED IN V3.6
    { VIEW_ANALYSIS, tr("Data"),GcWindowTypes::MetadataWindow },
    //{ VIEW_ANALYSIS, tr("Summary and Details"),GcWindowTypes::Summary },
    //{ VIEW_ANALYSIS, tr("Editor"),GcWindowTypes::RideEditor },
    { VIEW_ANALYSIS, tr("Performance"),GcWindowTypes::AllPlot },
    { VIEW_ANALYSIS, tr("Power Duration"),GcWindowTypes::CriticalPower },
    { VIEW_ANALYSIS, tr("Histogram"),GcWindowTypes::Histogram },
    { VIEW_TRENDS|VIEW_PLAN, tr("Distribution"),GcWindowTypes::Distribution },
    { VIEW_ANALYSIS, tr("Pedal Force vs Velocity"),GcWindowTypes::PfPv },
    { VIEW_ANALYSIS, tr("Heartrate vs Power"),GcWindowTypes::HrPw },
    { VIEW_ANALYSIS, tr("Map"),GcWindowTypes::RideMapWindow },
#ifdef GC_WANT_R
    { VIEW_ANALYSIS, tr("R Chart"),GcWindowTypes::RConsole },
    { VIEW_TRENDS|VIEW_PLAN, tr("R Chart "),GcWindowTypes::RConsoleSeason },
#endif
#ifdef GC_WANT_PYTHON
    { VIEW_ANALYSIS, tr("Python Chart"),GcWindowTypes::Python },
    { VIEW_TRENDS|VIEW_PLAN, tr("Python Chart "),GcWindowTypes::PythonSeason },
#endif
    //{ VIEW_ANALYSIS, tr("Bing Map"),GcWindowTypes::BingMap },
    { VIEW_ANALYSIS, tr("Scatter"),GcWindowTypes::Scatter },
    { VIEW_ANALYSIS, tr("Aerolab"),GcWindowTypes::Aerolab },
    //{ VIEW_TRENDS|VIEW_DIARY, tr("Calendar"),GcWindowTypes::Diary },
    { VIEW_TRENDS|VIEW_PLAN, tr("Navigator"), GcWindowTypes::ActivityNavigator },
    //{ VIEW_DIARY|VIEW_TRENDS, tr("Summary "), GcWindowTypes::DateRangeSummary }, // DEPRECATED IN V3.6
    { VIEW_TRAIN, tr("Telemetry"),GcWindowTypes::DialWindow },
    { VIEW_TRAIN, tr("Workout"),GcWindowTypes::WorkoutPlot },
    { VIEW_TRAIN, tr("Realtime"),GcWindowTypes::RealtimePlot },
    { VIEW_TRAIN, tr("Pedal Stroke"),GcWindowTypes::SpinScanPlot },
    { VIEW_TRAIN, tr("Video Player"),GcWindowTypes::VideoPlayer },
    { VIEW_TRAIN, tr("Workout Editor"),GcWindowTypes::WorkoutWindow },
    { VIEW_TRAIN, tr("Live Map"),GcWindowTypes::LiveMapWebPageWindow },
    { VIEW_TRAIN, tr("HTML Chart"),GcWindowTypes::HtmlTraining },
    { VIEW_TRAIN, tr("Video + HTML"),GcWindowTypes::VideoHtml },
    { VIEW_TRAIN, tr("Elevation Chart"),GcWindowTypes::ElevationChart },
    { VIEW_ANALYSIS|VIEW_TRENDS|VIEW_PLAN|VIEW_TRAIN, tr("Web page"),GcWindowTypes::WebPageWindow },
    { VIEW_TRENDS|VIEW_PLAN, tr("Calendar"),GcWindowTypes::Calendar },
    { VIEW_PLAN, tr("Agenda"),GcWindowTypes::Agenda },
    { VIEW_PLAN, tr("Plan Adherence"),GcWindowTypes::PlanAdherence },
    { 0, "", GcWindowTypes::None }};
  // initialize the global registry
  GcWindows = GcWindowsInit;
}

QStringList
GcWindowRegistry::windowsForType(int type)
{
    QStringList returning;

    for(int i=0; GcWindows[i].relevance; i++) {
        if (GcWindows[i].relevance & type) 
            returning << GcWindows[i].name;
    }
    return returning;
}

QString
GcWindowRegistry::title(GcWinID id)
{
    for(int i=0; GcWindows[i].relevance; i++) {
        if (GcWindows[i].relevance && GcWindows[i].id == id)
            return GcWindows[i].name;
    }
    return QString("unknown");
}

QList<GcWinID>
GcWindowRegistry::idsForType(int type)
{
    QList<GcWinID> returning;

    for(int i=0; GcWindows[i].relevance; i++) {
        if (GcWindows[i].relevance & type) 
            returning << GcWindows[i].id;
    }
    return returning;
}

unsigned int
GcWindowRegistry::relevanceForId(GcWinID id)
{
    for(int i=0; GcWindows[i].relevance; i++) {
        if (GcWindows[i].id == id)
            return GcWindows[i].relevance;
    }
    return 0;
}

// one that this build can't show. What was saved of it is saved again
static GcChartWindow *
keptWindow(Context *context)
{
    GcChartWindow *returning = new GcChartWindow(context);
    QLabel *why = new QLabel(GcWindowRegistry::tr("This version of GoldenCheetah can't show this chart. It is kept as it was."));
    why->setAlignment(Qt::AlignCenter);
    why->setWordWrap(true);
    QVBoxLayout *layout = new QVBoxLayout;
    layout->addWidget(why);
    returning->setChartLayout(layout);
    return returning;
}

// instantiate a new window
GcChartWindow *
GcWindowRegistry::newGcWindow(GcWinID id, Context *context, bool keeps)
{
    GcChartWindow *returning = NULL;

    switch(id) {
    case GcWindowTypes::Aerolab: returning = new AerolabWindow(context); break;
    case GcWindowTypes::AllPlot: returning = new AllPlotWindow(context); break;
    case GcWindowTypes::CriticalPower: returning = new CriticalPowerWindow(context, false); break;
    case GcWindowTypes::CriticalPowerSummary: returning = new CriticalPowerWindow(context, true); break;
    case GcWindowTypes::Histogram: returning = new RetiredHistogram(context); id=GcWindowTypes::UserAnalysis; break; // now a User Chart - note id gets reset
#ifdef GC_WANT_R
    case GcWindowTypes::RConsole: returning = new RChart(context, true); break;
    case GcWindowTypes::RConsoleSeason: returning = new RChart(context, false); break;
#else
    case GcWindowTypes::RConsole: returning = keptWindow(context); break;
    case GcWindowTypes::RConsoleSeason: returning = keptWindow(context); break;
#endif
#ifdef GC_WANT_PYTHON
    case GcWindowTypes::Python: returning = new PythonChart(context, true); break;
    case GcWindowTypes::PythonSeason: returning = new PythonChart(context, false); break;
#else
    case GcWindowTypes::PythonSeason:
    case GcWindowTypes::Python: returning = keptWindow(context); break;
#endif
    case GcWindowTypes::Distribution: returning = new RetiredDistribution(context); id=GcWindowTypes::UserTrends; break; // now a User Chart, in Plan too - note id gets reset
    case GcWindowTypes::PerformanceManager: 
            {
                // the old PMC is deprecated so we return a User Chart with PMC curves and default settings - note id gets reset
                returning = new RetiredLTM(context);
                id = GcWindowTypes::UserTrends;

                // a PMC LTM Setting
                QString value = "AAAACgBQAE0AQwArACsAAAAIADIAMAAwADkAJXS3AAAAAP8AJXZBAAAAAP8AAAABAAH///////////////8AAAALAAAAAwAAAAIAAAAAEgBzAGsAaQBiAGEAXwBzAHQAcwAAAC4AUwBrAGkAYgBhACAAUwBoAG8AcgB0ACAAVABlAHIAbQAgAFMAdAByAGUAcwBzAAAALgBTAGsAaQBiAGEAIABTAGgAbwByAHQAIABUAGUAcgBtACAAUwB0AHIAZQBzAHMAAAAMAFMAdAByAGUAcwBzAAAAAAABAAAAAAAAAAAAAAAAAQAAAAAAAAAAAAAAAQAAfyr8IRwk//////////8B/////wAA//8AAAAAAAA/8AAAAAAAAAAAAAAB//8AAAAAAAAAAAAAAAAAAAAAAgAADhD/////AAAACv////8AAAAAAAAAAAwAMgAgAFAAYQByAG0AAAAAAAAD5wAADhAAAAAAAgAAAAASAHMAawBpAGIAYQBfAGwAdABzAAAALABTAGsAaQBiAGEAIABMAG8AbgBnACAAVABlAHIAbQAgAFMAdAByAGUAcwBzAAAALABTAGsAaQBiAGEAIABMAG8AbgBnACAAVABlAHIAbQAgAFMAdAByAGUAcwBzAAAADABTAHQAcgBlAHMAcwAAAAAAAQAAAAAAAAAAAAAAAAEAAABYAAAAAwAAAEoAAAAbAAAAFP//////////Af//AAD/////AAAAAAAAP/AAAAAAAAAAAAAAAf//AAAAAAAAAAAAAAAAAAAAAAIAAA4Q/////wAAAAoAAAAAAAAAAAAAAAAMADIAIABQAGEAcgBtAAAAAAAAA+cAAA4QAAAAAAIAAAAAEABzAGsAaQBiAGEAXwBzAGIAAAAoAFMAawBpAGIAYQAgAFMAdAByAGUAcwBzACAAQgBhAGwAYQBuAGMAZQAAACgAUwBrAGkAYgBhACAAUwB0AHIAZQBzAHMAIABCAGEAbABhAG4AYwBlAAAADABTAHQAcgBlAHMAcwAAAAAAAAAAAADAjzgAAAAAAAH////A////wP///8AAAH//AAAAAP//////////Af//VVX//wAAAAAAAAAAP/AAAAAAAAAAAAAAAf//AAAAAAAAAAAAAAAAAQAAAAIAAA4Q/////wAAAAr/////AAAAAAEAAAAMADIAIABQAGEAcgBtAAAAAAAAA+cAAA4QAAAAAAAAAg==";

                // setup and apply the property
                QByteArray base64(value.toLatin1());
                QByteArray unmarshall = QByteArray::fromBase64(base64);
                QDataStream s(&unmarshall, QIODevice::ReadOnly);
                LTMSettings x;
                s >> x;
                returning->setProperty("settings", QVariant().fromValue<LTMSettings>(x));
            }
            break;
    case GcWindowTypes::LTM: returning = new RetiredLTM(context); id=GcWindowTypes::UserTrends; break; // now a User Chart, in Plan too - note id gets reset
    case GcWindowTypes::Model: returning = new GcChartWindow(context); break;
    case GcWindowTypes::PfPv: returning = new RetiredPfPv(context); id=GcWindowTypes::UserAnalysis; break; // now a User Chart - note id gets reset
    case GcWindowTypes::HrPw: returning = new RetiredHrPw(context); id=GcWindowTypes::UserAnalysis; break; // now a User Chart - note id gets reset
    case GcWindowTypes::RideEditor: returning = NULL; break;
    case GcWindowTypes::Scatter: returning = new RetiredScatter(context); id=GcWindowTypes::UserAnalysis; break; // now a User Chart - note id gets reset
    case GcWindowTypes::TreeMap: returning = new TreeMapWindow(context); break;
    case GcWindowTypes::WeeklySummary: returning = NULL; break; // deprecated
    case GcWindowTypes::VideoPlayer: returning = new VideoWindow(context); break;
    case GcWindowTypes::DialWindow: returning = new DialWindow(context); break;
    case GcWindowTypes::MetadataWindow: returning = new MetadataWindow(context); break;
    case GcWindowTypes::RealtimeControls: returning = new GcChartWindow(context); break;
    case GcWindowTypes::RealtimePlot: returning = new RealtimePlotWindow(context); break;
    case GcWindowTypes::SpinScanPlot: returning = new SpinScanPlotWindow(context); break;
    case GcWindowTypes::WorkoutPlot: returning = new WorkoutPlotWindow(context); break;
    case GcWindowTypes::MapWindow:
    case GcWindowTypes::StreetViewWindow:
        returning = new GcChartWindow(context); break;
    // old maps (GoogleMap and BingMap) replaced by RideMapWindow
    case GcWindowTypes::GoogleMap: id=GcWindowTypes::RideMapWindow; returning = new RideMapWindow(context, RideMapWindow::GOOGLE); break; // new GoogleMapControl(context);
    case GcWindowTypes::BingMap: id=GcWindowTypes::RideMapWindow; returning = new RideMapWindow(context, RideMapWindow::OSM); break; //returning = new BingMap(context);

    case GcWindowTypes::RideMapWindow: returning = new RideMapWindow(context, RideMapWindow::OSM); break; // Deprecated Bing, default to OSM

    case GcWindowTypes::ActivityNavigator: returning = new RideNavigator(context); break;
    case GcWindowTypes::WorkoutWindow: returning = new WorkoutWindow(context); break;

    case GcWindowTypes::WebPageWindow: returning = new WebPageWindow(context); break;
    case GcWindowTypes::LiveMapWebPageWindow: returning = new LiveMapWebPageWindow(context); break;
    case GcWindowTypes::HtmlTraining: returning = new HtmlChart(context); break;
    case GcWindowTypes::VideoHtml: returning = new VideoHtmlWindow(context); break;
    case GcWindowTypes::ElevationChart: returning = new ElevationChartWindow(context); break;
    case GcWindowTypes::RouteSegment: returning = new GcChartWindow(context); break; // Deprecated

    // summary and old ride summary charts now replaced with an Overview - note id gets reset
    case GcWindowTypes::Summary:
    case GcWindowTypes::RideSummary:
    case GcWindowTypes::Overview: returning = new OverviewWindow(context, OverviewScope::ANALYSIS); if (id != GcWindowTypes::Overview) { id=GcWindowTypes::Overview; static_cast<OverviewWindow*>(returning)->setConfiguration(""); } break;

    // blank analysis overview - note id gets reset
    case GcWindowTypes::OverviewAnalysisBlank: returning = new OverviewWindow(context, OverviewScope::ANALYSIS, true); id=GcWindowTypes::Overview; break;

    // old summary now gets a trends overview - note id gets reset
    case GcWindowTypes::DateRangeSummary: // deprecated so now replace with overview
    case GcWindowTypes::OverviewTrends: returning = new OverviewWindow(context, OverviewScope::TRENDS); if (id != GcWindowTypes::OverviewTrends) { id=GcWindowTypes::OverviewTrends; static_cast<OverviewWindow*>(returning)->setConfiguration(""); } break;

    // blank trends overview - note id gets reset
    case GcWindowTypes::OverviewTrendsBlank: returning = new OverviewWindow(context, OverviewScope::TRENDS, true); id=GcWindowTypes::OverviewTrends; break;

    // plan specific charts - note id gets reset for overview & blank
    case GcWindowTypes::OverviewPlan: returning = new OverviewWindow(context, OverviewScope::PLAN); if (id != GcWindowTypes::OverviewPlan) { id=GcWindowTypes::OverviewPlan; static_cast<OverviewWindow*>(returning)->setConfiguration(""); } break;
    case GcWindowTypes::OverviewPlanBlank: returning = new OverviewWindow(context, OverviewScope::PLAN, true); id=GcWindowTypes::OverviewPlan; break;
    case GcWindowTypes::UserPlan: returning = new UserChartWindow(context, true); break;

    case GcWindowTypes::SeasonPlan: returning = new PlanningWindow(context); break;
    case GcWindowTypes::UserAnalysis: returning = new UserChartWindow(context, false); break;
    case GcWindowTypes::UserTrends: returning = new UserChartWindow(context, true); break;

    case GcWindowTypes::Diary:
    case GcWindowTypes::Calendar: returning = new CalendarWindow(context); break;
    case GcWindowTypes::Agenda: returning = new AgendaWindow(context); break;
    case GcWindowTypes::PlanAdherence: returning = new PlanAdherenceWindow(context); break;
    case GcWindowTypes::Race: // deprecated, and nothing took their place
    case GcWindowTypes::Train: return NULL;
    default:
        if (!keeps || static_cast<int>(id) <= 0) return NULL;
        returning = keptWindow(context);
        break;
    }
    if (returning) returning->setProperty("type", QVariant::fromValue<GcWinID>(id));
    return returning;
}
