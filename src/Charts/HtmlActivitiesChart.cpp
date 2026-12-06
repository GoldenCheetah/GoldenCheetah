/*
 * Copyright (c) 2026 GoldenCheetah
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

#include "HtmlActivitiesChart.h"
#include "Context.h"
#include "HtmlActivitiesBridge.h"
#include "Colors.h"
#include <QWebChannel>

HtmlActivitiesChart::HtmlActivitiesChart(Context *context) : HtmlChart(context)
{
    initHtmlChart();
}

HtmlActivitiesChart::~HtmlActivitiesChart()
{
}

void HtmlActivitiesChart::setupBridges(QWebChannel *channel)
{
    HtmlActivitiesBridge *bridge = new HtmlActivitiesBridge(context, this);
    channel->registerObject("gc", bridge);
}

int HtmlActivitiesChart::backgroundColorIndex() const
{
    return CRIDEPLOTBACKGROUND;
}

QString HtmlActivitiesChart::defaultHtml() const
{
    return R"HTML(<!DOCTYPE html>
<html>
<head>
    <meta charset="utf-8">
    <title>HTML Test Chart for Activities</title>
    <script src="qrc:///qtwebchannel/qwebchannel.js"></script>
    <style>body{font-family:sans-serif;padding:12px;color:#333}</style>
</head>
<body>
    <h2>GC Activity Data</h2>
    <div id="summary">Loading metrics...</div>
    <div id="data">Loading series...</div>
    <script>
        var gc = null;
        function loadChartData() {
            if (!gc) return;
            gc.activityMetrics(function(response) {
                var metrics = JSON.parse(response);
                document.getElementById('summary').innerText =
                    "Date: " + (metrics.date || "N/A") + " | TSS: " + (metrics.TSS || 0).toFixed(1);
            });
            gc.series("power", function(response) {
                var watts = JSON.parse(response);
                document.getElementById('data').innerText =
                    "Loaded " + (watts && Array.isArray(watts) ? watts.length : 0) + " power samples.";
            });
        }
        if (typeof QWebChannel !== 'undefined') {
            new QWebChannel(qt.webChannelTransport, function(channel) {
                gc = channel.objects.gc;
                loadChartData();
                if (gc.activityChanged) {
                    gc.activityChanged.connect(function() {
                        loadChartData();
                    });
                }
            });
        }
    </script>
</body>
</html>)HTML";
}
