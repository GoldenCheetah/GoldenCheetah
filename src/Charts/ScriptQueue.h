// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_ScriptQueue_h
#define _GC_ScriptQueue_h 1

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>

// Runs scripts one at a time, in the order they were asked for. There is one Python and one R in the
// program, with one set of variables each, so a script that starts before another has ended breaks it.
//
// None starts before the program is back in its event loop, so whatever asked for it has returned. All
// of this is used from the GUI thread
class ScriptQueue : public QObject
{
    Q_OBJECT

    public:

        struct Job {
            std::function<void(std::function<void()> ended)> start; // calls ended when it has, before it returns or later
            std::function<void()> stop;     // asks it to end early. It still has to call ended
            const void *of = NULL;          // what it uses that has to be there until it has ended, see release()
            QString name;                   // to say what runs
        };

        explicit ScriptQueue(QObject *parent = NULL) : QObject(parent) {}

        // the one for all charts
        static ScriptQueue &charts();

        // An owner has one job: another takes the place of one that waits, and stops one that runs.
        // Nothing is started for an owner that is gone
        void add(QObject *owner, Job job);
        void remove(QObject *owner);

        bool isIdle() const { return !busy && waiting.isEmpty(); }
        bool isRunning() const { return busy; }
        bool isRunning(const QObject *owner) const { return busy && current.owner == owner; }
        bool isWaiting(const QObject *owner) const;

        // stop the one that runs, or only if it uses this. Those that wait take their turn
        void stop(const void *of = NULL);

        // what the one that runs is called, if it uses this
        bool isUsing(const void *of) const { return busy && current.job.of == of; }
        QString running() const { return busy ? current.job.name : QString(); }

        // Whether nothing that runs uses this, so that it can be deleted. If something does it is stopped,
        // and then is called once it has ended, before anything else starts. All that ask are called, in that
        // order, so each looks whether what it was for is still there. Ask with the same key to replace one
        bool release(const void *of, const void *key, std::function<void()> then);
        void forget(const void *key);       // it is not to be called any more
        bool isReleasing(const void *key) const; // whether it still is to be

        // nothing is started while there is one of these, as when a dialog is open halfway through closing something
        class Hold
        {
            public:
                explicit Hold(ScriptQueue &queue) : queue(queue) { queue.held++; }
                ~Hold() { queue.held--; queue.later(); }
                Hold(const Hold &) = delete;
                Hold &operator=(const Hold &) = delete;
            private:
                ScriptQueue &queue;
        };

    private:

        struct Entry { QPointer<QObject> owner; Job job; };

        void next();
        void later();
        void end(int run);

        QList<Entry> waiting;
        Entry current;
        bool busy = false, asked = false;
        int held = 0;
        int run = 0;                        // which one it is, as one that says twice that it has ended is not the next one
        QList<QPair<const void*, std::function<void()>>> releases; // by key
};

#endif
