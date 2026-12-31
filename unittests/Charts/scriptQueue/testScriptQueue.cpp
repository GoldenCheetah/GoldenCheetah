// SPDX-License-Identifier: GPL-2.0-or-later
#include "ScriptQueue.h"

#include <QTest>
#include <QTimer>

class TestScriptQueue : public QObject
{
    Q_OBJECT

    QStringList log;

    // one that has ended when it returns, as those in R do
    ScriptQueue::Job quick(QString name)
    {
        return { [this, name](std::function<void()> ended) { log << name; ended(); }, []() {}, NULL, name };
    }

    // one that goes on until it is stopped, as those in Python can
    std::function<void()> ending;
    ScriptQueue::Job slow(QString name, const void *of = NULL)
    {
        return { [this, name](std::function<void()> ended) { log << name; ending = ended; },
                 [this, name]() { log << "stop " + name; QTimer::singleShot(0, this, ending); }, of, name };
    }

private slots:

    void init() { log.clear(); ending = nullptr; }

    void startsOnceTheEventLoopIsBack()
    {
        ScriptQueue queue;
        QObject a;
        queue.add(&a, quick("a"));
        QVERIFY(log.isEmpty() && queue.isWaiting(&a) && !queue.isIdle());
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a" }));
    }

    void inTheOrderAskedFor()
    {
        ScriptQueue queue;
        QObject a, b, c;
        queue.add(&a, quick("a"));
        queue.add(&b, quick("b"));
        queue.add(&c, quick("c"));
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a", "b", "c" }));
    }

    void askingAgainKeepsItsPlace()
    {
        ScriptQueue queue;
        QObject a, b;
        queue.add(&a, quick("old"));
        queue.add(&b, quick("b"));
        queue.add(&a, quick("new"));
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "new", "b" }));
    }

    void askingAgainStopsTheOneThatRuns()
    {
        ScriptQueue queue;
        QObject a;
        queue.add(&a, slow("a"));
        QTRY_VERIFY(queue.isRunning(&a));
        queue.add(&a, quick("again"));
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a", "stop a", "again" }));
    }

    void nothingForAnOwnerThatIsGone()
    {
        ScriptQueue queue;
        QObject *a = new QObject, b;
        queue.add(a, quick("a"));
        queue.add(&b, quick("b"));
        delete a;
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "b" }));
    }

    void removed()
    {
        ScriptQueue queue;
        QObject a, b;
        queue.add(&a, slow("a"));
        queue.add(&b, quick("b"));
        QTRY_VERIFY(queue.isRunning(&a));
        queue.remove(&b);
        queue.remove(&a);
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a", "stop a" }));
    }

    // R handles events while it works
    void neverOneInsideAnother()
    {
        ScriptQueue queue;
        QObject a, b;
        queue.add(&a, { [&](std::function<void()> ended) {
            log << "a";
            queue.add(&b, quick("b"));
            QTest::qWait(50);
            log << "a ends";
            ended();
        }, []() {}, NULL, "a" });
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a", "a ends", "b" }));
    }

    void endingTwiceIsNotTheEndOfTheNext()
    {
        ScriptQueue queue;
        QObject a, b, c;
        queue.add(&a, slow("a"));
        queue.add(&b, slow("b"));
        queue.add(&c, quick("c"));
        QTRY_VERIFY(queue.isRunning(&a));
        const auto first = ending;
        first();
        QTRY_VERIFY(queue.isRunning(&b));
        first();
        QTest::qWait(20);
        QVERIFY(queue.isRunning(&b));
        ending();
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a", "b", "c" }));
    }

    void releases()
    {
        ScriptQueue queue;
        QObject a, b;
        int athlete = 0, other = 0;
        const auto close = [this]() { log << "closed"; };
        QVERIFY(queue.release(&athlete, &a, close));
        queue.add(&a, slow("a", &athlete));
        queue.add(&b, quick("b"));
        QTRY_VERIFY(queue.isRunning(&a));
        QVERIFY(queue.release(&other, &a, close));
        QVERIFY(!queue.release(&athlete, &a, close));
        QVERIFY(!queue.release(&athlete, &a, close));
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a", "stop a", "stop a", "closed", "b" }));
    }

    // as when a tab is closed, and then its window
    void releasesAllThatAsked()
    {
        ScriptQueue queue;
        QObject a, tab, window, third;
        int athlete = 0;
        queue.add(&a, slow("a", &athlete));
        QTRY_VERIFY(queue.isRunning(&a));
        QVERIFY(!queue.release(&athlete, &tab, [this]() { log << "tab"; }));
        QVERIFY(!queue.release(&athlete, &window, [this]() { log << "window"; }));
        QVERIFY(!queue.release(&athlete, &third, [this]() { log << "third"; }));
        QVERIFY(queue.isReleasing(&third));
        queue.forget(&third);
        QVERIFY(!queue.isReleasing(&third) && queue.isReleasing(&tab));
        QTRY_VERIFY(queue.isIdle());
        QTest::qWait(20);
        QCOMPARE(log, QStringList({ "a", "stop a", "stop a", "stop a", "tab", "window" }));
    }

    void stopsOnlyWhatUsesIt()
    {
        ScriptQueue queue;
        QObject a;
        int athlete = 0, other = 0;
        queue.add(&a, slow("a", &athlete));
        QTRY_VERIFY(queue.isRunning(&a));
        QVERIFY(queue.isUsing(&athlete) && !queue.isUsing(&other));
        QCOMPARE(queue.running(), QString("a"));
        queue.stop(&other);
        QCOMPARE(log, QStringList({ "a" }));
        queue.stop(&athlete);
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a", "stop a" }));
        QVERIFY(!queue.isUsing(&athlete) && queue.running().isEmpty());
    }

    void oneThatCannotBeStopped()
    {
        ScriptQueue queue;
        QObject a;
        queue.add(&a, { [this](std::function<void()> ended) { log << "a"; ending = ended; }, nullptr, NULL, "a" });
        QTRY_VERIFY(queue.isRunning(&a));
        queue.stop();
        QVERIFY(queue.isRunning(&a));
        ending();
        QTRY_VERIFY(queue.isIdle());
    }

    void held()
    {
        ScriptQueue queue;
        QObject a;
        {
            ScriptQueue::Hold hold(queue);
            queue.add(&a, quick("a"));
            QTest::qWait(20);
            QVERIFY(log.isEmpty());
        }
        QTRY_VERIFY(queue.isIdle());
        QCOMPARE(log, QStringList({ "a" }));
    }
};

QTEST_MAIN(TestScriptQueue)
#include "testScriptQueue.moc"
