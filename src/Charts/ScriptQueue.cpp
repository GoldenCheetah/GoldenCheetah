// SPDX-License-Identifier: GPL-2.0-or-later
#include "ScriptQueue.h"

ScriptQueue &
ScriptQueue::charts()
{
    // never deleted, as a script may still be running when the program ends
    static ScriptQueue *queue = new ScriptQueue();
    return *queue;
}

void
ScriptQueue::add(QObject *owner, Job job)
{
    if (isRunning(owner)) stop();

    bool replaced = false;
    for (Entry &entry : waiting) if (entry.owner == owner) { entry.job = job; replaced = true; }
    if (!replaced) waiting << Entry { owner, job };
    later();
}

void
ScriptQueue::remove(QObject *owner)
{
    waiting.removeIf([owner](const Entry &entry) { return entry.owner == owner; });
    if (isRunning(owner)) stop();
}

bool
ScriptQueue::isWaiting(const QObject *owner) const
{
    for (const Entry &entry : waiting) if (entry.owner == owner) return true;
    return false;
}

void
ScriptQueue::stop(const void *of)
{
    if (busy && current.job.stop && (!of || current.job.of == of)) current.job.stop();
}

void
ScriptQueue::forget(const void *key)
{
    releases.removeIf([key](const QPair<const void*, std::function<void()>> &release) { return release.first == key; });
}

bool
ScriptQueue::isReleasing(const void *key) const
{
    for (const auto &release : releases) if (release.first == key) return true;
    return false;
}

bool
ScriptQueue::release(const void *of, const void *key, std::function<void()> then)
{
    if (!busy || current.job.of != of) return true;

    // asked again, as when a window is closed twice, it is still only done once
    forget(key);
    releases << qMakePair(key, then);
    stop();
    return false;
}

void
ScriptQueue::later()
{
    if (asked) return;
    asked = true;
    QMetaObject::invokeMethod(this, [this]() { asked = false; next(); }, Qt::QueuedConnection);
}

void
ScriptQueue::next()
{
    // from the event loop of the one that runs, or while held. Either asks again when it is over
    if (busy || held) return;

    if (!releases.isEmpty()) {
        const auto then = releases.takeFirst().second;
        later();
        then();
        return;
    }

    while (!waiting.isEmpty() && !waiting.first().owner) waiting.removeFirst();
    if (waiting.isEmpty()) return;

    current = waiting.takeFirst();
    busy = true;
    const int which = ++run;
    const auto start = current.job.start; // it may end, and be replaced, before it returns
    start([this, which]() { end(which); });
}

void
ScriptQueue::end(int which)
{
    if (!busy || which != run) return;
    busy = false;
    current = Entry();
    later();
}
