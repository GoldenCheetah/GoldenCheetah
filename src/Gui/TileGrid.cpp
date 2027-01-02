// SPDX-License-Identifier: GPL-2.0-or-later
#include "TileGrid.h"

#include <algorithm>
#include <cmath>

int
TileGrid::used() const
{
    int n = 0;
    for (const GridTile &t : tiles) n = std::max(n, std::min(t.column + t.span, int(columns.count())));
    return n;
}

int
TileGrid::bottom() const
{
    int row = 0;
    for (const GridTile &t : tiles) row = std::max(row, t.row + t.deep);
    return row;
}

void
TileGrid::fromOrder()
{
    if (tiles.isEmpty()) return;
    QVector<int> order(tiles.count());
    for (int i=0; i<order.count(); i++) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](int l, int r) {
        return tiles[l].column != tiles[r].column ? tiles[l].column < tiles[r].column : tiles[l].order < tiles[r].order;
    });

    // columns start from 0
    const int first = tiles[order[0]].column;
    for (GridTile &t : tiles) t.column -= first;

    QVector<int> wide;              // those that span columns, which others go below
    int column = -1, row = 0;
    for (int i=0; i<order.count(); i++) {
        GridTile &t = tiles[order[i]];
        while (t.column > column) {
            if (column >= 0 && t.column != column + 1) {
                bool spanned = false;
                for (int k=0; k<i; k++) {
                    const GridTile &o = tiles[order[k]];
                    spanned |= o.column <= column && o.column + o.span > column + 1;
                }
                if (!spanned) {
                    // there is nothing in the columns before it
                    const int empty = t.column - column - 1;
                    for (int j=t.column-1; j < 8 && j+1 < columns.count(); j++) columns[j] = columns[j+1];
                    for (int j=i; j<order.count(); j++) tiles[order[j]].column -= empty;
                }
            }
            column++;
            row = 0;
        }

        t.row = row;
        for (bool again = true; again; ) {
            again = false;
            for (int j : wide) {
                const GridTile &o = tiles[j];
                if (t.sameColumns(o) && t.row < o.row + o.deep && o.row <= t.row + t.deep) { t.row = o.below(); again = true; }
            }
        }
        if (t.span > 1) wide << order[i];
        row = t.below();
    }
}

void
TileGrid::toOrder()
{
    // a column that is in order already keeps what it has, so that what is saved changes no more than it has to
    const QVector<int> rows = byRow(-1);
    for (int c=0; c<columns.count(); c++) {
        QVector<int> in;
        bool good = true;
        for (int i : rows) {
            if (tiles[i].column != c) continue;
            good &= in.isEmpty() || tiles[in.last()].order < tiles[i].order;
            in << i;
        }
        if (!good) for (int i=0; i<in.count(); i++) tiles[in[i]].order = i;
    }
}

QVector<int>
TileGrid::byRow(int except) const
{
    QVector<int> order;
    for (int i=0; i<tiles.count(); i++) if (i != except) order << i;
    std::stable_sort(order.begin(), order.end(), [&](int l, int r) {
        return tiles[l].row != tiles[r].row ? tiles[l].row < tiles[r].row : tiles[l].column < tiles[r].column;
    });
    return order;
}

void
TileGrid::makeRoom(int moved)
{
    QVector<int> placed;
    if (moved >= 0) placed << moved;
    for (int i : byRow(moved)) {
        GridTile &t = tiles[i];
        for (bool again = true; again; ) {
            again = false;
            for (int j : placed) if (t.overlaps(tiles[j])) { t.row = tiles[j].below(); again = true; }
        }
        placed << i;
    }
}

void
TileGrid::follow(int which, const GridTile &was)
{
    // all is worked out from where they were, from the top down
    QVector<GridTile> before = tiles;
    before[which] = was;
    QVector<int> order = byRow(which);
    int at = 0;
    while (at < order.count() && tiles[order[at]].row <= was.row) at++;
    order.insert(at, which);

    QVector<bool> rests(tiles.count(), false);
    rests[which] = true;
    for (int n=0; n<order.count(); n++) {
        const int i = order[n];
        if (i == which) continue;
        int row = 0;
        for (int k=0; k<n; k++) {
            const int j = order[k];
            if (rests[j] && before[i].sameColumns(before[j]) && before[i].row == before[j].below()) {
                rests[i] = true;
                if (j == which) row = std::max(row, was.row); // no further than the space it had
            }
            if (tiles[i].sameColumns(tiles[j])) row = std::max(row, tiles[j].below());
        }
        if (rests[i]) tiles[i].row = std::min(tiles[i].row, row);
    }
}

void
TileGrid::resized(int which, const GridTile &was)
{
    follow(which, was);
    makeRoom(which);
}

void
TileGrid::remove(int which)
{
    const GridTile was = tiles[which];
    tiles[which].column = -1; // in the way of nothing
    tiles[which].span = 0;
    follow(which, was);
    tiles.removeAt(which);
}

void
TileGrid::insert(QVector<int> added)
{
    // the lowest first, so that none goes after one that has no place yet
    std::stable_sort(added.begin(), added.end(), [&](int l, int r) { return tiles[l].order < tiles[r].order; });
    for (int i : added) tiles[i].row = 1000000; // until its turn comes
    for (int one : added) {
        GridTile &t = tiles[one];
        t.row = 0;
        for (int i=0; i<tiles.count(); i++)
            if (i != one && tiles[i].column == t.column && tiles[i].order < t.order) t.row = std::max(t.row, tiles[i].below());
        makeRoom(one);
    }
}

void
TileGrid::closeUp(int moved)
{
    QVector<int> order = byRow(moved);
    if (moved >= 0) {
        int at = 0;
        while (at < order.count() && tiles[order[at]].row < tiles[moved].row) at++;
        order.insert(at, moved);
    }
    QVector<int> placed;
    for (int i : order) {
        GridTile &t = tiles[i];
        int row = 0;
        for (int j : placed) if (t.sameColumns(tiles[j])) row = std::max(row, tiles[j].below());
        t.row = row;
        placed << i;
    }
}

void
TileGrid::closeColumns()
{
    for (int c=used()-1; c>=0; c--) {
        bool empty = true;
        for (const GridTile &t : tiles) empty &= !(t.column <= c && t.column + t.span > c);
        if (!empty) continue;
        for (GridTile &t : tiles) if (t.column > c) t.column--;
        const int width = columns.takeAt(c);
        columns << width;
    }
}

int
TileGrid::rowFor(int held, double at) const
{
    GridTile t = tiles[held];
    t.row = std::max(0, int(std::lround(at)));

    for (int tries=0; tries<=tiles.count(); tries++) {
        const GridTile *under = nullptr;
        for (int i=0; i<tiles.count(); i++) {
            const GridTile &o = tiles[i];
            if (i != held && o.sameColumns(t) && o.row <= t.row && t.row < o.below() && (!under || o.row > under->row)) under = &o;
        }
        if (!under || under->row == t.row) break;
        if (tries == 0 && t.row - under->row < under->deep / 2.0) { t.row = under->row; break; }
        t.row = under->below();
    }

    int best = t.row;
    double nearest = 1.5;
    for (int i=0; i<tiles.count(); i++) {
        const int off = std::abs(tiles[i].row - t.row);
        if (i == held || off >= nearest || off == 0) continue;
        GridTile there = t;
        there.row = tiles[i].row;
        bool free = true;
        for (int j=0; j<tiles.count(); j++) free &= j == held || !there.overlaps(tiles[j]);
        if (free) { nearest = off; best = there.row; }
    }
    return best;
}
