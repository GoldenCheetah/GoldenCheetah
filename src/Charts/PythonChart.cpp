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

#include "PythonChart.h"
#include "ChartHost.h"
#include "PythonEmbed.h"
#include "PythonScript.h"
#include "ScriptQueue.h"
#include "PythonSyntax.h"

#include "Colors.h"
#include "Utils.h"
#include "AbstractView.h"
#include "RideFileCommand.h"
#include "HelpWhatsThis.h"

#include <QWebEngineSettings>

// always pull in after all QT headers
#ifdef slots
#undef slots
#endif
#include <Python.h>

PythonConsole::PythonConsole(Context *context, PythonHost *pythonHost, QWidget *parent)
    : ScriptConsole(context, parent, tr("Python Console (%1)").arg(python->version), ">>> ", pythonHost->id()), pythonHost(pythonHost) {}

void
PythonConsole::evaluate(const QString &line)
{
    QList<RideFile *> editedRideFiles;
    ScriptContext given(context, nullptr, nullptr, true, pythonHost->readOnly(), &editedRideFiles);
    ScriptOutput output;
    pythonHost->give(given, output);

    const QString said = python->runline(given, line);

    // finish up commands on edited rides
    foreach (RideFile *f, editedRideFiles) {
        f->command->endLUW();
    }

    // the run command should result in some messages being generated
    putData(GColor(CPLOTMARKER), said);
    pythonHost->draw(output);
}

PythonChart::PythonChart(Context *context, bool ridesummary) : GcChartWindow(context), context(context), ridesummary(ridesummary)
{
    HelpWhatsThis *helpContents = new HelpWhatsThis(this);
    this->setWhatsThis(helpContents->getWhatsThisText(HelpWhatsThis::Chart_Python));

    // controls widget
    QWidget *c = new QWidget;
    HelpWhatsThis *helpConfig = new HelpWhatsThis(c);
    c->setWhatsThis(helpConfig->getWhatsThisText(HelpWhatsThis::Chart_Python));
    setControls(c);

    // settings
    QVBoxLayout *clv = new QVBoxLayout(c);
    web = new QCheckBox(tr("Web charting"), this);
    clv->addWidget(web);
    deprecated = new QLabel(tr("Web charts are deprecated. This one still works, but new ones can't be made. "
                               "Draw with GC.setChart() and GC.addCurve() instead."), this);
    deprecated->setWordWrap(true);
    clv->addWidget(deprecated);

    // sert no render widget
    canvas=NULL;
    plot=NULL;
    syntax=NULL;

    QVBoxLayout *mainLayout = new QVBoxLayout;
    mainLayout->setSpacing(0);
    mainLayout->setContentsMargins(0,0,0,0);
    setChartLayout(mainLayout);

    // if we failed to startup embedded R properly
    // then disable the PythonConsole altogether.
    if (python) {
        showCon = new QCheckBox(tr("Show Console"), this);
        showCon->setChecked(true);
        clv->addWidget(showCon);
        clv->addStretch();

        leftsplitter = new QSplitter(Qt::Vertical, this);
        leftsplitter->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
        leftsplitter->setHandleWidth(1);

        // LHS
        script = new  QTextEdit(this);
        script->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
        script->setFrameStyle(QFrame::NoFrame);
        script->setAcceptRichText(false);
        QFont courier("Courier", QFont().pointSize());
        script->setFont(courier);
        QPalette p = palette();
        p.setColor(QPalette::Base, GColor(CPLOTBACKGROUND));
        p.setColor(QPalette::Text, GCColor::invertColor(GColor(CPLOTBACKGROUND)));
        script->setPalette(p);
        script->setStyleSheet(AbstractView::ourStyleSheet());

        // syntax highlighter
        setScript("##\n## Python program will run on selection.\n##\n");

        leftsplitter->addWidget(script);
        runs = new PythonScript(context, this);
        connect(runs, &ChartScript::ended, this, &PythonChart::scriptEnded);
        console = new PythonConsole(context, this, this);
        console->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
        leftsplitter->addWidget(console);

        splitter = new QSplitter(Qt::Horizontal, this);
        splitter->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
        splitter->setHandleWidth(1);
        mainLayout->addWidget(splitter);

        splitter->addWidget(leftsplitter);

        // for Chart or webpage
        render = new QWidget(this);
        renderlayout = new QVBoxLayout(render);
        splitter->addWidget(render);

        // make splitter reasonable
        QList<int> sizes;
        sizes << 300 << 500;
        splitter->setSizes(sizes);

        // when a ride or date range is selected, or what is being compared changes
        // we apply BOTH filters, so update when either change
        host()->watch((ridesummary ? ChartHost::Ride | ChartHost::Samples | ChartHost::Intervals | ChartHost::CompareIntervals
                                   : ChartHost::Dates | ChartHost::CompareDates | ChartHost::PerspectiveFilter | ChartHost::PerspectiveChanged)
                      | ChartHost::Filters | ChartHost::Theme | ChartHost::Units | ChartHost::Settings);
        connect(host(), SIGNAL(changed(int)), this, SLOT(runScript()));

        // reveal controls
        connect(showCon, SIGNAL(stateChanged(int)), this, SLOT(showConChanged(int)));
        connect(web, SIGNAL(stateChanged(int)), this, SLOT(showWebChanged(int)));

        // config changes
        connect(host(), SIGNAL(configChanged(qint32)), this, SLOT(configChanged(qint32)));
        configChanged(CONFIG_APPEARANCE);
    } else {
        // not starting
        noPython = new QLabel(tr("Warning: Python is disabled"), this);
        clv->addWidget(noPython);
        clv->addStretch();

        script = NULL;
        splitter = NULL;
        console = NULL;
        canvas = NULL;
        showCon = NULL;
        leftsplitter = NULL;
    }
    web->setChecked(true);
}

PythonChart::~PythonChart()
{
    if (canvas) delete canvas->page();
    removePage();
}

void
PythonChart::setAsWeb(bool x)
{
    if (python && python->loaded) setWeb(x);
    else web->setChecked(x); // so that it is saved again
    web->setHidden(!x);
    deprecated->setHidden(!x);
}

// switch between rendering to a web page and rendering to a chart page
void
PythonChart::setWeb(bool x)
{
    // check python was loaded
    if (python == NULL || python->loaded == false) return;

    // toggle the use of a web chart or a qt chart for rendering the data
    if (x && canvas==NULL) {

        // delete the chart view if exists
        if (plot) {
            renderlayout->removeWidget(plot);
            delete plot; // deletes associated chart too
            plot = NULL;
        }

        // setup the canvas
        canvas = new QWebEngineView(this);
        canvas->setUrl(QUrl());
        canvas->setContentsMargins(0,0,0,0);
        canvas->setZoomFactor(dpiXFactor);
        canvas->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
        // stop stealing focus!
        canvas->settings()->setAttribute(QWebEngineSettings::FocusOnNavigationEnabled, false);
        canvas->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);
        canvas->setAcceptDrops(false);
        renderlayout->insertWidget(0, canvas);
    }

    if (!x && plot==NULL) {

        // delete the canvas if exists
        if (canvas) {
            renderlayout->removeWidget(canvas);
            delete canvas;
            canvas = NULL;
        }

        // setup the chart
        plot = new GenericChart(NULL,context); //XXX todo: null to avoid crash on close...
        renderlayout->insertWidget(0,plot);
    }

    // set the check state!
    web->setChecked(x);

    // config changed...
    configChanged(0);
    runScript();
}

void
PythonChart::configChanged(qint32)
{
    QColor bgcolor = !ridesummary ? GColor(CTRENDPLOTBACKGROUND) : GColor(CPLOTBACKGROUND);
    setProperty("color", bgcolor);
    if (plot) plot->setBackgroundColor(bgcolor);

    // tinted palette for headings etc
    QPalette palette;
    palette.setBrush(QPalette::Window, QBrush(GColor(CPLOTBACKGROUND)));
    palette.setColor(QPalette::WindowText, GColor(CPLOTMARKER));
    palette.setColor(QPalette::Text, GColor(CPLOTMARKER));
    palette.setColor(QPalette::Base, GCColor::alternateColor(GColor(CPLOTBACKGROUND)));
    setPalette(palette);
    script->setPalette(palette);
    script->setStyleSheet(AbstractView::ourStyleSheet());

    // refresh highlighter
    if (syntax) delete syntax;
    syntax = new PythonSyntax(script->document(), GCColor::isPaletteDark(palette));
}

void
PythonChart::setConsole(bool show)
{
    consoleSaved = show;
    if (showCon) showCon->setChecked(show);
}

void
PythonChart::showConChanged(int state)
{
    if (leftsplitter) leftsplitter->setVisible(state);
}

void
PythonChart::showWebChanged(int state)
{
    setWeb(state);
}

QString
PythonChart::getScript() const
{
    if (python && script) return script->toPlainText();
    else return text;
}
void
PythonChart::setScript(QString string)
{
    if (python && script) {
        script->setText(string);
    }
    text = string;
}

QString
PythonChart::getState() const
{
    //XXX FIXME
    //if (python && splitter)  return QString(splitter->saveState());
    //else return "";
    return "";
}

void
PythonChart::setState(QString)
{
    //XXX FIXME
    //if (python && splitter && b != "") splitter->restoreState(QByteArray(b.toLatin1()));
}

void
PythonChart::runScript()
{
    // don't run until we can be seen!
    if (!isVisible()) return;

    runs->text = script->toPlainText();
    runs->filterBy(myPerspective);
    runs->name = title();
    runs->pages = canvas != NULL;
    runs->run();
}

void
PythonChart::scriptEnded(const ScriptOutput &output)
{
    // output on console
    if (!output.said.isEmpty()) console->putData(GColor(CPLOTMARKER), output.said + "\n\n");

    setUpdatesEnabled(false);
    draw(output);
    if (plot) plot->finaliseChart(); // polish  the chart if needed
    setUpdatesEnabled(true);
}

QString PythonChart::id() const { return runs->id; }

void
PythonChart::give(ScriptContext &to, ScriptOutput &output)
{
    runs->filterBy(myPerspective);
    output.pages = canvas != NULL;
    runs->give(to, &output);
}

void
PythonChart::draw(const ScriptOutput &output)
{
    if (plot) output.drawOn(*plot);
    if (!output.page.isEmpty()) webpage(output.page);
}

// rendering to a web page
void
PythonChart::webpage(QUrl url)
{
    if (canvas) canvas->setUrl(url);

    // the page before this one is not needed any more
    QString file = url.toLocalFile();
    if (file != pagefile) {
        removePage();
        pagefile = file;
    }
}

// Scripts write a new GC_*.html to the temporary folder each time they run, and can't
// delete it as it is loaded after they end. Any other file is the user's, so is kept.
void
PythonChart::removePage()
{
    if (!pagefile.isEmpty()) Utils::removeTempFile(pagefile, "GC_*.html");
    pagefile.clear();
}
