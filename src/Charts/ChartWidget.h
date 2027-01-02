// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_ChartWidget_h
#define _GC_ChartWidget_h 1

#include "ChartSpec.h"

#include <QAbstractScrollArea>
#include <QList>

class QComboBox;
namespace ChartEngine { class ChartView; class ChartScene; }

// One or more charts in a chart window, drawn by the engine, one above the other or side
// by side. When there is no room for them all they scroll. They share one surface, which
// is only ever as large as what can be seen, as a taller one is slow to scroll.
class ChartWidget : public QAbstractScrollArea
{
    Q_OBJECT

    public:

        ChartWidget(QWidget *parent);

        // the charts to show. The first takes the place of the first there was, and so on
        // With rows, there are as many in each, see ChartGroup::setShape()
        void setSpecs(const QList<ChartEngine::ChartSpec> &specs, bool sideways, int rows = 1, bool lanes = false);

        // new colors and fonts, for what is shown already
        void setTheme(const ChartEngine::Theme &theme);

        // They are only to be looked at and pointed at, are as high as there is room for, and never scroll
        void setStill();

        // how many minutes there can be in a row, for a list to choose from that has them as its data
        static const QList<int> &rowWidths();
        static void addRowWidths(QComboBox *combo);

        ChartEngine::ChartView *view() const { return view_; }

    signals:

        // on a sample of one of them
        void clicked(int chart, QString series, int sample);

    protected:

        void resizeEvent(QResizeEvent *) override;
        void scrollContentsBy(int dx, int dy) override;

    private:

        void place();
        void placeCharts();

        ChartEngine::ChartView *view_;
        bool sideways_ = false, fits = false;
};

#endif
