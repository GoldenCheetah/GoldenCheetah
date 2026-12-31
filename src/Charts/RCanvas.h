/*
 * Copyright (c) 2016 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_RCanvas_h
#define _GC_RCanvas_h 1

#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QGraphicsEllipseItem>
#include <QGraphicsPolygonItem>
#include <QPolygonF>
#include <QVector>
#include <QWheelEvent>

class Context;

// A page that R draws on. A window shows it with an RCanvas, and a tile paints it
class RPage : public QGraphicsScene {

    Q_OBJECT

    public:
        RPage(QObject *parent) : QGraphicsScene(parent) {}

        // the room there is for it, which it fills unless the script chose its size
        QSizeF area() const { return area_; }
        void setArea(QSizeF area) { area_ = area; }

        // it was drawn to fill another
        bool isStale() const;
        bool isDrawn() const { return drawn; }

        // A script runs. What the one before drew stays until this one draws, and goes at the end if it did not
        void begin() { fresh = false; }
        void end(bool worked);

        // graphic events
        void newPage(double width, double height, QBrush background);
        void clip(double x0, double x1, double y0, double y1);
        void circle(double x, double y, double r, QPen, QBrush);
        void line(double x1, double y1, double x2, double y2, QPen);
        void polyline(int n, double *x, double *y, QPen);
        void polygon(int n, double *x, double *y, QPen, QBrush);
        void rectangle(double x0, double y0, double x1, double y1,QPen,QBrush);
        void path(int npoly, int *nper, double *x, double *y, bool winding, QPen p, QBrush b);
        void raster(unsigned int *pixels, int w, int h, double x, double y, double width, double height, double rot, bool smooth);
        void text(double x, double y, QString s, double rot, double hadj, QPen p, QFont f);

    private:
        // items are added inside the current clip rectangle, so it applies to them
        void add(QGraphicsItem *);
        QGraphicsRectItem *clipItem = NULL;
        QSizeF area_ { 500, 500 };
        bool drawn = false, fresh = false;
};

// the chart
class RCanvas : public QGraphicsView {

    Q_OBJECT

    public:
        RCanvas(Context *, RPage *page, QWidget *parent);

        // the page was drawn to fill a canvas of a different size
        bool pageIsStale() const { return page->isStale(); }

    signals:
        void resized(); // or shown, it may have been resized while hidden

    public slots:
        void configChanged(qint32);

        // show the whole page, at its real size if it was drawn to fit
        void fitPage();

    protected:
        virtual void dragMoveEvent(QDragMoveEvent *) {} // do nothing, to override QGraphicsView version
        virtual void dragEnterEvent(QDragEnterEvent *) {}
        virtual void dropEvent(QDropEvent *) {}
        RPage *page;
        void wheelEvent(QWheelEvent *event);
        void resizeEvent(QResizeEvent *event);
        void showEvent(QShowEvent *event);

    private:
        QWidget *parent;
        Context *context;
};


#endif
