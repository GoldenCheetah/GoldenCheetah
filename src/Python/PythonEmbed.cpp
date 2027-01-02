/*
 * Copyright (c) 2017 Mark Liversedge (liversedge@gmail.com)
 *
 * Additionally, for the original source used as a basis for this (RInside.cpp)
 * Released under the same GNU public license.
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

#include "PythonEmbed.h"
#include "ChartScript.h"
#include "Utils.h"
#include "Settings.h"
#include <stdexcept>

#include <QtGlobal>
#include <QMessageBox>
#include <QProcess>

#ifdef slots // clashes with python headers
#undef slots
#endif
#include <Python.h>

// we only really support Python 3, so lets only work on that basis
#if PY_MAJOR_VERSION >= 3
#define PYTHON3_VERSION PY_MINOR_VERSION
#endif

// global instance of embedded python
PythonEmbed *python;
PyThreadState *mainThreadState;

// SIP module with GoldenCheetah Bindings
extern "C" {
extern PyObject *PyInit_goldencheetah(void);
};

QString
PythonEmbed::buildVersion()
{
    return QString("%1.%2.%3").arg(PY_MAJOR_VERSION).arg(PY_MINOR_VERSION).arg(PY_MICRO_VERSION);
}

PythonEmbed::~PythonEmbed()
{
}

bool PythonEmbed::pythonInstalled(QString &pybin, QString &pypath, QString PYTHONHOME)
{
    QStringList names; names << QString("python3.%1").arg(PYTHON3_VERSION) << QString("bin/python3.%1").arg(PYTHON3_VERSION) << "python3" << "bin/python3" << "python" << "bin/python";
    QString pythonbinary;
    if (PYTHONHOME=="") {

        // where to check
        QString path = QProcessEnvironment::systemEnvironment().value("PATH", "");
        printd("PATH=%s\n", path.toStdString().c_str());

        // what we found
        QStringList installnames;

        // lets search
        foreach(QString name, names) {
            installnames = Utils::searchPath(path, name, true);
            if (installnames.count() >0) break;
        }

        printd("Binary found:%d\n", (int)installnames.count());
        // if we failed, its not installed
        if (installnames.count()==0) return false;

        // lets just use the first one we found
        pythonbinary = installnames[0];
        pybin=pythonbinary;

    } else {

        // look for python3 or python in PYTHONHOME
#ifdef WIN32
        QString ext= QString(".exe");
#else
        QString ext= QString("");
#endif
        foreach(QString name, names) {
            QString filename = PYTHONHOME + QDir::separator() + name + ext;
            if (QFileInfo(filename).exists() && QFileInfo(filename).isExecutable()) {
                pythonbinary=filename;
                pybin=pythonbinary;
                printd("Binary found\n");
                break;
            }
        }
        // not found give up straight away
        if (pythonbinary == "") return false;
    }

#ifdef WIN32
        // ugh. QProcess doesn't like spaces or backslashes. POC.
        pythonbinary=pythonbinary.replace("\\", "/");
        pythonbinary="\"" + pythonbinary + "\"";
#endif

    // get the version and path via an interaction
    printd("Running: %s\n", pythonbinary.toStdString().c_str());
    QProcess py;
    py.setProgram(pythonbinary);

    // set the arguments
    QStringList args;
    args << "-c";
    args << QString("import sys\n"
                    "print('ZZ',sys.version_info.major,'ZZ')\n"
                    "print('ZZ',sys.version_info.minor,'ZZ')\n"
                    "print('ZZ', '%1'.join(sys.path), 'ZZ')\n"
                    "quit()\n").arg(PATHSEP);
    py.setArguments(args);
    py.setProcessChannelMode(QProcess::ForwardedErrorChannel);

    // If checking a specific PYTHONHOME (e.g. bundled), ensure the process uses it
    // and doesn't get confused by local user environment variables.
    if (!PYTHONHOME.isEmpty()) {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert("PYTHONHOME", PYTHONHOME);
        env.remove("PYTHONPATH"); // Ensure isolation from user's python libs
        py.setProcessEnvironment(env);
    }

    py.start();

    // failed to start python
    if (py.waitForStarted(500) == false) {
        fprintf(stderr, "Failed to start: %s\n", pythonbinary.toStdString().c_str());
        py.terminate();
        return false;
    }

    // wait for output, should be rapid
    if (py.waitForReadyRead(4000)==false) {
        fprintf(stderr, "Didn't get output: %s\n", pythonbinary.toStdString().c_str());
        py.terminate();
        return false;
    }

    // get output
    QString output = py.readAll();

    // close if it didn't already
    if (py.waitForFinished(500)==false) {
        fprintf(stderr, "forced terminate of %s\n", pythonbinary.toStdString().c_str());
        py.terminate();
    }

    // scan output
    QRegExp contents("^ZZ(.*)ZZ.*ZZ(.*)ZZ.*ZZ(.*)ZZ.*$");
    printd("Output: %s\n", output.toStdString().c_str());
    if (contents.exactMatch(output)) {
        QString vmajor=contents.cap(1);
        QString vminor=contents.cap(2);
        QString path=contents.cap(3);

        // check its Python 3 matching the version used for build
        if (vmajor.toInt() != 3 || vminor.toInt() != PYTHON3_VERSION) {
            fprintf(stderr, "Python version mismatch: GoldenCheetah was built with Python 3.%d, but found Python %d.%d at %s\n",
                    PYTHON3_VERSION, vmajor.toInt(), vminor.toInt(), pythonbinary.toStdString().c_str());
            return false;
        }

        // now get python path
#ifdef WIN32
        pypath = path.replace("\\", "/");
#else
        pypath = path;
#endif
        printd("Python path: %s\n", pypath.toStdString().c_str());
        return true;

    } else {

        // didn't understand !
        printd("Python output doesn't parse: %s\n", output.toStdString().c_str());
    }

    // by default we return false (pessimistic)
    return false;
}

PythonEmbed::PythonEmbed(const bool verbose, const bool interactive) : verbose(verbose), interactive(interactive)
{
    loaded = false;
    name = QString("GoldenCheetah");

    // register metatypes used to pass between threads
    qRegisterMetaType<QVector<double> >();
    qRegisterMetaType<QStringList>();


    // Deployed Python location
    QString deployedPython = QCoreApplication::applicationDirPath();
#if defined(Q_OS_MACOS)
    deployedPython += "/../Frameworks/Python.framework/Versions/Current";
#elif defined(Q_OS_LINUX)
    deployedPython += QString("/opt/python3.%1").arg(PYTHON3_VERSION);
#endif

    // config, deployed or environment variable
    QString PYTHONHOME = appsettings->value(NULL, GC_PYTHON_HOME, "").toString().trimmed();
    if (PYTHONHOME == "") {
        if (pythonInstalled(pybin, pypath, deployedPython)) {
            PYTHONHOME = deployedPython;
            qputenv("PYTHONHOME",PYTHONHOME.toUtf8());
        } else {
            PYTHONHOME = QProcessEnvironment::systemEnvironment().value("PYTHONHOME", "");
        }
    } else {
        qputenv("PYTHONHOME",PYTHONHOME.toUtf8());
    }
    if (PYTHONHOME !="") printd("PYTHONHOME setting used: %s\n", PYTHONHOME.toStdString().c_str());

    // is python3 installed?
    if (pythonInstalled(pybin, pypath, PYTHONHOME)) {

        printd("Python is installed: %s\n", pybin.toStdString().c_str());

        // tell python our program name - pretend to be the usual interpreter
        printd("Py_SetProgramName: %s\n", pybin.toStdString().c_str()); // not wide char string as printd uses printf not wprintf
        Py_SetProgramName((wchar_t*) pybin.toStdWString().c_str());

        // our own module
        printd("PyImport_AppendInittab: goldencheetah\n");
        PyImport_AppendInittab("goldencheetah", PyInit_goldencheetah);

        // need to load the interpreter etc
        printd("PyInitializeEx(0)\n");
        Py_InitializeEx(0);

        // set path - allocate storage for it...
        //printd("set path=%s\n", pypath.toStdString().c_str());
        //wchar_t *here = new wchar_t(pypath.length()+1);
        //pypath.toWCharArray(here);
        //here[pypath.length()]=0;
        //PySys_SetPath(here);

        // set the module path in the same way the interpreter would
        printd("PyImportModule('sys')\n");
        PyObject *sys = PyImport_ImportModule("sys");

        // did module import fail (python not installed properly?)
        if (sys != NULL)  {

            printd("Add '.' to Path\n");
            PyObject *path = PyObject_GetAttrString(sys, "path");
            PyList_Append(path, PyUnicode_FromString("."));

            // get version
            printd("Py_GetVersion()\n");
            version = QString(Py_GetVersion());
            version.replace("\n", " ");

            fprintf(stderr, "Python loaded [%s]\n", version.toStdString().c_str()); fflush(stderr);

            // our base code - traps stdout and loads goldencheetan module
            // mapping all the bindings to a GC object.
            std::string stdOutErr = ("import sys\n"
                                     "class CatchOutErr:\n"
                                     "    # what each thread has said, as scripts take turns. A thread that a script starts speaks for that\n"
                                     "    from _thread import get_ident as thread\n"
                                     "    def __init__(self):\n"
                                     "        self.said = {}\n"
                                     "        self.script = None\n"
                                     "    def begin(self, who, script):\n"
                                     "        before = self.said.get(who)\n"
                                     "        self.said[who] = ''\n"
                                     "        if script: self.script = who\n"
                                     "        return before\n"
                                     "    def end(self, who, before):\n"
                                     "        text = self.said.pop(who, '')\n"
                                     "        if before is not None: self.said[who] = before\n"
                                     "        return text\n"
                                     "    def write(self, txt):\n"
                                     "        who = self.thread()\n"
                                     "        if who not in self.said: who = self.script\n"
                                     "        if who in self.said: self.said[who] += txt\n"
                                     "    def flush(self):\n"
                                     "        pass\n"
                                     "catchOutErr = CatchOutErr()\n"
                                     "sys.stdout = catchOutErr\n"
                                     "sys.stderr = catchOutErr\n"
                                     "import goldencheetah\n"
                                     "GC=goldencheetah.Bindings()\n");

            printd("Install stdio catcher\n");
            PyRun_SimpleString(stdOutErr.c_str()); //invoke code to redirect

 #ifdef Q_OS_LINUX
            // ensure site-packages is in path when using deployed Python on Linux
            if (PYTHONHOME == deployedPython) {
                std::string ensureSitePackages = ("import sys\n"
                                                  "import os\n"
                                                  "sys.setdlopenflags(os.RTLD_NOW | os.RTLD_DEEPBIND)\n"
                                                  "sys.path.append(sys.prefix+'/lib/python3.'+str(sys.version_info.minor)+'/site-packages')\n");
                PyRun_SimpleString(ensureSitePackages.c_str()); //invoke code
            }
 #endif

            // now load the library
            printd("Load library.py\n");
            QFile lib(":python/library.py");
            if (lib.open(QFile::ReadOnly)) {
                QString libstring=lib.readAll();
                lib.close();
                PyRun_SimpleString(libstring.toLatin1().constData());
            }


            // setup trapping of output
            printd("Get catcher refs\n");
            PyObject *pModule = PyImport_AddModule("__main__"); //create main module
            catcher = static_cast<void*>(PyObject_GetAttrString(pModule,"catchOutErr"));
            PyErr_Print(); //make python print any errors
            PyErr_Clear(); //and clear them !

            // prepare for threaded processing
            printd("PyEval_InitThreads\n");
            PyEval_InitThreads();
            mainThreadState = PyEval_SaveThread();
            loaded = true;

            printd("Embedding completes\n");
            return;
        } // sys != NULL
    } // pythonInstalled == true

    // if we get here loading failed
    fprintf(stderr, "Python embedding failed. GoldenCheetah requires Python 3.%d installed and in PATH.\n", PYTHON3_VERSION);
    // Notify user of the problem (they can disable Python in preferences if they don't want to see this)
    // Note: We don't permanently disable Python here - the user might fix the issue (install Python,
    // fix PYTHONHOME, etc.) and we should try again on next startup.
    QMessageBox msg(QMessageBox::Warning, QObject::tr("Python not available"),
                    QObject::tr("GoldenCheetah was built with Python 3.%1 but could not initialize Python.\n\n"
                                "Please ensure Python 3.%1 is installed and in your PATH.\n"
                                "You can disable Python in Options > General if you don't need it.").arg(PYTHON3_VERSION));
    msg.exec();
    loaded=false;
    return;
}

// run on called thread
QString PythonEmbed::runline(ScriptContext scriptContext, QString line)
{
    PyGILState_STATE gstate;
    gstate = PyGILState_Ensure();

    // Get current thread ID via Python thread functions
    PyObject* thread = PyImport_ImportModule("_thread");
    PyObject* get_ident = PyObject_GetAttrString(thread, "get_ident");
    PyObject* ident = PyObject_CallObject(get_ident, 0);
    Py_DECREF(get_ident);
    const long us = PyLong_AsLong(ident);

    // when a script runs this one, put back what is its own afterwards: its context, and what it has said so far
    const bool nested = contexts.contains(us);
    const ScriptContext outer = contexts.value(us);
    if (nested) scriptContext.within = outer.output ? outer.output : outer.within;
    const auto stopped = [&]() { return (scriptContext.output && scriptContext.output->stopped) || (scriptContext.within && scriptContext.within->stopped); };

    PyObject *whole = scriptContext.output || scriptContext.interactiveShell ? Py_True : Py_False;
    PyObject *said = PyObject_CallMethod(static_cast<PyObject*>(catcher), "begin", "OO", ident, whole);

    // add to the thread/context map
    contexts.insert(us, scriptContext);
    if (scriptContext.output) running.insert(scriptContext.output, us);

    // run and generate errors etc, unless it was stopped before it got here
    if (!stopped()) {
        if (scriptContext.interactiveShell) {
            PyObject *m, *d, *v;
            m = PyImport_AddModule("__main__");
            d = PyModule_GetDict(m);
            v = PyRun_StringFlags(line.toStdString().c_str(), Py_single_input, d, d, 0);
            if (v) Py_DECREF(v);
        } else {
            const int failed = PyRun_SimpleString(line.toStdString().c_str());
            if (scriptContext.output) scriptContext.output->failed = failed;
        }
    }
    PyErr_Print();
    PyErr_Clear(); //and clear them !

    // from here on it is too late to stop it, even if it was about to
    PyThreadState_SetAsyncExc(us, NULL);
    if (scriptContext.output) running.remove(scriptContext.output);
    if (nested) contexts.insert(us, outer);
    else contexts.remove(us);

    // capture what went to stdout and stderr
    QString messages;
    PyObject *value = said ? PyObject_CallMethod(static_cast<PyObject*>(catcher), "end", "OO", ident, said) : NULL;
    if (value) {
        // allocated as unicodeA
        Py_ssize_t size;
        wchar_t *string = PyUnicode_AsWideCharString(value, &size);
        if (string) {
            if (size) messages = QString::fromWCharArray(string);
            PyMem_Free(string);
        }
        Py_DECREF(value);
    }
    Py_XDECREF(said);
    Py_DECREF(ident);
    PyErr_Clear();

    // the stop was for the script that this ran inside, and ended only this
    if (nested && stopped()) PyThreadState_SetAsyncExc(us, PyExc_KeyboardInterrupt);

    PyGILState_Release(gstate);
    return messages;
}

double
PythonEmbed::formula(ScriptContext scriptContext, QString line)
{
    // Nothing waits for this lock with the GIL, or it and whoever has the one and wants the other would wait
    // for ever. A chart script has the GIL when it asks for something with python() in it
    PyThreadState *state = PyGILState_Check() ? PyEval_SaveThread() : NULL;
    QMutexLocker locker(&formulas);
    if (state) PyEval_RestoreThread(state);

    double result = 0;
    scriptContext.result = &result;
    runline(scriptContext, line);
    return result;
}

void
PythonEmbed::cancel(ScriptOutput *which)
{
    which->stopped = true;

    PyGILState_STATE gstate;
    gstate = PyGILState_Ensure();

    // raise an exception to cancel the execution
    if (running.contains(which)) PyThreadState_SetAsyncExc(running.value(which), PyExc_KeyboardInterrupt);

    PyGILState_Release(gstate);
}
