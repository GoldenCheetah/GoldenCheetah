// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_was_h
#define GC_baseline_was_h

// What the charts that are now User Charts gave for ChartTest, before their own code was removed. It is in was.json, one
// entry a line, and can't be made again: a check that no longer matches it needs a reason. Included by baseline.cpp.

namespace {

QJsonValue was(const QString &name)
{
    static const QJsonObject all = []() {
        QFile file(qEnvironmentVariable("GC_BASELINE_REPO") + "/unittests/Charts/baseline/was.json");
        return file.open(QFile::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    }();
    if (!all.contains(name)) qWarning().noquote() << "FAIL\tnothing is kept of" << name;
    return all.value(name);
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
