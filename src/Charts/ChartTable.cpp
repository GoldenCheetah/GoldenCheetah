// SPDX-License-Identifier: GPL-2.0-or-later

#include "ChartTable.h"

#include "Colors.h"
#include "TimeUtils.h"

#include <QHeaderView>

#include <algorithm>
#include <cmath>

void
ChartTableModel::set(const QString &title, const QList<Series> &series, std::function<QString(int axis, double x, bool file)> along, int leaveout)
{
    beginResetModel();
    this->title = title;
    this->series = series;
    this->along = along;

    places.clear();
    for (const Series &s : series) for (double x : s.x) if (std::isfinite(x)) places << Place(s.along, x);
    std::sort(places.begin(), places.end());
    places.erase(std::unique(places.begin(), places.end()), places.end());

    // the last that is there, when there are several
    const auto find = [&]() {
        at.clear();
        for (const Series &s : series) {
            QVector<int> rows(places.count(), -1);
            for (int i=0; i<s.x.count() && i<s.y.count(); i++) {
                const Place place(s.along, s.x[i]);
                const auto row = std::lower_bound(places.constBegin(), places.constEnd(), place);
                if (row != places.constEnd() && *row == place) rows[row - places.constBegin()] = i;
            }
            at << rows;
        }
    };
    find();
    if (leaveout >= 0) {
        QVector<Place> some;
        for (int row=0; row<places.count(); row++) {
            bool any = places[row].first != leaveout;
            for (int i=0; i<series.count() && !any; i++) any = at[i][row] >= 0 && std::isfinite(series[i].y[at[i][row]]) && series[i].y[at[i][row]] != 0;
            if (any) some << places[row];
        }
        places = some;
        find();
    }
    endResetModel();
}

QString
ChartTableModel::text(int which, int row) const
{
    const int i = at[which][row];
    const Series &s = series[which];
    if (i < 0 || !std::isfinite(s.y[i])) return QString();
    if (s.type == GenericAxisInfo::TIME) return time_to_string(s.y[i], true);
    if (s.type == GenericAxisInfo::MINUTES) return time_to_string(s.y[i] * 60, true);
    return QString::number(s.y[i], 'f', s.decimals);
}

QVariant
ChartTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) return QVariant();
    const int which = index.column() - 1;
    if (role == Qt::TextAlignmentRole) return int(Qt::AlignCenter);
    if (role == Qt::DisplayRole) return which < 0 ? along(places[index.row()].first, places[index.row()].second, false) : text(which, index.row());
    if (which < 0 || !series[which].marked.contains(at[which][index.row()])) return QVariant();
    if (role == Qt::BackgroundRole) return series[which].color;
    if (role == Qt::ForegroundRole) return GCColor::invertColor(series[which].color);
    return QVariant();
}

QVariant
ChartTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || section > series.count()) return QVariant();
    if (section == 0) return role == Qt::DisplayRole ? title : QVariant();
    const Series &s = series[section - 1];
    if (role == Qt::DisplayRole) return s.unit.isEmpty() || s.unit == s.name ? s.name : QString("%1\n(%2)").arg(s.name, s.unit);
    if (role == Qt::BackgroundRole) return s.color;
    if (role == Qt::ForegroundRole) return GCColor::invertColor(s.color);
    return QVariant();
}

QList<QStringList>
ChartTableModel::rows() const
{
    QList<QStringList> all { { title } };
    for (const Series &s : series) all[0] << (s.unit.isEmpty() || s.unit == s.name ? s.name : QString("%1 (%2)").arg(s.name, s.unit));
    for (int row=0; row<places.count(); row++) {
        QStringList line { along(places[row].first, places[row].second, true) };
        for (int i=0; i<series.count(); i++) line << text(i, row);
        all << line;
    }
    return all;
}

ChartTable::ChartTable(QWidget *parent) : QTableView(parent), model_(new ChartTableModel(this))
{
    setModel(model_);
    setFrameStyle(QFrame::NoFrame);
    setShowGrid(false);
    setAlternatingRowColors(true);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    verticalHeader()->hide();
    horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    horizontalHeader()->setSectionsClickable(false);
    horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
}

void
ChartTable::setColors(const QColor &background)
{
    QPalette palette = this->palette();
    palette.setColor(QPalette::Base, background);
    palette.setColor(QPalette::AlternateBase, GCColor::alternateColor(background));
    palette.setColor(QPalette::Text, GCColor::invertColor(background));
    setPalette(palette);
    setStyleSheet(QString("QHeaderView::section { background-color: %1; color: %2; border: 0px; padding: 4px; font-weight: bold; }").arg(background.name(), GCColor::invertColor(background).name()));
}
