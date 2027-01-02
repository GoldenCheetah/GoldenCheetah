// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_ChartScript_h
#define _GC_ChartScript_h 1

#include "Specification.h"

#include <QObject>
#include <QPointer>
#include <QUrl>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

class Context;
class GenericChart;
class QPainter;
class Perspective;

// What a script said and drew. It is filled where the script runs, which for Python is not the GUI
// thread, and only drawn once it has ended, on whatever asked for it if that is still there
struct ScriptOutput
{
    std::vector<std::function<void(GenericChart &)>> drawn; // with GC.setChart() and so on, in that order
    bool pages = false;                 // whether it can show a web page
    QUrl page;
    QString said;
    bool failed = false;
    std::atomic<bool> stopped { false };

    void drawOn(GenericChart &chart) const { for (const auto &draw : drawn) draw(chart); }
};

// The script of a chart, in a window or on a tile. It runs when the queue gets to it, see ScriptQueue
class ChartScript : public QObject
{
    Q_OBJECT

    public:

        ChartScript(Context *context, QObject *parent);
        ~ChartScript();

        QString text;
        const QString id;                   // in place of $$ in the script, as scripts share their variables
        QString name;                       // of the chart, to say what runs
        FilterSet only;                     // the activities that are left by the filters of the page, and of the tile
        bool pages = false;                 // see ScriptOutput
        bool charts = true;                 // it draws with GC.setChart(), and not with R's own graphics
        bool waits = true;                  // shows the hourglass while it runs
        std::function<bool()> wanted;       // asked when its turn comes, in case it can't be seen any more

        void run();
        void drop();                        // nothing more comes of what was asked for

        // by the filter of the page alone. It has to be asked for again each time, as it is a list of activities
        void filterBy(Perspective *page);

        // R's own graphics: the room there is, and whether there are any to paint
        virtual void setRoom(const QSizeF &) {}
        virtual bool isDrawn() const { return false; }
        virtual void paint(QPainter *, const QRectF &) {}

        // a line typed in a console, which is what waits for its turn. It is on the GUI thread
        static void type(QObject *console, Context *context, std::function<void()> line, std::function<void()> stop);

    signals:

        void ended(const ScriptOutput &output); // not if it was asked for again meanwhile, as then that is still to come
        void missed();                      // it was not wanted when its turn came
        void redrawn();                     // R's own graphics, at another size

    protected:

        typedef std::shared_ptr<ScriptOutput> Output;

        // calls done when it has ended, by when this may be gone
        virtual void execute(const QString &program, Output output, std::function<void()> done) = 0;
        virtual std::function<void()> stopping(Output output) = 0; // what stops it, also when this is gone

        Context *context;

    private:

        void busy(bool);
        bool hourglass = false;
        int asked = 0;                      // how often, to know the last
};

#endif
