/*
 * Copyright (c) 2021 Mark Liversedge (liversedge@gmail.com)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc., 51
 * Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#ifndef _GC_UserChartOverviewItem
#define _GC_UserChartOverviewItem_h 1

// basics
#include "ChartSpace.h"
#include "OverviewItems.h"
#include "GenericChart.h"
#include "UserChart.h"

class QLineEdit;
class UserChartOverviewItem : public ChartSpaceItem
{
    Q_OBJECT

    public:

        UserChartOverviewItem(ChartSpace *parent, QString name, QString config);
        ~UserChartOverviewItem();

        void itemPaint(QPainter *) override;
        void itemGeometryChanged() override;
        void setData(RideItem *item) override;
        void setDateRange(DateRange) override;
        void setCompared(const QVector<TileSubject> &) override;
        void seen() override;
        QColor color() override;
        QWidget *config()  override { return chart->settingsTool(); }
        bool isChoosing() const override { return chart->settingsTool()->isBlank(); }

        // create a blank one, which asks what kind of chart it is
        static ChartSpaceItem *create(ChartSpace *parent) {
            return new UserChartOverviewItem(parent, "User Chart", blank());
        }

        // Tiles that had code of their own, and are now a kind of User Chart. See 4.5 of doc/agents/CHARTING.md
        static UserChartOverviewItem *zones(ChartSpace *parent, QString name, int series, bool polarized);

        static UserChartOverviewItem *donut(ChartSpace *parent, QString name, QString symbol, QString field);

        // with the filter and background that one was saved with
        void keep(const QString &filter, const QString &color);

        // settings get and set
        QString getConfig() const { return chart->settings(); }
        void setConfig(QString config) { chart->applySettings(config); }

    public slots:

        void nameChanged();
        void configChanged(qint32) override;

    private:
        static QString blank() { return "{ \"title\": \"\", \"type\": 1, \"legendpos\": 2, \"orientation\": 2, \"scale\": 2.5 }"; }
        void rename(const QString &name);

        // it works out what to draw and has the settings, but is never shown
        UserChart *chart;
        QVector<TileSubject> compareNames;

        // we need to edit the tile name since we use a
        // custom config tool, it gets inserted into the
        // standard user chart config dialog
        QLineEdit *nameEdit;
};

#endif // _GC_UserChartOverviewItem_h
