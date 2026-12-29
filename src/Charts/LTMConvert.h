// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef GC_LTMConvert_h
#define GC_LTMConvert_h

#include "GenericChart.h"
#include "LTMSettings.h"

// Makes a User Chart of what an LTM chart was saved with, see 4.5 of doc/agents/CHARTING.md.
// All the curves are grouped by $group, which is a setting of the chart
struct LTMConvert
{
    // Why is set, and false returned, when it can't be one: it is of something that is not there any more
    static bool curve(Context *context, const MetricDetail &from, GenericSeriesInfo &series, QString &why);

    // the names of the curves that are left out are returned
    static QStringList chart(Context *context, const LTMSettings &from, GenericChartInfo &chart, QList<GenericSeriesInfo> &series, QList<GenericAxisInfo> &axes);

    // the settings of a chart in the list in the sidebar as a User Chart, whether it was one already or not
    static QString settings(Context *context, const LTMSettings &from);

    static int groupBy(const QString &period);
    static QString period(int groupBy); // as a formula has it, of LTM_DAY and so on
};

#endif
