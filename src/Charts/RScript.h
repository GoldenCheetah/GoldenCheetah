// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_RScript_h
#define _GC_RScript_h 1

#include "ChartScript.h"

#include <QTimer>

class RPage;

// A chart's script in R, which runs on the GUI thread but handles events while it does, so
// anything can happen to what asked for it meanwhile
class RScript : public ChartScript
{
    Q_OBJECT

    public:

        RScript(Context *context, QObject *parent);
        ~RScript();

        // what R's own graphics are drawn on
        RPage *page;

        void setRoom(const QSizeF &size) override;
        bool isDrawn() const override;
        void paint(QPainter *painter, const QRectF &where) override;

        // The room for the page has changed, so lay it out again, but not while it still does. That is from
        // what R kept of it, or by running the script if it can't be
        void fit();

        QString recording() const { return ".GC.page." + id; } // R's name for what it kept

        // tell R what it works for, and once it has ended that it is nothing
        void setTool(ScriptOutput *output);
        static void clearTool();

        // Run it and return whether it worked, with what R said and what went wrong. A line from a console shows its value
        static bool evaluate(const QString &text, bool shows, QString &said, QString &error);

    protected:

        void execute(const QString &program, Output output, std::function<void()> done) override;
        std::function<void()> stopping(Output output) override;

    private:

        void redraw();

        QTimer resizing;
        bool fixedPage = false; // the script chose its own page size
        bool recorded = false;
};

#endif
