// SPDX-License-Identifier: GPL-2.0-or-later
#include "TileCompare.h"

#include "TimeUtils.h"

#include <QCoreApplication>
#include <QFontMetricsF>
#include <QPainter>
#include <QRegularExpression>
#include <cmath>

QString
valueChange(const QString &value, const QString &from)
{
    static const QRegularExpression time("^\\d+(:\\d\\d)+$");
    auto seconds = [&](const QString &s, bool &ok) {
        if (!time.match(s).hasMatch()) return s.toDouble(&ok); // under a minute it may have no colon
        double total = 0;
        foreach (const QString &part, s.split(':')) total = total * 60 + part.toInt();
        ok = true;
        return total;
    };
    bool one = false, two = false;
    const double a = seconds(value, one), b = seconds(from, two), by = a - b;
    if (!one || !two || !std::isfinite(by)) return "";

    QString size;
    if (time.match(value).hasMatch() || time.match(from).hasMatch()) size = time_to_string(std::fabs(by), true);
    else {
        auto decimals = [](const QString &s) { return s.contains('.') ? int(s.length() - s.indexOf('.') - 1) : 0; };
        size = QString::number(std::fabs(by), 'f', qMax(decimals(value), decimals(from)));
    }
    return by == 0 ? QString("=") : (by > 0 ? "+" : QString(QChar(0x2212))) + size;
}

ComparedValues
ComparedValues::of(const QVector<TileSubject> &subjects, const QStringList &values, const QString &units, bool numbers)
{
    ComparedValues all;
    all.units = units;
    for (int i=0; i<subjects.count(); i++)
        all.rows << Row { subjects[i].name, subjects[i].color, { values[i] }, { i && numbers ? valueChange(values[i], values[0]) : "" } };
    return all;
}

ComparedValues::Fit
ComparedValues::fit(QSizeF size, const QList<QFont> &fonts) const
{
    Fit fit;
    int columns = headings.count();
    foreach (const Row &row, rows) columns = qMax(columns, int(row.values.count()));
    if (!columns || rows.isEmpty()) return fit;

    // from the largest font, and then without the differences in the smallest
    for (int i=0; i<=fonts.count(); i++) {
        const bool last = i == fonts.count();
        fit.font = fonts[qMin(i, int(fonts.count())-1)];
        fit.changes = !last;
        const QFontMetricsF fm(fit.font);
        fit.line = fm.height();

        fit.name = fit.column = 0;
        foreach (const Row &row, rows) {
            fit.name = qMax(fit.name, fm.horizontalAdvance(row.name));
            for (int c=0; c<row.values.count(); c++)
                fit.column = qMax(fit.column, fm.horizontalAdvance(row.values[c] + (fit.changes && row.changes.value(c) != "" ? "  " + row.changes[c] : "")));
        }
        // headings and names give way to the values, but only so far
        foreach (const QString &heading, headings) fit.column = qMax(fit.column, qMin(fm.horizontalAdvance(heading), fm.averageCharWidth() * 8));
        fit.column += fit.line / 2;
        fit.name = qMin(fit.name, fm.averageCharWidth() * (last ? 6 : 14)) + fit.line / 2;

        const int room = int(size.height() / fit.line) - (headings.isEmpty() ? 0 : 1);
        fit.columns = qBound(1, int((size.width() - fit.name) / fit.column), columns);
        fit.rows = room >= rows.count() ? rows.count() : qMax(0, room - 1); // the last says how many more there are
        fit.more = rows.count() - fit.rows;
        if (fit.columns == columns && !fit.more) break;
        // fewer rows are not helped by leaving out the differences
        if (i == fonts.count()-1 && fit.columns == columns) break;
    }

    // whatever is left over is for the names
    fit.column = qMin((size.width() - fit.name) / fit.columns, fit.column * 1.5);
    fit.name = size.width() - fit.column * fit.columns;
    return fit;
}

double
ComparedValues::height(double width, const QList<QFont> &fonts) const
{
    if (rows.isEmpty()) return 0;
    const Fit all = fit(QSizeF(width, 1e6), fonts);
    return all.line * (rows.count() + (headings.isEmpty() ? 0 : 1) + (units != "" ? 1 : 0)) + 1;
}

void
ComparedValues::paint(QPainter *painter, const QRectF &area, const QList<QFont> &fonts, const QColor &text) const
{
    bool any = false;
    foreach (const Row &row, rows) foreach (const QString &value, row.values) any |= value != "";
    painter->setPen(QColor(120,120,120));
    if (!any) {
        painter->setFont(fonts.last());
        painter->drawText(area, Qt::AlignCenter | Qt::TextWordWrap, QCoreApplication::translate("TileCompare", "Nothing to compare"));
        return;
    }

    const Fit f = fit(area.size(), fonts);
    const QFontMetricsF fm(f.font);
    painter->setFont(f.font);
    const double gap = f.line / 2;
    double y = area.top();
    auto cell = [&](int column) { return QRectF(area.left() + f.name + column * f.column, y, f.column, f.line); };

    if (!headings.isEmpty()) {
        for (int c=0; c<f.columns && c<headings.count(); c++) {
            painter->setPen(c < colors.count() ? colors[c] : QColor(120,120,120));
            painter->drawText(cell(c), Qt::AlignRight | Qt::AlignVCenter, fm.elidedText(headings[c], Qt::ElideRight, f.column - gap/2));
        }
        y += f.line;
    }
    for (int i=0; i<f.rows; i++) {
        const Row &row = rows[i];
        double left = area.left();
        if (row.color.isValid()) {
            painter->fillRect(QRectF(left, y + f.line * 0.2, f.line * 0.18, f.line * 0.6), row.color);
            left += gap;
        }
        painter->setPen(text);
        painter->drawText(QRectF(left, y, area.left() + f.name - left, f.line), Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(row.name, Qt::ElideRight, area.left() + f.name - left));
        for (int c=0; c<f.columns && c<row.values.count(); c++) {
            QRectF at = cell(c);
            const QString change = f.changes ? row.changes.value(c) : "";
            if (change != "") {
                painter->setPen(QColor(120,120,120));
                painter->drawText(at, Qt::AlignRight | Qt::AlignVCenter, change);
                at.setRight(at.right() - fm.horizontalAdvance("  " + change));
            }
            painter->setPen(text);
            painter->drawText(at, Qt::AlignRight | Qt::AlignVCenter, fm.elidedText(row.values[c], Qt::ElideRight, at.width()));
        }
        y += f.line;
    }
    painter->setPen(QColor(120,120,120));
    if (f.more) painter->drawText(QRectF(area.left(), y, area.width(), f.line), Qt::AlignLeft | Qt::AlignVCenter, QCoreApplication::translate("TileCompare", "%1 more").arg(f.more));
    else if (units != "" && y + f.line <= area.bottom()) painter->drawText(QRectF(area.left(), y, area.width(), f.line), Qt::AlignRight | Qt::AlignVCenter, units);
}

void
paintSubjects(QPainter *painter, const QVector<TileSubject> &subjects, const QRectF &area, const QFont &font, const QColor &text)
{
    if (subjects.isEmpty()) return;
    const QFontMetricsF fm(font);
    const double gap = fm.height() / 2, each = area.width() / subjects.count();
    painter->setFont(font);
    double x = area.left();
    foreach (const TileSubject &subject, subjects) {
        const QString name = fm.elidedText(subject.name, Qt::ElideRight, qMax(0.0, each - gap*2));
        painter->fillRect(QRectF(x, area.center().y() - gap*0.6, gap*0.36, gap*1.2), subject.color);
        painter->setPen(text);
        painter->drawText(QRectF(x + gap*0.8, area.top(), each, area.height()), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextDontClip, name);
        x += gap*2 + fm.horizontalAdvance(name);
    }
}
