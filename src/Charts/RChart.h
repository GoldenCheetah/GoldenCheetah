/*
 * Copyright (c) 2016 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_RChart_h
#define _GC_RChart_h 1

#include <REmbed.h>
#include <QString>
#include <QDebug>
#include <QColor>
#include <QTextEdit>
#include <QScrollBar>
#include <QCheckBox>
#include <QSplitter>
#include <QByteArray>
#include <QStackedWidget>
#include <string.h>

#include "GoldenCheetah.h"
#include "Context.h"
#include "Athlete.h"
#include "RCanvas.h"
#include "ScriptConsole.h"

class RChart;
class RScript;
struct ScriptOutput;
class GenericChart;

// a console widget to type commands and display response
class RConsole : public ScriptConsole {

    Q_OBJECT

public:
    explicit RConsole(Context *context, RChart *parent = 0);

protected:
    void evaluate(const QString &line) override;
    std::function<void()> stopping() override;
    bool continues() const override;
    void forget() override;

private:
    RChart *parent;
};

// the chart
class RChart : public GcChartWindow {

    Q_OBJECT

    Q_PROPERTY(QString script READ getScript WRITE setScript USER true)
    Q_PROPERTY(QString state READ getState WRITE setState USER true)
    Q_PROPERTY(bool plotOnChart READ plotOnChart WRITE setPlotOnChart USER true)
    Q_PROPERTY(bool showConsole READ showConsole WRITE setConsole USER true)

    public:
        RChart(Context *context, bool ridesummary);

        QCheckBox *showCon;
        QLabel *noR;

        // receives all the events
        QTextEdit *script;
        RConsole *console;
        RCanvas *canvas;
        GenericChart *chart;
        RScript *runs = NULL; // the script, as the queue has it

        bool showConsole() const { return (showCon ? showCon->isChecked() : consoleSaved); }
        void setConsole(bool);

        QString getScript() const;
        void setScript(QString);

        QString getState() const;
        void setState(QString);

        bool plotOnChart() const;
        void setPlotOnChart(bool x);

    public slots:
        void configChanged(qint32);
        void showConChanged(int state);
        void plotOnChartChanged();
        void runScript();
        void scriptEnded(const ScriptOutput &);

    protected:
        QStackedWidget *stack;
        QSplitter *splitter;
        QSplitter *leftsplitter;
        QCheckBox *plotOnChartSetting;

    private:
        Context *context;
        QString text; // if Rtool not alive
        bool consoleSaved = true; // nor is there a checkbox
        bool ridesummary;
        QSyntaxHighlighter *syntax = nullptr;
};


#endif
