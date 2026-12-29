/*
 * Copyright (c) 2020 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_UserChartWindow_h
#define _GC_UserChartWindow_h 1

#include "GoldenCheetah.h"
#include "UserChart.h"
#include "Context.h"
#include "Athlete.h"
#include "Colors.h"

class UserChartWindow : public GcChartWindow {

    Q_OBJECT

    // settings are maintained by the userchart widget, we are just a wrapper to include in a perspective.
    Q_PROPERTY(QString settings READ settings WRITE applySettings USER true)
    Q_PROPERTY(QString color READ readColor USER false)
    Q_PROPERTY(bool preset READ preset USER false)

    public:

        UserChartWindow(Context *context, bool rangemode);

        // for read and write of settings via chart properties
        QString settings() const { return chart->settings(); }
        void applySettings(QString x) { chart->applySettings(x); }
        bool isCompare() const override { return chart->comparing(); }
        bool isChoosing() const override { return settingsTool_->isBlank(); }
        bool preset() const { return chart->chartinfo.preset; }
        QString readColor() const { return chart->chartinfo.bgcolor.name(); }

    public slots:

        // watch color changes
        void configChanged();

        // what it shows, as CSV
        void exportData();

        // add what it is now to the list of charts in the sidebar
        void addToSidebar();

        // another one is selected in the sidebar
        void presetSelected(int index);

        // redraw, see ChartHost::Change
        void refresh(int what);

    protected:

        // what a chart that was something else becomes, see RetiredCharts.h
        void become(const QString &id, const QHash<QString, QVariant> &values, const QList<UserChart::Instead> &instead = {}, const UserChart::Look &look = { 0, false, QString() }) { chart->become(id, values, instead, look); }
        void limit(const DateSetting &dates, const QString &filter) { chart->limit(dates, filter); }

    private:

        Context *context;
        bool rangemode;

        UserChart *chart;
        UserChartSettings *settingsTool_;
};
#endif
