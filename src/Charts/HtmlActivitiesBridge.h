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

#ifndef _GC_HtmlActivitiesBridge_h
#define _GC_HtmlActivitiesBridge_h

#include <QObject>
#include <QString>

class Context;
class RideItem;

/**
 * HtmlActivitiesBridge - Qt/JavaScript bridge for HTML activities pages
 *
 * Exposes activity data to HTML pages via QtWebChannel.
 * Accessible in JavaScript as: window.gc.activity(), gc.series(), gc.athlete(), etc.
 */
class HtmlActivitiesBridge : public QObject
{
    Q_OBJECT

public:
    explicit HtmlActivitiesBridge(Context *context, QObject *parent = nullptr);
    ~HtmlActivitiesBridge();

    /// Get all time series and XData for the current activity as a JSON object,
    /// with XData joined to the activity samples like Python's GC.activity().
    /// join is "repeat" (default), "sparse", "interpolate" or "resample".
    Q_INVOKABLE QString activity(const QString &join = "repeat");

    /// Get summary metrics for the current activity as a JSON object
    Q_INVOKABLE QString activityMetrics();

    /// Get a specific time series array as a JSON string.
    /// metric is a Python-compatible series name (e.g. "power", "heart.rate").
    Q_INVOKABLE QString series(const QString &metric);

    /// Get a specific XData series array as a JSON string
    Q_INVOKABLE QString xdataSeries(const QString &name, const QString &series);

    /// Get athlete profile as a JSON object
    Q_INVOKABLE QString athlete();

    /// Get athlete zones as a JSON object of arrays (same fields as the Python API)
    Q_INVOKABLE QString athleteZones(const QString &dateStr = "", const QString &sport = "");

    // QWebChannel resolves methods by exact argument count, so Python's
    // defaults (all=false, group="Body") must be explicit overloads.
    /// Get Measures data for the current date range in Trends, for the Body group, as JSON.
    Q_INVOKABLE QString seasonMeasures();

    /// Get Measures data for the current date range, for a group, as JSON.
    /// all=true uses the group's own first/last measure dates instead.
    Q_INVOKABLE QString seasonMeasures(bool all);

    /// Get Measures data for the current date range (or all data), for a group,
    /// as JSON. The group may be a symbol ("Body", "Hrv", ...) or a name.
    Q_INVOKABLE QString seasonMeasures(bool all, const QString &group);

    /// Get metadata for all configured Measures groups as a JSON array.
    Q_INVOKABLE QString measuresGroups();

signals:
    /// Emitted when the selected activity changes
    void activityChanged();

private slots:
    void onRideSelected(RideItem *ride);

private:
    QString seasonMeasuresJson(bool all, const QString &group);

    Context *m_context;
};

#endif
