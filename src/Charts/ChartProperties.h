// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_ChartProperties_h
#define _GC_ChartProperties_h 1

#include <QList>
#include <QString>

class QObject;

// The settings of a chart are its Q_PROPERTYs marked USER. Layouts (XML) and .gchart
// files (JSON) both save them as text, in the order they are declared. The text is not
// protected here, as that depends on the file.
struct ChartProperty
{
    QString name, type, value;
    bool known;                 // or we don't know how to save one of this type

    static QList<ChartProperty> read(const QObject *chart);
    // the type may be blank, if it was kept from a .gchart file by a build that doesn't have the chart
    static void write(QObject *chart, const QString &name, const QString &type, const QString &value);

    // the type is not in a .gchart file, so look for it. Blank when the chart has no such property
    static QString typeOf(const QObject *chart, const QString &name);
};

#endif
