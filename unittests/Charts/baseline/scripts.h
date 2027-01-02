// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_scripts_h
#define GC_baseline_scripts_h

// Charts drawn by scripts, in windows and on tiles: one at a time, for whoever asked, and only when they can be seen.
// Included by baseline.cpp, after linked.h. It opens a second athlete, so it is run by itself

#include "ChartScript.h"
#include "ScriptOverviewItem.h"
#include "ScriptQueue.h"

#include <QJsonArray>
#include <QPlainTextEdit>
#include <QProxyStyle>
#include <QTemporaryDir>
#include <QUrl>

namespace {

bool ready(Context *context); // below, in baseline.cpp

// as a tile is saved
QJsonObject scriptTile(int type, const QString &name, const QString &script, int column, int order, bool charts = true, int deep = 12)
{
    return { { "type", type }, { "name", name }, { "span", 1 }, { "deep", deep }, { "column", column }, { "order", order }, { "datafilter", "" }, { "color", "" },
             { "script", QString::fromLatin1(QUrl::toPercentEncoding(script)) }, { "charts", int(charts) } };
}

QString overviewOf(const QList<QJsonObject> &tiles)
{
    QJsonArray widths, all;
    for (int i=0; i<10; i++) widths << 1200;
    for (const QJsonObject &t : tiles) all << t;
    return QJsonDocument(QJsonObject { { "version", "2.0" }, { "widths", widths }, { "CHARTS", all } }).toJson(QJsonDocument::Compact);
}

QJsonArray tilesOf(GcChartWindow *window)
{
    return QJsonDocument::fromJson(window->property("config").toString().toUtf8()).object()["CHARTS"].toArray();
}

// what a chart shows, but not what draws it
QString drawnBy(const Engine &e)
{
    QString text;
    QTextStream s(&text);
    dump(s, e);
    s.flush();
    return text.remove(QRegularExpression("^engine \\w+ ", QRegularExpression::MultilineOption));
}

// how much of a picture is not its commonest colour
double inked(const QImage &image)
{
    QHash<QRgb, int> count;
    for (int y=0; y<image.height(); y+=2) for (int x=0; x<image.width(); x+=2) count[image.pixel(x, y)]++;
    int most = 0, all = 0;
    for (int n : count) { most = qMax(most, n); all += n; }
    return all ? 1 - double(most) / all : 0;
}

#if defined(GC_WANT_PYTHON) && defined(GC_WANT_R)

void testScripts(MainWindow *window, Context *context, RideItem *ride, RideItem *stress)
{
    results.chart = "scripts";
    const auto check = [](const QString &what, bool ok, const QString &got = QString()) { results.check(qPrintable(what), ok, got); };
    const int PY = OverviewItemType::PYTHONCHART, R = OverviewItemType::RCHART;
    ScriptQueue &queue = ScriptQueue::charts();
    QTemporaryDir temp;
    const QString log = temp.filePath("log");
    context->ride = ride;

    // what ran, in order
    const auto ran = [&]() { QFile f(log); return f.open(QFile::ReadOnly) ? QString(f.readAll()).split('\n', Qt::SkipEmptyParts) : QStringList(); };
    const auto forget = [&]() { QFile::remove(log); };
    const auto nested = [&]() { QString in; for (const QString &l : ran()) { if (l.startsWith("begin ")) { if (!in.isEmpty()) return true; in = l.mid(6); } else { if (l.mid(4) != in) return true; in.clear(); } } return false; };
    const auto begun = [&](const QString &who) { return int(ran().count("begin " + who)); };

    // each says when it begins and ends, and takes a while, handling events if it can
    const auto pythonScript = [&](const QString &who, double takes = 0.02) {
        return QString("import time\nwith open('%1','a') as f: f.write('begin %2\\n')\n"
                       "w = GC.series(GC.SERIES_WATTS)\nfor i in range(%3): time.sleep(0.005)\n"
                       "GC.setChart(title='%2', type=GC.CHART_LINE, legpos=2)\n"
                       "GC.addCurve(name='%2', x=list(range(len(w))), y=w, xaxis='Time', yaxis='Watts', color='#ffaa00', symbol=0, size=2, opacity=100)\n"
                       "with open('%1','a') as f: f.write('end %2\\n')\n").arg(log, who).arg(int(takes / 0.005));
    };
    const auto rScript = [&](const QString &who, double takes = 0.02) {
        return QString("cat('begin %2\\n', file='%1', append=TRUE)\nd <- GC.activity()\nfor (i in seq_len(%3)) Sys.sleep(0.005)\n"
                       "GC.setChart(title='%2', type=GC.CHART.LINE, legpos=2)\n"
                       "GC.addCurve(name='%2', xseries=seq_along(d$power)-1, yseries=d$power, xname='Time', yname='Watts', color='#ffaa00', symbol=0, size=2)\n"
                       "cat('end %2\\n', file='%1', append=TRUE)\n").arg(log, who).arg(int(takes / 0.005));
    };

    struct Open {
        std::unique_ptr<GcChartWindow> window;
        ChartSpace *space() const { return window->findChild<ChartSpace*>(); }
        ScriptOverviewItem *tile(const QString &name) const { for (ChartSpaceItem *i : space()->allItems()) if (i->name == name) return qobject_cast<ScriptOverviewItem*>(i); return NULL; }
        Engine engine(const QString &name) const { for (const Engine &e : engines(window.get())) if (e.tile && e.tile->name == name) return e; return Engine(); }
        QString drawn(const QString &name) const { const Engine e = engine(name); return e.tile ? drawnBy(e) : QString("nothing"); }
    };
    const auto select = [&](Open &o, RideItem *item) { context->ride = item; o.window->setProperty("ride", QVariant::fromValue<RideItem*>(item)); };
    const auto overview = [&](const QList<QJsonObject> &tiles, QSize size = QSize(1200, 900)) {
        Open o { openSaved(context, 42, { { "config", "QString", overviewOf(tiles) } }) };
        o.window->resize(size);
        o.window->show();
        select(o, ride);
        settle(800);
        return o;
    };
    const auto inWindow = [&](int type, const QString &script, bool native = true) {
        QList<QStringList> saved { { "title", "QString", "Window" }, { "script", "QString", script }, { "showConsole", "bool", "0" } };
        saved << (type == PY ? QStringList { "asWeb", "bool", "0" } : QStringList { "plotOnChart", "bool", native ? "1" : "0" });
        Open o { openSaved(context, type == PY ? 43 : 38, saved) };
        o.window->resize(800, 500);
        o.window->show();
        select(o, ride);
        settle(500);
        return o;
    };

    // the same script gives the same chart
    {
        Open tiles = overview({ scriptTile(PY, "P", pythonScript("P"), 0, 0), scriptTile(R, "R", rScript("R"), 1, 0) });
        tiles.space()->grab().save(out.filePath("script-tiles.png"));
        for (int type : { PY, R }) {
            const QString name = type == PY ? "P" : "R";
            Open w = inWindow(type, type == PY ? pythonScript("P") : rScript("R"));
            const QList<Engine> e = engines(w.window.get());
            const QString there = e.count() ? drawnBy(e[0]) : QString("no chart");
            const QStringList a = there.split('\n'), b = tiles.drawn(name).split('\n');
            QString differs;
            for (int i=0; i<qMax(a.count(), b.count()) && differs.isEmpty(); i++) if (a.value(i) != b.value(i)) differs = QString("line %1: %2 | %3").arg(i).arg(a.value(i), b.value(i));
            check(name + " draws the same in a window and on a tile", a.count() > 1000 && a == b, QString("%1 lines, %2").arg(a.count()).arg(differs));
        }
    }

    // R's own graphics
    {
        const QString plot = "plot(1:10, col='red', pch=20, main='On a tile')\nabline(0, 1, col='blue')\n";
        Open o = overview({ scriptTile(R, "Page", plot, 0, 0, false, 20), scriptTile(R, "Empty", "x <- 1\n", 1, 0, false, 20) });
        const auto picture = [&](const QString &name) {
            const QRect r = o.space()->toView(o.tile(name)->geometry()).toRect();
            return o.space()->grab(r).toImage();
        };
        const QImage page = picture("Page"), empty = picture("Empty");
        page.save(out.filePath("script-r-page.png"));
        empty.save(out.filePath("script-r-empty.png"));
        const auto colored = [](const QImage &image) {
            int red = 0, blue = 0;
            for (int y=0; y<image.height(); y++) for (int x=0; x<image.width(); x++) { const QColor c = image.pixelColor(x, y); red += c.red() > 200 && c.green() < 60 && c.blue() < 60; blue += c.blue() > 200 && c.green() < 60 && c.red() < 60; }
            return qMakePair(red, blue);
        };
        const auto on = colored(page), off = colored(empty);
        check("R's own graphics are painted on a tile", on.first > 50 && on.second > 50, QString("%1 red, %2 blue").arg(on.first).arg(on.second));
        // under its name
        const double words = inked(empty.copy(0, empty.height() / 8, empty.width(), empty.height() * 3 / 4));
        check("one that draws nothing says so", !off.first && !off.second && words > 0 && words < 0.1, QString::number(words));
        RPage *drawn = o.tile("Page")->findChild<RPage*>();
        const QSizeF before = drawn->sceneRect().size();
        const QRectF place = o.tile("Page")->geometry();
        o.tile("Page")->setGeometry(QRectF(place.topLeft(), QSizeF(place.width(), place.height() * 1.4)));
        o.tile("Page")->itemGeometryChanged();
        settle(600);
        check("and laid out again for another size", drawn->sceneRect().size() != before && !drawn->isStale(), QString("%1x%2 then %3x%4").arg(before.width()).arg(before.height()).arg(drawn->sceneRect().width()).arg(drawn->sceneRect().height()));
    }

    // one that draws for some activities only, with another tile that draws on the same device
    {
        const QString some = "d <- GC.activity()\nif (nrow(d) == %1) plot(1:10, col='red', pch=20)\n";
        const int rows = ride->ride()->dataPoints().count();
        Open o = overview({ scriptTile(R, "Some", some.arg(rows), 0, 0, false, 20), scriptTile(R, "Always", "plot(1:3, col='blue', pch=20)\n", 1, 0, false, 20) });
        const auto drawn = [&](const QString &name) { return o.tile(name)->findChild<RPage*>()->isDrawn(); };
        check("a tile draws for one activity", rows != stress->ride()->dataPoints().count() && drawn("Some") && drawn("Always"));
        select(o, stress);
        settle(500);
        check("and has nothing of it, nor of another tile, for the next", !drawn("Some") && drawn("Always"));
        select(o, ride);
        settle(500);
        check("until it is back", drawn("Some"));
    }

    // a message that is longer than the tile shows its end, where the reason is
    {
        const QString lots = "for i in range(200): print('line')\nprint('%1')\n";
        Open o = overview({ scriptTile(PY, "Long", lots.arg("AAAAAAAA"), 0, 0) });
        const auto picture = [&]() { return o.space()->grab(o.space()->toView(o.tile("Long")->geometry()).toRect()).toImage(); };
        const auto again = [&](const QString &last) { o.tile("Long")->setScript(lots.arg(last)); select(o, context->ride == ride ? stress : ride); settle(500); return picture(); };
        const QImage a = picture(), w = again("WWWWWWWW"), same = again("AAAAAAAA");
        check("a message that doesn't fit shows its end", inked(a) > 0 && a == same && a != w);
    }

    // formulas in Python take their turn between the steps of a script, and wait for none
    {
        Open slow = inWindow(PY, "GC.setChart(title='x')\n");
        PythonChart *chart = qobject_cast<PythonChart*>(slow.window.get());
        forget();
        chart->setScript(QString("import time\nprint('before')\nwith open('%1','a') as f: f.write('begin L\\n')\nfor i in range(4000): time.sleep(0.005)\n").arg(log));
        chart->runScript();
        QElapsedTimer t;
        t.start();
        while (!begun("L") && t.elapsed() < 5000) events(2);
        Specification spec;
        ScriptContext of(context, ride, NULL, spec);
        t.restart();
        const double got = python->formula(of, "GC.result(6 * 7)");
        const qint64 took = t.elapsed();
        check("a formula doesn't wait for the script that runs", got == 42 && took < 2000 && queue.isRunning(), QString("%1 after %2 ms").arg(got).arg(took));
        t.restart();
        queue.stop();
        while (!queue.isIdle() && t.elapsed() < 5000) events(2);
        check("which can still be stopped after it", queue.isIdle(), QString("%1 ms").arg(t.elapsed()));
        settle(100);
        check("and what it said is there", chart->console->toPlainText().contains("before"));
    }

    // one that can't be seen
    forget();
    {
        QList<QJsonObject> tiles { scriptTile(PY, "Top", pythonScript("Top"), 0, 0, true, 60), scriptTile(PY, "Low", pythonScript("Low"), 0, 1), scriptTile(R, "Low R", rScript("LowR"), 0, 2) };
        Open o = overview(tiles);
        select(o, stress);
        settle(200);
        check("a tile that can't be seen runs nothing", begun("Top") == 2 && !begun("Low") && !begun("LowR"), ran().join(","));
        o.space()->setViewY(int(o.tile("Low")->geometry().top()));
        settle(300);
        check("until it can, and then once", begun("Low") == 1 && begun("LowR") == 1, ran().join(","));
        const QString there = o.drawn("Low");
        Open w = inWindow(PY, pythonScript("Low"));
        select(w, stress);
        settle(300);
        check("for what is selected by then", there == drawnBy(engines(w.window.get()).value(0)));
        forget();
        o.window->hide();
        select(o, ride);
        settle(200);
        check("nor is anything run on a page that is hidden", ran().isEmpty(), ran().join(","));

        // it scrolls out of sight while it waits for its turn
        o.window->show();
        o.space()->setViewY(0);
        settle(300);
        forget();
        Open slow = inWindow(PY, pythonScript("Slow", 0.5));
        qobject_cast<PythonChart*>(slow.window.get())->runScript();
        events(100);
        select(o, stress);
        o.space()->setViewY(int(o.tile("Low")->geometry().top()));
        events(20);
        settle(800);
        check("one that has gone from sight when its turn comes is not run", !begun("Top") && begun("Low") >= 1, ran().join(","));
    }

    // quickly from one activity to another, with formulas in Python on the same page
    forget();
    const QString formula = "{\"title\":\"F\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1,\"SERIES\":[{\"name\":\"F\",\"program\":\"{ finalise { v <- %%python\\nGC.result(sum(GC.series(GC.SERIES_WATTS)))\\n%%; } x { c(1,2); } y { c(v,v); } }\",\"xname\":\"x\",\"yname\":\"y\",\"line\":1,\"color\":\"#ff0000\",\"opacity\":100,\"legend\":true}],"
                            "\"AXES\":[{\"name\":\"x\",\"type\":0,\"orientation\":1,\"visible\":true},{\"name\":\"y\",\"type\":0,\"orientation\":2,\"visible\":true}]}";
    const QJsonObject user { { "type", int(OverviewItemType::USERCHART) }, { "name", "F" }, { "span", 1 }, { "deep", 12 }, { "column", 2 }, { "order", 0 }, { "datafilter", "" }, { "settings", formula } };
    const QList<QJsonObject> mixed { scriptTile(PY, "P1", pythonScript("P1"), 0, 0), scriptTile(R, "R1", rScript("R1"), 1, 0), user, scriptTile(PY, "P2", pythonScript("P2"), 0, 1), scriptTile(R, "R2", rScript("R2"), 1, 1), scriptTile(PY, "P3", pythonScript("P3"), 2, 1) };
    {
        Open o = overview(mixed);
        const QStringList names { "P1", "R1", "F", "P2", "R2", "P3" };
        QHash<QString, QString> first, second;
        for (const QString &n : names) first[n] = o.drawn(n);
        select(o, stress);
        settle(300);
        for (const QString &n : names) second[n] = o.drawn(n);
        QStringList same;
        for (const QString &n : names) if (first[n] == second[n] || first[n] == "nothing") same << n;
        check("each tile draws the activity that is selected", same.isEmpty(), same.join(","));

        forget();
        for (int i=0; i<30; i++) { select(o, i % 2 ? ride : stress); events(i % 7 * 4); }
        select(o, ride);
        settle(500);
        QStringList wrong;
        for (const QString &n : names) if (o.drawn(n) != first[n]) wrong << n;
        check("and the last of many selected quickly", wrong.isEmpty(), wrong.join(","));
        // one that is stopped never says that it ended
        int most = 0;
        for (const char *n : { "P1", "R1", "P2", "R2", "P3" }) most = qMax(most, begun(n));
        check("those passed over are not all run", most < 31, QString("%1 times at most, for 31").arg(most));
    }
    forget();
    {
        Open o = overview(mixed);
        check("one ends before another begins", ran().count() >= 10 && !nested(), ran().join(","));

        // what is asked for while R runs, which handles events
        forget();
        select(o, stress);
        settle(300);
        check("in Python and in R", ran().count() == 10 && !nested(), ran().join(","));

        // How long it takes to select one, with scripts that only draw: until that returns, the longest that the program is then
        // busy at once, and until all are drawn. R works on the GUI thread, and Python on one of its own
        const auto times = [&](const QString &what, const QList<QJsonObject> &tiles) {
            o = overview(tiles);
            QVector<double> chosen, longest, until;
            for (int i=0; i<11; i++) {
                QElapsedTimer t, step;
                t.start();
                select(o, i % 2 ? ride : stress);
                const double selected = t.nsecsElapsed() / 1e6;
                double most = 0;
                while (!queue.isIdle()) {
                    step.start();
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 1);
                    most = qMax(most, step.nsecsElapsed() / 1e6);
                }
                if (i) { chosen << selected; longest << most; until << t.nsecsElapsed() / 1e6; }
            }
            for (QVector<double> *v : { &chosen, &longest, &until }) std::sort(v->begin(), v->end());
            check("selecting an activity does not wait for the scripts, with " + what, chosen[5] < until[5] / 2,
                  QString("returns after %1 ms, then busy for %2 ms at most, all drawn after %3 ms").arg(chosen[5]).arg(longest[5]).arg(until[5]));
        };
        const QJsonObject p1 = scriptTile(PY, "P1", pythonScript("P1", 0), 0, 0), r1 = scriptTile(R, "R1", rScript("R1", 0), 1, 0);
        times("a tile in Python", { p1 });
        times("a tile in R", { r1 });
        times("five and a formula", { p1, r1, user, scriptTile(PY, "P2", pythonScript("P2", 0), 0, 1), scriptTile(R, "R2", rScript("R2", 0), 1, 1), scriptTile(PY, "P3", pythonScript("P3", 0), 2, 1) });
    }

    // what asked for it goes while it runs
    for (int type : { PY, R }) {
        const QString what = type == PY ? "Python" : "R";
        const auto script = [&](const QString &who, double takes) { return type == PY ? pythonScript(who, takes) : rScript(who, takes); };
        const auto until = [&](std::function<bool()> is) { QElapsedTimer t; t.start(); while (!is() && t.elapsed() < 5000) events(1); return is(); };
        {
            Open o = overview({ scriptTile(type, "Gone", script("Gone", 0.02), 0, 0), scriptTile(type, "Stays", script("Stays", 0.02), 1, 0) });
            const QString before = o.drawn("Stays");
            forget();
            // R runs on this thread, so it has to be from its own events
            bool during = false;
            QTimer timer;
            QObject::connect(&timer, &QTimer::timeout, &timer, [&]() {
                if (!begun("Gone") || during) return;
                during = queue.isRunning() && !ran().contains("end Gone");
                o.space()->removeItem(o.tile("Gone"));
                timer.stop();
            });
            timer.start(2);
            select(o, stress);
            settle(400);
            check(what + ": a tile is removed while its script runs", !o.tile("Gone") && begun("Stays") == 1 && o.drawn("Stays") != before && o.drawn("Stays") != "nothing", QString("%1, %2").arg(during ? "during" : "after").arg(ran().join(",")));
        }
        {
            forget();
            Open o = overview({ scriptTile(type, "T1", script("T1", 0.02), 0, 0), scriptTile(type, "T2", script("T2", 0.02), 1, 0) });
            QTimer::singleShot(5, qApp, [&]() { o.window.reset(); });
            select(o, stress);
            until([&]() { return !o.window; });
            settle(200);
            check(what + ": a page is closed while its scripts run", queue.isIdle());
        }
        {
            forget();
            Open w = inWindow(type, script("W", 0.02));
            forget();
            select(w, stress);
            QTimer::singleShot(5, qApp, [&]() { w.window.reset(); });
            until([&]() { return !w.window; });
            settle(200);
            check(what + ": a window is closed while its script runs", queue.isIdle());
        }
        {
            Open o = overview({ scriptTile(type, "Long", script("Long", 0.02), 0, 0) });
            o.tile("Long")->config()->findChild<QPlainTextEdit*>()->setPlainText(script("Long", 20));
            forget();
            QTimer timer;
            QObject::connect(&timer, &QTimer::timeout, &timer, [&]() { if (begun("Long")) { queue.stop(); timer.stop(); } });
            timer.start(50);
            QElapsedTimer t;
            t.start();
            select(o, stress);
            settle(100);
            check(what + ": a script can be stopped", t.elapsed() < 5000 && begun("Long") == 1 && !ran().contains("end Long"), QString("%1 ms").arg(t.elapsed()));
            o.tile("Long")->config()->findChild<QPlainTextEdit*>()->setPlainText(script("Long", 0.02));
            select(o, ride);
            settle(300);
            check(what + ": and the next one runs", ran().contains("end Long") && o.drawn("Long") != "nothing", ran().join(","));
        }
    }

    // saved, and by a build that hasn't what it needs
    {
        const QString hard = "x = \"a\\nb\" # 100% of 'it' :sl:n :qu: \\\\ {\"json\": [1,2]}\n\tprint('\u00e9 \u2713')\n";
        const QJsonObject other { { "type", 999 }, { "name", "Later \"one\"" }, { "span", 2 }, { "deep", 9 }, { "column", 2 }, { "order", 0 }, { "thing", QJsonObject { { "a", 1.5 }, { "b", QJsonArray { "x\ny", true } } } }, { "datafilter", "Distance > 5" } };
        const QString first = overviewOf({ scriptTile(PY, "P", hard, 0, 0), scriptTile(R, "R", hard, 1, 0, false), other });
        const auto open = [&](const QString &config) { return openSaved(context, 42, { { "config", "QString", config } }); };
        const auto tileNamed = [](const QJsonArray &all, const QString &name) { for (const QJsonValue &v : all) if (v.toObject()["name"].toString().trimmed() == name) return v.toObject(); return QJsonObject(); };

        auto a = open(first);
        const QJsonArray once = tilesOf(a.get());
        ScriptOverviewItem *p = NULL;
        for (ChartSpaceItem *i : a->findChild<ChartSpace*>()->allItems()) if (i->type == PY) p = qobject_cast<ScriptOverviewItem*>(i);
        check("a script is read back as it was written", p && p->script() == hard, p ? p->script() : "no tile");
        const QJsonObject kept = tileNamed(once, "Later \"one\"");
        check("a tile that isn't known is kept as it was", kept["type"] == 999 && kept["thing"] == other["thing"] && kept["datafilter"] == other["datafilter"] && kept["span"] == 2, QJsonDocument(kept).toJson(QJsonDocument::Compact));

        const QString full = a->property("config").toString();
        PythonEmbed *py = python;
        RTool *r = rtool;
        python = NULL;
        rtool = NULL;
        QString without;
        {
            auto b = open(full);
            b->resize(1200, 900);
            b->show();
            b->setProperty("ride", QVariant::fromValue<RideItem*>(ride));
            settle(500);
            b->grab().save(out.filePath("script-without.png"));
            without = b->property("config").toString();
        }
        python = py;
        rtool = r;
        check("a page goes through a program without Python and R, and is the same", without == full);
        check("and again", open(without)->property("config").toString() == full);

        // a window that isn't there at all
        std::unique_ptr<GcChartWindow> none(new GcChartWindow(context));
        const QList<QStringList> saved { { "title", "QString", "Mine" }, { "script", "QString", hard }, { "asWeb", "bool", "1" }, { "state", "QString", "" } };
        for (const QStringList &s : saved) ChartProperty::write(none.get(), s[0], s[1], s[2]);
        QStringList lost;
        const QList<ChartProperty> now = ChartProperty::read(none.get());
        for (const QStringList &s : saved) if (!std::any_of(now.begin(), now.end(), [&](const ChartProperty &x) { return x.name == s[0] && x.type == s[1] && x.value == s[2]; })) lost << s[0];
        check("so does a window", lost.isEmpty(), lost.join(","));
    }

    // through the file of a layout, with a chart that only a later version knows
    {
        const QString hard = "x = \"a\\nb\" # 100% & <b> 'it' :sl:n\n\tprint(1)\n";
        const QString config = overviewOf({ scriptTile(PY, "A \"quoted\" name", hard, 0, 0), scriptTile(R, "R", hard, 1, 0, false) });
        const auto property = [](const QString &name, const QString &type, const QString &value) { return QString("<property name=\"%1\" type=\"%2\" value=\"%3\" />").arg(name, type, Utils::xmlprotect(value)); };
        const QString xml = QString("<layouts><layout name=\"L\" style=\"2\" type=\"0\" expression=\"\" trainswitch=\"0\"><chart id=\"42\" name=\"\" title=\"O\">%1</chart><chart id=\"999\" name=\"\" title=\"Later\">%2</chart></layout></layouts>")
                            .arg(property("config", "QString", config), property("title", "QString", "Later") + property("thing", "QString", hard) + property("bins", "int", "7"));
        const auto through = [&](const QString &from) {
            QXmlInputSource source;
            source.setData(from);
            QXmlSimpleReader reader;
            ViewParser handler(context, VIEW_ANALYSIS, false);
            reader.setContentHandler(&handler);
            QString to;
            QTextStream s(&to);
            if (reader.parse(source)) for (Perspective *p : handler.perspectives) p->toXml(s);
            qDeleteAll(handler.perspectives);
            return "<layouts>" + to + "</layouts>";
        };
        const QString once = through(xml), twice = through(once);
        check("a layout is read and written the same", once == twice && once.count("<chart ") == 2, QString("%1 charts").arg(once.count("<chart ")));
        check("with a chart that isn't known, and its settings", once.contains("id=\"999\"") && once.contains(property("thing", "QString", hard)) && once.contains("name=\"bins\" type=\"int\" value=\"7\""), once.right(600));
        check("and quotes in the name of a tile", once.contains(Utils::xmlprotect(Utils::jsontext("A \"quoted\" name"))));
    }

    // a tile gives its chart its own colour, and its filter to the script
    {
        QJsonObject plain = scriptTile(PY, "Plain", pythonScript("Plain", 0), 0, 0), less = scriptTile(PY, "Less", pythonScript("Less", 0), 1, 0);
        plain["color"] = StandardColor(CCARDBACKGROUND).name();
        const double km = GlobalContext::context()->useMetricUnits ? 1 : KM_PER_MILE;
        QVector<double> far_;
        for (RideItem *item : context->athlete->rideCache->rides()) far_ << item->getForSymbol("total_distance") / km;
        std::sort(far_.begin(), far_.end());
        const int middle = far_.isEmpty() ? 0 : int(far_[far_.count() / 2]);
        less["datafilter"] = QString("filter:Distance > %1").arg(middle);
        less["script"] = QString::fromLatin1(QUrl::toPercentEncoding(QString("with open('%1','a') as f: f.write('begin %d\\n' % len(GC.activities()))\n").arg(log)));
        int pass = 0, all = 0;
        for (RideItem *item : context->athlete->rideCache->rides()) { all++; pass += item->getForSymbol("total_distance") / km > middle; }
        forget();
        Open o = overview({ plain, less });
        const QColor of = o.tile("Plain")->color(), is = o.tile("Plain")->*get(TileChart()) ? (o.tile("Plain")->*get(TileChart()))->*get(ChartBackground()) : QColor();
        check("a chart has the colour of its tile", NamedColor(of) && is.isValid() && is.rgb() == QColor(RGBColor(of)).rgb() && is.rgb() != of.rgb(), of.name() + " " + is.name());
        const auto names = [&](const QString &tile) { return o.tile(tile)->findChild<ChartScript*>()->only; };
        check("and the script the filter of its tile", !names("Plain").count() && pass > 0 && pass < all && names("Less").names().count() == pass, QString("%1, for %2 of %3").arg(names("Less").names().count()).arg(pass).arg(all));
        check("which has only those", begun(QString::number(pass)) >= 1, ran().join(","));
    }

    // web charts are deprecated
    {
        const QString page = "GC.webpage('about:blank')\n";
        const auto web = [&](const QList<QStringList> &more) { return openSaved(context, 43, QList<QStringList> { { "title", "QString", "Web" }, { "script", "QString", page } } + more); };
        const auto shown = [](GcChartWindow *w) { return !qobject_cast<PythonChart*>(w)->web->isHidden(); };
        auto old = web({}), said = web({ { "asWeb", "bool", "1" } }), off = web({ { "asWeb", "bool", "0" } });
        check("a saved chart that doesn't say is a web chart", old->property("asWeb").toBool() && shown(old.get()));
        check("as is one that says so", said->property("asWeb").toBool() && shown(said.get()));
        check("and one that says it isn't has no such setting", !off->property("asWeb").toBool() && !shown(off.get()));
        for (GcWinID type : { GcWindowTypes::Python, GcWindowTypes::PythonSeason }) {
            GcChartWindow *added = NULL;
            GcWindowDialog dialog(type, context, &added);
            PythonChart *fresh = dialog.findChild<PythonChart*>();
            check(QString("a new one isn't, of type %1").arg(type), fresh && !fresh->asWeb() && fresh->web->isHidden());
        }

        const auto show = [&](GcChartWindow *w) { w->resize(700, 500); w->show(); context->ride = ride; w->setProperty("ride", QVariant::fromValue<RideItem*>(ride)); settle(800); };
        show(said.get());
        show(off.get());
        const auto text = [](GcChartWindow *w) { return qobject_cast<PythonChart*>(w)->console->toPlainText(); };
        QWebEngineView *view = said->findChild<QWebEngineView*>();
        check("an old one shows its page", view && view->isVisible() && view->url() == QUrl("about:blank") && !text(said.get()).contains("deprecated"), view ? view->url().toString() : "no view");
        check("any other says why not", text(off.get()).contains("deprecated"), text(off.get()).right(300));
        Open o = overview({ scriptTile(PY, "Web", page, 0, 0) });
        check("a tile has no page", o.window->findChildren<QWebEngineView*>().isEmpty() && o.drawn("Web") == "nothing");
        o.space()->grab().save(out.filePath("script-web.png"));
    }

    // another athlete is closed while its script runs, last as it changes where athletes are looked for
    {
        const QDir from = context->athlete->home->root();
        QDir to(temp.path());
        for (const char *sub : { "config", "activities" }) {
            to.mkpath(QString("Second/") + sub);
            int n = 0;
            for (const QString &f : QDir(from.filePath(sub)).entryList(QDir::Files)) if (!strcmp(sub, "config") || n++ < 3) QFile::copy(from.filePath(sub) + "/" + f, to.filePath(QString("Second/") + sub + "/" + f));
        }
        gcroot = to.canonicalPath();
        const auto tabs = [&]() { return window->findChildren<AthleteTab*>().count(); };
        const int before = tabs();
        // the application expects a close button on the left of each tab, which there is not in the style used off screen
        struct Left : public QProxyStyle {
            int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *data) const override { return hint == SH_TabBar_CloseButtonPosition ? int(QTabBar::LeftSide) : QProxyStyle::styleHint(hint, option, widget, data); }
        };
        foreach (QTabBar *bar, window->findChildren<QTabBar*>()) if (bar->count() == before && bar->tabText(0) == context->athlete->cyclist) {
            Left *style = new Left;
            style->setParent(bar);
            bar->setStyle(style);
            if (!bar->tabButton(0, QTabBar::LeftSide)) bar->setTabButton(0, QTabBar::LeftSide, new QWidget);
        }
        window->openAthleteTab("Second");
        QElapsedTimer t;
        t.start();
        while (tabs() == before && t.elapsed() < 60000) events(20);
        AthleteTab *tab = window->athleteTab();
        Context *second = tab->*get(TabContext());
        check("another athlete is opened", tabs() == before + 1 && second != context);
        while (tabs() > before && !ready(second) && t.elapsed() < 60000) events(20);
        settle(500);
        if (second != context) {
            forget();
            PythonScript *runs = new PythonScript(second, tab);
            runs->text = QString("import time\nwith open('%1','a') as f: f.write('begin S\\n')\nfor i in range(2000): time.sleep(0.005)\n").arg(log);
            runs->run();
            t.restart();
            while (!begun("S") && t.elapsed() < 5000) events(2);
            QPointer<AthleteTab> still(tab);
            const bool put = !window->closeAthleteTab("Second") && still;
            t.restart();
            while (still && t.elapsed() < 10000) events(5);
            settle(500);
            check("an athlete is closed once the script that runs for it has ended", put && !still && tabs() == before && t.elapsed() < 8000, QString("%1 ms").arg(t.elapsed()));
            context->ride = ride;
            Open o = overview({ scriptTile(PY, "After", pythonScript("After"), 0, 0) });
            check("and those of others run on", o.drawn("After") != "nothing");
        }
    }
}

#else
void testScripts(MainWindow *, Context *, RideItem *, RideItem *) { results.chart = "scripts"; results.check("Python and R are in this build", false); }
#endif

}
#endif
