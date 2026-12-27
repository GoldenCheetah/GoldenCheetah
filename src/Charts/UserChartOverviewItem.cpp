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

#include "UserChartOverviewItem.h"
#include "UserChart.h"
#include "Perspective.h"
#include "TileCompare.h"

UserChartOverviewItem::UserChartOverviewItem(ChartSpace *parent, QString name, QString settings) : ChartSpaceItem(parent, name)
{

    this->type = OverviewItemType::USERCHART;

    // default is a bit bigger
    span = 2;
    deep = 30;

    // create the chart, which draws on this
    charts = new ChartEngine::ChartGroup(this);
    chart = new UserChart(NULL, parent->context, parent->scope & (OverviewScope::TRENDS | OverviewScope::PLAN), StandardColor(CCARDBACKGROUND).name());
    chart->hide();
    chart->setHost(parent->host());
    chart->setTile(charts, [this]() { return onscene && this->parent->isVisible() && this->parent->inView(this); });

    // name editor
    QFormLayout *form = new QFormLayout();
    nameEdit = new QLineEdit(parent);
    nameEdit->setText(name);
    form->addRow(new QLabel(tr("Name")), nameEdit);
    chart->settingsTool()->insertLayout(form);

    // settings... a boring one on first showing.
    setConfig(settings);

    connect(nameEdit, SIGNAL(textEdited(QString)), this, SLOT(nameChanged()));

    connect(chart->settingsTool(), &UserChartSettings::choosingKind, this, &ChartSpaceItem::choosing);

    // it is called what it is, until it is given a name
    connect(chart, &UserChart::kindChanged, this, [this](const QString &from, const QString &to) {
        const QString is = nameEdit->text().trimmed();
        if (is != "" && is != "User Chart" && is != tr("User Chart") && is != from) return;
        nameEdit->setText(to);
        nameChanged();
    });
}

UserChartOverviewItem::~UserChartOverviewItem() { delete chart; }

// any other series is of power, as it was
UserChartOverviewItem *
UserChartOverviewItem::zones(ChartSpace *parent, QString name, int series, bool polarized)
{
    static const QHash<int, QPair<int, int>> known { { RideFile::hr, { 1, CHEARTRATE } }, { RideFile::kph, { 2, CSPEED } }, { RideFile::wbal, { 3, CWBAL } } };
    const auto [of, color] = known.value(series, { 0, CPOWER });

    UserChartOverviewItem *item = new UserChartOverviewItem(parent, name, blank());
    item->chart->chartinfo.scale = 3.1; // the names are as large as on other tiles
    item->chart->become("zones", { { "$of", of }, { "$three", polarized ? 1 : 0 }, { "$limits", 0 } }, {}, { GC_CHART_BAR, false, QColor(1, 1, color).name(), true });
    item->rename(name);
    return item;
}

UserChartOverviewItem *
UserChartOverviewItem::donut(ChartSpace *parent, QString name, QString symbol, QString field)
{
    const RideMetric *metric = RideMetricFactory::instance().rideMetric(symbol);

    UserChartOverviewItem *item = new UserChartOverviewItem(parent, name, blank());
    item->chart->chartinfo.scale = 3.1;
    item->chart->become("breakdown", { { "$metric", metric ? metric->internalName().replace(" ", "_") : symbol }, { "$field", field } }, {}, { 0, false, QString(), true });
    item->rename(name);
    return item;
}

void
UserChartOverviewItem::keep(const QString &filter, const QString &color)
{
    chart->limit(DateSetting(), filter.trimmed());
    if (color.isEmpty()) return;
    chart->chartinfo.bgcolor = color;
    chart->configChanged(0);
}

void
UserChartOverviewItem::rename(const QString &name)
{
    nameEdit->setText(name);
    nameChanged();
}

QColor
UserChartOverviewItem::color()
{
    return QColor(chart->chartinfo.bgcolor);
}

void
UserChartOverviewItem::configChanged(qint32)
{
    //chart->setBackgroundColor(GColor(CCARDBACKGROUND));
}

void
UserChartOverviewItem::nameChanged()
{
    name = nameEdit->text();
}

void
UserChartOverviewItem::setData(RideItem *item)
{
    if (chart->compared()) chart->setStale(); // the ride may be the one it had before
    else if (item == NULL || item->ride() == NULL) return;
    chart->setRide(item);
}

// it asks who they are itself, as in a window
void
UserChartOverviewItem::setCompared(const QVector<TileSubject> &subjects)
{
    compareNames = subjects;
    chart->setStale();
    if (parent->scope & OverviewScope::ANALYSIS) chart->setRide(parent->currentRideItem);
    else chart->setDateRange(parent->currentDateRange);
}

void
UserChartOverviewItem::setDateRange(DateRange dr)
{
    // what the page leaves out, if the chart follows that
    chart->setPerspective(chart->followsPage() && parent->window ? parent->window->myPerspective : NULL);
    chart->setDateRange(dr);
}

// its charts are all there is, unless they have no legend to say whose is whose. Those with a plot for each say it there
void
UserChartOverviewItem::itemPaint(QPainter *painter)
{
    const int type = chart->chartinfo.type;
    if (comparing && chart->chartinfo.legendpos == ChartEngine::ChartSpec::Nowhere && !GenericChart::apart(type))
        paintSubjects(painter, compareNames, subjectsArea(), parent->smallfont, textColor());
}

// it does nothing while it can't be seen
void
UserChartOverviewItem::seen()
{
    if (!chart->catchUp()) return;
    parent->tell(this);
}

void
UserChartOverviewItem::itemGeometryChanged()
{
    // below the names of what is compared, when there is no legend to say them
    const double top = ROWHEIGHT*2 + (chart->chartinfo.legendpos == ChartEngine::ChartSpec::Nowhere ? 20 : 0);
    chartsAt = QRectF(20, top, geometry().width()-40, geometry().height()-(top+20));
    chart->setTileSize(chartsAt.size());
}
