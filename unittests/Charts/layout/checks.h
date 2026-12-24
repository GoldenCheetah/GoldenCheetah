// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_layout_checks_h
#define GC_layout_checks_h

#include "page.h"
#include "offscreen.h"

#include <QDir>
#include <QRandomGenerator>
#include <QtTest>

inline Arrangement readLayout(const QString &file)
{
    QFile f(file);
    Arrangement a;
    if (!f.open(QIODevice::ReadOnly)) return a;
    const QJsonObject properties = QJsonDocument::fromJson(f.readAll()).object()["CHART"].toObject()["PROPERTIES"].toObject();
    const QJsonObject config = QJsonDocument::fromJson(properties["config"].toString().toUtf8()).object();
    const QJsonArray widths = config["widths"].toArray();
    for (int i = 0; i < std::min(10, int(widths.size())); i++) a.columns[i] = widths[i].toInt();
    for (const QJsonValue &v : config["CHARTS"].toArray()) {
        const QJsonObject o = v.toObject();
        Tile t;
        t.id = int(a.tiles.count());
        t.type = o["type"].toInt();
        t.name = o["name"].toString();
        t.column = o["column"].toInt();
        t.order = o["order"].toInt();
        t.span = std::max(1, o["span"].toInt(1));
        t.deep = o["deep"].toInt();
        a.tiles << t;
    }
    return a;
}
inline Arrangement activities() { return readLayout(SHIPPED "overview-analysis.gchart"); }
inline Arrangement trends() { return readLayout(SHIPPED "overview-trends.gchart"); }

inline int gl_failed = 0, gl_checked = 0;
inline void check(bool ok, const QString &what)
{
    gl_checked++;
    if (!ok) gl_failed++;
    printf("%s  %s\n", ok ? "pass" : "FAIL", qPrintable(what));
    fflush(stdout);
}

inline bool overlaps(const Page &page)
{
    for (int i = 0; i < page.count(); i++) for (int j = 0; j < i; j++)
        if (page.card(i).to.adjusted(1, 1, -1, -1).intersects(page.card(j).to.adjusted(1, 1, -1, -1))) return true;
    return false;
}
inline QVector<QRectF> places(const Page &page) { QVector<QRectF> r; for (int i = 0; i < page.count(); i++) r << page.card(i).to; return r; }
inline double apart(const QVector<QRectF> &a, const QVector<QRectF> &b, int but = -1)
{
    double most = 0;
    for (int i = 0; i < a.size(); i++) if (i != but) most = std::max({ most, std::abs(a[i].x() - b[i].x()), std::abs(a[i].y() - b[i].y()), std::abs(a[i].width() - b[i].width()), std::abs(a[i].height() - b[i].height()) });
    return most;
}

// a little to the right of the middle of the title, which nothing else wants
inline QPointF handle(const Page &page, int i) { return page.toView(page.card(i).shown.topLeft() + QPointF(300, 150)); }

inline void drag(Page &page, QPointF from, QPointF to, int steps, double ms = 16)
{
    if (!page.pressAt(from)) return;
    for (int i = 1; i <= steps; i++) { page.moveTo(from + (to - from) * i / steps); page.step(ms); }
}

inline const char *gl_places[] = { "as now", "stay", "close up" };
inline const char *gl_whens[] = { "live", "pause", "release" };

inline int runChecks()
{
    for (bool analysis : { true, false }) {
        const Arrangement saved = analysis ? activities() : trends();
        const QString name = analysis ? "activities" : "trends";
        check(saved.tiles.count() == (analysis ? 23 : 19), name + ": the shipped layout is read");
        Page page(false);
        page.resize(1530, 863);
        page.ensurePolished();
        QResizeEvent sized(page.size(), QSize());
        QCoreApplication::sendEvent(&page, &sized);
        page.place = Place::Now;
        page.setArrangement(saved);
        const QVector<QRectF> now = places(page);
        check(!overlaps(page), name + ": no tiles overlap as now");
        for (Place p : { Place::Stay, Place::CloseUp }) {
            const QString mode = name + ", " + gl_places[int(p)];
            page.place = p;
            page.animate = true;
            page.setArrangement(saved);
            check(apart(now, places(page)) < 1, mode + ": tiles start where they are now");
            Arrangement up = page.arrangement();
            Grid::closeUp(up);
            int differ = 0;
            for (int i = 0; i < up.tiles.count(); i++) differ += up.tiles[i].row != page.arrangement().tiles[i].row;
            if (p == Place::CloseUp) printf("      closing up moves %d tiles of a layout nobody has touched\n", differ);

            QRandomGenerator random(7);
            bool clear = true, back = true, undone = true, inside = true;
            for (int n = 0; n < 150; n++) {
                const int i = random.bounded(page.count());
                const QVector<QRectF> was = places(page);
                const QPointF from = handle(page, i), to(random.bounded(1500), from.y() + random.bounded(-900, 900));
                // there and back again
                drag(page, from, to, 4);
                for (int k = 3; k >= 0; k--) page.moveTo(from + (to - from) * k / 4);
                page.release();
                page.settle();
                back &= apart(was, places(page)) < 1;
                const QVector<QRectF> before = places(page);
                drag(page, handle(page, i), to, 4);
                page.release();
                page.settle();
                clear &= !overlaps(page);
                for (const Tile &t : page.arrangement().tiles) inside &= t.column >= 0 && t.column + t.span <= 10 && t.row >= 0;
                if (n % 5 == 0) { page.undo(); page.settle(); undone &= apart(before, places(page)) < 1; }
                // and its size
                const QRectF r = page.toView(page.card(i).shown);
                drag(page, r.bottomRight() - QPointF(3, 3), r.bottomRight() + QPointF(random.bounded(-400, 400), random.bounded(-200, 200)), 4);
                page.release();
                page.settle();
                clear &= !overlaps(page);
                if (n % 12 == 11) page.setArrangement(saved);
            }
            check(clear, mode + ": nothing overlaps after 300 moves and changes of size");
            check(inside, mode + ": nothing leaves the grid");
            check(back, mode + ": a tile that is taken back to where it was leaves the others as they were");
            check(undone, mode + ": undo puts everything back");
        }
        for (When w : { When::Live, When::Release }) {
            page.place = Place::Now;
            page.when = w;
            page.setArrangement(saved);
            QRandomGenerator random(11);
            int apartAt = 0, outside = 0;
            for (int n = 0; n < 300; n++) {
                const int i = random.bounded(page.count());
                const QPointF from = handle(page, i);
                drag(page, from, QPointF(random.bounded(1500), from.y() + random.bounded(-900, 900)), 12);
                page.release();
                page.settle();
                const QRectF r = page.toView(page.card(i).shown);
                drag(page, QPointF(r.center().x(), r.bottom() - 2), QPointF(r.center().x(), r.bottom() + random.bounded(-200, 200)), 6);
                page.release();
                page.settle();
                apartAt += overlaps(page);
                for (const Tile &t : page.arrangement().tiles) outside += t.column < 0 || t.column > 9;
                if (n % 12 == 11) page.setArrangement(saved);
            }
            printf("      as now, %s: tiles overlapped after %d of 300 moves, and were outside the columns after %d\n", gl_whens[int(w)], apartAt, outside);
        }
        page.when = When::Live;
        page.place = Place::Now;
        page.setArrangement(saved);
        page.setPlace(Place::Stay);
        page.setPlace(Place::Now);
        check(apart(now, places(page)) < 1, name + ": to a grid and back is the same");
    }
    // the events that a window gets, and the pause
    {
        Page page(false);
        page.when = When::Pause;
        page.resize(1530, 863);
        page.show();
        page.setArrangement(activities());
        const QVector<QRectF> was = places(page);
        const QPoint from = handle(page, 13).toPoint(), to = handle(page, 7).toPoint() + QPoint(0, 5);
        QTest::mousePress(&page, Qt::LeftButton, Qt::NoModifier, from);
        for (int i = 1; i <= 10; i++) { QTest::mouseMove(&page, from + (to - from) * i / 10); QTest::qWait(10); }
        check(apart(was, places(page), 13) < 1, "events: others stay while the mouse moves");
        QTest::qWait(400);
        check(apart(was, places(page), 13) > ROWHEIGHT, "events: and make way when it stops");
        QTest::keyClick(&page, Qt::Key_Escape);
        check(apart(was, places(page)) < 1, "events: Esc puts everything back");
        QTest::mouseRelease(&page, Qt::LeftButton, Qt::NoModifier, to);
        QTest::mousePress(&page, Qt::LeftButton, Qt::NoModifier, from);
        for (int i = 1; i <= 10; i++) QTest::mouseMove(&page, from + (to - from) * i / 10);
        QTest::mouseRelease(&page, Qt::LeftButton, Qt::NoModifier, to);
        check(page.arrangement().tiles[13].column == 1 && !overlaps(page), "events: letting go puts it there");
        page.undo();
        check(apart(was, places(page)) < 1, "events: undo");
        QTest::mouseDClick(&page, Qt::LeftButton, Qt::NoModifier, page.toView(page.card(11).shown.topLeft() + QPointF(200, 60)).toPoint());
        page.settle();
        check(page.card(11).shown.width() * page.zoom() > 1400, "events: a double click on a title fills the page");
        page.cancel();
        page.settle();
        check(apart(was, places(page)) < 1, "events: and Esc goes back");
        // between the first two columns
        const QPoint gap = page.toView(QPointF(was[0].right() + SPACING / 2, 400)).toPoint();
        QTest::mousePress(&page, Qt::LeftButton, Qt::NoModifier, gap);
        for (int i = 1; i <= 5; i++) QTest::mouseMove(&page, gap + QPoint(-i * 8, 0));
        QTest::mouseRelease(&page, Qt::LeftButton, Qt::NoModifier, gap - QPoint(40, 0));
        const QVector<int> w = page.arrangement().columns;
        check(w[0] < 1200 && w[0] + w[1] == 2400 && w[2] == 1200, QString("events: a column gives its width to the next (%1, %2)").arg(w[0]).arg(w[1]));
    }
    return gl_failed ? 1 : 0;
}

// Every tile is taken to where each of the others is, a step at a time. How much else moves?
inline int runMeasure()
{
    printf("layout\tplacing\twhen\tms\tdrags\tmoves of others on the way\tothers moved at the end\trows they moved\n");
    for (bool analysis : { true, false }) for (Place p : { Place::Now, Place::Stay, Place::CloseUp }) for (When w : { When::Live, When::Release }) for (int steps : { 30, 120 }) { // about half a second, and two
        const Arrangement saved = analysis ? activities() : trends();
        Page page(false);
        page.resize(1530, 3000); // so that nothing has to scroll
        QResizeEvent sized(page.size(), QSize());
        QCoreApplication::sendEvent(&page, &sized);
        page.place = p;
        page.when = w;
        page.animate = true;    // as now goes by where tiles are, even on their way
        int drags = 0, started = 0, others = 0;
        double rows = 0;
        for (int i = 0; i < saved.tiles.count(); i++) for (int j = 0; j < saved.tiles.count(); j++) {
            if (i == j) continue;
            page.setArrangement(saved);
            const QVector<QRectF> was = places(page);
            page.moves = {};
            const QPointF from = handle(page, i);
            page.pressAt(from);
            const QPointF to = handle(page, j) + QPointF(0, 5);
            for (int k = 1; k <= steps; k++) { page.moveTo(from + (to - from) * k / steps); page.step(16); }
            started += page.moves.started;
            page.release();
            page.settle();
            for (int k = 0; k < was.size(); k++) {
                const double by = QLineF(was[k].topLeft(), page.card(k).to.topLeft()).length() / ROWHEIGHT;
                if (k != i && by > 0.1) { others++; rows += by; }
            }
            drags++;
        }
        printf("%s\t%s\t%s\t%d\t%d\t%.1f\t%.1f\t%.0f\n", analysis ? "activities" : "trends", gl_places[int(p)], gl_whens[int(w)], steps * 16, drags, double(started) / drags, double(others) / drags, rows / drags);
        fflush(stdout);
    }
    return 0;
}

// what it looks like, drawn by the GPU
inline int saveImages(const QString &dir)
{
    QDir().mkpath(dir);
    Offscreen gpu;
    const QSize size(1530, 863);
    auto open = [&](Page &page, const Arrangement &a) {
        page.animate = true;
        page.setRatio(2);
        page.resize(size);
        QResizeEvent sized(size, QSize());
        QCoreApplication::sendEvent(&page, &sized);
        page.setArrangement(a);
        page.settle();
    };
    auto save = [&](Page &page, const QString &name) {
        gpu.size(size, 2);
        const Surface::Frame f = page.frame();
        gpu.image(f.base, f.background).save(dir + "/" + name + ".png");
    };
    for (Place p : { Place::Now, Place::Stay, Place::CloseUp }) for (When w : { When::Live, When::Release }) {
        Page page(false);
        page.place = p;
        page.when = w;
        page.newLook = p != Place::Now;
        open(page, activities());
        const QString name = QString("%1-%2").arg(gl_places[int(p)], gl_whens[int(w)]).replace(' ', '-');
        if (w == When::Live) save(page, name + "-0-start");
        // the zones, to over the averages
        const QPointF from = handle(page, 13), to = handle(page, 7) + QPointF(20, 10);
        drag(page, from, to, 20, 30);
        page.settle();
        save(page, name + "-1-held");
        page.release();
        page.settle();
        save(page, name + "-2-dropped");
    }
    {
        Page page(false);
        open(page, trends());
        page.setColors(Colors::dark());
        page.moveTo(handle(page, 5));
        page.settle();
        save(page, "trends-dark");
        page.fill(3);
        page.settle();
        save(page, "trends-dark-filled");
    }
    for (bool grow : { false, true }) {
        Page page(false);
        page.grow = grow;
        open(page, activities());
        page.setSubjects(5);
        page.settle();
        save(page, grow ? "compare-grown" : "compare-same");
    }
    {
        Page page(false);
        open(page, activities());
        const QRectF r = page.toView(page.card(6).shown);
        drag(page, r.bottomRight() - QPointF(3, 3), r.bottomRight() + QPointF(200, 90), 10, 30);
        page.settle();
        save(page, "resizing");
    }
    return 0;
}

#endif
