// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_was_h
#define GC_baseline_was_h

// What the charts that are now User Charts gave for ChartTest, before their own code was removed. It is in was.json, one
// entry a line, and can't be made again: a check that no longer matches it needs a reason. Of the old Force/Velocity there is
// nothing, as the one that we ship had its points hidden. Included by baseline.cpp.

#include "ChartProperties.h"
#include "GcWindowRegistry.h"

namespace {

QJsonObject wasIn(const QString &name)
{
    QFile file(qEnvironmentVariable("GC_BASELINE_REPO") + "/unittests/Charts/baseline/" + name);
    return file.open(QFile::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

QJsonValue wasOf(const QJsonObject &all, const QString &name)
{
    if (!all.contains(name)) results.check("there is something to compare with", false, name);
    return all.value(name);
}

QJsonValue was(const QString &name)
{
    static const QJsonObject all = wasIn("was.json");
    return wasOf(all, name);
}

// a chart of a type that is gone, with what was saved of it, as from a layout
std::unique_ptr<GcChartWindow> openSaved(Context *context, int id, const QList<QStringList> &saved)
{
    std::unique_ptr<GcChartWindow> chart(GcWindowRegistry::newGcWindow(static_cast<GcWinID>(id), context));
    for (const QStringList &p : saved) ChartProperty::write(chart.get(), p[0], p[1], p[2]);
    return chart;
}

// What LTM gave, in ltm.json. It was written by the last build that had it, of 7409a5fed, with 9 digits. A name that is asked for
// again is of another curve that has the same one
const QJsonObject &ltmHad()
{
    static const QJsonObject all = wasIn("ltm.json");
    return all;
}

QJsonValue ltmWas(QString name)
{
    static QHash<QString, int> seen;
    if (const int n = seen[name]++) name += QString(" #%1").arg(n + 1);
    return wasOf(ltmHad(), name);
}

QVector<double> wasNumbers(const QJsonValue &from)
{
    QVector<double> v;
    for (const QJsonValue &one : from.toArray()) v << one.toDouble();
    return v;
}

// each bin that has something, and what
QMap<int, double> wasBins(const QJsonValue &from)
{
    const QVector<double> v = wasNumbers(from);
    QMap<int, double> bins;
    for (int i=0; i+1<v.count(); i+=2) bins.insert(int(v[i]), v[i+1]);
    return bins;
}
QMap<int, double> wasBins(const QString &name) { return wasBins(was(name)); }

}
#endif
