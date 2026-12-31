// SPDX-License-Identifier: GPL-2.0-or-later
#include "RScript.h"
#include "RCanvas.h"
#include "RTool.h"
#include "ScriptQueue.h"

RScript::RScript(Context *context, QObject *parent) : ChartScript(context, parent), page(new RPage(this))
{
    resizing.setSingleShot(true);
    resizing.setInterval(200);
    connect(&resizing, &QTimer::timeout, this, &RScript::redraw);
}

RScript::~RScript()
{
    // R goes on until it notices that it was stopped, and must not draw here
    if (rtool->page == page) rtool->page = NULL;

    // recordings hold the data that was plotted. Do not interrupt a script that is still running
    if (recorded && !rtool->context) {
        rtool->resume();
        rtool->R->parseEvalNT(QString("rm(\"%1\", envir=globalenv())\n").arg(recording()));
    }
}

void
RScript::setTool(ScriptOutput *output)
{
    // a stop was for what ran before
    rtool->resume();

    // R starts before the theme is loaded, and it may have changed since
    rtool->configChanged();

    rtool->context = context;
    rtool->page = page;
    rtool->only = only;
    rtool->output = output;

    // the page fills the room there is, unless the script calls GC.page()
    rtool->width = rtool->height = 0;
}

void
RScript::clearTool()
{
    rtool->context = NULL;
    rtool->page = NULL;
    rtool->only = FilterSet();
    rtool->output = NULL;
}

bool
RScript::evaluate(const QString &text, bool shows, QString &said, QString &error)
{
    try {
        SEXP value = NULL;
        const bool failed = rtool->R->parseEval(text, value);
        if (failed && !shows) error = QString("Error evaluating: %1").arg(text); // R has said so in a console

        // if this isn't an assignment then print the result
        // bit hacky, there must be a better way!
        if (!failed && shows && value && !Rf_isNull(value) && !text.contains("<-") && !text.contains("print")) Rf_PrintValue(value);

    } catch(std::exception& ex) {
        error = ex.what();
    } catch(...) {
        error = "error: general exception.";
    }
    said = rtool->messages.join("");
    rtool->messages.clear();
    return error.isEmpty();
}

void
RScript::execute(const QString &program, Output output, std::function<void()> done)
{
    QPointer<RScript> self(this);
    setTool(output.get());
    page->begin();

    // set to defaults with gc applied
    rtool->R->parseEvalQNT("par(par.gc)\n");

    QString said, error;
    output->failed = !evaluate(program, false, said, error);
    output->said = output->failed ? "\n" + error + "\n" + said : said;

    // if the program expects more we clear it, otherwise
    // weird things can happen!
    rtool->R->program.clear();

    // stopping it was for the script only, and not for what comes next
    rtool->resume();

    if (self) {
        page->end(!output->failed);
        fixedPage = rtool->width || rtool->height;

        // keep what was drawn, in case it has to be drawn at another size
        recorded = false;
        if (!charts && page->isDrawn()) {
            rtool->R->parseEvalNT(QString("assign(\"%1\", try(recordPlot(), silent=TRUE), envir=globalenv())\n").arg(recording()));
            rtool->messages.clear();
            rtool->R->program.clear();
            if (self) recorded = true;
        }
    }

    clearTool();
    if (self) fit(); // the room may have changed meanwhile
    done();
}

std::function<void()>
RScript::stopping(Output output)
{
    return [output]() { output->stopped = true; rtool->cancel(); };
}

bool RScript::isDrawn() const { return page->isDrawn(); }

void
RScript::paint(QPainter *painter, const QRectF &where)
{
    if (page->isDrawn()) page->render(painter, where, page->sceneRect(), Qt::KeepAspectRatio);
}

void
RScript::setRoom(const QSizeF &size)
{
    page->setArea(size);
    fit();
}

void
RScript::fit()
{
    if (!charts && !fixedPage && page->isStale()) resizing.start();
    else resizing.stop();
}

void
RScript::redraw()
{
    // It has another size by now, or is to be drawn anyway, or can't be seen and is drawn when it is
    if (charts || fixedPage || !page->isStale() || ScriptQueue::charts().isWaiting(this) || (wanted && !wanted())) return;

    // it is asked for again when that has ended
    if (ScriptQueue::charts().isRunning(this)) return;

    // R lays the page out again from what it recorded, without the script
    ScriptQueue::charts().add(this, { [this](std::function<void()> over) {
        QPointer<RScript> self(this);
        if (recorded) {
            setTool(NULL);
            rtool->R->parseEvalNT(QString("try(replayPlot(%1), silent=TRUE)\n").arg(recording()));
            rtool->messages.clear();
            rtool->R->program.clear();
            clearTool();
            if (self) emit redrawn();
        }

        // there was no recording, or R could not use it
        if (self && page->isStale() && !ScriptQueue::charts().isWaiting(this)) run();
        rtool->resume();
        over();
    }, []() { rtool->cancel(); }, context, name });
}
