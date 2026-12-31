/*
 * Copyright (c) 2017 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_PythonChart_h
#define _GC_PythonChart_h 1

#include <PythonEmbed.h>

#include <QString>
#include <QDebug>
#include <QColor>
#include <QTextEdit>
#include <QScrollBar>
#include <QCheckBox>
#include <QSplitter>
#include <QByteArray>
#include <string.h>
#include <QWebEngineView>
#include <QUrl>
#include <QGraphicsItem>
#include <QSyntaxHighlighter>

#include "GoldenCheetah.h"
#include "Context.h"
#include "Athlete.h"
#include "Colors.h"
#include "GenericChart.h"
#include "ScriptConsole.h"

class PythonScript;
struct ScriptOutput;

// what a console is part of. If that has a chart, what is typed can draw on it
class PythonHost {
public:
    virtual QString id() const = 0; // its variables are those of the chart, or of the script being edited
    virtual void give(ScriptContext &, ScriptOutput &) {}
    virtual void draw(const ScriptOutput &) {}
    virtual bool readOnly() = 0;
};

// a console widget to type commands and display response
class PythonConsole : public ScriptConsole {

    Q_OBJECT

public:
    explicit PythonConsole(Context *context, PythonHost *pythonHost, QWidget *parent = 0);

protected:
    void evaluate(const QString &line) override;

private:
    PythonHost *pythonHost;
};

// the chart
class PythonChart : public GcChartWindow, public PythonHost {

    Q_OBJECT

    Q_PROPERTY(QString script READ getScript WRITE setScript USER true)
    Q_PROPERTY(QString state READ getState WRITE setState USER true)
    Q_PROPERTY(bool showConsole READ showConsole WRITE setConsole USER true)
    Q_PROPERTY(bool asWeb READ asWeb WRITE setAsWeb USER true)

    public:
        PythonChart(Context *context, bool ridesummary);
        ~PythonChart();

        QCheckBox *showCon, *web;
        QLabel *noPython;

        // receives all the events
        QTextEdit *script;
        PythonConsole *console;
        QWidget *render;
        QVBoxLayout *renderlayout;

        // rendering via a web page or a generic plot
        QWebEngineView *canvas;
        GenericChart *plot;

        bool asWeb() const { return web->isChecked(); }
        void setWeb(bool);

        // As it was saved. One that does not say is a web chart, as they all were once. They are deprecated,
        // so only one that was saved as one can still be switched
        void setAsWeb(bool);

        bool showConsole() const { return (showCon ? showCon->isChecked() : consoleSaved); }
        void setConsole(bool);

        QString getScript() const;
        void setScript(QString);

        QString getState() const;
        void setState(QString);

        QString id() const;
        void give(ScriptContext &, ScriptOutput &);
        void draw(const ScriptOutput &);
        bool readOnly() { return true; }

    public slots:
        void configChanged(qint32);
        void showConChanged(int state);
        void showWebChanged(int state);
        void runScript();
        void scriptEnded(const ScriptOutput &);
        void webpage(QUrl);

    protected:
        QSplitter *splitter;
        QSplitter *leftsplitter;

    private:
        Context *context;
        QString text; // if Rtool not alive
        bool consoleSaved = true; // nor is there a checkbox
        QLabel *deprecated;
        bool ridesummary;
        QSyntaxHighlighter *syntax;
        PythonScript *runs = NULL; // the script, as the queue has it

        // the file being shown, if the page is one
        QString pagefile;
        void removePage();
};


#endif
