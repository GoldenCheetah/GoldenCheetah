// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartWidget.h"
#include "ChartView.h"
#include "Colors.h"

#include <QScrollBar>

using namespace ChartEngine;

static const int leastHeight = 225; // of one chart, before scaling for the screen

ChartWidget::ChartWidget(QWidget *parent, bool tile) : QAbstractScrollArea(parent)
{
    setFrameStyle(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    viewport()->setAutoFillBackground(false);
    viewport()->setMouseTracking(true);

    view_ = new ChartView(viewport(), tile ? ChartView::Image : ChartView::Gpu);
    view_->setPlaced(true);
    connect(view_, &ChartView::clicked, this, [this](ChartScene *scene, QString series, int sample) {
        for (int i=0; i<view_->count(); i++) {
            if (view_->scene(i) != scene) continue;
            emit clicked(i, series, sample); // which may lead to other charts being shown, so do nothing after it
            return;
        }
    });
}

void
ChartWidget::setSpecs(const QList<ChartSpec> &specs, bool sideways)
{
    sideways_ = sideways;
    view_->setCount(specs.count());
    if (specs.count()) view_->setBackground(specs.first().theme.background);
    place();
    for (int i=0; i<specs.count(); i++) {
        ChartSpec spec = specs[i];
        spec.title.clear(); // the window has it already
        view_->scene(i)->setSpec(spec, spec.animate && isVisible());
    }
    view_->redraw(ChartScene::Everything);
}

void
ChartWidget::setTheme(const Theme &theme)
{
    view_->setBackground(theme.background);
    for (int i=0; i<view_->count(); i++) view_->scene(i)->setTheme(theme);
    view_->redraw(ChartScene::Everything);
}

void
ChartWidget::place()
{
    const int count = view_->count(), least = leastHeight * dpiYFactor;
    const QSize room = viewport()->size();
    const int each = sideways_ || !count ? qMax(least, room.height()) : qMax(least, room.height() / count);
    const int tall = sideways_ ? each : qMax(room.height(), each * count);

    verticalScrollBar()->setPageStep(room.height());
    verticalScrollBar()->setSingleStep(20 * dpiYFactor);
    verticalScrollBar()->setRange(0, qMax(0, tall - room.height()));

    // this may have shown or hidden the scroll bar, and so have been here already
    const QRect all(QPoint(0, 0), viewport()->size());
    if (view_->geometry() != all) view_->setGeometry(all);
    const double top = -verticalScrollBar()->value();
    for (int i=0; i<count; i++) {
        if (sideways_) view_->scene(i)->setRect(QRectF(double(all.width()) * i / count, top, double(all.width()) / count, tall));
        else view_->scene(i)->setRect(QRectF(0, top + double(tall) * i / count, all.width(), double(tall) / count));
    }
    view_->redraw(ChartScene::Everything);
}

void ChartWidget::resizeEvent(QResizeEvent *) { place(); }
void ChartWidget::scrollContentsBy(int, int) { place(); }
