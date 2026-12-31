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

#include "RCanvas.h"

#include "Context.h"
#include "Colors.h"
#include "AbstractView.h"

//
//
// NOTE:                       X/Y CO-ORDINATES
//
//         R co-ordinates place the origin in the bottom-left as one would
//         expect when plotting. QGraphicsScene places the origin in the
//         top-left as one would expect when painting.
//
//         As a result the y co-ordinates need to be transformed from R
//         to painter co-ordinates -- we DO NOT do this with a global
//         world co-ordinate transformation -- this is because whilst it
//         flips co-ordinates it also flips text (!)
//
//         We transform y co-ordinates in the primitive functions that
//         draw circles, lines etc.
//
//         We also need to adjust text co-ordinates since R gives a point on
//         the baseline, and a text item is placed by its top-left. Rotation is
//         anticlockwise in R and clockwise when painting.
//
//

RCanvas::RCanvas(Context *context, RPage *page, QWidget *parent) : QGraphicsView(parent), page(page), context(context)
{
    // no frame, its ugly
    setFrameStyle(QFrame::NoFrame);

    // allow to click and drag
    setDragMode(QGraphicsView::ScrollHandDrag);

    // what it shows
    setScene(page);

    // turn on antialiasing too
    setRenderHint(QPainter::Antialiasing, true);

    // set colors etc
    configChanged(CONFIG_APPEARANCE);

    // connect
    connect(context, SIGNAL(configChanged(qint32)), this, SLOT(configChanged(qint32)));
}

void
RCanvas::configChanged(qint32)
{
    // set the background
    setBackgroundBrush(QBrush(GColor(CPLOTBACKGROUND)));

    // set background etc to the prevailing defaults
    QPalette p = palette();
    p.setColor(QPalette::Base, GColor(CPLOTBACKGROUND));
    p.setColor(QPalette::Text, GCColor::invertColor(GColor(CPLOTBACKGROUND)));
    setPalette(p);
    setStyleSheet(AbstractView::ourStyleSheet());
}

void
RCanvas::wheelEvent(QWheelEvent *event){

    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    // Scale the view / do the zoom
    double scaleFactor = 1.15;
    if(event->angleDelta().y() > 0) {
        // Zoom in
        scale(scaleFactor, scaleFactor);

    } else {
        // Zooming out
         scale(1.0 / scaleFactor, 1.0 / scaleFactor);
    }
}

void
RPage::newPage(double width, double height, QBrush background)
{
    // the page is fixed, or it would grow and shrink to fit what is drawn on it
    clipItem = NULL;
    clear();
    setSceneRect(0, -height, width, height);
    drawn = fresh = true;
    clip(0, width, 0, height);

    // the script may have asked for a background, e.g. par(bg="white")
    if (background.color().alpha()) rectangle(0, 0, width, height, QPen(Qt::NoPen), background);
}

void
RPage::end(bool worked)
{
    if (worked && fresh) return;
    clipItem = NULL;
    clear();
    drawn = false;
}

void
RCanvas::fitPage()
{
    resetTransform();
    if (pageIsStale()) fitInView(page->sceneRect(), Qt::KeepAspectRatio);
}

void
RCanvas::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    page->setArea(viewport()->size());
    fitPage(); // also when only the console was shown or hidden
    emit resized();
}

void
RCanvas::showEvent(QShowEvent *event)
{
    QGraphicsView::showEvent(event);
    page->setArea(viewport()->size());
    emit resized();
}

bool
RPage::isStale() const
{
    const QRectF page = sceneRect();
    return drawn && (qAbs(page.width() - area_.width()) > 1 || qAbs(page.height() - area_.height()) > 1);
}

void
RPage::clip(double x0, double x1, double y0, double y1)
{
    // R changes this often, and usually to what it was before
    QRectF area = QRectF(QPointF(x0, -y0), QPointF(x1, -y1)).normalized();
    if (clipItem && clipItem->rect() == area) return;

    clipItem = new QGraphicsRectItem(area);
    clipItem->setPen(QPen(Qt::NoPen));
    clipItem->setFlag(QGraphicsItem::ItemClipsChildrenToShape);
    addItem(clipItem);
}

void
RPage::add(QGraphicsItem *item)
{
    if (clipItem) item->setParentItem(clipItem);
    else addItem(item);
}

void
RPage::circle(double x, double y, double r, QPen p, QBrush b)
{
    y =-y;

    QGraphicsEllipseItem *c=new QGraphicsEllipseItem(x-r,y-r,r+r,r+r);
    c->setPen(p);
    c->setBrush(b);
    add(c);
}

void
RPage::line(double x1, double y1, double x2, double y2, QPen p)
{
    y1 =-y1;
    y2 =-y2;


    QGraphicsLineItem *l=new QGraphicsLineItem(x1,y1,x2,y2);
    l->setPen(p);
    add(l);
}

void
RPage::polyline(int n, double *x, double *y, QPen p)
{
    // one item, not one for each segment: a dash pattern has to carry on
    // around corners, and a transparent line must not overlap itself
    QPainterPath line(QPointF(x[0], -y[0]));
    for(int i=1; i<n;i++) line.lineTo(x[i], -y[i]);

    QGraphicsPathItem *l = new QGraphicsPathItem(line);
    l->setPen(p);
    add(l);
}

void
RPage::polygon(int n, double *x, double *y, QPen p, QBrush b)
{
    QVector<QPointF> points(n);

    // create a line per path
    for(int i=0; i<n;i++)  points[i] = QPointF(x[i],-y[i]);

    QGraphicsPolygonItem *g= new QGraphicsPolygonItem(QPolygonF(points),0);
    g->setPen(p);
    g->setBrush(b);
    add(g);
}

void
RPage::path(int npoly, int *nper, double *x, double *y, bool winding, QPen p, QBrush b)
{
    // several polygons filled as one shape, so one can be a hole in another
    QPainterPath shape;
    shape.setFillRule(winding ? Qt::WindingFill : Qt::OddEvenFill);
    for (int i=0, k=0; i<npoly; i++) {
        for (int j=0; j<nper[i]; j++, k++) {
            if (j) shape.lineTo(x[k], -y[k]);
            else shape.moveTo(x[k], -y[k]);
        }
        shape.closeSubpath();
    }

    QGraphicsPathItem *g = new QGraphicsPathItem(shape);
    g->setPen(p);
    g->setBrush(b);
    add(g);
}

void
RPage::raster(unsigned int *pixels, int w, int h, double x, double y, double width, double height, double rot, bool smooth)
{
    if (w < 1 || h < 1) return;

    // R has red in the lowest byte
    const QImage image(reinterpret_cast<const uchar*>(pixels), w, h, QImage::Format_RGBA8888);

    // x,y is the bottom left corner, and rotation is about it
    QGraphicsPixmapItem *g = new QGraphicsPixmapItem(QPixmap::fromImage(image));
    g->setTransformationMode(smooth ? Qt::SmoothTransformation : Qt::FastTransformation);
    g->setTransform(QTransform().translate(x, -y).rotate(-rot).translate(0, -height).scale(width/w, height/h));
    add(g);
}

void
RPage::rectangle(double x0, double y0, double x1, double y1,QPen p, QBrush b)
{
    // the corners can come in any order
    QGraphicsRectItem *r=new QGraphicsRectItem(QRectF(QPointF(x0,-y0), QPointF(x1,-y1)).normalized());
    r->setPen(p);
    r->setBrush(b);
    add(r);
}

void
RPage::text(double x, double y, QString s, double rot, double hadj, QPen p, QFont f)
{
    QFontMetricsF fm(f);

    QGraphicsSimpleTextItem *t = new QGraphicsSimpleTextItem(s);
    t->setFont(f);
    t->setBrush(p.color());

    // x,y is on the baseline, and rotation is about it. R turns anticlockwise
    t->setTransform(QTransform().translate(x, -y).rotate(-rot).translate(-hadj * fm.horizontalAdvance(s), -fm.ascent()));
    add(t);
}
