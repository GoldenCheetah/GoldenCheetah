// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartScript.h"
#include "Perspective.h"
#include "ScriptQueue.h"
#include "Utils.h"

#include <QApplication>

static int scripts = 0;

ChartScript::ChartScript(Context *context, QObject *parent) : QObject(parent), id(QString("gc%1").arg(scripts++)), context(context) {}

ChartScript::~ChartScript()
{
    ScriptQueue::charts().remove(this);
    busy(false);
}

void
ChartScript::busy(bool on)
{
    if (on == hourglass) return;
    hourglass = on;
    if (on) QApplication::setOverrideCursor(Qt::WaitCursor);
    else QApplication::restoreOverrideCursor();
}

void
ChartScript::run()
{
    if (text.isEmpty()) return;

    Output output = std::make_shared<ScriptOutput>();
    const int which = ++asked;
    ScriptQueue::charts().add(this, { [this, output, which](std::function<void()> over) {

        // the queue only starts it if this is still here
        if (wanted && !wanted()) {
            emit missed();
            over();
            return;
        }
        output->pages = pages;
        if (waits) busy(true);

        QPointer<ChartScript> self(this);
        execute(QString(text).replace("$$", id), output, [self, output, over, which]() {
            if (self) self->busy(false);
            if (self && self->asked == which) emit self->ended(*output);
            else if (!output->page.isEmpty()) Utils::removeTempFile(output->page.toLocalFile(), "GC_*.html"); // nothing shows it
            over();
        });
    }, stopping(output), context, name });
}

void
ChartScript::drop()
{
    asked++;
    ScriptQueue::charts().remove(this);
}

void
ChartScript::filterBy(Perspective *page)
{
    only = FilterSet();
    if (page && page->isFiltered()) only.addFilter(true, page->filterlist(DateRange()));
}

void
ChartScript::type(QObject *console, Context *context, std::function<void()> line, std::function<void()> stop)
{
    ScriptQueue::charts().add(console, { [line](std::function<void()> over) { line(); over(); }, stop, context, tr("Console") });
}
