// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_SmallPlot_h
#define _GC_SmallPlot_h 1

#include "ChartWidget.h"
#include "ChartSpec.h"

class RideFile;

// Power, heart rate and altitude of an activity, in a low chart with nothing but a time axis
class SmallPlot : public ChartWidget
{
    Q_OBJECT

    public:

        SmallPlot(QWidget *parent = nullptr);

        // the parts of it that are shaded, and lines across it, both in seconds
        void setData(const RideFile *ride);
        void setMarks(const QVector<ChartEngine::BandSpec> &bands, const QVector<ChartEngine::MarkerSpec> &lines);

        static ChartEngine::BandSpec band(double from, double to, const QColor &color);
        static ChartEngine::MarkerSpec line(double at, const QColor &color);

    signals:

        void pointed(double secs);      // at a moment
        void left();                    // and no longer

    private:

        void place(); // what it has, in the chart

        ChartEngine::ChartSpec spec;
        QVector<ChartEngine::BandSpec> bands;
        QVector<ChartEngine::MarkerSpec> lines;
};

#endif
