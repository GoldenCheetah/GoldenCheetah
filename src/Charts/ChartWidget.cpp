// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartWidget.h"
#include "ChartView.h"
#include "Colors.h"
#include "Settings.h"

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
        if (where.top() < 0) verticalScrollBar()->setValue(verticalScrollBar()->value() + qFloor(where.top()));
        else if (where.bottom() > viewport()->height()) verticalScrollBar()->setValue(verticalScrollBar()->value() + qCeil(qMin(where.top(), where.bottom() - viewport()->height())));
    });
    connect(view_, &ChartView::clicked, this, [this](ChartScene *scene, QString series, int sample) {
        for (int i=0; i<view_->count(); i++) {
            if (view_->scene(i) != scene) continue;
            emit clicked(i, series, sample); // which may lead to other charts being shown, so do nothing after it
            return;
        }
    });
}

void
ChartWidget::setSpecs(const QList<ChartSpec> &specs, bool sideways, int rows, bool lanes)
{
    sideways_ = sideways && rows <= 1;
    view_->setCount(specs.count());
    view_->charts().setShape(rows, lanes);
    if (specs.count()) view_->setBackground(specs.first().theme.background);
    place();
    for (int i=0; i<specs.count(); i++) {
        ChartSpec spec = specs[i];
        spec.title.clear(); // the window has it already
        view_->scene(i)->setSpec(spec, spec.animate && isVisible() && appsettings->value(NULL, GC_ANIMATE, true).toBool());
    }
    view_->charts().arrange();
    view_->redraw(ChartScene::Everything);
}

void
ChartWidget::setTheme(const Theme &theme)
{
    view_->setBackground(theme.background);
    for (int i=0; i<view_->count(); i++) view_->scene(i)->setTheme(theme);
    view_->charts().arrange();
    view_->redraw(ChartScene::Everything);
}

void
ChartWidget::place()
{
    // rows are what there is one above the other, and lanes need less
    const ChartGroup &charts = view_->charts();
    const bool row = charts.rows() > 1;
    const int count = row ? charts.rows() : view_->count(), lanes = charts.lanes() ? view_->count() / charts.rows() : 0;
    const int least = (row ? qMax(leastRow, leastLane * lanes) : lanes ? leastLane : leastHeight) * dpiYFactor;
    const QSize room = viewport()->size();
    const int each = sideways_ || !count ? qMax(least, room.height()) : qMax(least, room.height() / count);
    const int tall = sideways_ ? each : qMax(room.height(), each * count);

    verticalScrollBar()->setPageStep(room.height());
    verticalScrollBar()->setSingleStep(20 * dpiYFactor);
    verticalScrollBar()->setRange(0, qMax(0, tall - room.height()));

    // this may have shown or hidden the scroll bar, and so have been here already
    const QRect all(QPoint(0, 0), viewport()->size());
    if (view_->geometry() != all) view_->setGeometry(all);
    view_->charts().share(QRectF(0, -verticalScrollBar()->value(), all.width(), tall), sideways_);
    view_->redraw(ChartScene::Everything);
}

void ChartWidget::resizeEvent(QResizeEvent *) { place(); }
void ChartWidget::scrollContentsBy(int, int) { place(); }
