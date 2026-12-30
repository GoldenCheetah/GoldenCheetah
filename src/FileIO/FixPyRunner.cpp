#include <QApplication>
#include <QtConcurrent>

#include "FixPyRunner.h"
#include "PythonEmbed.h"
#include "RideFileCommand.h"
#include "Athlete.h"
#include "RideCache.h"

FixPyRunner::FixPyRunner(Context *context, RideFile *rideFile, RideItem *rideItem, bool useNewThread)
    : context(context), rideFile(rideFile), rideItem(rideItem), useNewThread(useNewThread)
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

    try {

        // replace $$ with script identifier (to avoid shared data)
        line = line.replace("$$", scriptKey);

        // run it
        FixPyRunParams params;
        params.context = context;
        params.rideFile = rideFile;
        params.rideItem = rideItem;
        params.script = QString(line);

        // activities are saved and deleted here, on the GUI thread, once the script has finished,
        // not in a Fix run by GC.postProcess(): that is on the thread of the calling script
        QStringList saveActivities;
        QList<QPointer<RideItem>> deleteActivities;
        params.saveActivities = useNewThread ? &saveActivities : nullptr;
        params.deleteActivities = useNewThread ? &deleteActivities : nullptr;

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

        foreach (QString fileName, saveActivities) {
            QString error;
            context->athlete->rideCache->saveActivity(context->athlete->rideCache->getRide(fileName), error);
        }
        foreach (QPointer<RideItem> item, deleteActivities) {
            if (item) context->athlete->rideCache->removeRide(item->fileName);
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

    // reset cursor
    QApplication::restoreOverrideCursor();

    return result;
}

void FixPyRunner::execScript(FixPyRunParams *params)
{
    QList<RideFile *> editedRideFiles;
    python->canvas = NULL;
    python->chart = NULL;
    ScriptContext scriptContext(params->context, params->rideFile, params->rideItem, false,
                                false, &editedRideFiles);
    scriptContext.saveActivities = params->saveActivities;
    scriptContext.deleteActivities = params->deleteActivities;
    python->runline(scriptContext, params->script);

    // finish up commands on edited rides
    foreach (RideFile *f, editedRideFiles) {
        f->command->endLUW();
    }
}
