/*
 * Copyright (c) 2020 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_ChartSpace_h
#define _GC_ChartSpace_h 1

// basics
#include "GoldenCheetah.h"
#include "Settings.h"
#include "Units.h"
#include "Colors.h"
#include "Context.h"
#include "Athlete.h"
#include "RideItem.h"

#include "ChartHost.h"
#include "ChartPage.h"
#include "TileCompare.h"

// qt
#include <QtGui>
#include <QIcon>
#include <QTimer>
#include <QPoint>

// geometry basics
#define SPACING 80
#define ROWHEIGHT 80

extern double gl_major;

class ChartSpace;
class ChartSpaceItemFactory;

// we need a scope for a chart space, one or more of
enum class OverviewScope : unsigned int { NO_SCOPE_SET=0x00, ANALYSIS=0x01, TRENDS=0x02, ATHLETES=0x04, PLAN=0x08 };

// support bitwise "|" and "&" operators for the OverviewScope class
inline constexpr OverviewScope operator|(OverviewScope Lhs, OverviewScope Rhs) {
    return static_cast<OverviewScope>( static_cast<std::underlying_type_t<OverviewScope>>(Lhs) | static_cast<std::underlying_type_t<OverviewScope>>(Rhs) );
}
inline constexpr bool operator&(OverviewScope Lhs, OverviewScope Rhs) {
    return static_cast<std::underlying_type_t<OverviewScope>>(Lhs) & static_cast<std::underlying_type_t<OverviewScope>>(Rhs);
}

// must be subclassed to add items to a ChartSpace
class ChartSpaceItem : public PageItem
{
    Q_OBJECT

    friend class ::ChartSpace;

    public:

        // When subclassing you must reimplement these
        virtual void itemPaint(QPainter *painter) =0;
        virtual void itemGeometryChanged() =0;
        virtual void setData(RideItem *item)=0;
        virtual void setDateRange(DateRange )=0;
        virtual QColor color();

        // Show these in place of what is selected. When there is one it is what was ticked, and there may be none.
        // Nothing is said when it ends but what is selected, and comparing is false by then
        virtual void setCompared(const QVector<TileSubject> &) = 0;
        bool comparing = false;

        // values beside each other, in place of what the tile has when it isn't comparing
        ComparedValues compared;
        bool paintCompared(QPainter *painter) const;
        QColor textColor() const;
        QRectF subjectsArea() const { return QRectF(40, 122, geometry().width() - 80, 56); } // for their names, under the title
        virtual QRectF hotspot() { return QRectF(0,0,0,0); } // don't steal events from this area of the item
        
        // Override to display tile specific edit menu
        virtual void displayTileEditMenu(const QPoint&) {};

        virtual QWidget *config()=0; // must supply a widget to configure
        virtual void configChanged(qint32) {}

        // turn off/on the config corner button
        void setShowConfig(bool x) { showconfig=x; update(); }
        bool showConfig() const { return showconfig; }

        // turn off/on the edit corner button
        void setShowEdit(bool x) { showedit = x; update(); }
        bool showEdit() const { return showedit && !comparing; } // what is compared can't be

        // it can be seen, after it could not or after something else was selected. What is
        // slow to work out waits until then
        virtual void seen() { }

        // what type am I- managed by user
        int type;

        ChartSpaceItem(ChartSpace *parent, QString name) : PageItem(NULL),
                                       parent(parent), name(name),
                                       column(0), order(0), deep(5), onscene(false),
                                       placing(false), drag(false), incorner(false), inedit(false),
                                       invisible(false), showconfig(true), showedit(false) {

            setZValue(10);

            // a sensible default?
            span = 1;
            type = 0;

            bgcolor = StandardColor(CCARDBACKGROUND).name();
        }

        // watch mouse enter/leave
        bool mouse(const PageMouse &event) override;
        bool inCorner();
        bool inEdit();
        bool inHotspot();
        bool underMouse();

        // when dragging around
        void setDrag(bool x);
        virtual void dragChanged(bool) {}

        // my parent
        ChartSpace *parent;

        // name
        QString name;

        // datafilter - only relevant on trends view
        QString datafilter;

        // which column, sequence and size in rows
        int column, span, order, deep;
        bool onscene, placing, drag;
        bool incorner;
        bool inedit;
        bool invisible;
        bool showconfig;
        bool showedit;
        QString bgcolor;

        // base paint
        void paint(QPainter *painter) override;
        void resized() override { itemGeometryChanged(); }
};

// we copy the current items and manage their layout (which is an iterative process)
// and once the layout is done we create an animation to move from the current positions
// to the new positions using this class to temporarily store new co-ordinates
class LayoutChartSpaceItem {

    public:
        LayoutChartSpaceItem(ChartSpaceItem *from) :
            column(from->column), span(from->span), order (from->order ), deep(from->deep), onscene(from->onscene),
            placing(from->placing), drag(from->drag), incorner(from->incorner), inedit(from->inedit), invisible(from->invisible),
            item(from), geometry(from->geometry()) {}

        static bool LayoutChartSpaceItemSort(const LayoutChartSpaceItem left, const LayoutChartSpaceItem right);

        int column, span, order, deep;
        bool onscene, placing, drag;
        bool incorner;
        bool inedit;
        bool invisible;

        ChartSpaceItem *item;
        QRectF geometry;
};

class ChartSpace : public ChartPage
{
    Q_OBJECT

    public:

        ChartSpace(Context *context, OverviewScope scope, GcWindow *window);

        // current state for event processing
        enum { NONE, DRAG, SPAN, XRESIZE, YRESIZE } state;

        void setMinimumColumns(int x) { mincols=x; updateGeometry(); updateView(); }
        int minimumColumns() const { return mincols; }

        // used by children
        Context *context;
        OverviewScope scope;
        int mincols;

        QFont titlefont, bigfont, midfont, smallfont, tinyfont;

        // the item we are currently showing
        RideItem *currentRideItem;
        DateRange currentDateRange;

        // to get paint device
        QWidget *device() { return this; }
        const QList<ChartSpaceItem*> allItems() { return items; }

        // window we are rendered in
        GcWindow *window;

        // The window it is in says what is being compared. The athlete view has none
        const ChartHost *host() const;
        bool comparing() const;
        QVector<TileSubject> subjects(const ChartSpaceItem *item) const;

        // Columns are as wide as what is saved with a layout, times this, so that they fill the page
        double columnStretch() const { return stretch; }

    signals:
        void itemConfigRequested(ChartSpaceItem*, QPoint);

    public slots:

        // Set what a tile shows, from what is selected or being compared
        void tell(ChartSpaceItem *item);

        // what is ticked has changed, or whether to compare
        void compareChanged();

        // user selection
        void rideSelected(RideItem *item);
        void dateRangeChanged(DateRange);
        void filterChanged();

        // column sizing
        QVector<int> columnWidths() { return columns; }
        void setColumnWidths(QVector<int> x) { columns =x; updateGeometry(); }

        // trap signals
        void refresh();
        void configChanged(qint32);

        // scrolling
        void edgeScroll(bool down);

        // set geometry on the widgets (size and pos)
        void updateGeometry(bool animate = true);
        QList<LayoutChartSpaceItem> layoutItems(); // moves geom and lays out items

        // set scale, zoom etc appropriately
        void updateView();

        // add a ChartSpaceItem to the view
        void addItem(int row, int column, int span, int deep, ChartSpaceItem *item);

        // remove an item
        void removeItem(ChartSpaceItem *item);

        // Columns are not made narrower than this to fit them all in, the page is made smaller instead. One
        // that someone has made narrower themselves stays so
        void setNarrowest(int width);

        // which column are we in for position x
        int columnForX(int x);
        // how many items are in this column?
        int columnCount(int x);

    protected:

        // moving tiles and changing their size
        bool grabPressed(PageItem *item, QMouseEvent *event) override;
        void grabMoved(QMouseEvent *event) override;
        void grabReleased(QMouseEvent *event) override;
        bool grabbed() const override { return state != NONE; }
        void hovered(PageItem *item) override;
        void drawUnder(ChartEngine::DrawList &list) const override;
        void viewChanged() override;
        int bottom() const override;
        int scrollTime(int distance) const override { return state != NONE ? 300 : ChartPage::scrollTime(distance); }

        void showEvent(QShowEvent *) override;
        void resizeEvent(QResizeEvent *) override;

        virtual bool clickOverride(ChartSpaceItem*, QPointF) { return false; } // on the page

    private:

        // for animating transitions
        QParallelAnimationGroup *group;
        QPropertyAnimation *zoomchange;

        // how much of the page there is, in the units that layouts are saved in
        QRectF sceneRect;
        double stretch = 1, fits = 0;       // of columns, and the zoom that goes with it
        int narrowest = 800;                // which is as narrow as they can be made
        void fit();
        void place(LayoutChartSpaceItem &item) const; // from those units to where it goes on the page

        // content
        QVector<int> columns;                // column widths
        QList<ChartSpaceItem*> items;        // tiles
        QRectF landingzone;                  // where the one that is dragged will be placed

        // state data
        bool yresizecursor;          // is the cursor set to resize?
        bool xresizecursor;          // is the cursor set to resize?
        double lasty;                // to see if the mouse is moving up or down

        union ChartSpaceState {
            struct {
                double offx, offy; // mouse grab position on card
                ChartSpaceItem *item;        // index of card in QList
                int width;         // how big was I when I started dragging?
            } drag;

            struct {
                double posy;
                int deep;
                ChartSpaceItem *item;
            } yresize;

            struct {
                ChartSpaceItem *item; // span resize
                double posx;
                int width;
                int column;
            } xresize;

        } stateData;

        bool stale;
        bool showsCompared = false;  // the tiles show what is being compared
        bool configured;
};

// each chart has an entry like this in the registry
struct ChartSpaceItemDetail {

    ChartSpaceItemDetail() : ChartSpaceItemDetail(0,"","",OverviewScope::NO_SCOPE_SET,NULL) {}
    ChartSpaceItemDetail(int type, QString quick, QString description, OverviewScope scope, ChartSpaceItem* (*create)(ChartSpace *))
        : type(type), scope(scope), quick(quick), description(description), create(create) {}

    int type;
    OverviewScope scope;
    QString quick, description;
    ChartSpaceItem* (*create)(ChartSpace *);
};

// registry of items and their details
class ChartSpaceItemRegistry {

    public:

        // singleton instance
        static ChartSpaceItemRegistry &instance() {
            if (!_instance) _instance = new ChartSpaceItemRegistry();
            return *_instance;
        }

        // register chartspace items
        bool addItem(int type, QString quick, QString description, OverviewScope scope, ChartSpaceItem* (*create)(ChartSpace *)) {

            // add to registry
            _items.append(ChartSpaceItemDetail(type, quick, description, scope, create));
            return true;
        }

        // get the detail spec for type requested
        ChartSpaceItemDetail detailForType(int type);

        // get the registry
        QList<ChartSpaceItemDetail> &items() { return _items; }

    private:

        static ChartSpaceItemRegistry *_instance;
        QList<ChartSpaceItemDetail> _items;

        // constructors
        ChartSpaceItemRegistry() {}
};
#endif // _GC_ChartSpace_h
