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

#ifndef GC_PYTHONEMBED_H
#define GC_PYTHONEMBED_H

#include <QWidget>
#include <QString>
#include <QHash>
#include <QMap>
#include <QStringList>
#include <QPointer>
#include <QRecursiveMutex>

#include "RideItem.h"
#include "Specification.h"

class Context;
struct ScriptOutput;

class PythonEmbed;
extern PythonEmbed *python;

// Context for Python Scripts
class ScriptContext {
    public:
        // read-only ctor
        ScriptContext(Context *context, RideItem *item=NULL, const QHash<QString,RideMetric*> *metrics=NULL,
                      Specification spec=Specification(), bool interactiveShell=false)
            : context(context), item(item), rideFile(NULL), metrics(metrics), spec(spec),
              interactiveShell(interactiveShell), readOnly(true), editedRideFiles(NULL) {}

        // read/write ctor
        ScriptContext(Context *context, RideFile *rideFile, RideItem *item, bool interactiveShell,
                      bool readOnly, QList<RideFile *> *editedRideFiles)
            : context(context), item(item), rideFile(rideFile), metrics(NULL), spec(),
              interactiveShell(interactiveShell), readOnly(readOnly), editedRideFiles(editedRideFiles) {}

        // default ctor
        ScriptContext() : context(NULL), item(NULL), rideFile(NULL), metrics(NULL), spec(),
            interactiveShell(false), readOnly(true), editedRideFiles(NULL) {}

        Context *context;
        RideItem *item;
        RideFile *rideFile;
        const QHash<QString,RideMetric*> *metrics;
        Specification spec;
        bool interactiveShell;

        bool readOnly;
        QList<RideFile *> *editedRideFiles;

        // file names of the activities a Python Fix asked to save,
        // NULL where that is not possible
        QStringList *saveActivities = NULL;
        // the activities it asked to delete, not by name since a save can rename the file
        QList<QPointer<RideItem>> *deleteActivities = NULL;

        // where the script of a chart draws, NULL for any other
        ScriptOutput *output = NULL;
        // the activities that are left by the filters of the page, and of the tile
        FilterSet only;

        // where GC.result() goes, NULL when nothing asks for it
        double *result = NULL;
        // the script of a chart that this runs inside, as a formula does when a script asks for a filter with python() in it
        const ScriptOutput *within = NULL;
};

// a plain C++ class, no QObject stuff
class PythonEmbed {

    public:
    
    PythonEmbed(const bool verbose=false, const bool interactive=false);
    ~PythonEmbed();

    static QString buildVersion(); // Python version used at build time
    // find installed binary and check version and module path
    static bool pythonInstalled(QString &pybin, QString &pypath, QString PYTHONHOME=QString(""));
    QString pybin, pypath;

    // catch and clear output - we use void* because we cannot
    // include the python headers here as they redefine the slots
    // mechanism that QT needs in header files. As a result they
    // are cast to PyObject* the CPP source code (which are in turn
    // typedefs so we can't even declare the class type here).
    void *catcher;

    // Run a script, or a line from a console, and return what it said. Those on other threads take turns with
    // it, by the GIL, so what is kept for a run is kept by its thread. A script may run another on its own thread
    QString runline(ScriptContext, QString);

    // run python() in a formula, and return its result. Only one at a time, as they share their variables
    double formula(ScriptContext, QString);

    // where the chart script that is running draws, for a thread that it has started. Only with the GIL
    ScriptOutput *chart() const { return running.isEmpty() ? NULL : running.constBegin().key(); }

    // stop the script that draws there, whether it runs or has yet to
    void cancel(ScriptOutput *output);

    // context for caller - can be called in a thread
    QMap<long, ScriptContext> contexts;

    // the program being constructed/parsed
    QStringList program;

    QString name;
    QString version;

    bool verbose;
    bool interactive;

    bool loaded;

    private:

    QHash<ScriptOutput*, long> running; // and the thread that it is on. Only with the GIL
    QRecursiveMutex formulas;           // see formula()
};

// embed debugging via 'printd' and enable via PYTHON_DEBUG
#ifndef PYTHON_DEBUG
#define PYTHON_DEBUG false
#endif

#include <QDebug>
#include <stdio.h>

#ifdef Q_CC_MSVC
#define printd(fmt, ...) do {                                                \
    if (PYTHON_DEBUG) {                                 \
        qDebug() << "PythonEmbed:" << QString::asprintf("[%s:%d %s] " fmt, __FILE__, __LINE__, __FUNCTION__, __VA_ARGS__); \
        fprintf(stderr, "[%s:%d %s] " fmt, __FILE__, __LINE__, __FUNCTION__, __VA_ARGS__); \
        fflush(stderr);                                       \
    }                                                         \
} while(0)
#else
#define printd(fmt, args...)                                            \
    do {                                                                \
        if (PYTHON_DEBUG) {                                       \
            qDebug() << "PythonEmbed:" << QString::asprintf("[%s:%d %s] " fmt, __FILE__, __LINE__, __FUNCTION__, ##args); \
            fprintf(stderr, "[%s:%d %s] " fmt, __FILE__, __LINE__, __FUNCTION__, ##args); \
            fflush(stderr);                                             \
        }                                                               \
    } while(0)
#endif
#endif
