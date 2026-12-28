#ifndef FIXPYRUNNER_H
#define FIXPYRUNNER_H

#include <QObject>
#include <QString>

#include "FixPyScript.h"
#include "Context.h"

class ScriptRequests;

struct FixPyRunParams
{
    Context *context;
    RideFile *rideFile;
    RideItem *rideItem;
    QString script;
    ScriptRequests *requests;
};

class FixPyRunner : public QObject
{
    Q_OBJECT

public:
    FixPyRunner(Context *context = nullptr, RideFile *rideFile = nullptr, RideItem *rideItem = nullptr, bool useNewThread = true);

    int run(QString source, QString scriptKey, QString &errText);
    static void execScript(FixPyRunParams *params);

    // the script rejected the activity being imported (GC.deleteActivity)
    bool isRejected() const { return rejected; }

private:
    void runRequests(const ScriptRequests &requests);

    Context *context;
    RideFile *rideFile;
    RideItem *rideItem;
    bool useNewThread;
    bool rejected;
};

#endif // FIXPYRUNNER_H
