// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef _GC_ChartCurves_h
#define _GC_ChartCurves_h 1

#include "GenericChart.h"

class Context;

// What a curve of a chart in Trends can be of, without a formula. Each is a program that declares what can be chosen,
// and how it is called and drawn. LTMConvert uses the same ones. See 4.5 of doc/agents/CHARTING.md
struct ChartCurve
{
    enum Kind { Metric, Best, Stress, Estimate, Power, Performance, Banister, Measure };

    Kind kind = Metric;
    QString name;
    GenericSeriesInfo series;

    // Period is the name of one, or of the parameter that says it. The colors taken are those of other curves
    static QList<ChartCurve> all(Context *context, const QString &period, const QStringList &taken = QStringList());
    static GenericSeriesInfo make(Kind kind, Context *context, const QString &period, const QStringList &taken = QStringList(), int group = 0); // group is that of the measures

    // Which of them it is by its program, or -1 when that is one of the user's. The labels don't count, as they are in
    // the language and with the units there were when it was saved
    static int find(const QList<ChartCurve> &all, const QString &program);

    // those that were saved with other labels have those of now
    static void relabel(QList<GenericSeriesInfo> &series, Context *context, const QString &period);

    // the values of y by the dates of the periods, with what is to come before them
    static QString program(const QString &period, const QString &parameters, const QString &y, const QString &before = QString());
};

#endif
