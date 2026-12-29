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

#include "UserChartWindow.h"

#include "ChartHost.h"
#include "Colors.h"
#include "AbstractView.h"
#include "RideFileCommand.h"
#include "Utils.h"
#include "AthleteTab.h"
#include "DataFilterEdit.h"
#include "RideNavigator.h"
#include "ColorButton.h"
#include "MainWindow.h"
#include "UserChartData.h"
#include "TimeUtils.h"
#include "HelpWhatsThis.h"

#include <limits>
#include <QAction>
#include <QScrollArea>
#include <QDialog>

UserChartWindow::UserChartWindow(Context *context, bool rangemode) : GcChartWindow(context), context(context), rangemode(rangemode)
{
    HelpWhatsThis *helpContents = new HelpWhatsThis(this);
    this->setWhatsThis(helpContents->getWhatsThisText(HelpWhatsThis::Chart_User));

    chart = new UserChart(this, context, rangemode);
    chart->setHost(host());

    // the config
    settingsTool_ = chart->settingsTool();

    // the menu is made from these when it has its controls
    QAction *settings = new QAction(tr("Chart Settings..."), this);
    addAction(settings);
    connect(settings, &QAction::triggered, this, &UserChartWindow::showControls);
    QAction *save = new QAction(tr("Export Chart Data..."), this);
    addAction(save);
    connect(save, &QAction::triggered, this, &UserChartWindow::exportData);
    if (rangemode) {
        QAction *add = new QAction(tr("Add to Sidebar"), this);
        addAction(add);
        connect(add, &QAction::triggered, this, &UserChartWindow::addToSidebar);
    }
    setControls(settingsTool_);

    // layout
    QVBoxLayout *main=new QVBoxLayout();
    setChartLayout(main);
    main->setSpacing(0);
    main->setContentsMargins(0,0,0,0);
    main->addWidget(chart);

    // when a ride or date range is selected, or anything that filters them changes
    if (rangemode) host()->watch(ChartHost::Dates | ChartHost::Filters | ChartHost::PerspectiveFilter | ChartHost::PerspectiveChanged | ChartHost::CompareDates | ChartHost::Values);
    else host()->watch(ChartHost::Ride | ChartHost::PerspectiveChanged | ChartHost::CompareIntervals);
    connect(host(), SIGNAL(changed(int)), this, SLOT(refresh(int)));
    connect(host(), SIGNAL(configChanged(qint32)), this, SLOT(configChanged()));

    if (rangemode) connect(context, &Context::presetSelected, this, &UserChartWindow::presetSelected);
    connect(chart, SIGNAL(userChartConfigChanged()), this, SLOT(configChanged()));

    // it is called what it is, until it is given a name
    connect(chart, &UserChart::kindChanged, this, [this](const QString &from, const QString &to) {
        const QString is = title().trimmed();
        if (is == "" || is == tr("User Chart") || is == from) setTitle(to);
    });
    connect(settingsTool_, &UserChartSettings::choosingKind, this, &GcWindow::choosing);
}

void
UserChartWindow::exportData()
{
    Utils::saveCSV(this, tr("Save Chart Data as CSV"), title(), chart->rows());
}

void
UserChartWindow::addToSidebar()
{
    // one that shows what is selected there is added as the chart that it shows
    GenericChartInfo info;
    QList<GenericSeriesInfo> series;
    QList<GenericAxisInfo> axes;
    UserChart::read(settings(), info, series, axes);
    const bool follows = info.preset;
    info.preset = false;

    LTMSettings add;
    add.chart = UserChart::write(info, series, axes);
    add.name = (follows ? info.title : title()).trimmed();
    if (add.name.isEmpty()) add.name = tr("Chart %1").arg(context->athlete->presets.count() + 1);
    add.title = add.name;

    context->athlete->presets.append(add);
    context->notifyPresetsChanged(); // which selects the first
    if (follows) context->notifyPresetSelected(context->athlete->presets.count() - 1);
}

void
UserChartWindow::presetSelected(int index)
{
    if (!preset() || index < 0 || index >= context->athlete->presets.count()) return;
    chart->showPreset(index);
    setProperty("subtitle", context->athlete->presets.at(index).name);
}

void
UserChartWindow::configChanged()
{
    chart->setProperty("perspective", QVariant::fromValue<Perspective*>(myPerspective));

    // tell perspective that we changed, bgcolor might need tabbar updating?
    // but only if we have been placed onto the perspective (after initial create)
    if (myPerspective) myPerspective->userChartConfigChanged(this);
    update();
}

void
UserChartWindow::refresh(int what)
{
    // filters and perspectives change so lets set the property
    chart->setProperty("perspective", QVariant::fromValue<Perspective*>(myPerspective));

    const int compare = ChartHost::CompareIntervals | ChartHost::CompareDates;
    if (what & compare) {
        // something may be added to the list before it is used
        if (!(what & ~(compare | ChartHost::Stale)) && !chart->comparing() && !chart->compared()) return;
        chart->setStale();
        what |= rangemode ? ChartHost::Dates : ChartHost::Ride;
    }

    if (what & ChartHost::Values) chart->setStale();
    if (what & ChartHost::Dates) chart->setDateRange(dateRange());
    else if (what & ChartHost::Ride) {
        // it only redraws for another ride, unless we know better
        if (what & ~ChartHost::Ride) chart->setStale();
        chart->setRide(rideItem());
    } else chart->refresh();
}
