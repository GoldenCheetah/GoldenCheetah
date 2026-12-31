// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_ChartPage_h
#define _GC_ChartPage_h 1

#include "ChartGroup.h"
#include "Canvas.h"

#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QPropertyAnimation>
#include <QScrollBar>
#include <QWidget>

class ChartPage;
class MainWindow;

// Something the mouse did. Positions are on the page, see ChartPage::pointer()
struct PageMouse
{
    enum Type { Enter, Move, Leave, Press, Drag, Release, Wheel } type;
    int delta = 0;              // of the wheel
};

// A tile on a page, or a part of one. A tile is painted by QPainter, with its parts over it, into
// a picture that is kept until update() is called. Charts drawn by the engine go over that.
class PageItem : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QRectF geometry READ geometry WRITE setGeometry)

    friend class ::ChartPage;

    public:

        PageItem(PageItem *over = NULL);        // the tile it is a part of
        ~PageItem();

        // where it is on the page, or for a part on its tile
        QRectF geometry() const { return geom; }
        void setGeometry(const QRectF &);
        void setGeometry(double x, double y, double width, double height) { setGeometry(QRectF(x, y, width, height)); }
        void setPos(double x, double y) { setGeometry(QRectF(QPointF(x, y), geom.size())); }

        // what is higher is painted over what is lower
        void setZValue(int z);

        void show() { setVisible(true); }
        void hide() { setVisible(false); }
        void setVisible(bool);
        bool isVisible() const { return visible; }

        // what it shows has changed, so paint it again
        void update();

        // only what draw() draws has, which costs much less
        void moved();

        // What it shows is about to change all at once, so what it was fades into what it is to be. This
        // paints it again
        void fade();

        // is the mouse over it?
        bool isUnderMouse() const;

        // charts to draw over it, and where they are on it. They are laid out in its units
        ChartEngine::ChartGroup *charts = NULL;
        QRectF chartsAt;
        bool chartsShown = true;
        bool chartsAnswer = true;               // the mouse. If not it does nothing over them

    protected:

        virtual void paint(QPainter *) {}       // in the units of the page, from the top left of the tile
        virtual void resized() {}

        // A part that moves is better drawn by the engine, over the picture. In the units of the tile, and in place of paint()
        virtual bool draws() const { return false; }
        virtual void draw(ChartEngine::DrawList &) const {}

        virtual bool mouse(const PageMouse &) { return false; } // true if a turn of the wheel was wanted
        virtual void chartHovered() {}          // the mouse has moved over a chart, or left it
        virtual QString called() const { return QString(); } // for accessibility tools
        virtual bool answers() const { return false; } // does this part have a use for the mouse?

        // For a tile, what goes under its picture and over all of it, given where it is in the view. In pixels
        virtual void drawBelow(ChartEngine::DrawList &, const QRectF &) const {}
        virtual void drawAbove(ChartEngine::DrawList &, const QRectF &) const {}
        virtual double raised() const { return 0; }     // how many pixels above its place it is drawn
        virtual bool advance(double) { return false; }  // by so many ms. True if there is more to come

        QRectF geom;

    private:

        void paintAll(QPainter *);

        PageItem *over;
        QList<PageItem*> parts;
        ChartPage *page = NULL;
        int z = 0;
        bool visible = true;

        // as it was last painted
        std::shared_ptr<const QImage> picture;
        QSizeF size;
        double zoom = 0;
        bool stale = true;

        std::shared_ptr<const QImage> before;           // while it fades into the picture
        ChartEngine::Moving faded = 1;
};

// A page of tiles on one surface, that scrolls up and down. It is drawn by the GPU, or by QPainter when
// that can't be used. Tiles have units of their own, zoom() of which are a pixel. It passes on the mouse,
// but does not know how tiles are arranged: that is for whoever derives from it.
class ChartPage : public QWidget, public ChartEngine::Surface
{
    Q_OBJECT

    Q_PROPERTY(double zoom READ zoom WRITE setZoom)
    Q_PROPERTY(int viewY READ getViewY WRITE setViewY)

    public:

        ChartPage(MainWindow *mainWindow, QWidget *parent);
        ~ChartPage();

        // pixels to a unit
        double zoom() const { return zoom_; }
        void setZoom(double);

        // what is at the top, in units
        int getViewY() const { return viewY; }
        void setViewY(int);
        void scrollTo(int y);                   // smoothly, if it is far

        // how much of the page can be seen, in units
        QRectF seen() const { return QRectF(0, viewY, view.width() / zoom_, view.height() / zoom_); }
        QSize viewSize() const { return view.size(); } // in pixels
        bool inView(const PageItem *item) const { return item->geometry().intersects(seen()); }

        // Where the mouse is, on the page and in the view. It comes from the events the page
        // gets, so it is well away from everything when the mouse is somewhere else
        QPointF pointer() const { return toPage(viewPointer()); }
        QPoint viewPointer() const { return mapFromGlobal(mouse); }
        QPointF toPage(QPointF view) const { return view / zoom_ + QPointF(0, viewY); }
        QPointF toView(QPointF page) const { return (page - QPointF(0, viewY)) * zoom_; }
        QRectF toView(const QRectF &page) const { return QRectF(toView(page.topLeft()), page.size() * zoom_); }

        // draw it again. Everything paints all of the tiles again too
        void redraw() { redraw(ChartEngine::ChartScene::Everything); }
        void redraw(int what);
        void repaintTiles();

        // for the canvas, and for exporting it
        Frame frame() override;
        void drawn() override;
        void paintTo(QPainter &p) override;
        void showCanvas(bool on) override { canvas.widget()->setVisible(on); }
        bool usesGpu() const { return canvas.usesGpu(); }
        bool animates() const { return usesGpu() && animated; } // whether anything moves by itself
        int frames() const { return frames_; }
        int painted() const { return painted_; } // how many times a tile has been, since the start

    protected:

        void addTile(PageItem *item);           // it is not ours, but forgets us when it is deleted
        PageItem *tileAt(QPointF page) const;
        bool answered(QPointF page) const;      // is there a part or a chart there, that has a use for the mouse?
        void setBackground(const QColor &);

        // how tall it all is, in units. How far it can be scrolled follows from that
        void setTall(double units);
        virtual int bottom() const;             // the furthest it can be scrolled

        // Before a tile is told of a press, when no part or chart of it is there. True if that was the start of
        // something else, and the rest of what the mouse does until the button is let go is then for these
        virtual bool grabPressed(PageItem *, QMouseEvent *) { return false; }
        virtual bool grabEdge(QMouseEvent *) { return false; } // the same, before any part or chart, and between tiles too
        virtual void grabMoved(QMouseEvent *) {}
        virtual void grabReleased(QMouseEvent *) {}
        virtual bool grabbed() const { return false; }

        virtual void hovered(PageItem *) {}     // the mouse has moved, over a tile but no part or chart of it, or NULL
        virtual void drawUnder(ChartEngine::DrawList &) const {} // below the tiles, in pixels
        virtual void drawBetween(ChartEngine::DrawList &) const {} // over them, but for those that are at Front
        static constexpr int Front = 100;
        virtual void doubleClicked(PageItem *) {} // on a tile, but not on a part or chart of it

        // The GPU has to draw it too
        void setAnimates(bool);
        virtual void viewChanged() {}           // scrolled, zoomed or resized
        virtual int scrollTime(int distance) const { return distance < 100 ? 150 : 250; } // in ms

        // charts and tiles forget the mouse, as it is wanted for something else
        void releaseMouse();

        QPoint mousePoint() const { return mouse; } // on the screen
        void letKeysGo();
        void sayKeyed();
        bool chartKey(QKeyEvent *);             // for the chart that has the keyboard. False when it has no use for it
        bool scrolling = false;

        bool event(QEvent *) override;
        void resizeEvent(QResizeEvent *) override;
        void hideEvent(QHideEvent *) override;
        void mouseMoveEvent(QMouseEvent *) override;
        void mousePressEvent(QMouseEvent *) override;
        void mouseReleaseEvent(QMouseEvent *) override;
        void mouseDoubleClickEvent(QMouseEvent *) override;
        void wheelEvent(QWheelEvent *) override;
        void keyPressEvent(QKeyEvent *) override;
        void focusInEvent(QFocusEvent *) override;
        void focusOutEvent(QFocusEvent *) override;
        bool focusNextPrevChild(bool next) override; // from one chart to another

        // what is dropped on it is for the main window
        void dragEnterEvent(QDragEnterEvent *) override;
        void dragLeaveEvent(QDragLeaveEvent *) override;
        void dragMoveEvent(QDragMoveEvent *) override;
        void dropEvent(QDropEvent *) override;

        QScrollBar *scrollbar;

    private:

        friend class ::PageItem;

        struct Under { PageItem *tile = NULL, *part = NULL; bool chart = false; };
        Under under(QPointF page) const;
        void hover();                           // whatever is under the mouse
        void hover(const Under &);
        bool keyTo(bool next);
        void forget(PageItem *);
        void sort();
        void adopt(PageItem *);                 // the charts of a tile
        QRectF place(const PageItem *) const;   // in the view, on whole pixels of the screen
        void refresh(PageItem *);               // its picture
        enum Layer { Base, Overlay, Words };    // the last is of the legends, for what is not on the screen
        void drawCharts(ChartEngine::DrawList &list, const PageItem *item, Layer layer) const;
        void drawScenes(ChartEngine::DrawList &list, const PageItem *item, Layer layer) const;
        QPointF onCharts(const PageItem *item, QPointF page) const { return page - item->geom.topLeft() - item->chartsAt.topLeft(); }
        void setScrollbar();

        MainWindow *mainWindow;
        ChartEngine::Canvas canvas;
        bool animated = true;
        QRect view;                             // all but the scroll bar
        QColor background;
        QList<PageItem*> tiles;                 // the lowest first

        double zoom_ = 0.22, tall = 0;
        int viewY = 0;
        QPropertyAnimation *scroller;
        bool settingScrollbar = false;

        static constexpr QPoint nowhere = QPoint(-100000, -100000);
        QPoint mouse = nowhere;                 // on the screen, as the page moves under it when it scrolls
        QPointer<PageItem> overTile, overPart, overChart, pressed, pressedChart;
        QPointer<PageItem> keyed;               // whose chart has the keyboard: it was clicked, or tabbed to
        bool ringed = false;                    // which is shown, when it was tabbed to

        ChartEngine::DrawList base, overlay;
        quint64 revision = 0;
        int dirty = ChartEngine::ChartScene::Everything, frames_ = 0, painted_ = 0;
        bool more = false;
        QElapsedTimer clock;
};

#endif
