// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartWidget.h"
#include "ChartGroup.h"
#include "ChartView.h"
#include "Colors.h"
#include "Settings.h"

#include <QComboBox>
#include <QScrollBar>
#include <QtMath>

using namespace ChartEngine;

static const int leastHeight = 225; // of one chart, before scaling for the screen
static const int leastLane = 90, leastRow = 170;

ChartWidget::ChartWidget(QWidget *parent) : QAbstractScrollArea(parent)
{
    setFrameStyle(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    viewport()->setAutoFillBackground(false);
    viewport()->setMouseTracking(true);

    view_ = new ChartView(viewport());
    view_->setPlaced(true);
    connect(&view_->charts(), &ChartGroup::reached, this, [this](QRectF where) {
        const double top = view_->charts().legendHeight(); // which what scrolls is under
        if (where.top() < top) verticalScrollBar()->setValue(verticalScrollBar()->value() + qFloor(where.top() - top));
        else if (where.bottom() > viewport()->height()) verticalScrollBar()->setValue(verticalScrollBar()->value() + qCeil(qMin(where.top() - top, where.bottom() - viewport()->height())));
    });
    connect(view_, &ChartView::clicked, this, [this](ChartScene *scene, QString series, int sample) {
        for (int i=0; i<view_->count(); i++) {
            if (view_->scene(i) != scene) continue;
            emit clicked(i, series, sample); // which may lead to other charts being shown, so do nothing after it
            return;
        }
    });
}

const QList<int> &
ChartWidget::rowWidths()
{
    static const QList<int> all = { 5, 10, 15, 20, 30, 45, 60, 120 };
    return all;
}

void
ChartWidget::addRowWidths(QComboBox *combo)
{
    for (int minutes : rowWidths()) combo->addItem(tr("%1 minutes").arg(minutes), minutes);
}

void
ChartWidget::setSpecs(const QList<ChartSpec> &specs, bool sideways, int rows, bool lanes)
{
    sideways_ = sideways && rows <= 1;
    const ChartGroup::Toggled toggled = view_->charts().toggled();
    view_->setCount(specs.count());
    view_->charts().setShape(rows, lanes);
    if (specs.count()) view_->setBackground(specs.first().theme.background);
    place();
    for (int i=0; i<specs.count(); i++) {
        ChartSpec spec = specs[i];
        spec.title.clear(); // the window has it already
        view_->scene(i)->setSpec(spec, spec.animate && isVisible() && appsettings->value(NULL, GC_ANIMATE, true).toBool());
    }
    view_->charts().setToggled(toggled);
    view_->charts().arrange();
    place(); // as the legend may be higher now
}

void
ChartWidget::setTheme(const Theme &theme)
{
    view_->setBackground(theme.background);
    for (int i=0; i<view_->count(); i++) view_->scene(i)->setTheme(theme);
    view_->charts().arrange();
    place();
}

void
ChartWidget::setStill()
{
    fits = true;
    view_->charts().setStill(true);
    place();
}

void
ChartWidget::place()
{
    // what is written along the edges may change how high the legend is
    const double was = view_->charts().legendHeight();
    placeCharts();
    if (view_->charts().legendHeight() != was) placeCharts();
}

void
ChartWidget::placeCharts()
{
    // rows are what there is one above the other, and lanes need less
    ChartGroup &charts = view_->charts();
    const bool row = charts.rows() > 1;
    const int count = row ? charts.rows() : view_->count(), lanes = charts.lanes() ? view_->count() / charts.rows() : 0;
    const int least = fits ? 0 : (row ? qMax(leastRow, leastLane * lanes) : lanes ? leastLane : leastHeight) * dpiYFactor;
    const QSize room = viewport()->size();
    const int each = sideways_ || !count ? qMax(least, room.height()) : qMax(least, room.height() / count);
    // lanes and rows have one legend, which stays where it is while they scroll under it
    const bool joined = charts.joined();
    const int tall = joined ? qMax(room.height(), least * count + qCeil(charts.legendHeight())) : sideways_ ? each : qMax(room.height(), each * count);

    verticalScrollBar()->setPageStep(room.height());
    verticalScrollBar()->setSingleStep(20 * dpiYFactor);
    verticalScrollBar()->setRange(0, qMax(0, tall - room.height()));

    // this may have shown or hidden the scroll bar, and so have been here already
    const QRect all(QPoint(0, 0), viewport()->size());
    if (view_->geometry() != all) view_->setGeometry(all);
    charts.share(QRectF(0, -verticalScrollBar()->value(), all.width(), joined ? least * count : tall), sideways_, joined ? all.height() : 0);
    view_->redraw(ChartScene::Everything);
}

void ChartWidget::resizeEvent(QResizeEvent *) { place(); }
void ChartWidget::scrollContentsBy(int, int) { place(); }
