// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_layout_placing_h
#define GC_layout_placing_h

#include "TileGrid.h"

#include <QList>
#include <QRectF>
#include <QString>
#include <QVector>
#include <algorithm>
#include <cmath>

// Where tiles go. Units are those that layouts are saved in, as in ChartSpace
#define SPACING 80
#define ROWHEIGHT 80

struct Tile
{
    int id = 0, type = 0;
    QString name;
    int column = 0, order = 0, span = 1, deep = 5;
    int row = 0;                    // only on a grid. Not in a saved layout
    bool onscene = true, placing = false, drag = false, invisible = false;
    QRectF geometry;
};

struct Arrangement
{
    QVector<int> columns = QVector<int>(10, 1200);
    QVector<Tile> tiles;            // tiles[i].id is i

    int used() const
    {
        int n = 0;
        for (const Tile &t : tiles) n = std::max(n, std::min(t.column + t.span, int(columns.count())));
        return n;
    }
};

// ---- as the application does it ------------------------------------------------
//
// Copied from ChartSpace, and changed only in what a tile and the page are called. It
// depends on where tiles are at that moment, even on their way to somewhere else, so
// that has to be in their geometry. See there for what it does.
namespace Now {

inline bool spanned(int column, const Tile &item)
{
    if (item.column+1 <= column && (item.column + item.span -1) >= column) return true;
    return false;
}

inline bool sorted(const Tile &left, const Tile &right)
{
    return (left.column < right.column ? true : (left.column == right.column && left.order < right.order ? true : false));
}

inline QList<Tile> layoutItems(Arrangement &a, int mincols, QRectF &sceneRect)
{
    QVector<int> &columns = a.columns;
    QList<QRectF> spanners;
    QList<Tile> items;
    for (const Tile &t : a.tiles) items << t;
    if (items.count() == 0) return items;

repeatlayout:

    std::sort(items.begin(), items.end(), sorted);
    spanners.clear();

    int y=SPACING;
    int maxy = y;
    int column=-1;
    int x=SPACING;

    int diff=items[0].column;
    for(int i=0; i<items.count(); i++)  items[i].column -= diff;

    for(int i=0; i<items.count(); i++) {

repeat:
        if (items[i].column > column) {
            if (column >= 0) {
                if (items[i].column == column+1) x+= columns[column] + SPACING;
                else {
                    bool isspanned = false;
                    for(int k=i-1; k>=0; k--)
                        if (spanned(column+1, items[k]))
                            isspanned = true;

                    if (isspanned) {
                        x += columns[column] + SPACING;
                        y = SPACING;
                        column++;
                        goto repeat;
                    }

                    int diff = items[i].column - column - 1;
                    if (diff > 0) {
                        for(int j=items[i].column-1; j < 8; j++) columns[j]=columns[j+1];
                        for(int j=i; j<items.count();j++) items[j].column -= diff;
                    }
                }
            }
            y=SPACING; column = items[i].column;
        }

        int ty = y;
        int tx = x;
        int twidth = columns[column];
        for(int c=1; c<items[i].span && (c+column)<columns.count(); c++) twidth += columns[column+c] + SPACING;
        int theight = items[i].deep * ROWHEIGHT;

again:
        for(int j=0; j< spanners.count(); j++) {
            if (spanners[j].intersects(QRect(tx,ty,twidth,theight + (SPACING/2)))) {
                ty = spanners[j].bottomLeft().y() + SPACING;
                goto again;
            }
        }

        if (maxy < ty+theight+SPACING) maxy = ty+theight+SPACING;

        if (!items[i].onscene) items[i].geometry = QRectF(tx, ty, twidth, theight);
        else if ((items[i].geometry.x() != tx ||
                    items[i].geometry.y() != ty ||
                    items[i].geometry.width() != twidth ||
                    items[i].geometry.height() != theight)) {

            items[i].geometry = QRect(tx,ty,twidth,theight);
            if (items[i].span > 1) goto repeatlayout;
        }

        if (items[i].span > 1) {
            if (items[i].drag)  spanners << QRectF(tx,ty,twidth-1,theight-1);
            else spanners << items[i].geometry;
        }

        y = ty + theight + SPACING;
    }

    x = x + columns[column];
    foreach(QRectF spanner, spanners) {
        if (spanner.topRight().x() > x) x = spanner.topRight().x();
    }

    int minwidth=SPACING;
    for(int i=0; i<mincols && i<columns.count(); i++)  minwidth += columns[i] + SPACING;
    if (x < minwidth) x= minwidth;

    sceneRect = QRectF(0, 0, x + SPACING, maxy);
    return items;
}

// The part of grabMoved() for a tile that is dragged. True if it is to be laid out again
inline bool dragTo(Arrangement &a, int dragged, int dragWidth, QPointF pos, const QRectF &landingzone, double stretch)
{
    QVector<int> &columns = a.columns;
    Tile *drag = &a.tiles[dragged];
    QList<Tile*> items;
    for (Tile &t : a.tiles) items << &t;
    auto columnCount = [&](int col) { int count = 0; for (Tile *t : items) if (t->column == col) count++; return count; };
    bool changed = false;

    if (   landingzone.isNull()
        || ! landingzone.contains(pos)) {
        int x = SPACING;
        int targetcol = -1;
        for (int i = 0; i < 10; i++) {
            if (pos.x() > x && pos.x() < (x + columns[i] * stretch + SPACING)) {
                targetcol = i;
                break;
            }
            x += columns[i] * stretch + SPACING;
        }

        Tile *over = nullptr;
        for (Tile *item : items) {
            if (item->geometry.contains(pos) && item != drag && item->column == targetcol) {
                over = item;
                break;
            }
        }

        QList<Tile*> columnItems;
        int highestcol = -1;
        for (Tile *item : items) {
            if (item->column == targetcol && item != drag) {
                columnItems << item;
            }
            highestcol = std::max(highestcol, item->column + item->span - 1);
        }
        std::sort(columnItems.begin(), columnItems.end(), [](Tile *l, Tile *r) { return sorted(*l, *r); });

        targetcol = std::min(targetcol, highestcol + 1);
        if (   highestcol >= 0
            && targetcol > highestcol
            && columnCount(highestcol) == 1
            && drag->column == highestcol) {
            targetcol = highestcol;
        }

        if (over != nullptr) {
            if (pos.y() - over->geometry.y() > over->geometry.height() / 2) {
                if (   drag->column != over->column
                    || drag->order <= over->order) {
                    drag->column = over->column;
                    drag->order = over->order + 1;
                    changed = true;
                    for (int i = columnItems.indexOf(over); i < columnItems.count(); i++) {
                        if (   columnItems[i]->order > over->order
                            && columnItems[i] != drag) {
                            columnItems[i]->order += 1;
                        }
                    }
                }
            } else {
                if (   drag->column != over->column
                    || drag->order >= over->order) {
                    drag->column = over->column;
                    drag->order = over->order;
                    changed = true;
                    for (Tile *colItem : columnItems) {
                        if (   colItem->order >= (over->order)
                            && colItem != drag) {
                            colItem->order += 1;
                        }
                    }
                }
            }
        } else {
            if (targetcol < 0) {
                if (highestcol < 9 && columnCount(0) > 1) {
                    for (Tile *item : items) {
                        item->column += 1;
                    }
                    drag->column = 0;
                    drag->order = 0;
                    for (int i = 9; i > 0; i--) {
                        columns[i] = columns[i - 1];
                    }
                    columns[0] = dragWidth;
                    changed = true;
                }
            } else if (targetcol <= 9) {
                if (columnItems.count() > 0) {
                    if (pos.y() > columnItems.last()->geometry.bottom()) {
                        if (   drag->column != targetcol
                            || (   drag->column == targetcol
                                && drag->order <= columnItems.last()->order)) {
                            drag->column = targetcol;
                            drag->order = columnItems.last()->order + 1;
                            changed = true;
                        }
                    } else {
                        for (Tile *colItem : columnItems) {
                            if (! changed && pos.y() < colItem->geometry.top()) {
                                if (   drag->column != targetcol
                                    || (   drag->column == targetcol
                                        && drag->order >= colItem->order)) {
                                    drag->column = targetcol;
                                    drag->order = colItem->order;
                                    changed = true;
                                }
                                if (! changed) {
                                    break;
                                }
                            }
                            if (changed) {
                                ++colItem->order;
                            }
                        }
                    }
                } else {
                    if (   drag->column != targetcol
                        || drag->order != 0) {
                        drag->column = targetcol;
                        drag->order = 0;
                        changed = true;
                    }
                }
            }
        }
    }
    return changed;
}

}

// how wide columns are, and the zoom, so that they fill the page. As ChartSpace::fit()
struct Fit
{
    double stretch = 1, zoom = 0.22;

    static Fit to(const Arrangement &a, int mincols, double room)
    {
        const double normal = 0.22, squeeze = 0.75, narrowest = 800;
        const int count = std::max(std::min(mincols, int(a.columns.count())), a.used());
        double content = 0, least = a.columns[0];
        for (int i=0; i<count; i++) { content += a.columns[i]; least = std::min(least, double(a.columns[i])); }
        const double gaps = (count + 1) * SPACING;
        Fit f { (room / normal - gaps) / content, normal };
        const double floor = std::clamp(std::min(narrowest / least, 1.0), squeeze, 1.0);
        if (f.stretch < floor) {
            f.stretch = floor;
            f.zoom = room / (content * floor + gaps);
        }
        return f;
    }
};

// the left of a column, once stretched
inline double columnLeft(const QVector<int> &columns, int column, double stretch)
{
    double x = SPACING;
    for (int i=0; i<column; i++) x += (i < columns.count() ? columns[i] : 1200) * stretch + SPACING;
    return x;
}

inline double tileWidth(const Arrangement &a, const Tile &t, double stretch)
{
    double width = 0;
    for (int i=t.column; i<t.column + t.span && i<a.columns.count(); i++) width += a.columns[i] * stretch + (i > t.column ? SPACING : 0);
    return width;
}

// ---- on a grid -----------------------------------------------------------------
//
// By the application's own code
namespace Grid {

inline TileGrid of(const Arrangement &a)
{
    TileGrid g { a.columns, {} };
    for (const Tile &t : a.tiles) g.tiles << GridTile { t.column, t.row, t.span, t.deep, t.order };
    return g;
}

inline void take(Arrangement &a, const TileGrid &g)
{
    a.columns = g.columns;
    for (int i=0; i<g.tiles.count(); i++) {
        const GridTile &t = g.tiles[i];
        a.tiles[i].column = t.column;
        a.tiles[i].row = t.row;
        a.tiles[i].order = t.order;
    }
}

inline void fromNow(Arrangement &a, int)
{
    TileGrid g = of(a);
    g.fromOrder();
    g.makeRoom();
    take(a, g);
    for (Tile &t : a.tiles) t.span = std::min(t.span, int(a.columns.count()) - t.column);
}

inline void toNow(Arrangement &a) { TileGrid g = of(a); g.toOrder(); take(a, g); }
inline void makeRoom(Arrangement &a, int moved = -1) { TileGrid g = of(a); g.makeRoom(moved); take(a, g); }
inline void closeUp(Arrangement &a, int moved = -1) { TileGrid g = of(a); g.closeUp(moved); take(a, g); }
inline void closeColumns(Arrangement &a) { TileGrid g = of(a); g.closeColumns(); take(a, g); }
inline int rowFor(const Arrangement &a, const Tile &t, double y)
{
    TileGrid g = of(a);
    g.tiles[t.id] = GridTile { t.column, t.row, t.span, t.deep, t.order };
    return g.rowFor(t.id, (y - SPACING) / ROWHEIGHT);
}
inline bool overlap(const Tile &a, const Tile &b) { return GridTile { a.column, a.row, a.span, a.deep }.overlaps(GridTile { b.column, b.row, b.span, b.deep }); }

}

#endif
