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

#include "RTool.h"
#include "RChart.h"
#include "RScript.h"
#include "ScriptQueue.h"
#include "ChartHost.h"
#include "RSyntax.h"

#include "Colors.h"
#include "AbstractView.h"
#include "GenericChart.h"
#include "HelpWhatsThis.h"

RConsole::RConsole(Context *context, RChart *parent)
    : ScriptConsole(context, parent, tr("R Console (%1)").arg(rtool->version), "> ", parent->runs->id), parent(parent) {}

bool RConsole::continues() const { return rtool->R->program.count(); }
void RConsole::forget() { rtool->R->program.clear(); }
std::function<void()> RConsole::stopping() { return []() { rtool->cancel(); }; }

void
RConsole::evaluate(const QString &line)
{
    // set the context for the call - used by all the
    // R functions to access the athlete data/model etc
    QPointer<RConsole> self(this);
    ScriptOutput output;
    parent->runs->filterBy(parent->myPerspective);
    parent->runs->setTool(&output);

    QString said, error;
    RScript::evaluate(line, true, said, error);
    RScript::clearTool();
    rtool->resume();

    // R handles events while it works
    if (!self) return;

    if (error != "") putData(QColor(Qt::red), error + "\n");
    putData(error != "" ? QColor(Qt::red) : GColor(CPLOTMARKER), said);
    output.drawOn(*parent->chart);
}

RChart::RChart(Context *context, bool ridesummary) : GcChartWindow(context), context(context), ridesummary(ridesummary)
{
    HelpWhatsThis *helpContents = new HelpWhatsThis(this);
    this->setWhatsThis(helpContents->getWhatsThisText(HelpWhatsThis::Chart_R));

    // settings - just choosing output type
    plotOnChartSetting = new QCheckBox(tr("Use GC charts"), this);
    plotOnChartSetting->setChecked(false);// by default we use R graphics device (legacy charts)
    QWidget *c=new QWidget(this);
    HelpWhatsThis *helpConfig = new HelpWhatsThis(c);
    c->setWhatsThis(helpConfig->getWhatsThisText(HelpWhatsThis::Chart_R));
    QVBoxLayout *cl = new QVBoxLayout(c);
    cl->addWidget(plotOnChartSetting);
    setControls(c);

    QVBoxLayout *mainLayout = new QVBoxLayout;
    mainLayout->setSpacing(0);
    mainLayout->setContentsMargins(2,0,2,2);
    setChartLayout(mainLayout);

    // if we failed to startup embedded R properly
    // then disable the RConsole altogether.
    if (rtool) {

        showCon = new QCheckBox(tr("Show Console"), this);
        showCon->setChecked(true);
        cl->addWidget(showCon);
        cl->addStretch();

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
        setScript("## R script will run on selection.\n"
                  "##\n"
                  "## GC.activity(compare=FALSE)\n"
                  "## GC.metrics(all=FALSE,\n"
                  "##            compare=FALSE)\n"
                  "##\n"
                  "## Get the current ride or metrics\n"
                  "##\n");

        runs = new RScript(context, this);
        runs->charts = plotOnChart();
        connect(runs, &ChartScript::ended, this, &RChart::scriptEnded);

        leftsplitter->addWidget(script);
        console = new RConsole(context, this);
        console->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
        leftsplitter->addWidget(console);

        splitter = new QSplitter(Qt::Horizontal, this);
        splitter->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
        splitter->setHandleWidth(1);
        mainLayout->addWidget(splitter);

        splitter->addWidget(leftsplitter);

        canvas = new RCanvas(context, runs->page, this);
        connect(runs, &RScript::redrawn, canvas, &RCanvas::fitPage);
        canvas->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));

        chart = new GenericChart(this, context);
        chart->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));

        stack = new QStackedWidget(this);
        stack->addWidget(canvas);
        stack->addWidget(chart);
        stack->setCurrentIndex(0);

        splitter->addWidget(stack);

        // make splitter reasonable
        QList<int> sizes;
        sizes << 300 << 500;
        splitter->setSizes(sizes);

        // when a ride or date range is selected, or what is being compared changes
        // we apply BOTH filters, so update when either change
        host()->watch((ridesummary ? ChartHost::Ride | ChartHost::Intervals | ChartHost::CompareIntervals
                                   : ChartHost::Dates | ChartHost::CompareDates | ChartHost::PerspectiveFilter | ChartHost::PerspectiveChanged)
                      | ChartHost::Filters | ChartHost::Theme | ChartHost::Units | ChartHost::Settings);
        connect(host(), SIGNAL(changed(int)), this, SLOT(runScript()));

        // draw the page again at its new size. Until then the old one is scaled to fit
        connect(canvas, &RCanvas::resized, runs, &RScript::fit);

        // reveal controls
        connect(showCon, SIGNAL(stateChanged(int)), this, SLOT(showConChanged(int)));

        // output to graphics device or qt chart
        connect(plotOnChartSetting, SIGNAL(stateChanged(int)), this, SLOT(plotOnChartChanged()));

        // config changes
        connect(host(), SIGNAL(configChanged(qint32)), this, SLOT(configChanged(qint32)));
        configChanged(CONFIG_APPEARANCE);

    } else {

        // not starting
        noR = new QLabel(tr("Warning: R is disabled"), this);
        cl->addWidget(noR);
        cl->addStretch();

        script = NULL;
        splitter = NULL;
        console = NULL;
        canvas = NULL;
        showCon = NULL;
        leftsplitter = NULL;
    }
}

bool
RChart::plotOnChart() const
{
    return plotOnChartSetting->isChecked();
}

void
RChart::setPlotOnChart(bool x)
{
    plotOnChartSetting->setChecked(x);
}

void
RChart::plotOnChartChanged()
{

    runs->charts = plotOnChart();

    // now deal with that by adjusting which is visible.
    if (plotOnChartSetting->isChecked()) stack->setCurrentIndex(1); // generic chart
    else stack->setCurrentIndex(0); // r graphics device
}

void
RChart::configChanged(qint32)
{
    QColor bgcolor = !ridesummary ? GColor(CTRENDPLOTBACKGROUND) : GColor(CPLOTBACKGROUND);
    setProperty("color", bgcolor);
    chart->setBackgroundColor(bgcolor);


    // tinted palette for headings etc
    QPalette palette = this->palette();
    palette.setBrush(QPalette::Window, QBrush(GColor(CPLOTBACKGROUND)));
    palette.setColor(QPalette::WindowText, GColor(CPLOTMARKER));
    palette.setColor(QPalette::Text, GColor(CPLOTMARKER));
    palette.setColor(QPalette::Base, GCColor::alternateColor(GColor(CPLOTBACKGROUND)));
    setPalette(palette);
    script->setPalette(palette);
    script->setStyleSheet(AbstractView::ourStyleSheet());

    // refresh highlighter
    if (syntax) delete syntax;
    syntax = new RSyntax(script->document(), GCColor::isPaletteDark(this->palette()));
}

void
RChart::setConsole(bool show)
{
    consoleSaved = show;
    if (showCon) showCon->setChecked(show);
}

void
RChart::showConChanged(int state)
{
    if (leftsplitter) leftsplitter->setVisible(state);
}

QString
RChart::getScript() const
{
    if (rtool && script) return script->toPlainText();
    else return text;
}
void
RChart::setScript(QString string)
{
    if (rtool && script) {
        script->setText(string);
    }
    text = string;
}

QString
RChart::getState() const
{
    //XXX FIXME
    //if (rtool && splitter)  return QString(splitter->saveState());
    //else return "";
    return "";
}

void
RChart::setState(QString)
{
    //XXX FIXME
    //if (rtool && splitter && b != "") splitter->restoreState(QByteArray(b.toLatin1()));
}


void
RChart::runScript()
{
    // don't run until we can be seen!
    if (!isVisible()) return;

    runs->text = script->toPlainText();
    runs->filterBy(myPerspective);
    runs->name = title();
    runs->charts = plotOnChart();
    runs->run();
}

void
RChart::scriptEnded(const ScriptOutput &output)
{
    // output on console
    if (!output.said.isEmpty()) {
        console->putData(output.failed ? QColor(Qt::red) : GColor(CPLOTMARKER), output.failed ? output.said : "\n" + output.said);
    }

    // finalise the chart (even if not on show)
    setUpdatesEnabled(false);
    output.drawOn(*chart);
    chart->finaliseChart();
    setUpdatesEnabled(true);

    // scale to fit and center on output
    canvas->fitPage();
}
