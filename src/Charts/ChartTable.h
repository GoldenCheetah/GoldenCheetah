// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef _GC_ChartTable_h
#define _GC_ChartTable_h 1

#include "GenericChart.h"

#include <QAbstractTableModel>
#include <QSet>
#include <QTableView>

// What a chart shows, as numbers: a row for each place along the x axis, and a column for each series
class ChartTableModel : public QAbstractTableModel
{
    Q_OBJECT

    public:
        struct Series
        {
            QString name, unit;
            QColor color;
            int type = GenericAxisInfo::CONTINUOUS; // of its axis
            int decimals = 1;
            int along = 0;                      // which x axis it has: those of each have rows of their own
            QVector<double> x, y;               // those of the series, not copies of them
            QSet<int> marked;                   // which of them are marked on the chart
        };

        ChartTableModel(QObject *parent) : QAbstractTableModel(parent) {}

        // Along says what a place on an x axis is called, for the user or for a file. Those of one axis can be left out where there is nothing
        void set(const QString &title, const QList<Series> &series, std::function<QString(int axis, double x, bool file)> along, int leaveout = -1);

        int rowCount(const QModelIndex &parent = QModelIndex()) const override { return parent.isValid() ? 0 : places.count(); }
        int columnCount(const QModelIndex &parent = QModelIndex()) const override { return parent.isValid() ? 0 : series.count() + 1; }
        QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
        QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

        QList<QStringList> rows() const;        // for a file, with the names first

    private:
        QString title;
        QList<Series> series;
        std::function<QString(int, double, bool)> along;
        typedef QPair<int, double> Place;       // on which axis, and where
        QVector<Place> places;                  // of each row, in order
        QVector<QVector<int>> at;               // for each series, which of its samples is in a row, or -1

        QString text(int which, int row) const;
};

class ChartTable : public QTableView
{
    Q_OBJECT

    public:
        ChartTable(QWidget *parent);
        ChartTableModel *numbers() const { return model_; }
        void setColors(const QColor &background);

    private:
        ChartTableModel *model_;
};

#endif
