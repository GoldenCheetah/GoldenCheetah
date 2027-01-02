// SPDX-License-Identifier: GPL-2.0-or-later
#include "TileGrid.h"

#include <QRandomGenerator>
#include <QTest>

class TestTileGrid : public QObject
{
    Q_OBJECT

    // column, order, span, deep
    static TileGrid ordered(const QVector<QVector<int>> &from)
    {
        TileGrid g { QVector<int>(10, 1200), {} };
        for (const auto &t : from) g.tiles << GridTile { t[0], -1, t[2], t[3], t[1] };
        return g;
    }
    static bool apart(const TileGrid &g)
    {
        for (int i=0; i<g.tiles.count(); i++) for (int j=0; j<i; j++) if (g.tiles[i].overlaps(g.tiles[j])) return false;
        return true;
    }
    static TileGrid random(QRandomGenerator &r)
    {
        TileGrid g { QVector<int>(10, 1200), {} };
        for (int i=0; i<12; i++) {
            const int column = r.bounded(5);
            g.tiles << GridTile { column, r.bounded(40), 1 + r.bounded(5 - column), 5 + r.bounded(15), i };
        }
        return g;
    }

private slots:

    void rowsFromOrder()
    {
        TileGrid g = ordered({ {0,1,1,7}, {0,0,1,5}, {1,0,1,9} });
        g.fromOrder();
        QCOMPARE(g.tiles[1].row, 0);
        QCOMPARE(g.tiles[0].row, 6);
        QCOMPARE(g.tiles[2].row, 0);
    }

    void goesBelowOneThatSpans()
    {
        TileGrid g = ordered({ {0,0,2,7}, {1,0,1,5}, {2,0,1,5} });
        g.fromOrder();
        QCOMPARE(g.tiles[1].row, 8);
        QCOMPARE(g.tiles[2].row, 0);
    }

    void emptyColumnsGo()
    {
        TileGrid g = ordered({ {1,0,1,5}, {4,0,1,5} });
        g.columns[4] = 900;
        g.fromOrder();
        QCOMPARE(g.tiles[0].column, 0);
        QCOMPARE(g.tiles[1].column, 1);
    }

    void orderFromRows()
    {
        // an older release shows the same tiles in each column, in the same order
        TileGrid g { QVector<int>(10, 1200), { { 0, 20, 1, 5 }, { 0, 3, 1, 5 }, { 1, 9, 1, 5 } } };
        g.toOrder();
        QCOMPARE(g.tiles[0].order, 1);
        QCOMPARE(g.tiles[1].order, 0);
        QCOMPARE(g.tiles[2].order, 0);
        g.fromOrder();
        QCOMPARE(g.tiles[1].row, 0);
        QCOMPARE(g.tiles[0].row, 6);
    }

    void othersMakeWay()
    {
        TileGrid g { QVector<int>(10, 1200), { { 0, 0, 1, 5 }, { 0, 6, 1, 5 }, { 0, 30, 1, 5 }, { 1, 0, 1, 5 } } };
        g.tiles[3].column = 0;
        g.tiles[3].row = 2;
        g.makeRoom(3);
        QCOMPARE(g.tiles[3].row, 2);
        QVERIFY(apart(g));
        QCOMPARE(g.tiles[2].row, 30); // there was room above it
    }

    // as when an edge is dragged
    static void resize(TileGrid &g, int which, int span, int deep)
    {
        const GridTile was = g.tiles[which];
        g.tiles[which].span = span;
        g.tiles[which].deep = deep;
        g.resized(which, was);
    }

    void thoseBelowFollowTheEdge()
    {
        const TileGrid was { QVector<int>(10, 1200), { { 0, 0, 1, 10 }, { 0, 11, 1, 5 }, { 0, 17, 1, 5 }, { 0, 30, 1, 5 }, { 1, 11, 1, 5 } } };
        TileGrid g = was;
        resize(g, 0, 1, 14);
        QCOMPARE(g.tiles[1].row, 15);
        QCOMPARE(g.tiles[2].row, 21);
        QCOMPARE(g.tiles[3].row, 30); // there is a gap above it
        resize(g, 0, 1, 10);
        QVERIFY(g == was);
        resize(g, 0, 1, 6);
        QCOMPARE(g.tiles[1].row, 7);
        QCOMPARE(g.tiles[2].row, 13);
        QCOMPARE(g.tiles[3].row, 30);
        QCOMPARE(g.tiles[4].row, 11); // it isn't under it
    }

    void aWideOneIsHeldByOtherColumns()
    {
        TileGrid g { QVector<int>(10, 1200), { { 0, 0, 1, 10 }, { 1, 0, 1, 7 }, { 0, 11, 2, 5 }, { 1, 17, 1, 5 } } };
        resize(g, 0, 1, 5);
        QCOMPARE(g.tiles[2].row, 8);
        QCOMPARE(g.tiles[3].row, 14);
    }

    void thoseBelowFollowTheSide()
    {
        // the one in the next column goes back to beside it, and not into the gap above that
        const TileGrid was { QVector<int>(10, 1200), { { 0, 20, 1, 10 }, { 1, 0, 1, 5 }, { 1, 20, 1, 5 } } };
        TileGrid g = was;
        resize(g, 0, 2, 10);
        QCOMPARE(g.tiles[2].row, 31);
        resize(g, 0, 1, 10);
        QVERIFY(g == was);
    }

    void thoseBelowCloseUpWhenOneGoes()
    {
        TileGrid g { QVector<int>(10, 1200), { { 0, 0, 1, 5 }, { 0, 10, 1, 5 }, { 0, 16, 1, 5 }, { 0, 40, 1, 5 } } };
        g.remove(1);
        QCOMPARE(g.tiles.count(), 3);
        QCOMPARE(g.tiles[1].row, 10); // the gap above what went is still there
        QCOMPARE(g.tiles[2].row, 40);
    }

    void aSizeAndBackWhenThereAreNoGaps()
    {
        QRandomGenerator r(2);
        for (int n=0; n<500; n++) {
            TileGrid g = random(r);
            g.makeRoom();
            g.closeUp();
            const TileGrid was = g;
            const int which = r.bounded(g.tiles.count());
            const GridTile t = g.tiles[which];
            resize(g, which, 1 + r.bounded(5 - t.column), 5 + r.bounded(15));
            QVERIFY(apart(g));
            QCOMPARE(g.tiles[which].row, t.row);
            for (int i=0; i<g.tiles.count(); i++) QVERIFY(g.tiles[i].row >= 0);

            g = was;
            resize(g, which, t.span, t.deep + 1 + r.bounded(10));
            QVERIFY(apart(g));
            resize(g, which, t.span, t.deep);
            QVERIFY(apart(g));
            for (int i=0; i<g.tiles.count(); i++) QVERIFY(g.tiles[i].row <= was.tiles[i].row);

            g = was;
            g.remove(which);
            QVERIFY(apart(g));
        }
    }

    void insertsByOrder()
    {
        TileGrid g { QVector<int>(10, 1200), { { 0, 0, 1, 5, 0 }, { 0, 6, 1, 5, 1 }, { 0, -1, 1, 7, 0 } } };
        g.insert({ 2 });
        QCOMPARE(g.tiles[2].row, 0);
        QCOMPARE(g.tiles[0].row, 8);
        QCOMPARE(g.tiles[1].row, 14);
    }

    void insertsSeveral()
    {
        // the later one first in the list
        TileGrid g { QVector<int>(10, 1200), { { 0, 0, 1, 5, 0 }, { 0, -1, 1, 7, 2 }, { 0, -1, 1, 7, 1 } } };
        g.insert({ 1, 2 });
        QCOMPARE(g.tiles[0].row, 0);
        QCOMPARE(g.tiles[2].row, 6);
        QCOMPARE(g.tiles[1].row, 14);
    }

    void neverOnTopOfAnother()
    {
        QRandomGenerator r(1);
        for (int n=0; n<500; n++) {
            TileGrid g = random(r);
            const int moved = r.bounded(g.tiles.count());
            const GridTile was = g.tiles[moved];
            g.makeRoom(moved);
            QVERIFY(apart(g));
            QVERIFY(g.tiles[moved] == was);
            const TileGrid once = g;
            g.makeRoom(moved);
            QVERIFY(g == once);
            g.closeUp();
            QVERIFY(apart(g));
            for (const GridTile &t : g.tiles) QVERIFY(t.row >= 0);
            const TileGrid closed = g;
            g.closeUp();
            QVERIFY(g == closed);
        }
    }

    void takesThePlaceOrGoesBelow()
    {
        TileGrid g { QVector<int>(10, 1200), { { 0, 0, 1, 10 }, { 0, 40, 1, 5 } } };
        QCOMPARE(g.rowFor(1, 3), 0);
        QCOMPARE(g.rowFor(1, 7), 11);
        QCOMPARE(g.rowFor(1, 30), 30);
        QCOMPARE(g.rowFor(1, -5), 0);
    }

    void closesColumns()
    {
        TileGrid g { { 1, 2, 3, 4 }, { { 0, 0, 1, 5 }, { 3, 0, 1, 5 } } };
        g.closeColumns();
        QCOMPARE(g.tiles[1].column, 1);
        QCOMPARE(g.columns, QVector<int>({ 1, 4, 3, 2 }));
    }
};

QTEST_MAIN(TestTileGrid)
#include "testTileGrid.moc"
