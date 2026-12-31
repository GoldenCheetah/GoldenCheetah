// SPDX-License-Identifier: GPL-2.0-or-later
#include "ScriptOverviewItem.h"
#include "ChartScript.h"
#include "Colors.h"
#include "GenericChart.h"
#include "ScriptQueue.h"

#ifdef GC_WANT_PYTHON
#include "PythonEmbed.h"
#include "PythonScript.h"
#include "PythonSyntax.h"
#endif
#ifdef GC_WANT_R
#include "RScript.h"
#include "RSyntax.h"
#include "RTool.h"
#endif

// text on a tile is larger than in a window, as the page is made smaller to fit
static const double gl_scale = 2.5;

// a new one, until it is given a script
static const char *gl_blank = "##\n## Runs when something is selected, and draws\n## with GC.setChart() and GC.addCurve()\n##\n";

static ChartScript *
runner(int type, Context *context, QObject *parent)
{
    Q_UNUSED(context)
    Q_UNUSED(parent)
#ifdef GC_WANT_PYTHON
    if (type == OverviewItemType::PYTHONCHART && python) return new PythonScript(context, parent);
#endif
#ifdef GC_WANT_R
    if (type == OverviewItemType::RCHART && rtool) return new RScript(context, parent);
#endif
    Q_UNUSED(type)
    return NULL;
}

ScriptOverviewItem::ScriptOverviewItem(ChartSpace *parent, QString name, OverviewItemType type, QString script, bool charts) :
    ChartSpaceItem(parent, name), text(script), withCharts(charts)
{
    this->type = type;

    this->charts = new ChartEngine::ChartGroup(this);
    chart = new GenericChart(NULL, parent->context);
    chart->hide();
    chart->setTile(this->charts, [this]() { return inSight(); }, gl_scale);

    runs = runner(type, parent->context, this);
    if (runs) {
        runs->waits = false; // the rest of the page can be used meanwhile
        runs->wanted = [this]() { return inSight(); };
        connect(runs, &ChartScript::missed, this, [this]() { late = true; patience.stop(); });
        connect(runs, &ChartScript::ended, this, &ScriptOverviewItem::ended);
        connect(runs, &ChartScript::redrawn, this, [this]() { update(); });
    } else said = unavailable();

    // what there was is of something else by now, and it may be a while
    patience.setSingleShot(true);
    patience.setInterval(3000);
    connect(&patience, &QTimer::timeout, this, [this]() {
        const ScriptQueue &queue = ScriptQueue::charts();
        if (!queue.isWaiting(runs)) say(tr("Running"));
        else if (queue.running().isEmpty()) say(tr("Waiting for another script"));
        else say(tr("Waiting for %1").arg(queue.running()));
        patience.start(); // it may be its turn by then
    });

    // in Trends and Plan the page says so for all tiles
    if (parent->scope & OverviewScope::ANALYSIS) {
        connect(parent->context, &Context::rideChanged, this, [this]() { ask(); });
        connect(parent->context, &Context::intervalSelected, this, [this]() { ask(); });
        connect(parent->context, &Context::filterChanged, this, [this]() { ask(); });
        connect(parent->context, &Context::homeFilterChanged, this, [this]() { ask(); });
    }

    settings = new OverviewItemConfig(this);
    settings->hide();
}

ScriptOverviewItem::~ScriptOverviewItem()
{
    delete runs;
    delete chart;
    delete settings;
}

ChartSpaceItem *
ScriptOverviewItem::createPython(ChartSpace *parent)
{
    return new ScriptOverviewItem(parent, tr("Python Chart"), OverviewItemType::PYTHONCHART, gl_blank, true);
}

ChartSpaceItem *
ScriptOverviewItem::createR(ChartSpace *parent)
{
    return new ScriptOverviewItem(parent, tr("R Chart"), OverviewItemType::RCHART, gl_blank, true);
}

QString
ScriptOverviewItem::unavailable() const
{
    if (runs) return QString();
    return type == OverviewItemType::PYTHONCHART ? tr("Python is not available. The script is kept, and runs once it is.")
                                                 : tr("R is not available. The script is kept, and runs once it is.");
}

void
ScriptOverviewItem::highlight(QTextDocument *script) const
{
    Q_UNUSED(script)
#ifdef GC_WANT_PYTHON
    if (type == OverviewItemType::PYTHONCHART) new PythonSyntax(script, GCColor::isPaletteDark(QPalette()));
#endif
#ifdef GC_WANT_R
    if (type == OverviewItemType::RCHART) new RSyntax(script, GCColor::isPaletteDark(QPalette()));
#endif
}

void
ScriptOverviewItem::ask()
{
    if (!runs) return;
    late = !inSight();
    if (late) return;

    runs->text = text;
    runs->name = name;
    runs->charts = !showsPage();
    runs->only = parent->filters(this, parent->context, FilterSet());
    if (text.trimmed().isEmpty()) {
        patience.stop();
        runs->drop();
        say(tr("There is no script"));
        return;
    }
    runs->run();
    patience.start();
}

void
ScriptOverviewItem::say(const QString &what)
{
    said = what;
    chart->initialiseChart("", GC_CHART_LINE, false, ChartEngine::ChartSpec::Nowhere, false, Qt::Vertical); // nothing
    chart->finaliseChart();
    chartsShown = false;
    update();
}

void
ScriptOverviewItem::ended(const ScriptOutput &output)
{
    patience.stop();
    const bool drawn = showsPage() ? runs->isDrawn() : !output.drawn.empty();
    QColor background = color();
    chart->setBackgroundColor(RGBColor(background));
    fade();

    // in place of a chart, not beside one, as scripts often print what they do
    if (drawn && !output.failed && !output.stopped) {
        said.clear();
        if (!showsPage()) {
            output.drawOn(*chart);
            chart->finaliseChart();
        }
        chartsShown = !showsPage();
        update();
        return;
    }
    if (output.stopped) say(tr("Stopped"));
    else if (!output.said.trimmed().isEmpty()) say(output.said.trimmed());
    else if (!showsPage() && runs->isDrawn()) say(tr("The script draws with R's own graphics. Turn off Use GC charts in the settings to see them."));
    else say(tr("The script has drawn nothing"));
}

void
ScriptOverviewItem::itemGeometryChanged()
{
    chartsAt = inside();
    chart->setTileSize(chartsAt.size());
    if (runs) runs->setRoom(chartsAt.size() / gl_scale);
}

void
ScriptOverviewItem::itemPaint(QPainter *painter)
{
    if (!said.isEmpty()) paintMessage(painter, said);
    else if (showsPage()) runs->paint(painter, inside());
}
