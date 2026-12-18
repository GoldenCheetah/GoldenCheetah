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

#include "HtmlTrainingChart.h"
#include "Context.h"
#include "HtmlTrainingBridge.h"
#include "Colors.h"
#include <QWebChannel>

HtmlTrainingChart::HtmlTrainingChart(Context *context) : HtmlChart(context)
{
    initHtmlChart();
    connect(context, SIGNAL(ergFileSelected(ErgFile*)), this, SLOT(applyHtml()));
}

HtmlTrainingChart::~HtmlTrainingChart()
{
}

void HtmlTrainingChart::setupBridges(QWebChannel *channel)
{
    HtmlTrainingBridge *bridge = context->getHtmlTrainingBridge();
    if (bridge) {
        channel->registerObject("gc", bridge);
    }
}

int HtmlTrainingChart::backgroundColorIndex() const
{
    return CTRAINPLOTBACKGROUND;
}

QString HtmlTrainingChart::defaultHtml() const
{
    return R"HTML(<!DOCTYPE html>
<html>
<head>
    <title>HTML Test Chart for Training</title>
    <meta charset="utf-8">
    <script src="qrc:///qtwebchannel/qwebchannel.js"></script>
    <style>
        body { font-family: sans-serif; padding: 12px; color: #333; }
        #telemetry-data { display: grid; grid-template-columns: repeat(auto-fill, minmax(250px, 1fr)); gap: 8px; margin-top: 16px; }
        #telemetry-data div { padding: 8px; background: #f4f6f8; border-radius: 6px; border: 1px solid #d2d6dc; word-wrap: break-word; }
    </style>
</head>
<body>
    <h2>GC WebChannel</h2>
    <h3>Workout: <b id="workout-name"></b> (<b id="workout-type"></b>)</h3>
    <h4><b id="workout-description"></b></h4>
    <h4>Dark: <b id="dark"></b></h4>
    <div>Filename: <b id="workout-filename"></b></div>
    <div>Orig. Filename: <b id="workout-origfilename"></b></div>
    <div>Duration: <b id="workout-duration">0</b> secs.</div>
    <div>Tags: <b id="workout-tags"></b></div>
    <h3>Telemetry</h3>
    <div id="telemetry-data"></div>
    <div>State: <b id="state">Stopped</b></div>
    <script>
        if (typeof QWebChannel !== 'undefined') {
            new QWebChannel(qt.webChannelTransport, function(channel) {
                window.gc = channel.objects.gc;

                if (window.gc.getPlannedRoute) {
                    window.gc.getPlannedRoute(function(route) {
                        if (route) {
                            var d = typeof route === 'string' ? JSON.parse(route) : route;
                            var workout = (d && d.workout) ? d.workout : {};
                            document.getElementById("workout-name").innerText = workout.name || "";
                            document.getElementById("workout-description").innerText = workout.description || "";
                            document.getElementById("workout-type").innerText = workout.type || "";
                            document.getElementById("workout-filename").innerText = workout.filename || "";
                            document.getElementById("workout-origfilename").innerText = workout.originalFilename || workout.filename || "";
                            document.getElementById("workout-duration").innerText = (((workout.duration_msecs || 0) / 1000) || 0).toFixed(1);
                            document.getElementById("workout-tags").innerText = Array.isArray(workout.tags) ? workout.tags.join(", ") : (workout.tags || "");
                        }
                    });
                }

                if (window.gc.getConfig) {
                    window.gc.getConfig(function(config) {
                        if (config) {
                            var d = typeof config === 'string' ? JSON.parse(config) : config;
                            document.getElementById("dark").innerText = d.is_dark_background;
                        }
                    });
                }

                if (window.gc.telemetry) {
                    var telContainer = document.getElementById("telemetry-data");
                    window.gc.telemetry.connect(function(payload) {
                        var d = typeof payload === 'string' ? JSON.parse(payload) : payload;

                        for (var key in d) {
                            if (d.hasOwnProperty(key)) {
                                var safeId = key.replace(/[^A-Za-z0-9_-]/g, "");
                                var el = document.getElementById("tel-" + safeId);
                                if (!el) {
                                    var div = document.createElement("div");
                                    var label = document.createTextNode(key + ': ');
                                    div.appendChild(label);
                                    el = document.createElement("b");
                                    el.id = "tel-" + safeId;
                                    div.appendChild(el);
                                    telContainer.appendChild(div);
                                }

                                var val = d[key];
                                if (typeof val === 'number') {
                                    // Generic formatting for numeric values
                                    if (key.toLowerCase().includes('msec')) {
                                        el.innerText = (val / 1000).toFixed(1) + " s";
                                    } else {
                                        el.innerText = Number.isInteger(val) ? val : val.toFixed(2);
                                    }
                                } else {
                                    el.innerText = val;
                                }
                            }
                        }
                    });
                }
                if (window.gc.stateChanged) {
                    window.gc.stateChanged.connect(function(state) {
                        document.getElementById("state").innerText = state.toUpperCase();
                    });
                }
            });
        }
    </script>
</body>
</html>)HTML";
}
