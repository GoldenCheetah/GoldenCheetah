// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartProperties.h"

#include "LTMSettings.h"

#include <QDataStream>
#include <QDate>
#include <QMetaProperty>
#include <QTime>
#include <QVariant>

static bool
toText(const QString &type, const QVariant &value, QString &text)
{
    if (type == "int") text = QString::number(value.toInt());
    else if (type == "double") text = QString::number(value.toDouble());
    else if (type == "QDate") text = value.toDate().toString();
    else if (type == "QTime") text = value.toTime().toString("hh:mm:ss");
    else if (type == "QString") text = value.toString();
    else if (type == "bool") text = value.toBool() ? "1" : "0";
    else if (type == "LTMSettings") {
        QByteArray marshall;
        QDataStream s(&marshall, QIODevice::WriteOnly);
        s << value.value<LTMSettings>();
        text = marshall.toBase64();
    } else return false;
    return true;
}

static QVariant
fromText(const QString &type, const QString &text)
{
    if (type == "int") return text.toInt();
    if (type == "double") return text.toDouble();
    if (type == "QDate") return QDate::fromString(text);
    if (type == "QTime") return QTime::fromString(text, "hh:mm:ss");
    if (type == "QString") return text;
    if (type == "bool") return text.toInt() ? true : false;
    if (type == "LTMSettings") {
        QByteArray unmarshall = QByteArray::fromBase64(text.toLatin1());
        QDataStream s(&unmarshall, QIODevice::ReadOnly);
        LTMSettings x;
        s >> x;
        return QVariant::fromValue<LTMSettings>(x);
    }
    return QVariant();
}

QList<ChartProperty>
ChartProperty::read(const QObject *chart)
{
    QList<ChartProperty> list;
    const QMetaObject *m = chart->metaObject();
    for (int i=0; i<m->propertyCount(); i++) {
        QMetaProperty p = m->property(i);
        if (!p.isUser()) continue;
        ChartProperty add { p.name(), p.typeName(), "", false };
        add.known = toText(add.type, p.read(chart), add.value);
        list << add;
    }
    return list;
}

void
ChartProperty::write(QObject *chart, const QString &name, const QString &type, const QString &value)
{
    const QVariant v = fromText(type, value);
    if (v.isValid()) chart->setProperty(name.toLatin1(), v);
}

QString
ChartProperty::typeOf(const QObject *chart, const QString &name)
{
    const QMetaObject *m = chart->metaObject();
    const int index = m->indexOfProperty(name.toLatin1());
    return index < 0 ? QString() : QString(m->property(index).typeName());
}
