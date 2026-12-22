// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_engine_ride_h
#define GC_engine_ride_h

#include "Dataset.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <limits>

// The ChartTest rides are plain JSON, so they can be read without GoldenCheetah
struct Ride
{
    ChartEngine::Dataset::Handle data;  // SECS is column 0, then as names
    QStringList names;
    int column(const QString &name) const { return int(names.indexOf(name)); }
};

inline Ride readRide(const QString &file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) qFatal("cannot read %s", qPrintable(file));
    const QJsonArray samples = QJsonDocument::fromJson(f.readAll()).object()["RIDE"].toObject()["SAMPLES"].toArray();
    if (samples.isEmpty()) qFatal("no samples in %s", qPrintable(file));
    Ride ride;
    ride.names = QStringList{ "SECS" };
    for (const QString &name : samples[0].toObject().keys()) if (name != "SECS") ride.names << name;
    std::vector<ChartEngine::Column::Handle> columns;
    for (const QString &name : ride.names) {
        std::vector<double> v;
        v.reserve(size_t(samples.size()));
        for (const QJsonValue &s : samples) v.push_back(s.toObject()[name].toDouble(std::numeric_limits<double>::quiet_NaN()));
        columns.push_back(ChartEngine::Column::make(std::move(v)));
    }
    ride.data = ChartEngine::Dataset::make(std::move(columns));
    return ride;
}

#endif
