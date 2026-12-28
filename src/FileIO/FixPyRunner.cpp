#include <QApplication>
#include <QtConcurrent>

#include "FixPyRunner.h"
#include "PythonEmbed.h"
#include "RideFileCommand.h"
#include "RideCache.h"
#include "Athlete.h"

FixPyRunner::FixPyRunner(Context *context, RideFile *rideFile, RideItem *rideItem, bool useNewThread)
    : context(context), rideFile(rideFile), rideItem(rideItem), useNewThread(useNewThread), rejected(false)
{
}

int FixPyRunner::run(QString source, QString scriptKey, QString &errText)
{
    if (source.isEmpty()) {
        return 1;
    }

    // hourglass .. for long running ones this helps user know its busy
    QApplication::setOverrideCursor(Qt::WaitCursor);

    // set to defaults with gc applied
    python->cancelled = false;

    QString line = source;
    int result = 0;
    rejected = false;

    // activities can be saved or deleted only when we run on the GUI thread, since
    // that is where the requests are done once the script has finished
    ScriptRequests requests;
    bool guiThread = QThread::currentThread() == QApplication::instance()->thread();

    try {

        // replace $$ with script identifier (to avoid shared data)
        line = line.replace("$$", scriptKey);

        // run it
        FixPyRunParams params;
        params.context = context;
        params.rideFile = rideFile;
        params.rideItem = rideItem;
        params.script = QString(line);
        params.requests = guiThread ? &requests : nullptr;

        if (useNewThread) {
            QFutureWatcher<void> watcher;
            QFuture<void> f = QtConcurrent::run(execScript, &params);

            // wait for it to finish -- remember ESC can be pressed to cancel
            watcher.setFuture(f);
            QEventLoop loop;
            connect(&watcher, SIGNAL(finished()), &loop, SLOT(quit()));
            loop.exec();
        } else {
            execScript(&params);
        }

        // output on console
        if (python->messages.count()) {
            errText = python->messages.join("\n");
        }

    } catch(std::exception& ex) {
        errText = QString("\n%1\n%2").arg(QString(ex.what())).arg(python->messages.join(""));
        result = 2;
    } catch(...) {
        errText = QString("\nerror: general exception.\n%1").arg(python->messages.join(""));
        result = 3;
    }

    python->messages.clear();

    // save and delete the activities the script asked for
    rejected = requests.rejected;
    if (guiThread) runRequests(requests);

    // reset cursor
    QApplication::restoreOverrideCursor();

    return result;
}

void FixPyRunner::execScript(FixPyRunParams *params)
{
    QList<RideFile *> editedRideFiles;
    python->canvas = NULL;
    python->chart = NULL;
    python->runline(ScriptContext(params->context, params->rideFile, params->rideItem, false,
                                  false, &editedRideFiles, params->requests), params->script);

    // finish up commands on edited rides
    foreach (RideFile *f, editedRideFiles) {
        f->command->endLUW();
    }
}

void FixPyRunner::runRequests(const ScriptRequests &requests)
{
    if (context == nullptr || context->athlete == nullptr) return;
    RideCache *rideCache = context->athlete->rideCache;

    // the activities may have gone while the script was running
    foreach (RideItem *item, requests.save) {
        if (!rideCache->rides().contains(item)) continue;

        QString error;
        rideCache->saveActivity(item, error);
    }

    foreach (RideItem *item, requests.remove) {
        if (!rideCache->rides().contains(item)) continue;

        rideCache->removeRide(item->fileName);
    }
}
