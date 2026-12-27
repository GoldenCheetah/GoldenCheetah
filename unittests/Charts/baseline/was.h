// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_was_h
#define GC_baseline_was_h

// What the charts that are now User Charts gave for ChartTest, before their own code was removed. It is in was.json, one
// entry a line, and can't be made again: a check that no longer matches it needs a reason. Of the old Force/Velocity there is
// nothing, as the one that we ship had its points hidden. Included by baseline.cpp.

#include "ChartProperties.h"
#include "GcWindowRegistry.h"

namespace {

QJsonValue was(const QString &name)
{
    static const QJsonObject all = []() {
        QFile file(qEnvironmentVariable("GC_BASELINE_REPO") + "/unittests/Charts/baseline/was.json");
        return file.open(QFile::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    }();
    if (!all.contains(name)) results.check("there is something to compare with", false, name);
    return all.value(name);
}

// a chart of a type that is gone, with what was saved of it, as from a layout
std::unique_ptr<GcChartWindow> openSaved(Context *context, int id, const QList<QStringList> &saved)
{
    std::unique_ptr<GcChartWindow> chart(GcWindowRegistry::newGcWindow(static_cast<GcWinID>(id), context));
    for (const QStringList &p : saved) ChartProperty::write(chart.get(), p[0], p[1], p[2]);
    return chart;
}

QVector<double> wasNumbers(const QJsonValue &from)
{
    QVector<double> v;
    for (const QJsonValue &one : from.toArray()) v << one.toDouble();
    return v;
}

// each bin that has something, and what
QMap<int, double> wasBins(const QString &name)
{
    const QVector<double> v = wasNumbers(was(name));
    QMap<int, double> bins;
    for (int i=0; i+1<v.count(); i+=2) bins.insert(int(v[i]), v[i+1]);
    return bins;
}

}
#endif
