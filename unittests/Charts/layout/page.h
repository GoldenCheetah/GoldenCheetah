// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_layout_page_h
#define GC_layout_page_h

#include "contents.h"
#include "ChartGroup.h"
#include "Surface.h"
#include "PainterRenderer.h"
#include "rhi/RhiCanvas.h"

#include <QElapsedTimer>
#include <QMouseEvent>
#include <QScrollBar>
#include <QWidget>
#include <functional>

// ---- a card with rounded corners and a shadow ----------------------------------
//
// Made of pictures of its corners and edges, which are stretched, so that a tile that changes size costs
// nothing. The engine would get a shape for it, if this is wanted
class Box
{
public:
    // blur 0 is a card, or else the shadow of one. In pixels of the page
    Box(double radius, double blur, QColor color, double ratio) : edge(std::ceil((radius + blur) * ratio) / ratio), out(std::ceil(blur * ratio) / ratio), color(color), ratio(ratio)
    {
        const int n = std::max(1, int(std::lround((edge + out) * ratio)));
        auto cover = [&](double x, double y) {
            // from the middle of the corner's curve, or from the edge beside it
            const double dx = std::max(0.0, edge - x), dy = std::max(0.0, edge - y);
            const double r = blur > 0 ? edge : radius;
            const double outside = blur > 0 ? std::hypot(dx, dy) - r : std::hypot(std::max(0.0, radius - x), std::max(0.0, radius - y)) - radius;
            if (blur <= 0) return std::clamp(0.5 - outside * ratio, 0.0, 1.0);
            const double k = std::clamp((blur - outside) / (2 * blur), 0.0, 1.0);
            return k * k * (3 - 2 * k);
        };
        QImage corner(n, n, QImage::Format_RGBA8888_Premultiplied);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) corner.setPixelColor(x, y, faded(cover((x + 0.5) / ratio - out, (y + 0.5) / ratio - out)));
        QImage side(n, 1, QImage::Format_RGBA8888_Premultiplied);
        for (int x = 0; x < n; x++) side.setPixelColor(x, 0, faded(cover((x + 0.5) / ratio - out, edge + 1000)));
        auto keep = [](const QImage &i) { return std::make_shared<const QImage>(i.convertToFormat(QImage::Format_RGBA8888_Premultiplied)); };
        for (int i = 0; i < 4; i++) corners[i] = keep(corner.transformed(QTransform().rotate(i * 90)));
        for (int i = 0; i < 4; i++) sides[i] = keep(side.transformed(QTransform().rotate(i * 90)));
    }

    void draw(DrawList &list, QRectF r, double opacity) const
    {
        if (opacity <= 0) return;
        auto whole = [&](double v) { return std::round(v * ratio) / ratio; };
        const double l = whole(r.left()) - out, t = whole(r.top()) - out, right = whole(r.right()) + out, b = whole(r.bottom()) + out, n = corners[0]->width() / ratio;
        if (right - l < 2 * n || b - t < 2 * n) return;
        auto put = [&](const std::shared_ptr<const QImage> &i, double x1, double y1, double x2, double y2) { if (x2 > x1 && y2 > y1) list.push_back(Picture { i, QRectF(QPointF(x1, y1), QPointF(x2, y2)), opacity }); };
        put(corners[0], l, t, l + n, t + n);
        put(corners[1], right - n, t, right, t + n);
        put(corners[2], right - n, b - n, right, b);
        put(corners[3], l, b - n, l + n, b);
        put(sides[0], l, t + n, l + n, b - n);
        put(sides[1], l + n, t, right - n, t + n);
        put(sides[2], right - n, t + n, right, b - n);
        put(sides[3], l + n, b - n, right - n, b);
        QColor middle = color;
        middle.setAlphaF(middle.alphaF() * opacity);
        list.push_back(Shape { Shape::Rect, QPointF(l + n, t + n), QPointF(right - n, b - n), middle, QColor(), 1, {} });
    }

private:
    QColor faded(double k) const { QColor c = color; c.setAlphaF(c.alphaF() * k); return c; }

    double edge, out;
    QColor color;
    double ratio;
    std::shared_ptr<const QImage> corners[4], sides[4];
};

// ---- a tile on the page --------------------------------------------------------
struct Card
{
    Tile tile;                      // for what is in it. Where it goes is in the arrangement
    QRectF shown, from, to;         // in units
    double at = 1, ms = 220;
    bool back = false;              // overshoots a little, as the application does when a tile is let go
    Moving lift, near, corner;      // off the page, the mouse is over it, and over its button
    std::unique_ptr<ChartGroup> chart;
    std::shared_ptr<const QImage> picture;
    QSizeF size;                    // of the picture
    double scale = 0;
    bool stale = true;

    void go(const QRectF &rect, double ms, bool back = false)
    {
        if (rect == to && at < 1) return;
        to = rect;
        this->back = back;
        this->ms = ms;
        if (ms <= 0 || rect == shown) { shown = rect; at = 1; return; }
        from = shown;
        at = 0;
    }
    bool advance(double passed)
    {
        if (at >= 1) return false;
        at = std::min(1.0, at + passed / ms);
        const double u = 1 - at, k = back ? 1 - u * u * ((1.70158 + 1) * u - 1.70158) : 1 - u * u * u;
        shown = at >= 1 ? to : QRectF(from.topLeft() + (to.topLeft() - from.topLeft()) * k, from.size() + (to.size() - from.size()) * k);
        return at < 1;
    }
};

// How tiles are placed, and when those in the way move
enum class Place { Now, Stay, CloseUp };
enum class When { Live, Pause, Release };

class Page : public QWidget, public Surface
{
public:
    explicit Page(bool gpu, QWidget *parent = nullptr) : QWidget(parent)
    {
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        bar = new QScrollBar(Qt::Vertical, this);
        connect(bar, &QScrollBar::valueChanged, this, [this](int y) { viewY = y; if (grab.what != Nothing) moved(mouse, grab.shift); redraw(); });
        pause.setSingleShot(true);
        pause.setInterval(250);
        connect(&pause, &QTimer::timeout, this, [this]() { if (grab.what != Nothing && !grab.asNow) preview(pending, 220); });
        edge.setInterval(16);
        connect(&edge, &QTimer::timeout, this, [this]() { scrollAtEdge(); });
        useCanvas(gpu);
    }

    // ---- what can be chosen ----
    Place place = Place::Stay;
    When when = When::Live;
    bool newLook = true;
    bool grow = false;              // tiles do, when comparing, to show everyone
    bool animate = true;
    std::function<void(QString)> say = [](QString) {};
    static constexpr int mincols = 5;

    void setArrangement(const Arrangement &a)       // as it was saved
    {
        stopGrab();
        full = -1;
        cards.clear();
        undos.clear();
        base = a;
        for (const Tile &t : a.tiles) {
            cards.emplace_back();
            cards.back().tile = t;
        }
        if (place != Place::Now) Grid::fromNow(base, mincols);
        for (Card &c : cards) spec(c, false);
        relayout(false);
        for (Card &c : cards) { c.shown = c.to; c.at = 1; }
        bar->setValue(0);
        redraw();
    }
    const Arrangement &arrangement() const { return base; }

    void setPlace(Place p)
    {
        if (p == place) return;
        stopGrab();
        const bool was = place != Place::Now, is = p != Place::Now;
        if (was && !is) Grid::toNow(base);
        if (!was && is) Grid::fromNow(base, mincols);
        place = p;
        undos.clear();
        relayout(true);
    }
    void setLook(bool x) { newLook = x; paintAll(); }
    void setColors(const Colors &c)
    {
        colors = c;
        boxes.clear();
        for (Card &card : cards) spec(card, false);
        paintAll();
    }
    const Colors &palette() const { return colors; }
    void setSubjects(int n) { stopGrab(); subjects = n; for (Card &c : cards) spec(c, true); paintAll(); relayout(true); }
    void setGrow(bool x) { stopGrab(); grow = x; relayout(true); }

    // numbers and charts go to those of another one together
    void changeActivity()
    {
        activityWas = activity;
        activity++;
        changing.jump(0);
        changing.go(1, animate ? 300 : 0);
        for (Card &c : cards) spec(c, true);
        paintAll();
    }

    void undo()
    {
        if (undos.isEmpty() || grab.what != Nothing) return;
        base = undos.takeLast();
        relayout(true);
        say("Undone.");
    }
    void tidy()
    {
        if (place == Place::Now || grab.what != Nothing) { say("Tiles are always closed up when they are placed as they are now."); return; }
        remember();
        Grid::closeUp(base);
        Grid::closeColumns(base);
        relayout(true);
    }

    // ---- the mouse, at a point in the view. Also for checks, which have none ----
    bool pressAt(QPointF at, Qt::KeyboardModifiers shift = Qt::NoModifier)
    {
        mouse = at;
        const Hit hit = under(at);
        if (full >= 0) { return false; }
        if (hit.what == Nothing || hit.what == Button) return false;
        if (subjects > 1 && grow) { say("Tiles can't be arranged while they have grown to show who is compared."); return false; }

        grab = Grab();
        grab.what = hit.what;
        grab.tile = hit.tile;
        grab.column = hit.column;
        grab.at = grab.began = toPage(at);
        grab.shift = shift;
        grab.asNow = place == Place::Now && when == When::Live;
        if (hit.tile >= 0) grab.off = grab.at - cards[size_t(hit.tile)].shown.topLeft();
        before = base;
        for (Tile &t : before.tiles) t.geometry = cards[size_t(t.id)].to;
        pending = before;
        if (place == Place::Now) start();       // which is as soon as the button is down
        return true;
    }

    void moveTo(QPointF at, Qt::KeyboardModifiers shift = Qt::NoModifier)
    {
        mouse = at;
        if (grab.what == Nothing) { hover(at); return; }
        if (!grab.started) {
            if (QLineF(toView(grab.began), at).length() < 4) return;
            start();
        }
        moved(at, shift);
    }

    void release()
    {
        if (grab.what == Nothing) return;
        edge.stop();
        pause.stop();
        const Grab was = grab;
        grab = Grab();
        if (was.started) {
            if (was.tile >= 0) {
                Tile &t = pending.tiles[was.tile];
                t.invisible = false;
                t.placing = was.what == Body;
                t.drag = false;
                cards[size_t(was.tile)].lift.go(0, time(180));
                cards[size_t(was.tile)].stale = true;
                front = was.tile;
            }
            undos << before;
            if (undos.count() > 100) undos.removeFirst();
            base = pending;
            if (place != Place::Now && was.newColumn) base = was.inserted;
            relayout(true);
            report(was);
        }
        landing = QRectF();
        hover(mouse);
        redraw();
    }

    void cancel()
    {
        if (full >= 0) { fill(-1); return; }
        if (grab.what == Nothing) return;
        const int tile = grab.tile;
        stopGrab();
        if (tile >= 0) { cards[size_t(tile)].lift.go(0, time(180)); cards[size_t(tile)].stale = true; }
        base = before;
        for (Tile &t : base.tiles) t.drag = t.invisible = t.placing = false;
        relayout(true);
        say("Put back.");
    }

    // it fills the page, or goes back
    void fill(int tile)
    {
        full = tile;
        if (tile >= 0) { front = tile; cards[size_t(tile)].go(filled(), time(280)); }
        relayout(true);
    }

    // ---- for checks ----
    const Card &card(int i) const { return cards[size_t(i)]; }
    int count() const { return int(cards.size()); }
    double zoom() const { return fits.zoom; }
    QRectF landingZone() const { return landing; }
    QPointF toView(QPointF p) const { return (p - QPointF(0, viewY)) * fits.zoom; }
    QPointF toPage(QPointF v) const { return v / fits.zoom + QPointF(0, viewY); }
    QRectF toView(const QRectF &r) const { return QRectF(toView(r.topLeft()), r.size() * fits.zoom); }
    bool step(double ms) { return advance(ms); }
    void settle() { for (int i = 0; i < 200 && advance(50); i++) {} }
    struct Moves { int started = 0; double distance = 0; } moves; // of tiles nobody had hold of, since it was last set to nothing
    void setRatio(double r) { fixedRatio = r; boxes.clear(); paintAll(); }

    // ---- for the canvas ----
    Frame frame() override
    {
        const double ms = more && clock.isValid() ? std::min(100.0, clock.nsecsElapsed() / 1e6) : 0;
        clock.start();
        more = advance(ms);
        list.clear();
        draw(list);
        frames++;
        return { list, ++revision, nothing, colors.page };
    }
    void drawn() override { if (more) canvas->update(); }
    void paintTo(QPainter &p) override { DrawList l; draw(l); p.fillRect(rect(), colors.page); paint(p, l, 1, true); }
    void showCanvas(bool on) override { canvas->setVisible(on); }
    int frames = 0;

    std::function<void(QPoint, int)> menu = [](QPoint, int) {};

protected:
    void resizeEvent(QResizeEvent *) override
    {
        const int w = bar->sizeHint().width();
        bar->setGeometry(width() - w, 0, w, height());
        view = QRect(0, 0, width() - w, height());
        canvas->setGeometry(view);
        if (!cards.empty()) relayout(false);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton || grab.what != Nothing) return;
        pressAt(e->position(), e->modifiers());
        shape(e->position());
    }
    void mouseMoveEvent(QMouseEvent *e) override { moveTo(e->position(), e->modifiers()); }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        mouse = e->position();
        if (grab.what != Nothing) { release(); return; }
        const Hit hit = under(mouse);
        if (hit.what == Button) menu(e->globalPosition().toPoint(), hit.tile);
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override
    {
        if (full >= 0) { fill(-1); return; }
        const Hit hit = under(e->position());
        if (hit.what == Body && toPage(e->position()).y() - cards[size_t(hit.tile)].shown.top() < 130) fill(hit.tile); // its title
    }
    void leaveEvent(QEvent *) override { if (grab.what == Nothing) hover(QPointF(-1e6, -1e6)); }
    void wheelEvent(QWheelEvent *e) override { bar->setValue(bar->value() - int((e->pixelDelta().isNull() ? e->angleDelta().y() / 2 : e->pixelDelta().y()) / fits.zoom)); }
    void keyPressEvent(QKeyEvent *e) override { if (e->key() == Qt::Key_Escape) cancel(); else QWidget::keyPressEvent(e); }

private:
    enum What { Nothing, Body, Bottom, Right, Corner, Divider, Button };
    struct Hit { What what = Nothing; int tile = -1, column = -1; };
    struct Grab
    {
        What what = Nothing;
        int tile = -1, column = -1;
        QPointF began, at, off;     // on the page, and where in the tile
        Qt::KeyboardModifiers shift;
        bool started = false, asNow = false, newColumn = false;
        Arrangement inserted;       // with that new column
        double lasty = 0;
    };

    // ---- where things are ----
    double units(double pixels) const { return pixels / fits.zoom; }

    Hit under(QPointF at) const
    {
        const QPointF p = toPage(at);
        if (full >= 0) return { cards[size_t(full)].shown.contains(p) ? Body : Nothing, full, -1 };
        // as now it is 20 units inside an edge, which is 4 pixels. Otherwise it is easier to get hold of
        const double in = place == Place::Now ? 20 : units(9), out = place == Place::Now ? 0 : units(5);
        for (int i = int(cards.size()) - 1; i >= 0; i--) {
            const QRectF r = cards[size_t(i)].shown;
            if (!r.adjusted(0, 0, out, out).contains(p)) continue;
            const bool bottom = r.bottom() - p.y() < in, right = r.right() - p.x() < in;
            if (place != Place::Now && ((bottom && r.right() - p.x() < in * 2) || (right && r.bottom() - p.y() < in * 2))) return { Corner, i, -1 };
            if (r.right() - p.x() < 120 && p.y() - r.top() < 120 && r.contains(p)) return { Button, i, -1 };
            if (bottom) return { Bottom, i, -1 };
            if (right) return { Right, i, -1 };
            return { Body, i, -1 };
        }
        if (place != Place::Now) {
            double x = SPACING;
            for (int c = 0; c + 1 < shownColumns(); c++) {
                x += base.columns[c] * fits.stretch;
                if (p.x() > x && p.x() < x + SPACING) return { Divider, -1, c };
                x += SPACING;
            }
        }
        return {};
    }

    int shownColumns() const { return std::min(int(base.columns.count()), std::max(mincols, base.used())); }

    QRectF gridRect(const Arrangement &a, const Tile &t) const
    {
        return QRectF(columnLeft(a.columns, t.column, fits.stretch), SPACING + t.row * ROWHEIGHT, tileWidth(a, t, fits.stretch), t.deep * ROWHEIGHT);
    }

    QRectF filled() const { return QRectF(SPACING / 2, viewY + SPACING / 2, view.width() / fits.zoom - SPACING, view.height() / fits.zoom - SPACING); }

    // Works out where each tile goes, in its geometry
    void work(Arrangement &a, QRectF *all = nullptr) const
    {
        QRectF scene;
        if (place == Place::Now) {
            for (const Tile &t : Now::layoutItems(a, mincols, scene)) {
                Tile &to = a.tiles[t.id];
                to.column = t.column;
                to.geometry = t.geometry;
            }
            for (Tile &t : a.tiles) t.geometry = QRectF(columnLeft(a.columns, t.column, fits.stretch), t.geometry.y(), tileWidth(a, t, fits.stretch), t.geometry.height());
        } else {
            double bottom = 0;
            for (Tile &t : a.tiles) { t.geometry = gridRect(a, t); bottom = std::max(bottom, t.geometry.bottom()); }
            scene = QRectF(0, 0, 0, bottom + SPACING);
        }
        if (all) *all = scene;
    }

    // Everything goes to where the arrangement says
    void relayout(bool animated)
    {
        Arrangement a = base;
        if (grow && subjects > 1) {
            for (Tile &t : a.tiles) t.deep = wanted(t, subjects);
            if (place != Place::Now) Grid::makeRoom(a);
        }
        const Fit was = fits;
        fits = Fit::to(base, mincols, std::max(1, view.width()));
        zoomed |= was.zoom != fits.zoom;
        for (Tile &t : a.tiles) if (place == Place::Now) t.geometry = cards[size_t(t.id)].shown;
        QRectF all;
        work(a, &all);
        if (place == Place::Now) for (const Tile &t : a.tiles) base.tiles[t.id].column = t.column;
        if (place == Place::Now) base.columns = a.columns;
        tall = all.height();
        setBar();
        const bool asTheyDo = place == Place::Now;
        for (const Tile &t : a.tiles) {
            const bool back = asTheyDo && base.tiles[t.id].placing;
            base.tiles[t.id].placing = false;
            cards[size_t(t.id)].go(t.id == full ? filled() : t.geometry, animated ? time(asTheyDo ? 300 : 220) : 0, back);
        }
        redraw();
    }

    // Others go to where they would be, while something is held
    void preview(const Arrangement &a, double ms)
    {
        for (const Tile &t : a.tiles) {
            if (t.id == grab.tile) continue;
            Card &c = cards[size_t(t.id)];
            if (QLineF(c.to.topLeft(), t.geometry.topLeft()).length() > 1) { moves.started++; moves.distance += QLineF(c.to.topLeft(), t.geometry.topLeft()).length() / ROWHEIGHT; }
            c.go(t.geometry, time(ms));
        }
        redraw();
    }

    // ---- while something is held ----
    void start()
    {
        grab.started = true;
        front = grab.tile;
        if (grab.tile >= 0) {
            Card &c = cards[size_t(grab.tile)];
            c.at = 1;
            c.stale = true;
            if (grab.what == Body) {
                c.lift.go(1, time(140));
                pending.tiles[grab.tile].drag = pending.tiles[grab.tile].invisible = true;
                before.tiles[grab.tile].drag = false;
            }
        }
        landing = QRectF();
        lastLanding = QRectF();
        edge.start();
        say(grab.what == Body ? "Esc puts it back." : "");
    }

    void moved(QPointF at, Qt::KeyboardModifiers shift)
    {
        if (!grab.started) return;
        grab.at = toPage(at);
        grab.shift = shift;
        if (grab.asNow) movedAsNow();
        else if (place == Place::Now) movedLater();
        else movedOnGrid();
        redraw();
    }

    // for those who go by where tiles are at this moment
    void geometryNow(Arrangement &a) const { for (Tile &t : a.tiles) t.geometry = cards[size_t(t.id)].shown; }

    bool applyNow(Arrangement &a) // what the mouse does to it, as in ChartSpace::grabMoved()
    {
        const Tile &start = before.tiles[grab.tile];
        Tile &t = a.tiles[grab.tile];
        const QPointF by = grab.at - grab.began;
        switch (grab.what) {
        case Body: return Now::dragTo(a, grab.tile, before.columns[start.column], grab.at, landing, fits.stretch) || landing.isNull();
        case Bottom: t.deep = std::max(5, start.deep + int(by.y() / ROWHEIGHT)); return true;
        case Right:
            if (grab.shift & Qt::ShiftModifier) {
                int col = 0;
                double offset = SPACING;
                for (int i = 0; i < a.columns.count(); i++) { if (grab.at.x() > offset) col = i; offset += a.columns[i] * fits.stretch + SPACING; }
                t.span = std::max(1, col - t.column + 1); // it can go below 1 in the application
            } else {
                const int column = start.column + start.span - 1;
                a.columns[column] = std::clamp(before.columns[start.column] + int(by.x() / fits.stretch / 50) * 50, 800, 4400);
            }
            return true;
        default: return false;
        }
    }

    // lays it out, and everything goes there
    void take(Arrangement &a)
    {
        geometryNow(a);
        QRectF all;
        work(a, &all);
        tall = all.height();
        setBar();
        landing = a.tiles[grab.tile >= 0 ? grab.tile : 0].geometry;
        if (grab.what == Body || grab.what == Nothing) preview(a, 300);
        else for (const Tile &t : a.tiles) { if (t.id != grab.tile) continue; preview(a, 300); cards[size_t(t.id)].go(t.geometry, time(300)); }
    }

    void movedAsNow()
    {
        if (grab.what == Body) follow();
        geometryNow(pending);
        if (applyNow(pending)) take(pending);
        if (grab.what != Body) landing = QRectF();
    }

    // As now, but from how it was at the start, and others move later if at all
    void movedLater()
    {
        if (grab.what == Body) follow();
        Arrangement a = before;
        landing = QRectF();
        applyNow(a);
        a.tiles[grab.tile].drag = grab.what == Body;
        work(a);
        landing = a.tiles[grab.tile].geometry;
        a.tiles[grab.tile].drag = false;
        if (grab.what != Body) cards[size_t(grab.tile)].go(a.tiles[grab.tile].geometry, 0);
        settleOn(a);
    }

    void movedOnGrid()
    {
        Arrangement a = before;
        grab.newColumn = false;
        if (grab.what == Divider) {
            // what one gets the other gives, so that no others change
            int &l = a.columns[grab.column], &r = a.columns[grab.column + 1];
            const int least = std::min({ 800, l, r });
            const int by = std::clamp(int(std::lround((grab.at.x() - grab.began.x()) / fits.stretch / 20)) * 20, least - l, r - least);
            l += by;
            r -= by;
            work(a);
            pending = a;
            preview(a, 0);
            return;
        }
        Tile &t = a.tiles[grab.tile];
        Card &c = cards[size_t(grab.tile)];
        const QRectF was = before.tiles[grab.tile].geometry;
        if (grab.what == Body) {
            follow();
            const int used = std::max(mincols, before.used());
            const double right = columnLeft(before.columns, used, fits.stretch) - SPACING;
            const bool afterLast = grab.at.x() > right && used < 10, beforeFirst = grab.at.x() < SPACING && before.used() < 10;
            if (afterLast || beforeFirst) { newColumn(a, beforeFirst); return; }
            int best = 0;
            double nearest = 1e9;
            const int most = std::max(0, std::max(used, t.span) - t.span);
            for (int i = 0; i <= most; i++) {
                const double off = std::abs(columnLeft(a.columns, i, fits.stretch) - c.shown.left());
                if (off < nearest) { nearest = off; best = i; }
            }
            t.column = best;
            // close to where it was is where it was, before it lines up with anything else
            const bool home = best == before.tiles[grab.tile].column && std::abs(c.shown.top() - was.top()) < 1.5 * ROWHEIGHT;
            if (!home) t.row = Grid::rowFor(before, t, c.shown.top());
        } else {
            QRectF r = was;
            if (grab.what != Right) r.setBottom(std::max(r.top() + 5 * ROWHEIGHT, was.bottom() + grab.at.y() - grab.began.y()));
            if (grab.what != Bottom) r.setRight(std::max(r.left() + 400, was.right() + grab.at.x() - grab.began.x()));
            t.deep = std::max(5, int(std::lround(r.height() / ROWHEIGHT)));
            if (grab.what != Bottom) {
                double nearest = 1e9;
                for (int s = 1; t.column + s <= std::max(mincols, before.used()); s++) {
                    Tile w = t;
                    w.span = s;
                    const double off = std::abs(gridRect(a, w).right() - r.right());
                    if (off < nearest) { nearest = off; t.span = s; }
                }
            }
            c.go(r, 0);
        }
        Grid::makeRoom(a, grab.tile);
        if (place == Place::CloseUp) Grid::closeUp(a, grab.tile);
        work(a);
        landing = a.tiles[grab.tile].geometry;
        settleOn(a);
    }

    // Beyond the first or last column. Others stay until it is let go, as the page gets another column
    void newColumn(Arrangement a, bool first)
    {
        Arrangement in = before;
        const int used = std::max(mincols, before.used());
        if (first) {
            for (Tile &t : in.tiles) t.column++;
            in.columns.insert(0, 1200);
            in.columns.removeLast();
        }
        Tile &t = in.tiles[grab.tile];
        t.column = first ? 0 : used;
        t.span = 1;
        t.row = Grid::rowFor(in, t, cards[size_t(grab.tile)].shown.top());
        Grid::makeRoom(in, grab.tile);
        if (place == Place::CloseUp) Grid::closeUp(in, grab.tile);
        grab.newColumn = true;
        grab.inserted = in;
        const double x = first ? 20 : columnLeft(before.columns, used, fits.stretch) - SPACING + 20;
        landing = QRectF(x, SPACING + t.row * ROWHEIGHT, SPACING - 40, t.deep * ROWHEIGHT);
        a = before;
        a.tiles[grab.tile].geometry = QRectF();
        settleOn(a);
    }

    // It would be like this if it was let go
    void settleOn(const Arrangement &a)
    {
        pending = a;
        if (landing == lastLanding) return;
        lastLanding = landing;
        if (when == When::Live) preview(a, 220);
        else if (when == When::Pause) pause.start();
        redraw();
    }

    void follow()
    {
        Card &c = cards[size_t(grab.tile)];
        c.at = 1;
        c.shown = c.to = QRectF(grab.at - grab.off, c.shown.size());
    }

    void scrollAtEdge()
    {
        if (grab.what == Nothing || grab.what == Divider || grab.what == Right) return;
        const double top = mouse.y(), bottom = view.height() - mouse.y(), zone = 50;
        double by = 0;
        if (place == Place::Now) {
            // as it does now: once the mouse has left the page, by a quarter of a screen. There it slides, here it jumps
            if (top <= 0) by = -view.height() / fits.zoom / 4 / 18;
            else if (bottom <= 0) by = view.height() / fits.zoom / 4 / 18;
        } else if (top < zone) by = -(zone - std::max(top, -zone)) * 0.9;
        else if (bottom < zone) by = (zone - std::max(bottom, -zone)) * 0.9;
        if (by == 0) return;
        if (by > 0) { tall = std::max(tall, viewY + view.height() / fits.zoom + 400); setBar(); }
        bar->setValue(bar->value() + int(by));
    }

    void stopGrab()
    {
        edge.stop();
        pause.stop();
        grab = Grab();
        landing = lastLanding = QRectF();
    }

    void remember() { undos << base; }

    void report(const Grab &was)
    {
        if (was.what == Divider) { say("Two columns changed width. Undo with ⌘Z."); return; }
        int others = 0;
        double rows = 0;
        for (const Tile &t : before.tiles) {
            if (t.id == was.tile) continue;
            const double by = QLineF(t.geometry.topLeft(), cards[size_t(t.id)].to.topLeft()).length() / ROWHEIGHT;
            if (by > 0.1) { others++; rows += by; }
        }
        say(others ? QString("%1 other%2 moved as a result, by %3 rows in all. Undo with ⌘Z.").arg(others).arg(others == 1 ? " tile" : " tiles").arg(rows, 0, 'f', 0) : "Nothing else moved. Undo with ⌘Z.");
    }

    // ---- what is under the mouse ----
    void hover(QPointF at)
    {
        const Hit hit = under(at);
        for (int i = 0; i < int(cards.size()); i++) {
            Card &c = cards[size_t(i)];
            c.near.go(hit.tile == i, time(150));
            c.corner.go(hit.tile == i && hit.what == Button, time(100));
        }
        const int was = divider;
        divider = hit.what == Divider ? hit.column : -1;
        shape(at);
        if (was != divider || hit.tile != hovered || hit.what != hoveredWhat) redraw();
        hovered = hit.tile;
        hoveredWhat = hit.what;
    }

    void shape(QPointF at)
    {
        const What what = grab.what != Nothing ? grab.what : under(at).what;
        const Qt::CursorShape c = full >= 0 ? Qt::ArrowCursor : what == Bottom ? Qt::SizeVerCursor : what == Right ? Qt::SizeHorCursor : what == Divider ? Qt::SplitHCursor : what == Corner ? Qt::SizeFDiagCursor
            : what == Body && place != Place::Now ? (grab.what == Body ? Qt::ClosedHandCursor : Qt::OpenHandCursor) : Qt::ArrowCursor;
        if (cursor().shape() != c) setCursor(c);
    }

    // ---- drawing ----
    double time(double ms) const { return animate ? ms : 0; }
    double ratio() const { return fixedRatio > 0 ? fixedRatio : devicePixelRatioF(); }
    void redraw() { canvas->update(); }
    void paintAll() { for (Card &c : cards) c.stale = true; redraw(); }

    void useCanvas(bool gpu)
    {
        if (canvas) canvas->deleteLater();
        animate = gpu;
        canvas = gpu ? newRhiCanvas(this, this, [this]() { useCanvas(false); say("The GPU could not be used, so QPainter is drawing and nothing is animated."); }) : newPainterCanvas(this, this);
        canvas->setAttribute(Qt::WA_TransparentForMouseEvents);
        canvas->setGeometry(view);
        canvas->lower();
        canvas->show();
    }

    void setBar()
    {
        const int most = std::max(0, int(std::ceil(tall - view.height() / fits.zoom)));
        if (grab.what == Nothing || most > bar->maximum()) bar->setRange(0, most);
        bar->setPageStep(int(view.height() / fits.zoom));
        bar->setSingleStep(ROWHEIGHT);
    }

    void spec(Card &c, bool animated)
    {
        if (kindOf(c.tile) != Kind::Chart) return;
        if (!c.chart) { c.chart.reset(new ChartGroup); c.chart->add(); animated = false; }
        c.chart->scene()->setAnimated(animate);
        c.chart->scene()->setSpec(chartOf(c.tile, colors, activity, subjects), animated && animate);
    }

    bool advance(double ms)
    {
        bool going = false;
        for (Card &c : cards) {
            going |= c.advance(ms);
            going |= c.lift.advance(ms);
            going |= c.near.advance(ms);
            going |= c.corner.advance(ms);
            if (c.chart && c.chart->moving()) going |= c.chart->advance(ms);
        }
        if (changing.now() < 1) {
            going |= changing.advance(ms);
            for (Card &c : cards) if (!c.chart) c.stale = true;
        }
        if (!going && front >= 0 && grab.what == Nothing && full < 0) front = -1;
        return going;
    }

    void refresh(Card &c)
    {
        const double scale = fits.zoom * ratio();
        if (c.picture && !c.stale && c.size == c.shown.size() && c.scale == scale) return;
        QImage image(QSize(std::max(1, int(std::lround(c.shown.width() * scale))), std::max(1, int(std::lround(c.shown.height() * scale)))), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        p.scale(scale, scale);
        const bool flat = !newLook && c.lift.target() > 0; // only its name, when it is dragged
        if (flat) {
            p.setPen(Qt::white);
            p.setFont(fontOf(74));
            p.drawText(QPointF(40, 88), c.tile.name);
        } else paintContents(p, c.tile, c.shown.size(), colors, activityWas, activity, changing.now(), subjects);
        p.end();
        c.picture = std::make_shared<const QImage>(image.convertToFormat(QImage::Format_RGBA8888_Premultiplied));
        c.size = c.shown.size();
        c.scale = scale;
        c.stale = false;
    }

    const Box &box(const QString &name, double radius, double blur, QColor color)
    {
        auto &b = boxes[name];
        if (!b) b.reset(new Box(radius, blur, color, ratio()));
        return *b;
    }

    void block(DrawList &l, const QRectF &r, QColor c, double opacity = 1) { c.setAlphaF(c.alphaF() * opacity); l.push_back(Shape { Shape::Rect, r.topLeft(), r.bottomRight(), c, QColor(), 1, {} }); }
    void line(DrawList &l, QPointF a, QPointF b, QColor c, double width, double opacity) { c.setAlphaF(c.alphaF() * opacity); l.push_back(Shape { Shape::Line, a, b, c, QColor(), width, {} }); }

    void drawLanding(DrawList &l)
    {
        if (landing.isNull() || grab.what == Nothing || grab.what == Divider) return;
        const QRectF r = toView(landing);
        QColor soft = colors.marker;
        soft.setAlpha(45);
        if (newLook) box("landing", 8, 0, soft).draw(l, r, 1);
        else block(l, r, colors.card, 0.45);
    }

    // Over the others when they have not made way for it
    void drawLandingEdge(DrawList &l)
    {
        if (landing.isNull() || grab.what == Nothing || grab.what == Divider || (!newLook && when == When::Live)) return;
        const QRectF r = toView(landing);
        const double w = 2.5;
        for (const QLineF &e : { QLineF(r.topLeft(), r.topRight()), QLineF(r.topRight(), r.bottomRight()), QLineF(r.bottomRight(), r.bottomLeft()), QLineF(r.bottomLeft(), r.topLeft()) }) {
            const QPointF along = (e.p2() - e.p1()) / std::max(1.0, e.length()) * w / 2;
            line(l, e.p1() - along, e.p2() + along, colors.marker, w, 0.9);
        }
    }

    void drawCard(DrawList &l, Card &c)
    {
        const QRectF seen(QPointF(0, 0), QSizeF(view.size()));
        QRectF at = toView(c.shown);
        if (!at.adjusted(-60, -60, 60, 60).intersects(seen)) return;
        const double r = ratio(), up = c.lift.now();
        at.moveTopLeft(QPointF(std::round(at.x() * r) / r, std::round((at.y() - (newLook ? 3 * up : 0)) * r) / r));
        refresh(c);

        if (newLook) {
            QColor shade(0, 0, 0, colors.shadow), deep(0, 0, 0, std::min(255, colors.shadow * 2));
            box("shadow", 8, 6, shade).draw(l, at.translated(0, 1.5), (1 - up) * 0.55 * (1 + 0.5 * c.near.now()));
            box("lifted", 8, 22, deep).draw(l, at.translated(0, 12), up * 0.8);
            box("card", 8, 0, colors.card).draw(l, at, 1);
        } else {
            const bool flat = c.lift.target() > 0;
            box("edge", 3.5, 0, colors.card.darker(105)).draw(l, at, 1);
            box(flat ? "dragged" : "plain", 3.5, 0, flat ? colors.accent : colors.card).draw(l, flat ? at : at.adjusted(0.7, 0.7, -0.7, -0.7), 1);
        }
        l.push_back(Picture { c.picture, QRectF(at.topLeft(), QSizeF(c.picture->size()) / r) });

        if (c.chart && (newLook || c.lift.target() <= 0)) {
            const QRectF in(30, 125, c.shown.width() - 60, c.shown.height() - 150);
            if (in.width() > 100 && in.height() > 100) {
                c.chart->setGrain(1 / fits.zoom);
                c.chart->scene()->setRect(QRectF(QPointF(0, 0), in.size()));
                const size_t first = l.size();
                l.push_back(Clip { QRectF(QPointF(0, 0), in.size()) });
                c.chart->draw(l, QRectF(QPointF(0, 0), in.size()));
                ChartEngine::place(l, first, at.topLeft() + in.topLeft() * fits.zoom, fits.zoom);
                l.push_back(Clip {});
            }
        }

        // its button is there when the mouse is, and always as it is now
        const double shown = newLook ? c.near.now() * (1 - up) : c.lift.target() > 0 ? 0 : 1;
        if (shown > 0) {
            const QPointF middle(at.right() - 15, at.top() + 14);
            if (c.corner.now() > 0) { QColor ring = colors.text; ring.setAlphaF(0.12 * c.corner.now()); l.push_back(Shape { Shape::Ellipse, middle - QPointF(11, 11), middle + QPointF(11, 11), ring, QColor(), 1, {} }); }
            QColor dot = colors.text;
            dot.setAlphaF(shown * (0.55 + 0.45 * c.corner.now()));
            for (int i = -1; i <= 1; i++) l.push_back(Shape { Shape::Ellipse, middle + QPointF(i * 5 - 1.6, -1.6), middle + QPointF(i * 5 + 1.6, 1.6), dot, QColor(), 1, {} });
        }
        if (newLook && place != Place::Now && shown > 0 && full < 0)
            for (int i = 1; i <= 2; i++) line(l, QPointF(at.right() - 4 - 4 * i, at.bottom() - 4), QPointF(at.right() - 4, at.bottom() - 4 - 4 * i), colors.text, 1.4, 0.5 * shown);
    }

    void draw(DrawList &l)
    {
        if (cards.empty()) return;
        drawLanding(l);
        for (int i = 0; i < int(cards.size()); i++) if (i != front) drawCard(l, cards[size_t(i)]);

        // the columns that a divider is between
        const int c = grab.what == Divider ? grab.column : divider;
        if (c >= 0) {
            const Arrangement &a = grab.what == Divider ? pending : base;
            const double x = toView(QPointF(columnLeft(a.columns, c + 1, fits.stretch) - SPACING / 2, 0)).x();
            line(l, QPointF(x, 0), QPointF(x, view.height()), colors.marker, 3, 0.9);
        }
        drawLandingEdge(l);
        if (front >= 0) drawCard(l, cards[size_t(front)]);
    }

    Arrangement base, before, pending; // as it is, as it was when something was taken hold of, and as it would be
    QVector<Arrangement> undos;
    std::vector<Card> cards;
    Fit fits;
    bool zoomed = false;
    double tall = 0;
    int viewY = 0, front = -1, full = -1, divider = -1, hovered = -1;
    What hoveredWhat = Nothing;
    Grab grab;
    QRectF landing, lastLanding;
    QPointF mouse;
    QTimer pause, edge;

    int subjects = 1, activity = 0, activityWas = 0;
    Moving changing = 1;
    Colors colors = Colors::light();
    std::map<QString, std::unique_ptr<Box>> boxes;

    QScrollBar *bar;
    QWidget *canvas = nullptr;
    QRect view;
    double fixedRatio = 0;
    DrawList list, nothing;
    quint64 revision = 0;
    bool more = false;
    QElapsedTimer clock;
};

#endif
