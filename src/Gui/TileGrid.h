// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_TileGrid_h
#define _GC_TileGrid_h 1

#include <QVector>

// Where the tiles of a ChartSpace go. A tile stays in the column and row where it was put, and there
// may be gaps. Rows are ROWHEIGHT tall, and there is an empty one between tiles. Nothing here depends on how
// they came to be where they are, so what a drag does is always worked out from how things were when it started.
struct GridTile
{
    int column = 0, row = 0, span = 1, deep = 5;
    int order = 0;                  // in its column, for releases that know of no rows. There may be gaps

    int below() const { return row + deep + 1; } // the first row that another can have
    bool sameColumns(const GridTile &o) const { return column < o.column + o.span && o.column < column + span; }
    bool overlaps(const GridTile &o) const { return sameColumns(o) && row < o.below() && o.row < below(); }
    bool operator==(const GridTile &o) const { return column == o.column && row == o.row && span == o.span && deep == o.deep; }
};

struct TileGrid
{
    QVector<int> columns;           // how wide they are
    QVector<GridTile> tiles;

    int used() const;               // how many columns have something in them, or before one that does
    int bottom() const;             // the last row of all
    bool operator==(const TileGrid &o) const { return columns == o.columns && tiles == o.tiles; }

    // Rows from the order of tiles in their columns, as releases that know of no rows place them, and back again
    void fromOrder();
    void toOrder();

    // One was put where it is, and those that are in its way go down, only as far as they have to
    void makeRoom(int moved = -1);

    // One was given another size, or is to go. Tiles that rest on it, with no gap between, and those that rest on them,
    // go up into the space it leaves as they went down to make it, as far as others allow. Those with a gap above them stay
    void resized(int which, const GridTile &was);
    void remove(int which);

    // The rows for new ones, each after those in its column with a lower order
    void insert(QVector<int> added);

    // tiles go up as far as they can without passing another, and columns with nothing in them go
    void closeUp(int moved = -1);
    void closeColumns();

    // The row a tile goes in when its top is held at this one. Over the top half of another it takes its place,
    // and over the bottom half it goes below. Close to the top of any other it lines up with it
    int rowFor(int held, double row) const;

private:
    void follow(int which, const GridTile &was);
    QVector<int> byRow(int except) const;
};

#endif
