// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_ScriptOverviewItem_h
#define _GC_ScriptOverviewItem_h 1

#include "ChartSpace.h"
#include "OverviewItems.h"

class ChartScript;
class GenericChart;
class QTextDocument;
struct ScriptOutput;

// A chart drawn by a script in Python or R. All builds have it, so that one without them keeps the script
class ScriptOverviewItem : public ChartSpaceItem
{
    Q_OBJECT

    public:

        // of type PYTHONCHART or RCHART. One in R draws with GC.setChart() when it has charts, and otherwise with R's own graphics
        ScriptOverviewItem(ChartSpace *parent, QString name, OverviewItemType type, QString script, bool charts);
        ~ScriptOverviewItem();

        void itemPaint(QPainter *) override;
        void itemGeometryChanged() override;
        void setData(RideItem *) override { ask(); }
        void setDateRange(DateRange) override { ask(); }
        void setCompared(const QVector<TileSubject> &) override { ask(); } // the script says who is who
        void seen() override { if (late) ask(); }
        void configChanged(qint32) override { ask(); } // it may draw in colours or units of the program
        QWidget *config() override { return settings; }

        static ChartSpaceItem *createPython(ChartSpace *parent);
        static ChartSpaceItem *createR(ChartSpace *parent);

        // it runs once the settings are closed, not as it is typed
        const QString &script() const { return text; }
        void setScript(const QString &script) { text = script; }
        bool drawsCharts() const { return withCharts; }
        void setDrawsCharts(bool on) { withCharts = on; }

        QString unavailable() const;    // why it can't run in this build, or blank
        void highlight(QTextDocument *script) const;

    private:

        void ask();                     // for the script to run, or once it can be seen
        void ended(const ScriptOutput &output);
        void say(const QString &what);  // in place of a chart
        bool showsPage() const { return type == OverviewItemType::RCHART && !withCharts; } // of R's own graphics

        QString text;
        bool withCharts;
        bool late = false;              // it has to run once it can be seen
        QString said;

        ChartScript *runs = NULL;       // or NULL when there is no Python or R
        GenericChart *chart;            // it works out what to draw, but is never shown
        QTimer patience;                // until it says what it waits for

        QPointer<QWidget> settings;
};

#endif
