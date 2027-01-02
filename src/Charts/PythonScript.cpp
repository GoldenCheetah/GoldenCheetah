// SPDX-License-Identifier: GPL-2.0-or-later
#include "PythonScript.h"
#include "PythonEmbed.h"

#include <QFutureWatcher>
#include <QtConcurrent>

void
PythonScript::give(ScriptContext &to, ScriptOutput *output) const
{
    to.output = output;
    to.only = only;
}

void
PythonScript::execute(const QString &program, Output output, std::function<void()> done)
{
    ScriptContext given(context);
    give(given, output.get());

    // not a child of this, which may go before the script has ended
    QFutureWatcher<void> *watcher = new QFutureWatcher<void>();
    connect(watcher, &QFutureWatcher<void>::finished, watcher, [watcher, done]() {
        watcher->deleteLater();
        done();
    });
    watcher->setFuture(QtConcurrent::run([given, program, output]() { output->said = python->runline(given, program); }));
}

std::function<void()>
PythonScript::stopping(Output output)
{
    return [output]() { python->cancel(output.get()); };
}
