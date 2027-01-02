// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_engine_tests_h
#define GC_engine_tests_h

#include "ChartView.h"
#include "offscreen.h"
#include "specs.h"

#include <QDate>
#include <QDir>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QTemporaryDir>
#include <QtTest/qtestmouse.h>

struct Rides { Ride typical, stress; };

inline int gl_failed = 0, gl_checked = 0;
inline void check(bool ok, const QString &what)
{
    gl_checked++;
    if (!ok) gl_failed++;
    printf("%s\t%s\n", ok ? "pass" : "FAIL", qPrintable(what));
    fflush(stdout);
}
inline bool near(double a, double b, double by = 1e-6) { return std::abs(a - b) <= by; }
inline void finish(ChartScene &s) { for (int i = 0; i < 100 && s.advance(16); i++) {} }
inline DrawList drawn(const ChartScene &s) { DrawList l; s.draw(l); return l; }
inline DrawList over(const ChartScene &s)
{
    DrawList l;
    s.drawOverlay(l);
    for (const auto &i : l) if (std::holds_alternative<Curve>(i)) { check(false, "there is a curve over a chart, where the GPU draws none"); break; }
    return l;
}
inline bool writes(const DrawList &l, const QString &what)
{
    return std::any_of(l.begin(), l.end(), [&](const auto &d) { const Text *t = std::get_if<Text>(&d); return t && t->text == what; });
}
// one series of a chart, with a chart to itself
inline ChartSpec laneOf(const ChartSpec &from, int i)
{
    ChartSpec one = from;
    one.series = { from.series[i] };
    one.axes.removeIf([&](const AxisSpec &a) { return a.vertical && a.id != from.series[i].yaxis; });
    one.markers.clear();
    one.bands.clear();
    return one;
}
inline const QColor gl_ground(30, 30, 30);

inline void testText()
{
    Offscreen gpu;
    for (double ratio : { 0.45, 0.6, 1.0, 1.3, 1.5, 2.0 }) {
        gpu.size(QSize(700, 220), ratio);
        DrawList list;
        int i = 0;
        for (double angle : { 0.0, -90.0, 90.0, -45.0, 30.0 }) for (double size : { 8.0, 12.0 }) {
            QFont f = QApplication::font();
            f.setPointSizeF(size);
            list.push_back(Text { "Power 1234.5 Wÿ", f, i % 2 ? QColor("#ffaa00") : QColor(Qt::white), QPointF(40.3 + i * 66, 110.7), Qt::AlignLeft | Qt::AlignVCenter, angle });
            i++;
        }
        // less than 1 is a tile on an Overview, drawn smaller than it is
        const Difference d = difference(gpu.reference(list, gl_ground), gpu.image(list, gl_ground), gl_ground);
        check(d.worst <= 3, QString("text is as QPainter draws it, at pixel ratio %1: no pixel is more than %2 of 255 apart").arg(ratio).arg(d.worst));
    }

    // more than the texture it starts with can hold, and then a pointer moving for a long time
    gpu.size(QSize(1200, 900), 2);
    DrawList many;
    for (int i = 0; i < 1200; i++) many.push_back(Text { QString("Text %1").arg(i * 7919), QApplication::font(), Qt::white, QPointF(i % 15 * 80 + 2, i / 15 * 11 + 2) });
    int worst = difference(gpu.reference(many, gl_ground), gpu.image(many, gl_ground), gl_ground).worst;
    for (int i = 0; i < 4000; i++) gpu.draw({}, { Text { QString::number(i * 1.37), QApplication::font(), Qt::white, QPointF(5, 5) } }, gl_ground, false);
    worst = std::max(worst, difference(gpu.reference(many, gl_ground), gpu.image(many, gl_ground), gl_ground).worst);
    check(worst <= 3, QString("it still is when there is a lot of it: no pixel is more than %1 of 255 apart").arg(worst));
}

inline Curve line(const Ride &r, const char *name, QSize size, double from, double to)
{
    Curve c;
    c.x = r.data->column(0);
    c.y = r.data->column(r.column(name));
    c.clip = QRectF(QPointF(0, 0), size);
    c.sx = { from, size.width() / (to - from), 0 };
    c.sy = { c.y->lowest(), -size.height() * 0.9 / (c.y->highest() - c.y->lowest()), size.height() * 0.95 };
    c.color = QColor("#ffaa00");
    return c;
}

inline void testThinning(const Rides &rides)
{
    Offscreen gpu;
    double worst = 0, ink = 0;
    int thinned = 0;
    QString which;
    for (const Ride *r : { &rides.typical, &rides.stress }) for (QSize size : { QSize(200, 150), QSize(400, 200) }) for (double ratio : { 1.0, 2.0 }) {
        gpu.size(size, ratio);
        for (const char *name : { "WATTS", "HR", "ALT", "KPH", "SLOPE", "CAD", "NM" }) {
            Curve c = line(*r, name, size, 0, r->data->column(0)->highest());
            if (curveSamples(c, ratio).bucket == 1) continue;
            thinned++;
            const QImage few = gpu.image({ c }, gl_ground);
            c.bucket = 1;
            const Difference d = difference(gpu.image({ c }, gl_ground), few, gl_ground);
            if (d.visible > worst) which = QString("%1 at %2 wide, ratio %3, bucket %4").arg(name).arg(size.width()).arg(ratio).arg(curveSamples(line(*r, name, size, 0, r->data->column(0)->highest()), ratio).bucket);
            worst = std::max(worst, d.visible);
            ink = std::max(ink, std::abs(1 - d.ink));
        }
    }
    check(thinned > 10 && worst < 2, QString("%1 thinned lines look like the full ones: at most %2% of drawn pixels differ (%3)").arg(thinned).arg(worst, 0, 'f', 2).arg(which));
    check(ink < 0.02, QString("and are as heavy, to %1%").arg(ink * 100, 0, 'f', 2));

    // zoom in until every sample is drawn. Where the bucket changes, draw that view both ways
    gpu.size(QSize(400, 200), 2);
    int changes = 0, last = 0;
    double jump = 0;
    for (double span = 18000; span > 600; span *= 0.97) {
        Curve c = line(rides.stress, "WATTS", QSize(400, 200), 0, span);
        const int bucket = curveSamples(c, 2).bucket;
        if (last && bucket != last) {
            changes++;
            c.bucket = last;
            const QImage before = gpu.image({ c }, gl_ground);
            c.bucket = bucket;
            jump = std::max(jump, difference(before, gpu.image({ c }, gl_ground), gl_ground).visible);
        }
        last = bucket;
    }
    check(changes >= 1 && last == 1 && jump < 1, QString("zooming in changes level %1 times, by at most %2% of drawn pixels").arg(changes).arg(jump, 0, 'f', 2));

    // one sample in a hundred thousand
    std::vector<double> x, y;
    for (int i = 0; i < 100000; i++) { x.push_back(i); y.push_back(i == 54321 ? 1000 : i == 77777 ? -1000 : i % 7); }
    for (int i = 30000; i < 33000; i++) y[size_t(i)] = std::nan("");
    const auto cy = Column::make(std::move(y));
    bool kept = true, gaps = true;
    for (int bucket = 4; bucket <= 4096; bucket *= 2) {
        bool high = false, low = false, gap = false;
        for (uint32_t i : cy->thinned(bucket)) { high |= i == 54321; low |= i == 77777; gap |= std::isnan((*cy)[int(i)]); }
        kept &= high && low;
        gaps &= gap;
    }
    check(kept, "a peak and a trough of one sample survive every bucket from 4 to 4096");
    check(gaps, "and so does a gap");
}

// what the renderers take from whatever makes the lists
inline void testColumns()
{
    Offscreen gpu;
    gpu.size(QSize(200, 100), 1);
    const Scale across { 0, 1, 0 }, down { 0, 1, 0 };
    const QRectF all(0, 0, 200, 100);

    // a point of a column that is made where another was. The base stays, as when the mouse moves
    const DrawList base { Shape { Shape::Line, QPointF(0, 90), QPointF(200, 90), Qt::black, QColor(), 1, {} } }; // or it is made again each time
    gpu.draw(base, {}, Qt::white);
    std::vector<const Column*> seen;
    int again = 0, wrong = 0;
    for (int i = 0; i < 200 && again < 5; i++) {
        const double at = 10 + i % 18 * 10; // the first is not moved, as what is sent is relative to it
        Points p { Column::make({ 0, at }), Column::make({ 50, 50 }), {}, across, down, all };
        p.size = 8;
        p.color = Qt::black;
        again += std::count(seen.begin(), seen.end(), p.x.get()) > 0;
        seen.push_back(p.x.get());
        QImage image;
        gpu.draw(base, { p }, Qt::white, false, &image);
        wrong += qGray(image.pixel(int(at), 50)) > 50;
    }
    check(again > 0 && !wrong, QString("a column made where one was before it is drawn with its own values: %1 were, %2 wrong").arg(again).arg(wrong));

    Curve c;
    c.x = Column::make({ 0, 50, 100, 150, 200 });
    c.y = Column::make({ 10, 20, 10 });
    c.sx = across;
    c.sy = down;
    c.clip = all;
    c.color = Qt::black;
    check(curveSamples(c, 1).count == 3, "a curve has as many samples as the shortest of its columns");
    c.low = Column::make({ 50, 50 });
    check(curveSamples(c, 1).count == 2, "and so does a band");
}

inline QList<ChartSpec> rowsOf(const ChartSpec &from, int rows, double each);
inline void testCopies(const Rides &rides)
{
    Offscreen gpu;
    gpu.size(QSize(1000, 500), 2);
    ChartScene s;
    s.setRect(QRectF(0, 0, 1000, 500));
    s.setSpec(rideSpec(rides.stress), false);
    const qint64 start = RhiRenderer::sampleBytesSent(); // by the tests before this one
    gpu.draw(drawn(s), over(s), gl_ground);
    const qint64 first = RhiRenderer::sampleBytesSent();
    const int made = Column::created();
    const qint64 samples = rides.stress.data->column(0)->count();
    check(first - start <= samples * 4 * 11, QString("the stress ride is sent once: %1 KB for 10 series and their times").arg((first - start) / 1024));

    auto use = [&]() {
        for (int i = 0; i < 30; i++) { s.move(QPointF(100 + i * 25, 250)); gpu.draw({}, over(s), gl_ground, false); }
        s.zoomTo("time", { 3000, 4000 });
        while (s.advance(16)) gpu.draw(drawn(s), over(s), gl_ground);
        s.press(QPointF(400, 250));
        for (int i = 0; i < 20; i++) { s.move(QPointF(400 + i * 5, 250)); gpu.draw(drawn(s), over(s), gl_ground); }
        s.release(QPointF(500, 250));
        s.resetZoom();
        while (s.advance(16)) gpu.draw(drawn(s), over(s), gl_ground);
        for (int w = 1000; w > 300; w -= 50) { s.setRect(QRectF(0, 0, w, 300)); gpu.draw(drawn(s), over(s), gl_ground); }
        s.setRect(QRectF(0, 0, 1000, 500));
    };
    use();
    const qint64 levels = RhiRenderer::sampleBytesSent() - first;
    // a bucket of 4 leaves half the samples, each with its time, and every larger one half as many again
    check(levels <= samples * 4 * 10 * 2, QString("thinned levels are sent when first needed, %1 KB in all").arg(levels / 1024));
    const qint64 before = RhiRenderer::sampleBytesSent();
    use();
    check(RhiRenderer::sampleBytesSent() == before, "after that hover, zoom, selection and resizing send nothing");

    // rows of it
    ChartGroup g;
    ChartSpec all = rideSpec(rides.stress);
    for (SeriesSpec &s : all.series) s.moment = s.x;
    g.setCount(15);
    g.setShape(15, false);
    g.share(QRectF(0, 0, 1000, 15 * 170), false);
    const QList<ChartSpec> rows = rowsOf(all, 15, 1200);
    for (int i = 0; i < 15; i++) g.scene(i)->setSpec(rows[i], false);
    g.arrange();
    for (int down = 0; down < 15 * 170; down += 500) { g.share(QRectF(0, -down, 1000, 15 * 170), false); DrawList l; g.draw(l, QRectF(0, 0, 1000, 500)); gpu.draw(l, {}, gl_ground); }
    check(RhiRenderer::sampleBytesSent() - before <= samples * 4 * 10 * 2, QString("rows of a ride send no more than one chart of it, %1 KB").arg((RhiRenderer::sampleBytesSent() - before) / 1024));

    ChartScene other;
    other.setRect(QRectF(500, 0, 500, 500));
    other.setSpec(rideSpec(rides.stress), false);
    DrawList both = drawn(s);
    other.draw(both);
    gpu.draw(both, {}, gl_ground);
    check(RhiRenderer::sampleBytesSent() == before, "nor does a second chart of the same ride");
    check(Column::created() == made, "and no column of samples was made");
}

inline void testShapes()
{
    Offscreen gpu;
    for (double ratio : { 1.0, 2.0 }) {
        gpu.size(QSize(1000, 600), ratio);
        ChartScene s;
        s.setRect(QRectF(0, 0, 1000, 600));
        s.setSpec(shapesSpec(), false);
        const Difference d = difference(gpu.reference(drawn(s), gl_ground), gpu.image(drawn(s), gl_ground), s.spec().theme.background);
        // dashes are measured along x by one and along the line by the other
        check(d.visible < 6 && near(d.ink, 1, 0.03), QString("shapes look as QPainter draws them at pixel ratio %1: %2% of drawn pixels differ, weight %3").arg(ratio).arg(d.visible, 0, 'f', 2).arg(d.ink, 0, 'f', 3));
    }
    // cards, their shadows and outlines. One is smaller than its corners
    for (double ratio : { 1.0, 2.0 }) {
        gpu.size(QSize(1000, 600), ratio);
        auto card = [](QRectF r, QColor color, double radius, double blur, double ring) { Shape c { Shape::Card, r.topLeft(), r.bottomRight(), color }; c.radius = radius; c.blur = blur; c.ring = ring; return c; };
        const DrawList cards { card(QRectF(40, 40, 300, 200), QColor("#c0ffffff"), 8, 0, 0), card(QRectF(400, 40, 300, 200), QColor(255, 255, 255, 120), 8, 6, 0), card(QRectF(40, 320, 300, 200), QColor(255, 255, 255, 160), 8, 22, 0),
                               card(QRectF(400, 320, 300, 200), Qt::white, 8, 0, 2.5), card(QRectF(800, 60, 10, 90), Qt::white, 8, 0, 0) };
        const Difference d = difference(gpu.reference(cards, gl_ground), gpu.image(cards, gl_ground), gl_ground);
        check(d.visible < 2 && near(d.ink, 1, 0.01), QString("cards look as QPainter draws them at pixel ratio %1: %2% of drawn pixels differ, the most by %3, weight %4").arg(ratio).arg(d.visible, 0, 'f', 2).arg(d.worst).arg(d.ink, 0, 'f', 3));
        // made larger and moved as part of a page
        DrawList placed = { card(QRectF(10, 10, 100, 60), Qt::white, 4, 3, 0) }, large = { card(QRectF(40, 50, 200, 120), Qt::white, 8, 6, 0) };
        place(placed, 0, QPointF(20, 30), 2);
        check(difference(gpu.image(placed, gl_ground), gpu.image(large, gl_ground), gl_ground).worst == 0, "and are as large as the page they are on");
    }
    // On a tile a line may be thinner than a pixel. Those of the grid fade, as with QPainter, but data does not
    gpu.size(QSize(1000, 600), 0.25);
    DrawList thin;
    for (int i = 0; i < 8; i++) thin.push_back(Shape { Shape::Line, QPointF(20, 30 + 60 * i), QPointF(980, 75 + 60 * i), Qt::white, {}, 1 + i * 0.25 });
    const Difference t = difference(gpu.reference(thin, gl_ground), gpu.image(thin, gl_ground), gl_ground);
    check(near(t.ink, 1, 0.05), QString("lines thinner than a pixel fade as with QPainter: weight %1").arg(t.ink, 0, 'f', 3));
    Curve slope;
    slope.x = Column::make({ 0, 1 });
    slope.y = Column::make({ 0, 1 });
    slope.clip = QRectF(0, 0, 1000, 600);
    slope.sx = { 0, 960, 20 };
    slope.sy = { 0, 45, 300 };
    slope.color = Qt::white;
    auto ink = [&](double width) { slope.width = width; const QImage none = gpu.image({}, Qt::black), seen = gpu.image({ slope }, Qt::black); double sum = 0;
                                   for (int y = 0; y < seen.height(); y++) for (int x = 0; x < seen.width(); x++) sum += qRed(seen.pixel(x, y)) - qRed(none.pixel(x, y)); return sum; };
    const double hair = ink(1), pixel = ink(4);
    check(near(hair, pixel, pixel * 0.01) && pixel > 0, QString("but data is never thinner than one: weight %1").arg(hair / pixel, 0, 'f', 3));

    // half an hour at a tenth of a pixel, far from the start of a long series
    std::vector<double> x, y;
    for (int i = 0; i < 2000; i++) { x.push_back(1.7e12 + i * 1000.0); y.push_back(i % 2); }
    gpu.size(QSize(400, 200), 2);
    Curve c;
    c.x = Column::make(std::move(x));
    c.y = Column::make(std::move(y));
    c.clip = QRectF(0, 0, 400, 200);
    c.sx = { 1.7e12 + 1500000, 400 / 5000.0, 0 };
    c.sy = { 0, -150, 180 };
    c.color = Qt::white;
    c.width = 2;
    const Difference d = difference(gpu.reference({ c }, gl_ground), gpu.image({ c }, gl_ground), gl_ground);
    check(d.visible < 1, QString("dates in milliseconds are exact when zoomed to 5 seconds: %1% differ").arg(d.visible, 0, 'f', 2));
}

// a chart on a page that has been scrolled, so that only part of it can be seen
// a chart that is part of a page is laid out by itself, then moved to its place and made smaller
inline void testPlaced(const Rides &rides)
{
    Offscreen alone, page;
    const QPoint at(130, 70);
    const QVector<QPair<QString, ChartSpec>> all { { "a ride", rideSpec(rides.typical, 7, true) }, { "a scatter", scatterSpec(rides.typical) }, { "zones", zonesSpec(rides.typical) }, { "shapes", shapesSpec() },
                                                   { "stacked bars", barsSpec(ChartSpec::Stacked) }, { "a pie", pieSpec() }, { "markers", markedSpec() }, { "a comparison", comparedSpec() } };
    for (const auto &c : all) for (double k : { 0.22, 0.5, 1.0 }) {
        ChartScene s;
        s.setRect(QRectF(0, 0, 1000, 600));
        s.setSpec(c.second, false);
        const QPointF middle = s.plot().center();
        if (s.press(middle - QPointF(150, 100))) { s.move(middle + QPointF(80, 90)); s.release(middle + QPointF(80, 90)); }
        s.move(middle);
        DrawList list { Clip { s.rect() } };
        s.draw(list);
        s.drawOverlay(list);

        alone.size(QSize(1000, 600), 2 * k);
        page.size(QSize(1200, 700), 2);
        const QImage was = alone.image(list, gl_ground);
        // something before it, which must stay where it is
        DrawList both { Shape { Shape::Rect, QPointF(0, 0), QPointF(10, 10), Qt::red, QColor(), 1, {} } };
        both.insert(both.end(), list.begin(), list.end());
        place(both, 1, QPointF(at), k);
        const QImage all = page.image(both, gl_ground), now = all.copy(QRect(at * 2, was.size()));
        const Difference d = difference(was, now, gl_ground), q = difference(alone.reference(list, gl_ground), page.reference(both, gl_ground).copy(QRect(at * 2, was.size())), gl_ground);
        check(d.visible == 0 && all.pixelColor(5, 5) == QColor(Qt::red), QString("%1 on a page at %2 is as it was by itself, %3% apart").arg(c.first).arg(k).arg(d.visible, 0, 'f', 2));
        check(q.visible < 0.5, QString("and so it is when QPainter draws both, %1% apart").arg(q.visible, 0, 'f', 2));
    }

    // those of a tile share the mouse, but have a release that comes after they have gone
    ChartGroup group;
    int told = 0;
    QObject::connect(&group, &ChartGroup::changed, &group, [&](int) { told++; });
    group.setCount(2);
    for (int i = 0; i < 2; i++) { group.scene(i)->setRect(QRectF(500 * i, 0, 500, 400)); group.scene(i)->setSpec(scatterSpec(rides.typical), false); }
    const QPointF on = group.scene(0)->plot().center();
    check(group.press(on) && group.move(on + QPointF(500, 50)) && !group.scene(1)->selecting() && told > 0, "a drag that leaves a chart stays with it");
    group.setCount(1);
    check(!group.release(on), "and a release does nothing once the charts have changed");
    group.press(on);
    group.forget();
    check(!group.release(on), "or once the page has taken the mouse");
}

inline void testClips(const Rides &rides)
{
    Offscreen gpu;
    const QSize size(800, 400);
    for (double ratio : { 1.0, 2.0 }) {
        gpu.size(size, ratio);
        Curve area = line(rides.typical, "WATTS", size, 0, 7200), over = line(rides.typical, "HR", size, 0, 7200);
        area.fill = true;
        area.base = size.height();
        area.color = QColor("#ffaa00");
        area.bottom = QColor(0, 0, 255);
        Points dots;
        dots.x = over.x; dots.y = over.y; dots.sx = over.sx; dots.sy = over.sy; dots.clip = over.clip;
        dots.size = 7;
        dots.color = QColor(Qt::green);
        for (const QRectF &seen : { QRectF(100, 120, 300, 90), QRectF(0, 0, 800, 100), QRectF(500, 150, 900, 900) }) {
            const QString what = QString("ratio %1, %2 by %3").arg(ratio).arg(seen.width()).arg(seen.height());
            const std::pair<const char*, DrawList> kinds[] = { { "a line", { Clip { seen }, over } }, { "a fill", { Clip { seen }, area } }, { "points", { Clip { seen }, dots } } };
            for (const auto &[name, list] : kinds) {
                const QImage image = gpu.image(list, gl_ground);
                const QRect in = QRectF(seen.topLeft() * ratio, seen.size() * ratio).toAlignedRect();
                int out = 0, inside = 0;
                for (int y = 0; y < image.height(); y++) for (int x = 0; x < image.width(); x++)
                    if (image.pixelColor(x, y).rgb() != gl_ground.rgb()) (in.contains(x, y) ? inside : out)++;
                check(out == 0 && inside > 0, QString("%1 is only drawn where it can be seen, %2: %3 pixels in, %4 out").arg(name, what).arg(inside).arg(out));
            }
        }
        // and what can be seen is the same as if all of it could
        const QRect part = QRect(QPoint(0, 100) * ratio, QSize(800, 200) * ratio);
        const QImage all = gpu.image({ area, over }, gl_ground).copy(part), some = gpu.image({ Clip { QRectF(0, 100, 800, 200) }, area, over }, gl_ground).copy(part);
        check(all == some, QString("and looks as it does when all of it can, at ratio %1").arg(ratio));
        // scrolled half off the top
        Curve up = area;
        up.clip.translate(0, -200);
        up.base -= 200;
        up.sy.pixel -= 200;
        const QImage scrolled = gpu.image({ up }, gl_ground), still = gpu.image({ area }, gl_ground);
        const int half = int(200 * ratio);
        int worst = 0;
        for (int y = 0; y < half; y++) for (int x = 0; x < still.width(); x++) {
            const QColor a = still.pixelColor(x, y + half), b = scrolled.pixelColor(x, y);
            worst = std::max({ worst, std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue()) });
        }
        check(worst <= 3, QString("a fill fades the same when it is half off the page, at ratio %1: no pixel is more than %2 of 255 apart").arg(ratio).arg(worst));
    }
}

// each point may have a colour of its own, which a selection still takes from those outside it
inline void testPointColors()
{
    Offscreen gpu;
    const QSize size(400, 100);
    const std::vector<QColor> want { QColor("#ff0000"), QColor("#123456"), QColor("#000000"), QColor("#ffffff"), QColor("#00ff01"), QColor("#808080") };
    std::vector<double> x, y, colors;
    for (size_t i = 0; i < want.size(); i++) { x.push_back(double(i)); y.push_back(1); colors.push_back(i == 5 ? NAN : double(want[i].rgb() & 0xffffff)); }
    Points dots;
    dots.x = Column::make(std::move(x));
    dots.y = Column::make(std::move(y));
    dots.colors = Column::make(std::move(colors));
    dots.sx = { 0, 60, 40 };
    dots.sy = { 1, 1, 50 };
    dots.clip = QRectF(QPointF(0, 0), size);
    dots.size = 20;
    dots.symbol = Symbol::Square;
    dots.color = QColor("#808080"); // of the last, which has none
    dots.unselected = QColor("#404040");
    dots.selection = QRectF(0, 0, 130, 100);
    for (bool selecting : { false, true }) {
        dots.selecting = selecting;
        gpu.size(size, 2);
        QImage painted(size * 2, QImage::Format_ARGB32_Premultiplied);
        painted.setDevicePixelRatio(2);
        painted.fill(gl_ground);
        { QPainter p(&painted); paint(p, { dots }, 2); }
        const QImage drawn = gpu.image({ dots }, gl_ground);
        for (const auto &[name, image] : { std::pair<const char*, const QImage&>("GPU", drawn), { "QPainter", painted } })
            for (size_t i = 0; i < want.size(); i++) {
                const QColor is = image.pixelColor(QPoint(40 + 60 * int(i), 50) * 2), should = selecting && i > 1 ? dots.unselected : want[i];
                check(is.rgb() == should.rgb(), QString("point %1 is %2 with the %3%4: %5").arg(i).arg(should.name(), name, selecting ? ", selecting" : "", is.name()));
            }
    }
}

inline void testPictures()
{
    Offscreen gpu;
    for (double ratio : { 1.0, 1.5, 2.0 }) {
        gpu.size(QSize(600, 300), ratio);
        auto made = std::make_shared<QImage>(QSize(200, 120) * ratio, QImage::Format_ARGB32_Premultiplied);
        made->fill(Qt::transparent);
        {
            QPainter p(made.get());
            p.setRenderHint(QPainter::Antialiasing);
            p.scale(ratio, ratio);
            p.setBrush(QColor(255, 120, 0, 128));
            p.drawEllipse(QRectF(5, 5, 90, 90));
            p.setPen(Qt::white);
            p.drawText(QPointF(20, 110), "Painted 123");
        }
        const Picture one { made, QRectF(QPointF(20, 30), QSizeF(200, 120)) };
        Picture two = one, big = one;
        two.rect.translate(180, 60);    // over the first
        two.opacity = 0.5;
        big.rect = QRectF(420, 20, 300, 180); // stretched, and over the edge
        // between shapes and text, in the order that they are given
        const DrawList list { Shape { Shape::Rect, QPointF(0, 0), QPointF(300, 90), QColor("#204060") }, one, Text { "over", QApplication::font(), Qt::white, QPointF(60, 60) }, two,
                              Clip { QRectF(400, 0, 200, 100) }, big, Clip {}, Shape { Shape::Rect, QPointF(10, 40), QPointF(60, 60), QColor(Qt::red) } };
        const qint64 before = gpu.renderer->counters().pictureBytes;
        const Difference d = difference(gpu.reference(list, gl_ground), gpu.image(list, gl_ground), gl_ground);
        check(d.visible < 0.2 && near(d.ink, 1, 0.01), QString("pictures look as QPainter draws them at pixel ratio %1: %2% of drawn pixels differ, the most by %3").arg(ratio).arg(d.visible, 0, 'f', 2).arg(d.worst));
        const Difference sharp = difference(gpu.reference({ one }, gl_ground), gpu.image({ one }, gl_ground), gl_ground);
        check(sharp.worst <= 3, QString("and are sharp: no pixel is more than %1 of 255 apart").arg(sharp.worst));
        for (int i = 0; i < 20; i++) { two.rect.translate(3, 1); gpu.draw({ one, two }, { two }, gl_ground); }
        const qint64 sent = gpu.renderer->counters().pictureBytes - before;
        check(sent == made->sizeInBytes(), QString("one is sent once, however often it is drawn or moved: %1 KB").arg(sent / 1024));
    }
    // each made where the last may have been
    bool right = true;
    for (int i = 0; i < 50; i++) {
        auto p = std::make_shared<QImage>(20, 20, QImage::Format_ARGB32_Premultiplied);
        const QColor c(i * 5, 255 - i * 5, 100);
        p->fill(c);
        right &= gpu.image({ Picture { p, QRectF(0, 0, 40, 40) } }, gl_ground).pixelColor(10, 10) == c;
    }
    check(right, "one that takes the place of another is not mistaken for it");

    // a new one each time the mouse moves, over something that does not change
    auto still = std::make_shared<QImage>(20, 20, QImage::Format_ARGB32_Premultiplied);
    still->fill(Qt::red);
    const DrawList under { Picture { still, QRectF(0, 0, 40, 40) } };
    gpu.draw(under, {}, gl_ground);
    for (int i = 0; i < 50; i++) {
        auto p = std::make_shared<QImage>(20, 20, QImage::Format_ARGB32_Premultiplied);
        p->fill(Qt::blue);
        gpu.draw(under, { Picture { p, QRectF(100, 0, 40, 40) } }, gl_ground, false);
    }
    QImage after;
    gpu.draw(under, {}, gl_ground, false, &after);
    check(gpu.renderer->counters().pictures == 1 && after.pixelColor(10, 10) == QColor(Qt::red), QString("those that followed the mouse are let go: %1 held").arg(gpu.renderer->counters().pictures));

    // many lines over each other need more room than a few do
    const auto lines = [&](int many) {
        ChartSpec c;
        c.theme = darkTheme();
        c.legend = ChartSpec::Nowhere;
        c.axes << AxisSpec { "x", "x", AxisSpec::Linear, false, false, QColor("#a0a0a0") } << AxisSpec { "y", "y", AxisSpec::Linear, true, false, QColor("#a0a0a0") };
        for (int i = 0; i < many; i++) {
            SeriesSpec s;
            s.id = s.name = QString::number(i);
            s.xaxis = "x";
            s.yaxis = "y";
            s.x = 0;
            s.y = 1;
            s.color = QColor::fromHsv(i * 5, 255, 255);
            s.data = numbers({ { 0, 1, 2 }, { double(i), 40.0 - i, double(i) } });
            c.series << s;
        }
        ChartScene s;
        s.setRect(QRectF(0, 0, 300, 90));
        s.setSpec(c, false);
        return drawn(s);
    };
    gpu.draw(lines(40), {}, gl_ground, true);
    const int most = gpu.renderer->counters().textures;
    QImage few;
    const DrawList two = lines(2);
    gpu.draw(two, {}, gl_ground, true, &few);
    const Difference same = difference(gpu.reference(two, gl_ground), few, gl_ground);
    check(most >= 10 && gpu.renderer->counters().textures == 1 && same.visible < 6, QString("%1 textures for 40 lines, and then %2 for 2, %3% differ").arg(most).arg(gpu.renderer->counters().textures).arg(same.visible, 0, 'f', 2));
}

inline void testMouse(const Rides &rides)
{
    ChartScene s;
    s.setRect(QRectF(0, 0, 1200, 600));
    s.setSpec(rideSpec(rides.typical), false);
    const QRectF p = s.plot();
    {
        bool named = s.spec().series.size() == 7 && near(s.nameRect("WATTS").left(), p.left(), 0.01);
        QVector<QRectF> rects;
        for (const SeriesSpec &x : s.spec().series) {
            const QRectF r = s.nameRect(x.id);
            named &= r.bottom() < s.plot().top() && s.rect().contains(r) && r.contains(s.eyeRect(x.id));
            for (const QRectF &o : rects) named &= !o.intersects(r.adjusted(0, 0.01, 0, -0.01));
            rects << r;
        }
        check(named, "names: each of 7 series has one above the plot, from its left, with an eye, and none is over another");
    }

    // hover on a line chart
    s.move(p.center());
    check(near(s.readout("").split(':')[0].toInt(), 1), "hover: the time is known, " + s.readout(""));
    bool all = true;
    for (const SeriesSpec &x : s.spec().series) all &= !s.readout(x.id).isEmpty();
    check(all, "hover: and a value for every series");
    const double at = 3600;
    check(s.readout("WATTS").toDouble() == (*rides.typical.data->column(rides.typical.column("WATTS")))[int(at)], "hover: which is that of the nearest sample");
    int marks = 0, texts = 0;
    for (const auto &i : over(s)) { if (auto e = std::get_if<Shape>(&i)) marks += e->kind == Shape::Ellipse; if (std::get_if<Text>(&i)) texts++; }
    check(marks == 7, "hover: with a marker on each");
    check(texts == 7 + 2 + 2, "hover: a number for each, where that is, and the pointer's value on the axes that are seen, " + QString::number(texts));
    s.leave();
    check(s.readout("WATTS").isEmpty(), "leave: the values are cleared");

    // one y axis, of the curve in front
    {
        const auto seen = [&]() { QStringList l; for (const AxisSpec &a : s.spec().axes) if (a.vertical && !s.axisRect(a.id).isEmpty()) l << a.id; return l.join(" "); };
        const auto lines = [&]() { QVector<QColor> l; for (const auto &i : drawn(s)) if (auto c = std::get_if<Curve>(&i)) l << c->color; return l; };
        const auto grid = [&]() { QVector<double> l; for (const auto &i : drawn(s)) if (auto g = std::get_if<Shape>(&i)) if (g->kind == Shape::Line && g->color == s.spec().theme.grid) l << g->a.y(); return l; };
        const QVector<double> first = grid();
        const QString front = s.spec().series[0].yaxis;
        check(seen() == front && s.inFront() == &s.spec().series[0], "front: only the y axis of the first series is seen, " + seen());
        check(s.move(s.nameRect("HR").center()) == ChartScene::Everything && seen() == "HR", "front: pointing at a name shows its axis instead, " + seen());
        check(lines().last() == s.spec().find("HR")->color, "front: and draws its curve over the others");
        check(s.plot() == p, "front: and the plot stays where it is");
        check(!first.isEmpty() && grid() != first, "front: and the grid is that of the axis");
        check(s.move(p.center()) == ChartScene::Everything && seen() == front && grid() == first, "front: as it was when the pointer leaves");
        s.move(s.nameRect("HR").center());
        check(s.leave() == ChartScene::Everything && seen() == front, "front: also when it leaves the chart");
        s.setHidden(s.spec().series[0].id, true);
        check(seen() == s.spec().series[1].yaxis, "front: the next is in front when the first is hidden, " + seen());
        s.setHidden(s.spec().series[0].id, false);
        finish(s);
    }

    // over an axis
    {
        const auto w = rides.typical.data->column(rides.typical.column("WATTS"));
        const auto axis = [&](double level) { const Range r = s.range("WATTS"); return QPointF(s.axisRect("WATTS").center().x(), p.bottom() - (level - r.from) / r.span() * p.height()); };
        int more = 0;
        for (int i = 0; i < w->count(); i++) more += (*w)[i] > 250.5;
        check(s.move(axis(250.5)) == ChartScene::Everything && s.along() == "WATTS", "axis: the pointer is on it");
        const QStringList parts = s.beyond().section(' ', 0, 0).split(':');
        const int said = parts.value(0).toInt() * 3600 + parts.value(1).toInt() * 60 + parts.value(2).toInt();
        check(near(said, more, 3), QString("axis: it says how long was above, %1 for %2 s").arg(s.beyond()).arg(more));
        double sum = 0, high = 1e9;
        bool lit = false, grey = true;
        for (const auto &i : drawn(s)) {
            if (const Shape *b = std::get_if<Shape>(&i)) if (b->kind == Shape::Rect && near(b->a.x(), p.left(), 0.01) && b->b.x() > p.left() + 1 && b->b.x() < p.center().x() && b->b.y() <= p.bottom() + 0.01) { sum += b->b.x() - b->a.x(); high = std::min(high, b->a.y()); }
            if (const Curve *c = std::get_if<Curve>(&i)) lit |= c->color == s.spec().find("WATTS")->color && near(c->clip.bottom(), axis(250.5).y(), 0.5);
        }
        for (const auto &i : drawn(s)) if (const Curve *c = std::get_if<Curve>(&i)) if (!c->fill && near(c->clip.bottom(), p.bottom(), 1)) grey &= c->color != s.spec().find("WATTS")->color;
        check(sum > 0 && lit && grey, "axis: with bars along it, and only what is above the pointer in color");
        {
            // as many of each whole number, so every bar but those at the ends is as long
            std::vector<double> xs, ys;
            for (int i = 0; i < 4000; i++) { xs.push_back(i); ys.push_back(i % 400); }
            ChartSpec c = rideSpec(rides.typical, 1);
            c.series[0].data = Dataset::make({ Column::make(std::move(xs)), Column::make(std::move(ys)) });
            c.series[0].x = 0; c.series[0].y = 1;
            ChartScene even;
            even.setRect(s.rect());
            even.setSpec(c, false);
            even.move(QPointF(even.axisRect(c.series[0].yaxis).center().x(), even.plot().center().y()));
            std::vector<double> longs;
            for (const auto &i : drawn(even)) if (const Shape *b = std::get_if<Shape>(&i)) if (b->kind == Shape::Rect && near(b->a.x(), even.plot().left(), 0.01) && b->b.x() > b->a.x() + 1 && b->b.x() < even.plot().center().x()) longs.push_back(b->b.x() - b->a.x());
            double least = 1e9, most = 0;
            for (size_t i = 1; i + 1 < longs.size(); i++) { least = std::min(least, longs[i]); most = std::max(most, longs[i]); }
            check(longs.size() > 20 && near(least, most, 0.01), QString("axis: whole numbers are spread evenly over the bars, %1 of %2 to %3").arg(longs.size()).arg(least).arg(most));
        }
        {
            // a stop in the recording is not time at the value before it
            std::vector<double> xs, ys;
            for (int i = 0; i < 200; i++) { xs.push_back(i < 100 ? i : 5000 + i); ys.push_back(i % 2 ? 100 : 300); }
            ChartSpec c = rideSpec(rides.typical, 1);
            c.series[0].data = Dataset::make({ Column::make(std::move(xs)), Column::make(std::move(ys)) });
            c.series[0].x = 0; c.series[0].y = 1;
            ChartScene stop;
            stop.setRect(s.rect());
            stop.setSpec(c, false);
            stop.move(QPointF(stop.axisRect(c.series[0].yaxis).center().x(), stop.plot().center().y()));
            check(stop.beyond().startsWith("0:01:40 ") && stop.beyond().endsWith(" 50%"), "axis: a stop in the recording is no time at a value, " + stop.beyond());
        }
        {
            const int was = s.spreadsMade();
            for (int i = 0; i < 10; i++) { s.move(axis(200 + 10 * i)); drawn(s); s.beyond(); }
            check(s.spreadsMade() == was, QString("axis: it is worked out once for what is seen, %1").arg(s.spreadsMade() - was));
        }
        check(s.move(axis(300)) == ChartScene::Everything, "axis: moving along it draws the curves again, as they are lit above it");
        s.move(p.center());
        check(s.along().isEmpty() && s.beyond().isEmpty(), "axis: until the pointer leaves");
        s.key(Qt::Key_A, false);
        const QString first = s.beyond();
        for (int i = 0; i < 10; i++) s.key(Qt::Key_Up, false);
        check(!first.isEmpty() && s.beyond() != first && s.sentence().endsWith(s.beyond()), "axis: the keyboard goes there too, " + s.sentence());
        s.key(Qt::Key_Escape, false);
        check(s.along().isEmpty(), "axis: and escape leaves it");
    }

    // names
    s.press(s.eyeRect("CAD").center());
    s.release(s.eyeRect("CAD").center());
    finish(s);
    check(s.hidden("CAD") && s.opacity("CAD") == 0, "names: a click on the eye hides a series");
    s.move(p.center());
    check(s.readout("CAD").isEmpty(), "names: and it has no value");
    s.press(s.eyeRect("CAD").center());
    s.release(s.eyeRect("CAD").center());
    finish(s);
    check(!s.hidden("CAD"), "names: another shows it");
    {
        const auto click = [&](QPointF at) { s.press(at); s.release(at); finish(s); };
        const auto name = [&](const char *id) { const QRectF r = s.nameRect(id); return QPointF(r.right() - 3, r.center().y()); };
        const auto greys = [&]() { int n = 0; for (const auto &i : drawn(s)) if (auto c = std::get_if<Curve>(&i)) n += c->color == s.spec().theme.grid; return n; };
        const auto says = [&](const QString &what) { return writes(over(s), what); };
        s.move(name("HR"));
        check(greys() == 6, QString("names: the others are grey while one is pointed at, %1").arg(greys()));
        click(name("HR"));
        s.move(p.center());
        check(s.inFront()->id == "HR" && !s.hidden("HR") && greys() == 0, "names: a click keeps it in front, and hides nothing");
        s.setHidden("HR", true);
        check(s.inFront()->id == "WATTS" && s.nameRect("HR").isValid(), "names: one that is hidden is not in front, and keeps its name");
        click(name("HR"));
        check(!s.hidden("HR"), "names: a click anywhere on it brings it back");
        click(name("HR"));
        s.move(p.center());
        check(s.inFront()->id == "WATTS", "names: another click on what was kept lets it go");
        check(says(s.readout("CAD")) && !s.readout("CAD").isEmpty(), "names: the value at the pointer is with the name");
        s.leave();
        s.press(QPointF(p.left() + p.width() * 0.25, 60)); s.move(QPointF(p.left() + p.width() * 0.5, 90)); s.release(QPointF(p.left() + p.width() * 0.5, 90));
        s.leave();
        const double mean = s.stats("HR").meany;
        bool found = false;
        for (const auto &i : over(s)) if (auto x = std::get_if<Text>(&i)) { bool ok; const double v = x->text.toDouble(&ok); found |= ok && std::abs(v - mean) < 0.51; }
        check(found, QString("names: and the average of what is selected when it is not there, %1").arg(mean));
        s.letGo();

        // a tile with room for three
        ChartScene low;
        low.setAnimated(false);
        low.setRect(QRectF(0, 0, 420, 180));
        ChartSpec tile = s.spec();
        tile.tile = true;
        low.setSpec(tile, false);
        const auto count = [&]() { QStringList l; for (const SeriesSpec &x : low.spec().series) if (low.nameRect(x.id).isValid()) l << x.id; return l; };
        const QStringList before = count();
        check(before.size() >= 2 && before.size() < 7 && before.contains("WATTS"), "names: only those that fit are on a small tile, with that in front, " + before.join(" "));
        const QString other = low.spec().series.last().id;
        low.setFront(other);
        check(!before.contains(other) && count().contains(other) && count().size() == before.size(), "names: whichever that is, " + count().join(" "));
        low.setRect(QRectF(0, 0, 160, 400));
        const QStringList left = count();
        const QRectF with = low.plot();
        ChartSpec bare = low.spec();
        bare.legend = ChartSpec::Nowhere;
        low.setSpec(bare, false);
        check(left.isEmpty() && with == low.plot(), "names: and none when it is too narrow, where the plot has the room");
    }

    // select a range
    const QPointF a = p.topLeft() + QPointF(p.width() * 0.25, 50), b = p.topLeft() + QPointF(p.width() * 0.5, 90);
    check(s.press(a), "select: a press on the plot is accepted");
    s.move(QPointF((a.x() + b.x()) / 2, 60));
    s.move(b);
    s.release(b);
    const auto stats = s.stats("WATTS");
    check(s.selecting() && near(stats.minx, 1800, 2) && near(stats.maxx, 3600, 2), QString("select: dragging selects %1 to %2 s").arg(stats.minx).arg(stats.maxx));
    {
        const auto w = rides.typical.data->column(rides.typical.column("WATTS"))->values();
        double n = 0, sum = 0, low = 1e9, high = -1e9, sx = 0, sxx = 0, sxy = 0;
        for (int i = int(stats.minx); i <= int(stats.maxx); i++) { const double y = w[size_t(i)]; n++; sum += y; low = std::min(low, y); high = std::max(high, y); sx += i; sxx += double(i) * i; sxy += i * y; }
        check(stats.count == n && near(stats.meany, sum / n) && stats.miny == low && stats.maxy == high && near(stats.slope, (n * sxy - sx * sum) / (n * sxx - sx * sx), 1e-9), "select: its statistics are right");
    }
    bool grey = false;
    for (const auto &i : drawn(s)) if (auto c = std::get_if<Curve>(&i)) grey |= c->selecting && near(c->from, a.x(), 1) && near(c->to, b.x(), 1);
    check(grey, "select: what is outside is drawn grey");
    const QPointF mid = s.selection().center();
    s.press(mid);
    s.move(mid + QPointF(p.width() * 0.25, 0));
    s.release(mid + QPointF(p.width() * 0.25, 0));
    check(near(s.stats("WATTS").minx, 3600, 3) && near(s.stats("WATTS").maxx, 5400, 3), "select: dragging the selection moves it");
    // the first press and release of a double click are an ordinary click
    auto twice = [&](QPointF at) { s.press(at); s.release(at); s.doubleClick(at); s.release(at); };
    twice(s.selection().center());
    finish(s);
    check(near(s.range("time").from, 3600, 3) && near(s.range("time").to, 5400, 3), "zoom: a double click on the selection zooms to it");

    // pan and zoom
    s.press(p.center());
    s.hold();
    s.move(p.center() + QPointF(p.width() / 2, 0));
    s.release(p.center() + QPointF(p.width() / 2, 0));
    check(near(s.range("time").from, 2700, 5) && near(s.range("time").span(), 1800, 5), "pan: hold and drag moves the chart");
    check(!s.wheel(p.center(), 1, false), "wheel: it is left for the page to scroll");
    const double under = 2700 + 1800 * 0.25;
    s.wheel(p.topLeft() + QPointF(p.width() * 0.25, 10), 2, true);
    finish(s);
    check(near(s.range("time").span(), 1800 * 0.64, 5) && near(s.range("time").from + s.range("time").span() * 0.25, under, 5), "wheel: with a modifier it zooms about the pointer");
    twice(p.center());
    finish(s);
    check(s.range("time") == Range { 0, 7200 }, "zoom: a double click elsewhere shows everything");
    s.press(a); s.move(b); s.release(b);
    s.press(p.bottomLeft() + QPointF(5, -5)); s.release(p.bottomLeft() + QPointF(5, -5));
    check(s.selecting() && s.pinned() && near(*s.pinned(), 7200 * 5 / p.width(), 1), "pin: a click pins a moment, and leaves what is selected");
    {
        const auto w = rides.typical.data->column(rides.typical.column("WATTS"));
        const auto says = [&](const QString &what) { return writes(over(s), what); };
        const auto at = [&](double t) { return QPointF(p.left() + p.width() * t / 7200, p.center().y()); };
        const auto click = [&](QPointF q) { s.press(q); s.release(q); };
        check(s.letGo() != ChartScene::Nothing && !s.pinned() && s.selecting(), "escape: lets go of the pin first");
        s.letGo();
        check(!s.selecting(), "escape: then of what is selected");
        s.setFront("HR");
        s.letGo();
        check(s.inFront()->id == "WATTS", "escape: then of the curve that was kept in front");
        s.zoomTo("time", { 1000, 2000 });
        finish(s);
        s.letGo();
        finish(s);
        check(s.range("time") == Range { 0, 7200 }, "escape: then of the zoom");
        check(s.letGo() == ChartScene::Nothing, "escape: and there is nothing left");

        click(at(1000));
        const int one = int(std::lround(*s.pinned()));
        s.leave();
        check(says(s.spec().axis("WATTS")->decimals ? QString::number((*w)[one]) : QString::number(std::lround((*w)[one]))), QString("pin: its values are with the names when the pointer is not there, %1").arg((*w)[one]));
        int other = one + 900;
        while (std::lround((*w)[other]) == std::lround((*w)[one])) other++;
        s.move(at(other));
        const int there = int(std::lround(s.readout("").section(':', 0, 0).toInt() * 3600 + s.readout("").section(':', 1, 1).toInt() * 60 + s.readout("").section(':', 2, 2).toInt()));
        const long by = std::lround((*w)[there]) - std::lround((*w)[one]);
        check(says((by < 0 ? QString(QChar(0x2212)) : QString("+")) + QString::number(std::abs(by))), QString("pin: and the difference from them when it is, %1").arg(by));
        check(s.sentence().contains("from the pin") && s.sentence().contains("Heartrate") | s.sentence().contains(s.spec().find("HR")->name), "words: they say the same, " + s.sentence());
        // a double click on what is selected zooms, and pins nothing
        s.press(a); s.move(b); s.release(b);
        const double had = *s.pinned();
        twice(s.selection().center());
        finish(s);
        check(s.range("time").span() < 7000 && s.pinned() == had, "pin: the first click of a double click moves no pin");
        while (s.letGo() != ChartScene::Nothing) finish(s);

        // all of it with the keyboard
        s.leave();
        s.key(Qt::Key_Right, false);
        check(near(s.readout("").section(':', 0, 0).toInt(), 1), "keys: the pointer starts in the middle, " + s.readout(""));
        const QString first = s.readout("");
        s.key(Qt::Key_Right, false);
        const QString second = s.readout("");
        s.key(Qt::Key_Left, false);
        check(second > first && s.readout("") == first, "keys: right and left move it, " + second);
        for (int i = 0; i < 20; i++) s.key(Qt::Key_Right, true);
        const auto k = s.stats("WATTS");
        check(s.selecting() && near(k.minx, 3600, 40) && near(k.maxx - k.minx, 720, 5), QString("keys: with shift they pick a stretch, %1 to %2").arg(k.minx).arg(k.maxx));
        s.key(Qt::Key_Enter, false);
        finish(s);
        check(near(s.range("time").span(), 720, 5) && !s.selecting(), "keys: enter zooms to it");
        s.key(Qt::Key_Enter, false);
        check(s.pinned().has_value(), "keys: and pins when nothing is selected");
        s.key(Qt::Key_Down, false);
        check(s.inFront()->id == "HR", "keys: down brings the next to the front");
        s.key(Qt::Key_H, false);
        check(s.hidden("HR") && s.inFront()->id == "WATTS", "keys: h hides that in front");
        check(!s.key(Qt::Key_Up, false), "keys: up is not wanted at the first");
        s.key(Qt::Key_Down, false);
        check(!s.hidden(s.inFront()->id) && s.inFront()->id != "WATTS", "keys: down goes past one that is hidden, to " + s.inFront()->id);
        s.key(Qt::Key_Up, false);
        s.setHidden("HR", false);
        int most = 0;
        while (s.key(Qt::Key_Escape, false) && most < 10) { finish(s); most++; }
        check(most > 1 && most < 10 && !s.pinned() && s.range("time") == Range { 0, 7200 } && s.readout("").isEmpty(), QString("keys: escape lets go of it all, in %1").arg(most));
    }
    s.setRect(QRectF(100, 50, 1200, 600));
    check(s.plot() == p.translated(100, 50), "a chart that is moved is not laid out again");

    // scatter
    ChartScene c;
    c.setRect(QRectF(0, 0, 900, 600));
    c.setSpec(scatterSpec(rides.typical), false);
    const int sample = 1000;
    const QPointF dot = c.position("power", sample);
    c.move(dot + QPointF(1, 1));
    const auto pick = c.picked();
    const QPointF found = c.position(pick.series, pick.sample) - dot - QPointF(1, 1);
    check(pick.sample >= 0 && found.manhattanLength() <= 3, "scatter: the nearest point is found");
    check(!c.readout(pick.series).isEmpty() && !c.readout("").isEmpty(), "scatter: and it has its values");
    c.press(dot); c.release(dot);
    check(c.clicked().sample >= 0 && !c.selecting(), "scatter: a click on a point is reported");
    c.move(c.plot().topLeft() + QPointF(3, 3));
    check(c.picked().sample < 0, "scatter: nothing is found far from any point");
    const QPointF from = c.plot().center() - QPointF(100, 80), to = c.plot().center() + QPointF(100, 80);
    c.press(from); c.move(to); c.release(to);
    const double width = c.selection().width();
    const auto k = c.stats("power");
    check(k.count > 0 && k.r2 >= 0 && k.r2 <= 1 && k.see > 0, QString("scatter: a rectangle gives r² %1 and see %2 for %3 points").arg(k.r2, 0, 'f', 3).arg(k.see, 0, 'f', 2).arg(k.count));
    check(c.wheel(c.plot().center(), 1, false) && c.selection().width() > width, "scatter: the wheel makes the selection larger");
    c.zoomToSelection();
    finish(c);
    check(c.range("hr").span() < 60 && c.range("power").span() < 400, "scatter: zoom changes both axes");

    // bars
    ChartScene z;
    z.setRect(QRectF(0, 0, 800, 400));
    z.setSpec(zonesSpec(rides.typical), false);
    z.move(QPointF(z.position("first", 2).x(), z.plot().center().y()));
    check(z.readout("") == "Z3" && !z.readout("first").isEmpty() && !z.readout("second").isEmpty(), "bars: there is a value for every bar of the category");
}

inline int count(const DrawList &l, Shape::Kind kind) { int n = 0; for (const auto &i : l) if (auto s = std::get_if<Shape>(&i)) n += s->kind == kind; return n; }
inline QStringList words(const DrawList &l) { QStringList out; for (const auto &i : l) if (auto t = std::get_if<Text>(&i)) out << t->text; return out; }

// what the User, Python and R charts need that the rides do not
inline void testKinds()
{
    Offscreen gpu;
    gpu.size(QSize(900, 500), 2);
    const auto looks = [&](const ChartScene &s, const QString &what) {
        const Difference d = difference(gpu.reference(drawn(s), gl_ground), gpu.image(drawn(s), gl_ground), s.spec().theme.background);
        check(d.visible < 6 && near(d.ink, 1, 0.03), QString("%1: the GPU draws what QPainter does, %2% of drawn pixels differ, weight %3").arg(what).arg(d.visible, 0, 'f', 2).arg(d.ink, 0, 'f', 3));
    };
    const auto show = [&](ChartScene &s, const ChartSpec &c) { s.setRect(QRectF(0, 0, 900, 500)); s.setSpec(c, false); };

    // bars
    ChartScene side, stack, percent;
    show(side, barsSpec(ChartSpec::Grouped));
    show(stack, barsSpec(ChartSpec::Stacked));
    show(percent, barsSpec(ChartSpec::Percent));
    check(side.range("minutes") == Range { -5, 50 }, "bars: the axis has zero, the lowest and the highest");
    check(stack.range("minutes") == Range { -5, 100 }, "stacked bars: the axis has the highest stack, and what is below zero");
    check(percent.range("minutes") == Range { 0, 100 }, "percent bars: the axis is 0 to 100");
    const auto top = [](const ChartScene &s, const QString &id, int i) { const Range r = s.shown("minutes"); return r.from + (s.plot().bottom() - s.position(id, i).y()) / s.plot().height() * r.span(); };
    check(near(top(stack, "b1", 1), 92, 1e-6) && near(top(stack, "b2", 0), 85, 1e-6) && near(top(stack, "b2", 2), -5, 1e-6), "stacked bars: each starts where the last one ends, and one below zero goes down from it");
    check(near(top(percent, "b0", 0), 100 * 30 / 85.0, 1e-6) && near(top(percent, "b2", 0), 100, 1e-6), "percent bars: each is its share");
    const QStringList names = words(drawn(side));
    check(names.contains("Z1") && names.contains("(blank)") && names.contains("Z3") && names.contains("4"), "bars: a category with no name is blank, and one that was not named has its number");
    stack.move(QPointF(stack.position("b0", 3).x(), stack.plot().center().y()));
    check(stack.readout("") == "4" && stack.readout("b0") == "10" && stack.readout("b1").isEmpty() && stack.readout("b2") == "5", "stacked bars: each has its value, and none where it is missing");
    stack.setAnimated(false);
    stack.setHidden("b0", true);
    finish(stack);
    check(near(top(stack, "b1", 1), 42, 1e-6), "stacked bars: they close up when one is hidden");
    looks(side, "bars");
    looks(percent, "percent bars");

    // however many there are, each can be seen and some have their names
    for (int many : { 400, 3000 }) {
        ChartSpec lots = barsSpec(ChartSpec::Grouped);
        lots.series.resize(1);
        lots.legend = ChartSpec::Nowhere;
        lots.series[0].data = numbers({ std::vector<double>(size_t(many), 10.0) });
        lots.axes[0].categories.clear();
        for (int i = 0; i < many; i++) lots.axes[0].categories << QString::number(i);
        ChartScene thin;
        show(thin, lots);
        int seen = 0, bad = 0;
        double last = -1;
        for (const auto &item : drawn(thin)) {
            if (const Shape *s = std::get_if<Shape>(&item)) if (s->kind == Shape::Rect && s->color == lots.series[0].color) { seen++; bad += s->b.x() - s->a.x() < 0.999; }
            if (const Text *t = std::get_if<Text>(&item)) { bool number; const int n = t->text.toInt(&number); if (number && t->align & Qt::AlignTop) last = std::max(last, double(n)); }
        }
        check(seen == many && !bad && last > 0.9 * many, QString("%1 bars: %2 are drawn, %3 are too narrow, and the last name is %4").arg(many).arg(seen).arg(bad).arg(last));
    }

    // dates have a line where a week starts, on the day that it is told
    for (const int weekstart : { 0, 6 }) {
        ChartSpec weeks;
        weeks.axes << AxisSpec { "date", "Date", AxisSpec::Date, false, false, QColor("#a0a0a0") } << AxisSpec { "y", "y", AxisSpec::Linear, true, false, QColor("#ffaa00") };
        weeks.axes[0].weekstart = weekstart;
        const double june = QDate(1900, 1, 1).daysTo(QDate(2026, 6, 24));
        SeriesSpec s;
        s.id = s.name = "s";
        s.xaxis = "date";
        s.yaxis = "y";
        s.data = numbers({ { june, june + 10, june + 20, june + 30, june + 40 }, { 9, 1, std::nan(""), 3, 9 } }); // the ends are not selected below
        s.x = 0;
        s.y = 1;
        weeks.series << s;
        ChartScene dates;
        show(dates, weeks);
        int right = 0, wrong = 0;
        for (const QString &w : words(drawn(dates))) if (const QDate d = QLocale::c().toDate(w, "dd MMM yy").addYears(100); d.isValid()) (d.dayOfWeek() == (weekstart ? 7 : 1) ? right : wrong)++;
        check(right > 2 && !wrong, QString("dates: weeks start on day %1, %2 do and %3 don't").arg(weekstart).arg(right).arg(wrong));

        // a value that is missing is left out of the statistics, and a line through two points is exact
        const auto all = [&]() { const QRectF p = dates.plot(); dates.press(p.topLeft() + QPointF(1, 5)); dates.move(p.center()); dates.move(p.bottomRight() - QPointF(1, 5)); dates.release(p.bottomRight() - QPointF(1, 5)); };
        all();
        const auto k = dates.stats("s");
        check(k.count == 2 && near(k.slope, 2 / 20.0, 1e-9) && near(k.r2, 1, 1e-9) && k.see == 0 && near(k.meany, 2, 1e-9), "statistics: what is missing is left out");
        weeks.series[0].data = numbers({ { june, june, june }, { 1, 2, 3 } });
        weeks.series[0].type = SeriesSpec::Scatter;
        ChartScene same;
        show(same, weeks);
        const QRectF p = same.plot();
        same.press(p.topLeft() + QPointF(1, 1)); same.move(p.center()); same.move(p.bottomRight() - QPointF(1, 1)); same.release(p.bottomRight() - QPointF(1, 1));
        const auto none = same.stats("s");
        check(none.count == 3 && none.slope == 0 && none.r2 == 0 && none.meany == 2, QString("statistics: no line when every x is the same, of %1").arg(none.count));

        // with points that are not on the line: the first of Anscombe's four, and what is published for it
        weeks.axes[0].kind = AxisSpec::Linear;
        weeks.series[0].data = numbers({ { 10, 8, 13, 9, 11, 14, 6, 4, 12, 7, 5 }, { 8.04, 6.95, 7.58, 8.81, 8.33, 9.96, 7.24, 4.26, 10.84, 4.82, 5.68 } });
        ChartScene spread;
        show(spread, weeks);
        const QRectF q = spread.plot();
        spread.press(q.topLeft() + QPointF(1, 1)); spread.move(q.center()); spread.move(q.bottomRight() - QPointF(1, 1)); spread.release(q.bottomRight() - QPointF(1, 1));
        const auto fit = spread.stats("s");
        check(fit.count == 11 && near(fit.slope, 0.500091, 1e-6) && near(fit.intercept, 3.000091, 1e-6) && near(fit.r2, 0.666542, 1e-6) && near(fit.see, 1.236603, 1e-6),
              QString("statistics: with noise, slope %1, intercept %2, r² %3 and see %4 of %5").arg(fit.slope).arg(fit.intercept).arg(fit.r2).arg(fit.see).arg(fit.count));
    }

    // as on an Overview tile, with values above them and only one axis
    ChartSpec zones = barsSpec(ChartSpec::Grouped);
    zones.series.resize(1);
    zones.series[0].data = numbers({ { 30, 50, 0, 20 } }, { "Z1", "Z2", "Z3", "Z4" });
    zones.series[0].x = zones.series[0].y = 0;
    zones.series[0].values = true;
    for (AxisSpec &a : zones.axes) if (a.vertical) { a.shown = false; a.unit = " %"; a.decimals = 0; }
    ChartScene tile;
    show(tile, zones);
    const DrawList zoned = drawn(tile);
    QStringList above;
    bool over = true;
    for (const auto &i : zoned) if (auto t = std::get_if<Text>(&i)) if (t->text.endsWith(" %")) {
        const int bar = above.isEmpty() ? 0 : above.count() == 1 ? 1 : 3; // nothing is written for zero
        above << t->text;
        over &= near(t->at.x(), tile.position("b0", bar).x(), 1) && t->at.y() < tile.position("b0", bar).y() && t->at.y() - 10 > tile.rect().top();
    }
    check(above == QStringList({ "30 %", "50 %", "20 %" }) && over, "bars: values are written above them with their unit, but not for one that is not there: " + above.join(", "));
    check(tile.axisRect("minutes").isNull() && tile.plot().left() < side.plot().left() && !words(zoned).contains("10"), "a hidden axis has no labels, and no room is left for it");
    looks(tile, "bars with values");

    // several share an area
    ChartGroup group;
    group.setCount(3);
    for (int i = 0; i < 3; i++) group.scene(i)->setSpec(barsSpec(ChartSpec::Grouped), false);
    group.share(QRectF(10, 20, 600, 300), false);
    check(group.scene(0)->rect() == QRectF(10, 20, 600, 100) && group.scene(2)->rect() == QRectF(10, 220, 600, 100), "charts share an area, one above another");
    group.share(QRectF(10, 20, 600, 300), true);
    check(group.scene(1)->rect() == QRectF(210, 20, 200, 300), "or side by side");

    // a pie
    ChartScene pie;
    show(pie, pieSpec());
    check(count(drawn(pie), Shape::Slice) == 3, "pie: a slice for each value but zero");
    pie.move(pie.position("pie", 3));
    check(pie.readout("pie") == "20" && pie.readout("pie %") == "20", "pie: hover shows a slice's value and share");
    check(pie.picked().series == "pie" && pie.picked().sample == 3 && pie.picked().y == 20, "pie: and says which slice it is");
    pie.move(pie.position("pie", 1));
    check(pie.readout("pie") == "50", "pie: and each slice is where it is drawn");
    pie.move(pie.plot().center());
    check(pie.readout("pie").isEmpty() && pie.picked().sample == -1, "pie: the hole is not a slice");
    looks(pie, "pie");
    pie.setSpec(pieSpec({ 10, 0, 0, 0 }), false);
    looks(pie, "a pie of one slice");
    // in a small one with a name, the labels of thin slices keep to the plot and clear of each other
    ChartScene little;
    ChartSpec named = pieSpec({ 94, 2, 2, 2 });
    named.panel = "Autumn";
    named.legend = ChartSpec::Nowhere;
    little.setRect(QRectF(0, 0, 160, 110));
    little.setSpec(named, false);
    const double tall = QFontMetricsF(named.theme.legend).height();
    std::vector<double> at;
    bool within = true;
    QStringList places;
    for (const auto &i : drawn(little)) if (auto t = std::get_if<Text>(&i)) places << QString("%1 at %2").arg(t->text).arg(t->at.y());
    for (const auto &i : drawn(little)) if (auto t = std::get_if<Text>(&i)) if (t->text.startsWith("Z")) {
        within &= t->at.y() - tall / 2 >= little.plot().top() - 0.01 && t->at.y() + tall / 2 <= little.plot().bottom() + 0.01;
        if (t->align & Qt::AlignRight) for (double y : at) within &= std::abs(y - t->at.y()) >= tall - 0.01;
        if (t->align & Qt::AlignRight) at.push_back(t->at.y());
    }
    check(within && at.size() == 3, QString("pie: the labels of a small one are clear of its name and of each other, in %1 to %2: ").arg(little.plot().top()).arg(little.plot().bottom()) + places.join(", "));
    pie.setSpec(pieSpec({ 60, 20, 10, 10 }), true);
    for (int i = 0; i < 4; i++) pie.advance(16);
    check(pie.moving() && count(drawn(pie), Shape::Slice) == 4, "pie: slices grow from what they were");

    // log and date axes, symbols, values and markers
    ChartScene m;
    show(m, markedSpec());
    check(near(m.range("log").from, 0) && near(m.range("log").to, 4), "log axis: from 1 to 10,000, leaving out zero");
    check(near((m.position("p", 12).y() - m.plot().bottom()) / m.plot().height(), -0.5, 1e-9), "log axis: 100 is half way up it");
    const QStringList said = words(drawn(m));
    check(said.contains("1000") && said.contains("10"), "log axis: its labels are values");
    check(said.filter(QRegularExpression("^01 [A-Z][a-z]{2} \\d\\d$")).size() >= 4, "date axis: months start on the first, " + said.filter(QRegularExpression("^\\d\\d [A-Z]")).join(", "));
    check(said.contains("A note") && said.contains("Hundred") && !said.filter("y = 0.286").isEmpty(), "markers: a level, a note and a trend with its equation");
    check(said.contains("51"), "values are written beside samples");
    m.move(QPointF(m.position("p", 12).x() + 8, m.plot().center().y()));
    check(m.readout("p") == "100" && m.readout("f") == "27" && m.readout("") == QDate(1900, 1, 1).addDays(46184).toString("dd MMM yy"), "hover: values are those of the samples, " + m.readout(""));
    const double between = (m.position("p", 12).x() + m.position("p", 13).x()) / 2;
    m.move(QPointF(between - 3, 200));
    check(m.readout("f") == "27", "hover: between samples that are far apart it is the nearest one");
    m.move(QPointF(m.position("p", 4).x(), 200));
    check(m.readout("p").isEmpty() && m.readout("f") == "11", "hover: a value with no place on a log axis is missing");
    m.press(QPointF(m.position("p", 6).x() - 3, m.plot().top() + 9)); m.move(QPointF(m.position("p", 12).x() + 3, 200)); m.release(QPointF(m.position("p", 12).x() + 3, 200));
    check(m.stats("p").count == 7 && near(m.stats("p").maxy, 100, 1e-9) && words(drawn(m)).contains("42 days"), "select: statistics on a log axis are of the values, and dates are days apart");
    m.zoomToSelection();
    finish(m);
    check(m.range("date").span() < 60 && !words(drawn(m)).filter("y = 0.286").isEmpty(), "zoom: a trend stays as it was");
    m.resetZoom();
    finish(m);
    m.setHidden("p", true);
    finish(m);
    check(!words(drawn(m)).contains("Hundred"), "markers: one that belongs to a series is hidden with it");
    m.setHidden("p", false);
    finish(m);
    looks(m, "log, dates, dots and dashes");
    const int made = Column::created();
    m.move(m.plot().center()); m.zoomTo("log", { 1, 2 }); finish(m); m.setRect(QRectF(0, 0, 500, 400)); drawn(m);
    check(Column::created() == made, "log axis: its column is made once");

    // steps, over bands
    ChartSpec flat;
    AxisSpec watts, minutes;
    watts.id = "watts"; watts.vertical = false; watts.margin = 0;
    minutes.id = "minutes"; minutes.zero = true; minutes.margin = 0;
    flat.axes = { watts, minutes };
    SeriesSpec stairs;
    stairs.id = "stairs"; stairs.type = SeriesSpec::Area; stairs.xaxis = "watts"; stairs.yaxis = "minutes"; stairs.steps = true;
    stairs.data = Dataset::make({ Column::make({ 100, 110, 120, 130 }), Column::make({ 1, 4, 2, 0 }) });
    flat.series = { stairs };
    flat.bands = { { "a", "watts", 0, 115, Qt::blue, "Low" }, { "b", "watts", 115, std::numeric_limits<double>::infinity(), Qt::red, "High" }, { "c", "watts", 500, 600, Qt::green, "Beyond" } };
    ChartScene steps;
    show(steps, flat);
    std::vector<std::pair<double, double>> corners;
    const DrawList stepped = drawn(steps);
    for (const auto &item : stepped) if (const Curve *c = std::get_if<Curve>(&item)) if (c->fill) for (int i = 0; i < c->x->count(); i++) corners.push_back({ (*c->x)[i], (*c->y)[i] });
    check(corners == std::vector<std::pair<double, double>>({ { 100, 1 }, { 110, 1 }, { 110, 4 }, { 120, 4 }, { 120, 2 }, { 130, 2 }, { 130, 0 } }), QString("steps: each value is drawn up to the next, with %1 points").arg(corners.size()));
    const double x1 = steps.position("stairs", 1).x(), x2 = steps.position("stairs", 2).x();
    steps.move(QPointF(x2 - 2, steps.plot().center().y()));
    check(steps.readout("stairs") == "4", "steps: hovering near the end of one is still in it, " + steps.readout("stairs"));
    steps.press(QPointF(x1 - 3, 100)); steps.move(QPointF(x2 + 3, 200)); steps.release(QPointF(x2 + 3, 200));
    check(steps.stats("stairs").count == 2, QString("steps: a selection has each once, %1").arg(steps.stats("stairs").count));
    const QRectF inside_ = steps.plot();
    int bands = 0;
    bool clear = true;
    for (const auto &item : stepped) if (const Shape *s = std::get_if<Shape>(&item)) if (s->kind == Shape::Rect && (s->color == QColor(Qt::blue) || s->color == QColor(Qt::red) || s->color == QColor(Qt::green))) {
        bands++;
        clear &= s->a.x() >= inside_.left() - 0.01 && s->b.x() <= inside_.right() + 0.01 && s->a.x() < s->b.x();
    }
    check(steps.nameRect("stairs").bottom() < steps.plot().top(), "names: a histogram has them along the top");
    check(bands == 2 && clear && words(stepped).contains("Low") && words(stepped).contains("High") && !words(stepped).contains("Beyond"), QString("bands: %1 are drawn, as far as the axis goes, and one beyond it is not").arg(bands));

    // minutes are written with their seconds, and marked at whole ones
    ChartSpec pace = markedSpec();
    for (AxisSpec &axis : pace.axes) if (axis.vertical) { axis.kind = AxisSpec::Minutes; axis.log = false; axis.from = 4; axis.to = 6; }
    ChartScene paced;
    show(paced, pace);
    const QStringList times = words(drawn(paced));
    check(times.contains("04:30") && times.contains("05:00") && !times.contains("5"), "a pace is written as minutes and seconds: " + times.join(", "));
    for (AxisSpec &axis : pace.axes) if (axis.vertical) { axis.from = 50; axis.to = 100; }
    show(paced, pace);
    check(words(drawn(paced)).contains("1:20:00"), "and with hours when there are any: " + words(drawn(paced)).join(", "));

    // a name that is wider than its axis
    ChartSpec thin = markedSpec();
    thin.axes[0].name = "Time (minutes)";
    ChartScene narrow;
    show(narrow, thin);
    narrow.setRect(QRectF(0, 0, 190, 200));
    bool inside = false;
    for (const auto &item : drawn(narrow)) if (const Text *t = std::get_if<Text>(&item)) if (t->text == "Time (minutes)") {
        if (!(t->align & Qt::AlignHCenter)) continue; // it is said at the top too
        const double half = QFontMetricsF(t->font).horizontalAdvance(t->text) / 2;
        inside = t->at.x() - half >= -0.01 && t->at.x() + half <= 190.01;
    }
    check(inside, "the name of an axis is not cut off when the chart is narrow");

    // bests by how long they are
    ChartScene bests;
    show(bests, bestsSpec());
    const DrawList best = drawn(bests);
    const QStringList marks = words(best);
    check(marks.contains("5s") && marks.contains("1m") && marks.contains("20m") && marks.contains("1h") && !marks.contains("10"), "durations: a log axis is marked where they are looked for: " + marks.join(", ").replace('\n', ' '));
    const auto spot = [&](double secs) { return bests.plot().left() + std::log10(secs) / std::log10(3600) * bests.plot().width(); };
    check(near(bests.position("best", 599).x(), spot(600), 1e-6), "durations: and they are where a log axis has them");
    QVector<QPair<QColor, QRectF>> pieces;
    for (const auto &item : best) if (const Curve *c = std::get_if<Curve>(&item)) if (c->fill) pieces << qMakePair(QColor(c->color.rgb()), c->clip);
    check(pieces.size() == 2 && pieces[0].first == QColor(Qt::red) && pieces[1].first == QColor(Qt::blue) && near(pieces[0].second.right(), spot(600), 1e-6) && near(pieces[1].second.left(), spot(600), 1e-6)
          && near(pieces[0].second.left(), bests.plot().left()) && near(pieces[1].second.right(), bests.plot().right()), QString("area: what is under it has the colour of each part, %1 of them, that meet").arg(pieces.size()));
    int inTint = 0, beside = 0;
    for (const auto &item : best) if (const Text *t = std::get_if<Text>(&item)) {
        if ((t->text == "Hard" && t->color == QColor(Qt::red)) || (t->text == "Easy" && t->color == QColor(Qt::blue))) inTint += t->font.bold() && t->align == Qt::AlignCenter;
        const QFontMetricsF fm(t->font);
        if (t->text == "First") beside += t->at.x() > bests.position("tests", 0).x() && t->at.y() + 2 * fm.height() < bests.position("tests", 0).y();
        if (t->text == "Last") beside += t->at.x() + fm.horizontalAdvance("280 watts") < bests.position("tests", 1).x();
    }
    check(inTint == 2, "text at points: large and in their colours where there is no symbol");
    check(beside == 2, "text at points: beside a symbol, and on the other side where there is no room");
    looks(bests, "bests");
    ChartSpec close = bestsSpec();
    close.axes[0].from = 60; close.axes[0].to = 95;
    show(bests, close);
    check(words(drawn(bests)).contains("1m10s"), "durations: zoomed in, there are others between: " + words(drawn(bests)).join(", ").replace('\n', ' '));

    // told the same thing again
    const auto held = m.spec().series[0].data;
    ChartSpec again = markedSpec();
    m.setSpec(again, true);
    check(m.spec().series[0].data == held && !m.moving() | (m.opacity("p") == 1), "the same samples again are not taken for new ones");

    // wherever a script asked for the legend
    for (auto where : { ChartSpec::Left, ChartSpec::Right, ChartSpec::Bottom, ChartSpec::Top }) {
        ChartScene l;
        show(l, markedSpec(where));
        check(l.nameRect("p").bottom() < l.plot().top() && l.rect().contains(l.nameRect("p")), QString("names: above the plot, for place %1").arg(int(where)));
    }
    ChartScene none;
    show(none, markedSpec(ChartSpec::Nowhere));
    check(!none.nameRect("p").isValid(), "names: or nowhere");
    ChartSpec empty = markedSpec();
    for (SeriesSpec &s : empty.series) s.data = numbers({ {}, {}, {} });
    show(none, empty);
    none.move(none.plot().center());
    check(!drawn(none).empty() && none.readout("p").isEmpty() && words(drawn(none)).filter(QRegularExpression("^\\d\\d [A-Z]")).isEmpty(), "a series with nothing in it is drawn as nothing, and has no dates");
}

// the height of a bar, in its own units
inline double barNow(const ChartScene &s, const QString &id, int i)
{
    const Range r = s.shown("minutes");
    return r.from + (s.plot().bottom() - s.position(id, i).y()) / s.plot().height() * r.span();
}

inline void testTransitions(const Rides &rides)
{
    Offscreen gpu;
    gpu.size(QSize(1000, 500), 2);
    ChartScene s;
    s.setRect(QRectF(0, 0, 1000, 500));
    std::weak_ptr<const Dataset> old;
    {
        // a copy of the ride that nothing else holds
        std::vector<Column::Handle> columns;
        for (int i = 0; i < rides.typical.data->columns(); i++) {
            const auto v = rides.typical.data->column(i)->values();
            columns.push_back(Column::make(std::vector<double>(v.begin(), v.end())));
        }
        Ride ride { Dataset::make(std::move(columns)), rides.typical.names };
        old = ride.data;
        s.setSpec(rideSpec(ride, 7), false);
    }
    gpu.draw(drawn(s), {}, gl_ground);
    s.setSpec(rideSpec(rides.stress, 7), true);
    s.advance(1); // it is sent when it can first be seen
    gpu.draw(drawn(s), {}, gl_ground);
    const qint64 sent = RhiRenderer::sampleBytesSent();
    int frames = 0, together = 0;
    while (s.advance(16)) {
        frames++;
        int lines = 0;
        const DrawList l = drawn(s);
        for (const auto &i : l) if (auto c = std::get_if<Curve>(&i)) lines += c->opacity > 0 && c->opacity < 1;
        together += lines == 14;
        gpu.draw(l, {}, gl_ground);
    }
    check(frames > 10 && together > 10, QString("a new ride cross-fades over %1 frames, with the old and the new drawn in each").arg(frames));
    check(old.expired(), "and then lets go of the old one");
    check(s.shown("time") == Range { 0, 18000 }, "the axis arrives at the new ride's length");
    const qint64 extra = RhiRenderer::sampleBytesSent() - sent;
    // the first level of 7 series is as many bytes as the samples and their times. None is as good
    check(extra <= qint64(rides.stress.data->column(0)->count()) * 4 * 2 * 7, QString("nothing but thinned levels was sent during it, %1 KB").arg(extra / 1024));
    check(!s.moving() && !s.advance(16), "nothing moves once it is done");

    // change direction half way
    s.zoomTo("time", { 0, 1000 });
    for (int i = 0; i < 4; i++) s.advance(16);
    const Range half = s.shown("time");
    s.zoomTo("time", { 9000, 10000 });
    check(s.shown("time") == half, "a change during another starts from what is on screen");
    finish(s);
    check(s.shown("time") == Range { 9000, 10000 }, "and ends in the right place");

    // zones mean the same in both rides
    ChartScene z;
    z.setRect(QRectF(0, 0, 800, 400));
    z.setSpec(zonesSpec(rides.typical), false);
    const double from = barNow(z, "first", 1);
    z.setSpec(zonesSpec(rides.stress), true);
    check(near(barNow(z, "first", 1), from), "bars start from where they were");
    for (int i = 0; i < 5; i++) z.advance(16);
    const double between = barNow(z, "first", 1);
    finish(z);
    const double end = barNow(z, "first", 1);
    check((between - from) * (between - end) < 0, QString("pass between, %1 then %2 then %3 minutes").arg(from, 0, 'f', 1).arg(between, 0, 'f', 1).arg(end, 0, 'f', 1));
    check(near(end, (*zonesSpec(rides.stress).series[0].data->column(0))[1]), "and arrive");

    s.setAnimated(false);
    s.setSpec(rideSpec(rides.typical, 7), true);
    check(s.shown("time") == Range { 0, 7200 } && s.opacity("WATTS") == 1, "with animation off a change is immediate");
}

inline void testWidget(const Rides &rides)
{
    // the widget itself, drawn by QPainter as there is no window for a GPU to draw in
    ChartView v(nullptr, ChartView::Painter);
    v.resize(1000, 500);
    v.add()->setSpec(rideSpec(rides.typical), true);
    v.show();
    QTest::qWait(100);
    const int shown = v.frames();
    QTest::qWait(300);
    check(shown > 0 && v.frames() == shown, "no frames are drawn when nothing changes");
    const QPointF p = v.scene()->plot().center();
    QTest::mouseMove(&v, p.toPoint());
    QTest::qWait(50);
    check(!v.scene()->readout("WATTS").isEmpty() && v.frames() > shown, "the mouse reaches the chart");
    QTest::mousePress(&v, Qt::LeftButton, {}, p.toPoint());
    QTest::mouseMove(&v, p.toPoint() + QPoint(100, 0));
    QTest::mouseRelease(&v, Qt::LeftButton, {}, p.toPoint() + QPoint(100, 0));
    check(v.scene()->selecting(), "a drag selects");
    QTest::mouseClick(&v, Qt::LeftButton, {}, p.toPoint() - QPoint(200, 0));
    check(v.scene()->pinned().has_value(), "a click pins");
    for (int i = 0; i < 2; i++) { QKeyEvent e(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier); QApplication::sendEvent(&v, &e); }
    check(!v.scene()->pinned() && !v.scene()->selecting(), "and escape reaches it, to let go");
    check(!v.accessibleDescription().isEmpty(), "what is seen is there for accessibility tools: " + v.accessibleDescription());
    QTest::mousePress(&v, Qt::LeftButton, {}, p.toPoint());
    QTest::qWait(500);
    check(v.cursor().shape() == Qt::ClosedHandCursor, "holding the button still starts a pan");
    QTest::mouseRelease(&v, Qt::LeftButton, {}, p.toPoint());

    // the button is let go of where the chart does not hear of it
    const auto held = [&](const QPoint &at, Qt::MouseButtons buttons) { QMouseEvent e(QEvent::MouseMove, at, v.mapToGlobal(at), Qt::NoButton, buttons, Qt::NoModifier); QApplication::sendEvent(&v, &e); };
    for (bool hides : { true, false }) {
        v.charts().deselect();
        QTest::mousePress(&v, Qt::LeftButton, {}, p.toPoint());
        held(p.toPoint() + QPoint(60, 0), Qt::LeftButton);
        const bool was = v.charts().pressed();
        if (hides) { v.hide(); v.show(); }
        held(p.toPoint() + QPoint(200, 0), hides ? Qt::LeftButton : Qt::NoButton);
        check(was && !v.charts().pressed() && v.scene()->selection().width() < 100, hides ? "a drag ends when the chart is hidden" : "and when the mouse comes back with no button down");
        QTest::mouseRelease(&v, Qt::LeftButton, {}, p.toPoint());
    }

    // there is no GPU to be had without a screen, so this is what happens on a machine that has none
    int told = 0;
    Canvas::setFailed([&]() { told++; });
    ChartView none, other;
    none.resize(600, 300);
    other.resize(600, 300);
    other.add()->setSpec(rideSpec(rides.typical), false);
    other.show();
    none.add()->setSpec(rideSpec(rides.typical), false);
    none.show();
    QTest::qWait(300);
    check(none.renderer() == ChartView::Painter && none.frames() > 0 && other.renderer() == ChartView::Painter && other.frames() > 0, "without a GPU QPainter draws instead");
    check(told == 1, "and it says so once, however many charts there are");
    Canvas::setFailed([&]() { told++; });
    Canvas::setGpu(false);
    ChartView off;
    off.resize(600, 300);
    off.add()->setSpec(rideSpec(rides.typical), false);
    off.show();
    QTest::qWait(300);
    check(told == 1 && off.renderer() == ChartView::Painter && off.frames() > 0, "with the GPU turned off QPainter draws from the start, and nothing is said");
    Canvas::setGpu(true);
    Canvas::setFailed(nullptr);
    const QImage seen = none.grab().toImage();
    QSet<QRgb> colours;
    for (int x = 0; x < seen.width(); x += 2) for (int y = 0; y < seen.height(); y += 2) colours << seen.pixel(x, y);
    check(colours.size() > 20, "and there is a chart to see");
    none.scene()->setSpec(rideSpec(rides.stress), true);
    check(!none.scene()->moving() || !none.scene()->advance(1), "but nothing is animated");

    // a page: the chart that took the press keeps the mouse
    ChartView page(nullptr, ChartView::Painter);
    page.resize(1000, 400);
    for (int i = 0; i < 2; i++) { ChartScene *s = page.add(); s->setRect(QRectF(i * 500, 0, 500, 400)); s->setSpec(scatterSpec(rides.typical), false); }
    page.show();
    const QPoint from = page.scene(0)->plot().topRight().toPoint() + QPoint(-20, 10);
    QTest::mousePress(&page, Qt::LeftButton, {}, from);
    QTest::mouseMove(&page, page.scene(1)->plot().center().toPoint());
    QTest::mouseRelease(&page, Qt::LeftButton, {}, page.scene(1)->plot().center().toPoint());
    check(page.scene(0)->selecting() && !page.scene(1)->selecting(), "a drag into the next chart stays with the first");
    int clicks = 0;
    QObject::connect(&page, &ChartView::clicked, &page, [&]() { clicks++; });
    const ChartScene *second = page.scene(1);
    QTest::mouseMove(&page, second->position("power", 1000).toPoint());
    QTest::mouseClick(&page, Qt::LeftButton, {}, second->position("power", 1000).toPoint());
    check(clicks == 1, "a click on a point is passed on, once");
}

inline void testExport(const Rides &rides)
{
    QTemporaryDir dir;
    ChartView v(nullptr, ChartView::Painter);
    v.resize(1000, 500);
    v.add()->setSpec(rideSpec(rides.typical, 7, true), false);
    const int said = v.scene()->legend().spoken();
    v.saveSvg(dir.filePath("chart.svg"));
    DrawList words;
    v.charts().drawWords(words, QRectF(v.rect()));
    QFile f(dir.filePath("chart.svg"));
    if (!f.open(QIODevice::ReadOnly)) { check(false, "the SVG was written"); return; }
    const QByteArray svg = f.readAll();
    check(QSvgRenderer(svg).isValid(), QString("the SVG is valid, %1 KB").arg(svg.size() / 1024));
    check(!svg.contains("<image"), "it has no pictures in it");
    check(svg.count("<text") > 20, "its text is text");
    int numbers = 0, there = 0;
    for (const auto &one : words) if (const Text *t = std::get_if<Text>(&one)) { numbers++; there += svg.contains(t->text.toUtf8()); }
    check(numbers > 6 && there == numbers && v.scene()->legend().spoken() == said, QString("the numbers of the legend are in it, %1 of %2, and what is on the screen goes on as it was").arg(there).arg(numbers));
    const int most = [&]() { int n = 0; for (const QByteArray &l : svg.split('\n')) if (l.contains("<polyline")) n = std::max(n, int(l.count(','))); return n; }();
    check(most >= 7201, QString("its lines have every sample, %1 points").arg(most));
}

// several subjects: each has a name, with values and real dates
inline void testCompared()
{
    {
        ChartScene s;
        s.setAnimated(false);
        s.setRect(QRectF(0, 0, 1400, 500));
        s.setSpec(comparedSpec(), false);
        const auto click = [&](QRectF r) { s.press(r.center()); s.release(r.center()); };
        const auto count = [&](const QString &what) { int n = 0; for (const auto &d : drawn(s)) if (const Text *t = std::get_if<Text>(&d)) n += t->text == what; return n; };
        check(count("Summer") == 1 && count("Distance") == 1 && s.nameRect("0/s2") == s.nameRect("1/s2") && s.nameRect("0/s2").bottom() < s.plot().top(), "compared: one name for each subject, and one for what they each have");
        s.move(s.position("0/s1", 30));
        check(s.readout("0/s1").endsWith(" (02 Apr 26)") && s.readout("0/s2").endsWith(" (03 Jul 26)") && s.readout("").toDouble() == 30 && writes(over(s), s.readout("0/s3").section(' ', 0, 0)) && writes(over(s), ", 03 Jul 26"),
              QString("compared: values say which day they are from, as %1").arg(s.readout("0/s1")));
        s.move(s.position("0/s1", 80));
        check(!s.readout("0/s2").isEmpty() && s.readout("0/s3").isEmpty(), "compared: one that has ended has no value");
        click(s.eyeRect("0/s3"));
        check(s.hidden("0/s3") && s.hidden("1/s3") && !s.hidden("0/s1"), "compared: the eye hides all of a subject");
        click(s.eyeRect("0/s3"));
        check(!s.hidden("0/s3") && !s.hidden("1/s3"), "compared: and shows it again");
    }
    ChartScene s;
    s.setAnimated(false);
    s.setRect(QRectF(0, 0, 1000, 500));
    ChartSpec noted = comparedSpec();
    for (const SeriesSpec &c : noted.series) for (const char *what : { "First", "Second" }) {
        if (c.id.startsWith("1/")) continue;
        MarkerSpec m { c.id + what, "", 0, c.color, c.who + " " + what };
        m.kind = MarkerSpec::Note;
        m.series = c.id;
        noted.markers << m;
    }
    s.setSpec(noted, false);
    QMap<double, int> lines;
    for (const auto &d : drawn(s)) if (const Text *t = std::get_if<Text>(&d)) if (t->text.endsWith(" First") || t->text.endsWith(" Second")) lines[t->at.y()]++;
    check(std::accumulate(lines.begin(), lines.end(), 0) == 6 && lines.lastKey() < s.plot().top(), "compared: what is said of each subject is above the plot");
    for (MarkerSpec &m : noted.markers) { m.kind = MarkerSpec::Corner; m.corner = Qt::AlignRight | (m.label.endsWith("First") ? Qt::AlignTop : Qt::AlignBottom); }
    s.setSpec(noted, false);
    QMap<double, int> tops, bottoms;
    QMap<double, QString> up, down;
    bool inside = true;
    for (const auto &d : drawn(s)) if (const Text *t = std::get_if<Text>(&d)) {
        if (!t->text.endsWith(" First") && !t->text.endsWith(" Second")) continue;
        (t->text.endsWith(" First") ? tops : bottoms)[t->at.y()]++;
        (t->text.endsWith(" First") ? up : down)[t->at.y()] = t->text.section(' ', 0, -2);
        inside &= s.plot().contains(t->at) && t->at.x() > s.plot().center().x();
    }
    const int each = noted.markers.count() / 2;
    check(inside && tops.size() == each && bottoms.size() == each && tops.lastKey() < bottoms.firstKey(), "text in a corner is inside the plot, each on a line of its own");
    check(up.values() == down.values(), "and in the same order at the top and the bottom");
    s.setSpec(comparedSpec(ChartSpec::Top, 1), false);
    check(writes(drawn(s), "Summer") && !writes(drawn(s), "Distance") && s.nameRect("0/s2").isValid(), "compared: with one series there is a name for each subject too");
}

// charts of one ride, with a gap in it from 40 to 60 s
// two with one x axis, of which one has less
inline void testUneven()
{
    const auto spec = [](int count) {
        std::vector<double> x, y;
        for (int i = 0; i <= count; i++) { x.push_back(i); y.push_back(i % 7); }
        ChartSpec c;
        AxisSpec ax, ay;
        ax.id = "time"; ax.vertical = false;
        ay.id = "y"; ay.vertical = true;
        c.axes = { ax, ay };
        SeriesSpec s;
        s.id = "s"; s.name = "s"; s.type = SeriesSpec::Line; s.x = 0; s.y = 1; s.xaxis = "time"; s.yaxis = "y"; s.color = Qt::red;
        s.data = Dataset::make({ Column::make(std::move(x)), Column::make(std::move(y)) });
        c.series = { s };
        return c;
    };
    ChartGroup g;
    g.setAnimated(false);
    int what = 0;
    QObject::connect(&g, &ChartGroup::changed, &g, [&](int w) { what |= w; });
    ChartScene &whole = *g.add(), &less = *g.add();
    g.share(QRectF(0, 0, 800, 600), false);
    whole.setSpec(spec(1000), false);
    less.setSpec(spec(600), false);
    whole.zoomTo("time", { 500, 900 });
    g.move(whole.plot().center());
    const Range zoomed = whole.range("time"), other = less.range("time");
    check(near(other.from, 200, 1) && near(other.to, 600, 1), QString("linked: one with less shows as much of what it has, %1 to %2").arg(other.from).arg(other.to));
    what = 0;
    for (int i = 0; i < 5; i++) g.move(whole.plot().center() + QPointF(i, 0));
    check(what == ChartScene::Overlay, QString("linked: and is not drawn in full each time the pointer moves, %1").arg(what));
    g.move(less.plot().center());
    check(whole.range("time") == zoomed && less.range("time") == other, QString("linked: nor does the first change when the pointer goes to it, %1 to %2").arg(whole.range("time").from).arg(whole.range("time").to));
    const QPointF there = less.plot().center();
    g.press(there); g.move(there + QPointF(40, 0)); g.release(there + QPointF(40, 0));
    check(less.selecting() && whole.selecting() && whole.range("time") == zoomed, QString("linked: nor when something is selected in it, %1 to %2").arg(whole.range("time").from).arg(whole.range("time").to));

    // nothing is drawn for what neither can show
    check(whole.setLinked({ 5.0, Range { 1, 2 }, false }) == ChartScene::Nothing, "linked: one without any times has nothing to draw");
}

// a line that is dragged on to the plot from an axis
inline void testLines(const Rides &rides)
{
    ChartGroup g;
    QString axis;
    double at = 0;
    int times = 0;
    bool change = false;
    QObject::connect(&g, &ChartGroup::placed, &g, [&](QString a, double v, bool c) { axis = a; at = v; change = c; times++; });
    ChartScene &s = *g.add();
    g.share(QRectF(0, 0, 900, 500), false);
    ChartSpec c = rideSpec(rides.typical, 2);
    s.setSpec(c, false);
    g.arrange();
    const QPointF middle = s.plot().center();
    const auto drag = [&](QPointF from, QPointF to) { g.move(from); const bool taken = g.press(from); g.move(to); g.release(to); return taken; };
    check(!drag(s.axisRect("time").center(), middle) && !times, "lines: none from an axis that has none");

    QString y;
    for (AxisSpec &a : c.axes) a.lines = true;
    s.setSpec(c, false);
    g.arrange();
    for (const AxisSpec &a : c.axes) if (a.vertical && !s.axisRect(a.id).isEmpty()) y = a.id;
    check(drag(s.axisRect("time").center(), middle) && times == 1 && axis == "time" && !change && near(at, s.xAt(middle), 1), QString("lines: from the x axis, at %1").arg(at));
    check(!s.selecting(), "lines: and nothing is selected");
    const Range r = s.range(y);
    drag(s.axisRect(y).center(), middle);
    check(times == 2 && axis == y && near(at, (r.from + r.to) / 2, r.span() / 50), QString("lines: from the y axis, at %1").arg(at));
    drag(s.axisRect(y).center(), s.axisRect(y).center() + QPointF(0, 30));
    check(times == 2, "lines: none when it is let go of on the axis");
    g.press(s.axisRect(y).center());
    g.move(middle);
    g.key(Qt::Key_Escape, false);
    g.release(middle);
    check(times == 2, "lines: nor after escape");
    g.doubleClick(s.axisRect(y).center());
    check(times == 3 && change, "lines: a double click on the axis is to change them");
    drag(s.axisRect("time").center(), QPointF(middle.x(), 2));
    drag(s.axisRect("time").center(), QPointF(middle.x(), -50));
    check(times == 3, "lines: none when it is let go of over the legend, or outside");
    g.press(s.axisRect(y).center());
    g.move(middle);
    for (AxisSpec &a : c.axes) a.lines = false;
    s.setSpec(c, false);
    g.arrange();
    g.release(middle);
    check(times == 3 && !s.selecting(), "lines: none when the axis has no lines any more");
    for (AxisSpec &a : c.axes) a.lines = true;
    s.setSpec(c, false);
    g.arrange();

    // only to be looked at
    const int had = times;
    const Range all = s.range("time");
    g.setStill(true);
    drag(s.axisRect("time").center(), middle);
    drag(s.plot().center() - QPointF(100, 0), middle);
    g.doubleClick(middle);
    g.key(Qt::Key_Plus, false);
    check(times == had && !s.selecting() && s.range("time") == all, "still: nothing is dragged, selected or zoomed");
    QStringList said;
    QObject::connect(&g, &ChartGroup::linked, &g, [&](const ChartScene::Linked &what) { said << QString::number(what.moment.value_or(-1)); });
    for (SeriesSpec &one : c.series) one.moment = one.x;
    s.setSpec(c, false);
    g.move(middle + QPointF(30, 0));
    check(!said.isEmpty() && said.last() != "-1", "still: but it can be pointed at");
}

// along the time of day, a length of time is still a length, and what is round is the time of day
inline void testTimeOfDay(const Rides &rides)
{
    ChartScene s;
    s.setRect(QRectF(0, 0, 900, 500));
    ChartSpec c = rideSpec(rides.typical, 2);
    const double start = 9 * 3600 + 7 * 60 + 13;
    c.axes[0].clock = start;
    s.setSpec(c, false);
    const QRegularExpression when("^([0-9]?[0-9]):([0-9][0-9])(:([0-9][0-9]))?$");
    int times = 0, uneven = 0;
    for (const auto &i : drawn(s)) if (const Text *t = std::get_if<Text>(&i)) if (const auto m = when.match(t->text); m.hasMatch() && t->at.y() > s.plot().bottom()) {
        times++;
        uneven += m.captured(2).toInt() % 5 != 0 || (!m.captured(4).isEmpty() && m.captured(4).toInt());
    }
    check(times >= 3 && !uneven, QString("time of day: the ticks are at round times, %1 of %2 are not").arg(uneven).arg(times));
    const QRectF p = s.plot();
    s.press(QPointF(p.left() + p.width() * 0.3, p.center().y()));
    s.move(QPointF(p.left() + p.width() * 0.5, p.center().y()));
    s.release(QPointF(p.left() + p.width() * 0.5, p.center().y()));
    const QString all = (words(drawn(s)) + words(over(s))).join("|");
    check(s.selecting() && all.contains("24:0"), "time of day: 24 minutes that are selected are 24 minutes");
    check(!all.contains("09:31:") && !all.contains("9:31:1"), "time of day: and not the time that is that long after the start, " + all);
}

// what is under a line has the color of each sample, in no more pieces than can be seen
inline void testNoisyColors(const Rides &rides)
{
    ChartScene s;
    s.setRect(QRectF(0, 0, 900, 500));
    ChartSpec c = rideSpec(rides.stress, 1);
    SeriesSpec &noisy = c.series[0];
    std::vector<double> tints(size_t(noisy.data->column(noisy.y)->count()));
    for (size_t i = 0; i < tints.size(); i++) tints[i] = double(QColor(i % 2 ? Qt::red : Qt::blue).rgb());
    const size_t samples = tints.size();
    noisy.type = SeriesSpec::Area;
    noisy.tint = noisy.data->columns();
    noisy.data = noisy.data->with(Column::make(std::move(tints)));
    s.setSpec(c, false);
    int pieces = 0;
    double right = s.plot().left(), gap = 0;
    for (const auto &i : drawn(s)) if (const Curve *one = std::get_if<Curve>(&i); one && one->fill) {
        pieces++;
        gap = std::max(gap, std::abs(one->clip.left() - right));
        right = one->clip.right();
    }
    check(samples > 5000 && pieces > 100 && pieces <= s.plot().width() + 1, QString("noisy colors: %1 pieces for %2 samples").arg(pieces).arg(samples));
    check(gap < 0.01 && near(right, s.plot().right(), 1), QString("noisy colors: with nothing between them, %1").arg(gap));
}

// those that are behind are drawn first, wherever they are in the list
inline void testBehind(const Rides &rides)
{
    const auto order = [&](int behind) { // where the last two are among what is drawn
        ChartScene s;
        s.setRect(QRectF(0, 0, 900, 500));
        ChartSpec c = rideSpec(rides.typical, 3);
        if (behind >= 0) c.series[behind].behind = true;
        s.setSpec(c, false);
        s.setFront(c.series[0].id);
        QList<const Column*> all;
        for (const auto &i : drawn(s)) if (const Curve *one = std::get_if<Curve>(&i)) if (!all.contains(one->y.get())) all << one->y.get();
        const auto at = [&](int k) { return all.indexOf(c.series[k].data->column(c.series[k].y).get()); };
        return at(1) < 0 || at(2) < 0 ? 0 : at(1) < at(2) ? 1 : 2;
    };
    check(order(-1) == 1, "behind: they are drawn in the order of the list");
    check(order(2) == 2 && order(1) == 1, "behind: but for those that are behind, which are first");
}

// what can be done with a stretch, and all there is of a ride while zoomed in to a part of it
inline void testStretch(const Rides &rides)
{
    ChartGroup g;
    int acts = 0;
    QString last;
    QObject::connect(&g, &ChartGroup::acted, &g, [&](QString what) { last = what; acts++; });
    g.add(); g.add();
    g.share(QRectF(0, 0, 900, 900), false);
    ChartSpec c = rideSpec(rides.typical, 2);
    for (SeriesSpec &s : c.series) s.moment = s.x;
    ChartScene &one = *g.scene(0), &two = *g.scene(1);
    one.setSpec(c, false);
    two.setSpec(c, false);
    g.arrange();
    g.setActions({ { "keep", "Keep as interval", Qt::Key_K } });
    const auto settled = [&]() { for (int i = 0; i < 100 && g.advance(16); i++) {} };
    const QRectF was = one.plot(), below = two.plot();
    const auto x = [&](double part) { return was.left() + was.width() * part; };
    const auto y = [&]() { return one.plot().center().y(); };
    const auto drag = [&](double from, double to) { g.press({ x(from), y() }); g.move({ x(to), y() }); g.release({ x(to), y() }); };
    const auto click = [&](QPointF at) { g.move(at); g.press(at); g.release(at); };

    g.press({ x(0.2), y() });
    g.move({ x(0.4), y() });
    check(one.selecting() && one.plot() == was && one.buttonRect("zoom").isEmpty(), "bar: not while dragging, as the plot would move");
    g.release({ x(0.4), y() });
    const QRectF keep = one.buttonRect("keep"), zoom = one.buttonRect("zoom");
    check(!keep.isEmpty() && !zoom.isEmpty() && !keep.intersects(zoom) && zoom.bottom() < one.plot().top(), "bar: there once it is let go, above the plot");
    check(one.plot().left() == was.left() && one.plot().right() == was.right() && near(one.selection().left(), x(0.2), 1), "bar: what is selected is in the same place along it");
    check(two.selecting() && two.buttonRect("keep").isEmpty() && two.plot() == below, "bar: only the first of those with the same x axis has it");
    g.press(keep.center());
    g.release({ keep.center().x(), y() });
    check(acts == 0 && one.selecting(), "bar: a button that is left before it is let go does nothing");
    click(keep.center());
    check(acts == 1 && last == "keep" && one.selecting(), "bar: a click on one asks for it once");
    g.key(Qt::Key_K, false);
    check(acts == 2, "bar: as does its key");
    g.deselect();
    check(!one.selecting() && !two.selecting() && one.plot() == was, "bar: it goes with the selection, in all of them");
    g.key(Qt::Key_K, false);
    check(acts == 2, "bar: and then the key does nothing");
    g.setActions({});
    drag(0.2, 0.4);
    check(one.buttonRect("keep").isEmpty() && !one.buttonRect("zoom").isEmpty(), "bar: zooming in can always be done");

    check(one.strip().isEmpty() && two.strip().isEmpty(), "strip: not there while all is seen");
    click(one.buttonRect("zoom").center());
    settled();
    const auto seen = [&]() { return one.range("time"); };
    check(near(seen().from, 1440, 10) && near(seen().to, 2880, 10) && !one.selecting(), QString("bar: zooms in, %1 to %2").arg(seen().from).arg(seen().to));
    const QRectF s = two.strip();
    check(one.strip().isEmpty() && !s.isEmpty() && s.top() > two.plot().bottom() && s.bottom() <= two.rect().bottom(), "strip: under the last of them while zoomed in");
    check(near(two.window().left(), s.left() + s.width() * 0.2, 2) && near(two.window().right(), s.left() + s.width() * 0.4, 2), "strip: marks the part that is seen");
    int whole = 0;
    for (const auto &i : drawn(two)) if (const Curve *k = std::get_if<Curve>(&i)) whole += near(k->clip.top(), s.top(), 0.01) && near(k->sx.map(0), s.left(), 0.5) && near(k->sx.map(7200), s.right(), 0.5);
    check(whole == 1, "strip: has all of the curve in front");

    const auto pull = [&](double from, double to) { const double h = s.center().y(); g.press({ s.left() + s.width() * from, h }); g.move({ s.left() + s.width() * to, h }); g.release({ s.left() + s.width() * to, h }); settled(); };
    pull(0.3, 0.5);
    check(near(seen().from, 2880, 15) && near(seen().span(), 1440, 1), QString("strip: dragging it moves along, to %1").arg(seen().from));
    pull(0.6, 0.8);
    check(near(seen().from, 2880, 15) && near(seen().to, 5760, 15), QString("strip: dragging an end shows more, to %1").arg(seen().to));
    pull(0.4, 0.95);
    check(seen().span() > 0 && seen().to <= 5775 && seen().from > 5000, "strip: an end does not go past the other");
    {
        const double h = s.center().y();
        const auto end = [&](bool right) {
            const double x = right ? two.window().right() + 1 : two.window().left() - 1, to = right ? s.right() + 50 : s.left() - 50;
            g.press({ x, h });
            g.move({ to, h });
            return to;
        };
        g.release({ end(true), h });
        const double to = end(false);
        check(seen() == Range { 0, 7200 } && !two.strip().isEmpty(), "strip: it stays while an end of it is dragged as far as it goes");
        g.release({ to, h });
        settled();
        check(two.strip().isEmpty(), "strip: and goes when it is let go");
        drag(0.8, 0.9);
        click(one.buttonRect("zoom").center());
        settled();
    }
    {
        const QRectF a = one.plot(), b = two.strip();
        drag(0.3, 0.6);
        const QRectF c = one.buttonRect("zoom");
        for (int i = 0; i < 2; i++) g.scene(i)->setRect(g.scene(i)->rect().translated(0, -100));
        check(near(two.strip().top(), b.top() - 100, 0.01) && near(one.buttonRect("zoom").top(), c.top() - 100, 0.01), "strip: it and the bar scroll with the chart");
        for (int i = 0; i < 2; i++) g.scene(i)->setRect(g.scene(i)->rect().translated(0, 100));
        g.deselect();
        check(one.plot() == a && two.strip() == b, "strip: and back");
    }
    pull(0.1, 0.1);
    check(near((seen().from + seen().to) / 2, 720, 15), QString("strip: a click elsewhere goes there, %1").arg((seen().from + seen().to) / 2));
    pull(0.1, -0.5);
    check(seen().from == 0 && seen().span() > 0, "strip: and no further than the start");
    g.press({ x(0.99), y() }); g.release({ x(0.99), y() });
    g.key(Qt::Key_Escape, false);
    const Range before = seen();
    for (int i = 0; i < 20; i++) g.key(Qt::Key_Right, false);
    settled();
    check(seen().from > before.from && near(seen().span(), before.span(), 1), "strip: at the edge the arrows move what is seen");
    for (int i = 0; i < 5; i++) g.key(Qt::Key_Escape, false);
    settled();
    check(two.strip().isEmpty() && two.plot() == below, "strip: gone when all is seen again");

    // no room, and no line
    ChartScene small;
    small.setRect(QRectF(0, 0, 300, 160));
    small.setSpec(c, false);
    small.zoomTo("time", { 1000, 2000 }, false);
    check(small.strip().isEmpty() && small.plot().height() > 60, "strip: not on a chart that has no room for it");
    ChartScene dots;
    dots.setRect(QRectF(0, 0, 900, 500));
    dots.setSpec(scatterSpec(rides.typical), false);
    const QRectF p = dots.plot();
    dots.setActions({ { "keep", "Keep", Qt::Key_K } });
    dots.press(p.center()); dots.move(p.center() + QPointF(80, 80)); dots.release(p.center() + QPointF(80, 80));
    check(dots.selecting() && dots.plot() == p && dots.buttonRect("keep").isEmpty() && dots.buttonRect("zoom").isEmpty(), "bar: none for a box on a scatter, as the points would move under it");
    dots.zoomToSelection();
    check(dots.strip().isEmpty(), "strip: nor has it one");
}

// a ride in lanes, in rows of equal time, and in both
inline QList<ChartSpec> rowsOf(const ChartSpec &from, int rows, double each)
{
    QList<ChartSpec> all;
    for (int r = 0; r < rows; r++) {
        ChartSpec c = from;
        for (AxisSpec &a : c.axes) if (a.id == "time") { a.id = QString("time#%1").arg(r); a.from = r * each; a.to = (r + 1) * each; }
        for (SeriesSpec &s : c.series) s.xaxis = QString("time#%1").arg(r);
        c.row = r;
        all << c;
    }
    return all;
}

inline void testLanes(const Rides &rides)
{
    ChartSpec c = rideSpec(rides.typical, 3);
    for (SeriesSpec &s : c.series) s.moment = s.x;
    const auto lane = [&](int i) { return laneOf(c, i); };
    const auto settled = [](ChartGroup &g) { for (int i = 0; i < 100 && g.advance(16); i++) {} };
    const auto click = [](ChartGroup &g, QPointF at) { g.move(at); g.press(at); g.release(at); };
    {
        ChartGroup g;
        g.setCount(3);
        g.setShape(1, true);
        g.share(QRectF(0, 0, 1000, 700), false);
        for (int i = 0; i < 3; i++) g.scene(i)->setSpec(lane(i), false);
        g.arrange();
        ChartScene &top = *g.scene(0), &middle = *g.scene(1), &bottom = *g.scene(2);
        check(near(top.plot().left(), bottom.plot().left(), 0.01) && near(top.plot().left(), middle.plot().left(), 0.01) && near(top.plot().right(), bottom.plot().right(), 0.01) && near(top.plot().right(), middle.plot().right(), 0.01), "lanes: plots begin and end at the same place");
        check(near(top.plot().height(), middle.plot().height(), 1) && near(top.plot().height(), bottom.plot().height(), 1), QString("lanes: and are as high, %1 and %2").arg(top.plot().height()).arg(bottom.plot().height()));
        check(top.axisRect("time").isEmpty() && middle.axisRect("time").isEmpty() && !bottom.axisRect("time").isEmpty(), "lanes: there is one time axis, under the last");
        check(!top.axisRect(c.series[0].yaxis).isEmpty() && !middle.axisRect(c.series[1].yaxis).isEmpty(), "lanes: and a y axis for each");
        const double high = top.plot().height();
        click(g, g.legend().eye(c.series[1].id).center());
        settled(g);
        check(middle.hidden(c.series[1].id) && middle.rect().isEmpty() && top.plot().height() > high * 1.2 && !g.legend().eye(c.series[1].id).isEmpty(), QString("lanes: one that is hidden leaves its room to the others, %1 from %2").arg(top.plot().height()).arg(high));
        click(g, g.legend().eye(c.series[1].id).center());
        settled(g);
        check(!middle.hidden(c.series[1].id) && near(top.plot().height(), high, 0.01), "lanes: until it is shown again");
        g.move(QPointF(middle.plot().center()));
        check(!top.readout(c.series[0].id).isEmpty() && !bottom.readout(c.series[2].id).isEmpty(), "lanes: the pointer is on all of them");
    }

    { // the first is turned off in the settings, so the others are each one lane up
        ChartGroup g;
        const auto show = [&](QList<int> which) {
            const ChartGroup::Toggled toggled = g.toggled();
            g.setCount(int(which.size()));
            g.setShape(1, true);
            g.share(QRectF(0, 0, 1000, 700), false);
            for (int i = 0; i < which.size(); i++) g.scene(i)->setSpec(lane(which[i]), false);
            g.setToggled(toggled);
            g.arrange();
        };
        show({ 0, 1, 2 });
        click(g, g.legend().eye(c.series[2].id).center());
        settled(g);
        const bool was = g.scene(2)->hidden(c.series[2].id);
        show({ 1, 2 });
        check(was && g.scene(1)->hidden(c.series[2].id) && g.scene(1)->rect().isEmpty() && !g.scene(0)->hidden(c.series[1].id), "lanes: what is hidden stays hidden when another lane goes");
        show({ 0, 1 });
        show({ 0, 1, 2 });
        check(!g.scene(2)->hidden(c.series[2].id), "lanes: one that was turned off itself is shown when it is turned on");
        click(g, g.legend().eye(c.series[2].id).center());
        show({ 1, 2 });
        show({ 0, 1, 2 });
        check(g.scene(2)->hidden(c.series[2].id) && g.scene(2)->rect().isEmpty() && !g.scene(1)->hidden(c.series[1].id), "lanes: and when it is back");
    }
    { // one plot, and then one of its own for each interval, which have the same series
        ChartGroup g;
        const auto show = [&](QStringList whose) {
            const ChartGroup::Toggled toggled = g.toggled();
            g.setCount(int(whose.size()));
            g.setShape(1, false);
            g.share(QRectF(0, 0, 1000, 900), false);
            for (int i = 0; i < whose.size(); i++) { ChartSpec spec = c; spec.panel = whose[i]; g.scene(i)->setSpec(spec, false); }
            g.setToggled(toggled);
            g.arrange();
        };
        const auto hidden = [&](int i, int k) { return g.scene(i)->hidden(c.series[k].id); };
        show({ QString() });
        g.scene()->setHidden(c.series[1].id, true);
        show({ "A", "B", "B" });
        check(hidden(0, 1) && hidden(1, 1) && hidden(2, 1), "apart: what is hidden in one plot is in those that take its place");
        g.scene(0)->setHidden(c.series[2].id, true);
        g.scene(2)->setHidden(c.series[0].id, true);
        show({ "A", "B", "B" });
        check(hidden(0, 2) && !hidden(1, 2) && !hidden(1, 0) && hidden(2, 0), "apart: each has its own, also when two are called the same");
        show({ "B", "B" });
        check(!hidden(0, 2) && !hidden(0, 0) && hidden(1, 0) && hidden(0, 1), "apart: and when the first goes the others keep theirs");
    }
    { // what is kept in front goes with its lane
        ChartGroup g;
        const auto show = [&](QList<int> which) {
            const ChartGroup::Toggled toggled = g.toggled();
            g.setCount(int(which.size()));
            g.setShape(1, true);
            g.share(QRectF(0, 0, 1000, 700), false);
            for (int i = 0; i < which.size(); i++) g.scene(i)->setSpec(lane(which[i]), false);
            g.setToggled(toggled);
            g.arrange();
        };
        show({ 0, 1, 2 });
        g.scene(1)->setFront(c.series[1].id);
        show({ 1, 2 });
        check(g.scene(0)->front() == c.series[1].id && g.scene(1)->front().isEmpty(), "lanes: what is kept in front is when another lane goes");
    }
    for (double height : { 380., 300. }) { // plots of two or three lines of text
        ChartGroup g;
        g.setCount(3);
        g.setShape(1, true);
        g.share(QRectF(0, 0, 1000, height), false);
        QList<ChartSpec> specs;
        for (int i = 0; i < 3; i++) {
            specs << lane(i);
            AxisSpec *y = nullptr;
            for (AxisSpec &a : specs.last().axes) if (a.id == c.series[i].yaxis) y = &a;
            y->from = QList<double> { 0, -2.6, 90 }[i];
            y->to = QList<double> { 470.8, 21, 228 }[i];
            g.scene(i)->setSpec(specs.last(), false);
        }
        g.arrange();
        for (int i = 0; i < 3; i++) {
            const ChartScene &s = *g.scene(i);
            const QRectF axis = s.axisRect(c.series[i].yaxis);
            QList<double> ys;
            for (const auto &d : drawn(s)) if (const Text *t = std::get_if<Text>(&d)) { bool ok; t->text.toDouble(&ok); if (ok && t->at.x() <= axis.right() && t->at.x() >= axis.left() && t->at.y() >= s.plot().top() - 1 && t->at.y() <= s.plot().bottom() + 1) ys << t->at.y(); }
            std::sort(ys.begin(), ys.end());
            double apart = 1e9;
            for (int k = 1; k < ys.size(); k++) apart = std::min(apart, ys[k] - ys[k - 1]);
            check(ys.size() >= 2 && apart >= QFontMetricsF(c.theme.labels).height(), QString("lanes: a low one, %1 high, has two numbers on its y axis at least, and apart: %2, %3").arg(s.plot().height()).arg(ys.size()).arg(apart));
        }
    }

    const double each = 1200;
    ChartGroup g;
    std::optional<ChartScene::Linked> said;
    QString asked;
    QRectF reached;
    QObject::connect(&g, &ChartGroup::linked, &g, [&](ChartScene::Linked l) { said = l; });
    QObject::connect(&g, &ChartGroup::acted, &g, [&](QString what) { asked = what; });
    QObject::connect(&g, &ChartGroup::reached, &g, [&](QRectF r) { reached = r; });
    g.setCount(6);
    g.setShape(6, false);
    g.setActions({ { "keep", "Keep", Qt::Key_K } });
    g.share(QRectF(0, 0, 1000, 1500), false);
    const int made = Column::created();
    const QList<ChartSpec> specs = rowsOf(c, 6, each);
    for (int i = 0; i < 6; i++) g.scene(i)->setSpec(specs[i], false);
    g.arrange();
    check(Column::created() == made, "rows: no samples are copied for them");
    const auto row = [&](int i) -> ChartScene & { return *g.scene(i); };
    const auto x = [&](int i) { return QString("time#%1").arg(i); };
    const QString first = c.series[0].id, other = c.series[1].id;
    check(row(2).range(x(2)) == Range { 2400, 3600 } && row(0).range(c.series[0].yaxis) == row(5).range(c.series[0].yaxis) && near(row(0).plot().width(), row(5).plot().width(), 0.01), "rows: each has the next part of the time, on the same scale");
    {
        const auto w = c.series[0].data->column(c.series[0].y);
        double sum = 0; int n = 0;
        for (int i = 0; i < w->count(); i++) if (std::isfinite((*w)[i])) { sum += (*w)[i]; n++; }
        const QString mean = QString::number(std::lround(sum / n));
        bool has = false;
        DrawList all; g.drawOverlay(all, QRectF(0, 0, 1000, 1500));
        for (const auto &i : all) if (auto t = std::get_if<Text>(&i)) has |= std::abs(t->text.toDouble() - sum / n) < 1;
        check(has, "rows: their legend has the average of them all, " + mean);
    }
    const auto at = [&](double t) { const int i = std::clamp(int(t / each), 0, 5); const QRectF p = row(i).plot(); return QPointF(p.left() + p.width() * (t - i * each) / each, p.center().y()); };

    // a selection runs on
    g.move(at(1000));
    g.press(at(1000));
    g.move(at(1100));
    g.move(at(3000));
    const auto some = [&]() { QString s; for (int i = 0; i < 6; i++) s += row(i).selecting() ? "x" : "-"; return s; };
    check(some() == "xxx---" && near(row(1).selection().width(), row(1).plot().width(), 0.01), "rows: a selection runs on from one to the next, " + some());
    check(said && said->stretch && near(said->stretch->from, 1000, 2) && near(said->stretch->to, 3000, 2), "rows: and is one stretch for others");
    check(row(0).buttonRect("keep").isEmpty(), "rows: with no bar while it is dragged");
    g.release(at(3000));
    check(some() == "xxx---" && !row(0).buttonRect("keep").isEmpty() && row(1).buttonRect("keep").isEmpty() && row(0).buttonRect("zoom").isEmpty(), "rows: then the first of them has the bar, and there is no zooming");
    check(said && said->stretch && near(said->stretch->to, 3000, 2), "rows: which changes nothing of the selection");
    int lengths = 0;
    for (int r = 0; r < 6; r++) for (const auto &i : drawn(row(r))) if (auto t = std::get_if<Text>(&i)) if (t->align == (Qt::AlignHCenter | Qt::AlignTop) && t->text.startsWith("0:33:")) lengths += r == 0 ? 1 : 100;
    check(lengths == 1, QString("rows: how long it is in all is written once, where it starts, %1").arg(lengths));
    {
        const auto &t = *c.series[0].data->column(c.series[0].x), &w = *c.series[0].data->column(c.series[0].y);
        double sum = 0; int n = 0;
        for (int i = 0; i < t.count(); i++) if (t[i] >= said->stretch->from && t[i] <= said->stretch->to) { sum += w[i]; n++; }
        g.leave();
        int has = 0;
        DrawList all; g.drawOverlay(all, QRectF(0, 0, 1000, 1500));
        for (const auto &i : all) if (auto t = std::get_if<Text>(&i)) has += std::abs(t->text.toDouble() - sum / n) < 0.51;
        check(has == 1, QString("rows: the average is of all that is selected, and said once, %1").arg(sum / n));
        QVector<double> slopes;
        for (int r : { 0, 1, 2 }) for (const auto &i : drawn(row(r))) if (auto l = std::get_if<Shape>(&i); l && l->kind == Shape::Line && l->color == c.theme.marker) { slopes << (l->b.y() - l->a.y()) / (l->b.x() - l->a.x()) / row(r).plot().height(); break; }
        check(slopes.count() == 3 && near(slopes[0], slopes[1], 1e-6) && near(slopes[1], slopes[2], 1e-6), QString("rows: and so is its trend, %1").arg(slopes.count()));
    }
    bool grey = false, colored = false;
    for (const auto &i : drawn(row(4))) if (auto k = std::get_if<Curve>(&i)) grey |= k->selecting && (k->to < row(4).plot().left() || k->from > row(4).plot().right());
    for (const auto &i : drawn(row(1))) if (auto k = std::get_if<Curve>(&i)) colored |= k->selecting && k->from <= row(1).plot().left() + 0.01 && k->to >= row(1).plot().right() - 0.01;
    check(grey && colored, "rows: what is not selected is grey in the others too");
    click(g, row(0).buttonRect("keep").center());
    check(asked == "keep", "rows: it can be kept");
    g.press(at(2000)); g.move(at(2100)); g.move(at(3200)); g.release(at(3200));
    check(said->stretch && near(said->stretch->from, 2200, 4) && near(said->stretch->to, 4200, 4), QString("rows: it is moved as one, to %1").arg(said->stretch ? said->stretch->from : 0));
    g.press(at(3000)); g.move(at(3100)); g.move(at(9000)); g.release(at(9000));
    check(said->stretch && near(said->stretch->to, 7200, 4) && near(said->stretch->to - said->stretch->from, 2000, 8), "rows: and no further than the end, as long as it was");
    g.press(at(5000)); g.release(at(5000));
    check(row(4).pinned() && row(0).pinned() && some().contains("x"), "rows: a click pins in all of them");
    g.key(Qt::Key_Escape, false);
    check(!row(0).pinned() && some().contains("x"), "rows: escape lets go of that");
    g.key(Qt::Key_Escape, false);
    check(!some().contains("x") && !said->stretch, "rows: and then of the selection in all of them");

    // what is hidden or in front is so in every row
    click(g, g.legend().eye(first).center());
    settled(g);
    check(row(0).hidden(first) && row(5).hidden(first) && row(5).inFront()->id == row(3).inFront()->id, "rows: what is hidden in one is in all");
    click(g, g.legend().eye(first).center());
    click(g, g.legend().rect(other).center());
    g.leave();
    check(!row(0).hidden(first) && row(0).inFront()->id == other && row(5).inFront()->id == other, "rows: and what is in front");
    const QPointF p = at(1500);
    g.wheel(p, 3, true);
    g.doubleClick(p);
    settled(g);
    check(row(1).range(x(1)) == Range { 1200, 2400 }, "rows: they are not zoomed");

    // the keyboard
    click(g, at(1190));
    g.key(Qt::Key_Escape, false);
    for (int i = 0; i < 12; i++) g.key(Qt::Key_Right, false);
    check(reached == row(1).rect() && !row(1).readout(first).isEmpty() && row(0).readout(first).isEmpty(), "rows: right goes on to the next, " + row(1).readout(""));
    for (int i = 0; i < 30; i++) g.key(Qt::Key_Left, true);
    check(some() == "xx----", "rows: with shift it picks from one to another, " + some());
    asked.clear();
    g.key(Qt::Key_K, false);
    check(asked == "keep", "rows: which can be kept");
    asked.clear();
    for (int i = 0; i < 4000 && row(3).readout(first).isEmpty(); i++) g.key(Qt::Key_Right, false);
    check(some() == "xx----" && !row(3).readout(first).isEmpty(), "rows: the arrows go on without it");
    g.key(Qt::Key_K, false);
    check(asked == "keep", "rows: and it can still be kept");
    g.deselect();
    check(!some().contains("x"), "rows: and is gone then");
    g.leave();
    g.move(at(1000));
    g.press(at(4000));
    check(row(0).readout(first).isEmpty() && !row(3).readout(first).isEmpty(), "rows: a press that comes with no move takes the pointer along");
    g.release(at(4000));
    g.key(Qt::Key_Escape, false);

    // lanes in rows
    ChartGroup both;
    both.setCount(18);
    both.setShape(6, true);
    both.share(QRectF(0, 0, 1000, 2400), false);
    for (int k = 0; k < 3; k++) { const QList<ChartSpec> one = rowsOf(lane(k), 6, each); for (int r = 0; r < 6; r++) both.scene(r * 3 + k)->setSpec(one[r], false); }
    both.arrange();
    int axes = 0, lined = 0;
    for (int i = 0; i < 18; i++) { axes += !both.scene(i)->axisRect(x(i / 3)).isEmpty(); lined += near(both.scene(i)->plot().left(), both.scene(0)->plot().left(), 0.01); }
    check(axes == 6 && lined == 18, QString("lanes in rows: a time axis for each row, and all in line, %1 and %2").arg(axes).arg(lined));
    const QPointF from = both.scene(1)->plot().center(), to = both.scene(8)->plot().center();
    both.press(from); both.move(from + QPointF(20, 0)); both.move(to); both.release(to);
    int picked = 0;
    for (int i = 0; i < 18; i++) picked += both.scene(i)->selecting();
    check(picked == 9 && near(both.scene(0)->selection().left(), from.x(), 1) && near(both.scene(6)->selection().right(), to.x(), 1), QString("lanes in rows: a selection is in every lane of its rows, %1").arg(picked));
    const double high = both.scene(3)->plot().height();
    click(both, both.legend().eye(other).center());
    settled(both);
    check(both.scene(1)->hidden(other) && both.scene(16)->hidden(other) && both.scene(3)->plot().height() > high, "lanes in rows: a lane is hidden in all of them");
}

// what is at the edges of all that: little room, things that are hidden, and what is let go of half way
inline void testEdges(const Rides &rides)
{
    ChartSpec c = rideSpec(rides.typical, 3);
    for (SeriesSpec &s : c.series) s.moment = s.x;
    const auto settled = [](ChartGroup &g) { for (int i = 0; i < 100 && g.advance(16); i++) {} };
    const auto click = [](ChartGroup &g, QPointF at) { g.move(at); g.press(at); g.release(at); };
    const auto across = [](const ChartScene &s, double p) { return QPointF(s.plot().left() + s.plot().width() * p, s.plot().center().y()); };
    const auto drag = [&](ChartGroup &g, ChartScene &s, double from, double to) { g.press(across(s, from)); g.move(across(s, (from + to) / 2)); g.move(across(s, to)); g.release(across(s, to)); settled(g); };
    std::optional<ChartScene::Linked> said;
    QString asked;
    const auto make = [&](ChartGroup &g, int rows, int lanes, double high, const ChartSpec &of) {
        g.setCount(rows * lanes);
        g.setShape(rows, lanes > 1);
        g.setActions({ { "keep", "Keep", Qt::Key_K } });
        g.share(QRectF(0, 0, 1000, high), false);
        for (int k = 0; k < lanes; k++) {
            const ChartSpec one = lanes > 1 ? laneOf(of, k) : of;
            const QList<ChartSpec> all = rows > 1 ? rowsOf(one, rows, 7200.0 / rows) : QList<ChartSpec>{ one };
            for (int r = 0; r < rows; r++) g.scene(r * lanes + k)->setSpec(all[r], false);
        }
        g.arrange();
        QObject::connect(&g, &ChartGroup::linked, &g, [&](ChartScene::Linked l) { said = l; });
        QObject::connect(&g, &ChartGroup::acted, &g, [&](QString what) { asked = what; });
    };
    const auto lined = [](ChartGroup &g) { for (int i = 1; i < g.count(); i++) if (!near(g.scene(i)->plot().left(), g.scene(0)->plot().left(), 0.01) || !near(g.scene(i)->plot().right(), g.scene(0)->plot().right(), 0.01)) return false; return true; };
    {
        ChartGroup g; make(g, 6, 1, 6 * 170, c);
        drag(g, *g.scene(0), 0.2, 0.6);
        check(!g.scene(0)->buttonRect("keep").isEmpty() && g.scene(0)->plot().height() > 55, QString("low: the lowest row there is has room for the bar, and a plot of %1").arg(g.scene(0)->plot().height()));
        g.key(Qt::Key_Return, false);
        check(g.scene(0)->pinned().has_value(), "rows: enter pins, as there is no zooming to what is selected");
    }
    {
        ChartGroup g; make(g, 1, 3, 3 * 90, c);
        ChartScene &a = *g.scene(0), &b = *g.scene(1), &d = *g.scene(2);
        const auto even = [&]() { return QString("%1 %2 %3").arg(a.plot().height()).arg(b.plot().height()).arg(d.plot().height()); };
        drag(g, b, 0.2, 0.6);
        check(!a.buttonRect("keep").isEmpty() && near(a.plot().height(), b.plot().height(), 1) && near(b.plot().height(), d.plot().height(), 1), "low: the first lane has room for the bar, and all plots are as high, " + even());
        click(g, a.buttonRect("zoom").center());
        settled(g);
        check(a.buttonRect("keep").isEmpty() && !d.strip().isEmpty() && near(a.plot().height(), d.plot().height(), 1) && d.strip().bottom() < d.rect().bottom(), "low: and the last for the strip, " + even());
        g.share(QRectF(0, 0, 1000, 3 * 75), false);
        bool all = true;
        for (ChartScene *s : { &a, &b, &d }) all &= !g.legend().rect(s->spec().series[0].id).isEmpty() && near(s->plot().height(), a.plot().height(), 1);
        check(all && g.legend().low(), "low: low lanes have a legend still, which is low too, " + even());
        g.share(QRectF(0, 0, 1000, 420), false);
        drag(g, b, 0.2, 0.6);
        click(g, g.legend().eye(a.spec().series[0].id).center()); settled(g);
        check(a.buttonRect("keep").isEmpty() && !b.buttonRect("keep").isEmpty(), "hidden: the next lane has the bar, when the first has nothing in it");
        click(g, g.legend().eye(d.spec().series[0].id).center()); settled(g);
        check(d.strip().isEmpty() && !b.strip().isEmpty() && d.axisRect("time").isEmpty() && !b.axisRect("time").isEmpty() && b.plot().height() > 60, "hidden: and the one before the last the strip and the time axis, " + even());
        g.press(b.strip().center()); g.move(b.strip().center() + QPointF(30, 0)); g.release(b.strip().center() + QPointF(30, 0));
        check(a.range("time") == b.range("time") && b.range("time") == d.range("time"), "hidden: which moves all of them");
        said->stretch.reset();
        for (ChartScene *s : { &a, &d }) { click(g, g.legend().eye(s->spec().series[0].id).center()); settled(g); }
        check(!a.buttonRect("keep").isEmpty() && b.buttonRect("keep").isEmpty() && !d.strip().isEmpty() && b.strip().isEmpty(), "hidden: until they are shown again");
    }
    {
        ChartGroup g; make(g, 2, 3, 2 * 270, c);
        drag(g, *g.scene(1), 0.2, 0.6);
        click(g, g.legend().eye(c.series[0].id).center()); settled(g);
        check(g.scene(0)->buttonRect("keep").isEmpty() && !g.scene(1)->buttonRect("keep").isEmpty() && g.scene(4)->buttonRect("keep").isEmpty(), "hidden: so it is with lanes in rows");
    }
    {
        // the one that was dragged in is hidden, which leaves the selection in the others
        ChartGroup g; make(g, 1, 3, 600, c);
        ChartScene &b = *g.scene(1);
        drag(g, b, 0.2, 0.6);
        const auto was = said->stretch;
        click(g, g.legend().eye(b.spec().series[0].id).center()); settled(g);
        check(was && said->stretch == was, "hidden: what was selected in it is still selected for other charts");
        asked.clear();
        g.key(Qt::Key_K, false);
        check(asked == "keep", "hidden: and can be kept from the keyboard");
    }
    {
        ChartSpec fine = c; // one has more decimals on its axis, the more room there is
        fine.axes << AxisSpec { "fine", "Fine" };
        fine.series[1] = SeriesSpec { "fine", "Fine", SeriesSpec::Line, "time", "fine", numbers({ { 0, 7200 }, { 0, 0.0002 } }), 0, 1 };
        ChartGroup g; make(g, 1, 3, 280, fine);
        const bool before = lined(g);
        g.share(QRectF(0, 0, 1000, 1400), false);
        check(before && lined(g), "lanes: they are in line at another size");
        Theme large = c.theme;
        large.labels.setPointSizeF(large.labels.pointSizeF() * 1.8);
        for (int i = 0; i < 3; i++) g.scene(i)->setTheme(large);
        g.arrange();
        check(lined(g), "lanes: and with other text");
    }
    {
        // the same trend in every row, which is that of the whole ride
        ChartSpec t = c;
        MarkerSpec m;
        m.id = "trend"; m.kind = MarkerSpec::Trend; m.series = t.series[0].id; m.color = Qt::magenta;
        t.markers = { m };
        ChartScene whole;
        whole.setRect(QRectF(0, 0, 1000, 400));
        whole.setSpec(t, false);
        const auto texts = [](const ChartScene &s) { QStringList l; for (const auto &i : drawn(s)) if (auto x = std::get_if<Text>(&i); x && x->text.startsWith("y = ")) l << x->text; return l; };
        ChartGroup g; make(g, 6, 1, 1500, t);
        QStringList all;
        QVector<double> ends;
        for (int r = 0; r < 6; r++) {
            const ChartScene &s = *g.scene(r);
            all << texts(s);
            const QString y = t.series[0].yaxis;
            for (const auto &i : drawn(s)) if (auto l = std::get_if<Shape>(&i); l && l->kind == Shape::Line && l->color.rgb() == QColor(Qt::magenta).rgb())
                for (double at : { l->a.y(), l->b.y() }) ends << s.range(y).from + (s.plot().bottom() - at) / s.plot().height() * s.range(y).span();
        }
        bool on = ends.count() == 12;
        for (int r = 1; r < 6 && on; r++) on = near(ends[r * 2], ends[r * 2 - 1], 0.01);
        check(all.count() == 1 && all == texts(whole), "rows: the trend is that of all of it, and is written once, " + all.join(" / "));
        check(on, "rows: and goes on from one to the next");
    }
    {
        ChartScene s;
        s.setAnimated(false);
        s.setRect(QRectF(0, 0, 1000, 400));
        s.setSpec(c, false);
        const auto over = [&]() { s.move(QPointF(s.axisRect(s.inFront()->yaxis).center())); };
        over();
        const QString was = s.along();
        s.setFront(c.series[1].id);
        check(was == c.series[0].yaxis && s.along() == c.series[1].yaxis && s.beyond().contains("above"), "over an axis: another that is brought to the front has its own values there, " + s.beyond());
        s.setHidden(c.series[1].id, true);
        check(s.along() == s.inFront()->yaxis && s.along() != c.series[1].yaxis, "over an axis: and when that is hidden, the next");
        s.setHidden(c.series[1].id, false);
        s.setFront(QString());

        // the ends
        const QRectF p = s.plot();
        const auto go = [&](double from, double to) { s.press(across(s, from)); s.move(across(s, (from + to) / 2)); s.move(across(s, to)); };
        go(0.5, 0.8); s.release(across(s, 0.8));
        const double wide = s.selection().width();
        go(0.6, 0.99); s.release(across(s, 0.99));
        check(near(s.selection().width(), wide, 0.01) && near(s.selection().right(), p.right(), 0.01), QString("a selection is moved no further than the end, as wide as it was, %1 and %2").arg(s.selection().width()).arg(wide));
        const QRectF had = s.selection();
        go(0.1, 0.3);
        const bool other = s.selection() != had;
        s.letGo();
        check(other && s.selection() == had, "escape: while selecting, what was selected before is again");
        s.release(across(s, 0.3));
        s.deselect();
        s.move(across(s, 0.4));
        const auto x = s.pointerX();
        const QString there = s.readout(QString());
        s.setRect(QRectF(0, -130, 1000, 400));
        check(x && s.pointerX() == x && s.readout(QString()) == there, "a chart that is scrolled takes the pointer along");
        s.setRect(QRectF(50, -130, 1000, 400));
        check(s.pointerX() && near(*s.pointerX(), *x, 0.001), "and sideways");
    }
    {
        // the keyboard, in rows
        ChartGroup g; make(g, 6, 1, 1500, c);
        const auto keys = [&](int key, bool shift, int n) { for (int i = 0; i < n; i++) g.key(key, shift); };
        click(g, across(*g.scene(0), 0.2));
        g.key(Qt::Key_Escape, false);
        keys(Qt::Key_Right, true, 5);
        const auto first = said->stretch;
        g.key(Qt::Key_Escape, false);
        const bool gone = !said->stretch;
        keys(Qt::Key_Right, true, 3);
        check(first && gone && said->stretch && said->stretch->from >= first->to - 2, "rows: after escape, shift starts another selection from there");
        g.move(across(*g.scene(2), 0.5));
        g.key(Qt::Key_Right, true);
        check(said->stretch && said->stretch->from > 2 * 1200, "rows: and after the mouse has moved");
        const auto kept = said->stretch;
        g.press(across(*g.scene(3), 0.2)); g.move(across(*g.scene(3), 0.3)); g.move(across(*g.scene(4), 0.5));
        const bool other = said->stretch != kept;
        const bool wanted = g.key(Qt::Key_Escape, false);
        check(other && wanted && said->stretch == kept, "rows: escape while selecting has what was selected before");
        const auto after = said->stretch;
        g.move(across(*g.scene(5), 0.5));
        g.release(across(*g.scene(5), 0.5));
        check(said->stretch == after, "rows: and nothing more comes of that press");
    }
    {
        ChartGroup g; make(g, 1, 1, 400, c);
        ChartScene &s = *g.scene();
        g.press(across(s, 0.2)); g.move(across(s, 0.4));
        g.forget();
        const QRectF had = s.selection();
        g.move(across(s, 0.7));
        check(!had.isEmpty() && s.selection() == had && !s.sizing(), "when the mouse goes elsewhere with its button down, moving it back selects nothing more");
    }
    {
        // the plots stay where they are until the button is up, whichever lane it is in
        ChartGroup g;
        make(g, 1, 3, 3 * 90, c);
        settled(g);
        const auto where = [&]() { return QVector<QRectF> { g.scene(0)->plot(), g.scene(1)->plot(), g.scene(2)->plot() }; };
        const auto was = where();
        g.press(across(*g.scene(1), 0.3));
        g.move(across(*g.scene(1), 0.5));
        g.move(across(*g.scene(1), 0.6));
        const bool still = where() == was;
        g.release(across(*g.scene(1), 0.6));
        check(still && !g.scene(0)->buttonRect("keep").isEmpty() && where() != was, "a drag in one lane moves no other, until it is let go");
    }
    {
        // a hidden lane has what it needs at another width too, where it may have no name
        ChartGroup g;
        make(g, 1, 3, 600, c);
        g.scene(1)->setHidden(c.series[1].id, true);
        g.arrange();
        g.share(QRectF(0, 0, 130, 600), false);
        QVector<double> now, then;
        for (int i = 0; i < 3; i++) now << g.scene(i)->rect().height();
        g.arrange();
        for (int i = 0; i < 3; i++) then << g.scene(i)->rect().height();
        check(now == then, QString("narrow: the lanes are as high as they will be, %1 and %2").arg(now[1]).arg(then[1]));
    }
    {
        ChartSpec d = c;
        for (AxisSpec &a : d.axes) if (a.id == c.series[1].yaxis) a.shown = false;
        ChartScene s;
        s.setRect(QRectF(0, 0, 1000, 400));
        s.setSpec(d, false);
        s.key(Qt::Key_Down, false);
        check(s.inFront()->id == c.series[2].id, "down skips a curve with no axis to show, " + s.inFront()->id);

        // little room for names
        s.setFront(QString());
        s.setSpec(c, false);
        ChartSpec small = c;
        small.tile = true;
        s.setSpec(small, false);
        s.setRect(QRectF(0, 0, 400, 155));
        int names = 0;
        for (const SeriesSpec &one : c.series) names += !s.nameRect(one.id).isEmpty();
        s.setHidden(c.series[1].id, true);
        check(names == 2 && !s.nameRect(c.series[1].id).isEmpty(), QString("low: one that is hidden has its name still, of the %1 there is room for").arg(names));
        s.setHidden(c.series[0].id, true);
        check(s.inFront()->id == c.series[2].id && !s.nameRect(c.series[2].id).isEmpty() && !s.nameRect(c.series[0].id).isEmpty(), "low: but the one in front comes first, and then a hidden one");
        s.key(Qt::Key_H, true);
        check(!s.hidden(c.series[0].id) && !s.hidden(c.series[1].id), "keys: shift and h brings back all that is hidden");
        check(!s.key(Qt::Key_H, true), "keys: and is not wanted when nothing is");
        s.setRect(QRectF(0, 0, 310, 155));
        names = 0;
        for (const SeriesSpec &one : c.series) names += !s.nameRect(one.id).isEmpty();
        s.setHidden(c.series[0].id, true);
        check(names == 1 && !s.nameRect(s.inFront()->id).isEmpty() && s.inFront()->id == c.series[1].id, QString("low: and with room for %1, it is that of the one in front").arg(names));
    }
    {
        // points at one place, of which the pointer is on the first
        ChartSpec d;
        d.theme = darkTheme();
        d.axes << AxisSpec { "x", "X", AxisSpec::Linear, false } << AxisSpec { "y", "Y" };
        d.series << SeriesSpec { "s", "S", SeriesSpec::Scatter, "x", "y", numbers({ { 1, 2, 2, 2, 3 }, { 1, 2, 2, 2, 3 } }), 0, 1 };
        ChartScene s;
        s.setRect(QRectF(0, 0, 600, 400));
        s.setSpec(d, false);
        QStringList went;
        for (int i = 0; i < 5; i++) { s.key(Qt::Key_Right, false); went << QString::number(s.picked().sample); }
        check(went.join(" ") == "0 1 2 3 4", "right goes on past points that are at one place, " + went.join(" "));

        // what is said with a value: after the name, where there is room for that
        ChartSpec e;
        e.theme = darkTheme();
        e.axes << AxisSpec { "x", "X", AxisSpec::Time, false } << AxisSpec { "y", "Y" };
        e.series << SeriesSpec { "s", "S", SeriesSpec::Line, "x", "y", numbers({ { 0, 10, 20 }, { 1, 2, 3 } }, { "5:00\n1 May", "4:00\n2 May", "" }), 0, 1 };
        for (double high : { 400.0, 150.0 }) {
            ChartScene l;
            l.setRect(QRectF(0, 0, 600, high));
            l.setSpec(e, false);
            l.move(QPointF(l.position("s", 1).x(), l.plot().center().y()));
            const DrawList o = ::over(l);
            check(l.readout("s") == "2 (4:00, 2 May)" && writes(o, "2") && writes(o, ", 4:00, 2 May") == (high > 200),
                  QString("more is said with a value, %1 high: ").arg(high) + words(o).join("|"));
            l.move(QPointF(l.position("s", 2).x() - 1, l.plot().center().y()));
            check(l.readout("s") == "3" && writes(::over(l), "3"), "and nothing where there is no more to say: " + words(::over(l)).join("|"));
        }

        const auto dots = [&]() { int n = 0; ChartScene l; l.setRect(QRectF(0, 0, 600, 300)); l.setSpec(e, false); l.move(QPointF(l.position("s", 1).x(), l.plot().center().y())); for (const auto &i : ::over(l)) if (auto d = std::get_if<Shape>(&i)) n += d->kind == Shape::Ellipse; return n; };
        const int line = dots();
        e.series[0].line = Qt::NoPen;
        check(line == 1 && dots() == 0, "there is no dot on a series that has nothing drawn, only what is written at it");

        // names along the top, with less room than they need
        d.series[0].name = "A series with a name that is much longer than there is any room for";
        s.setRect(QRectF(0, 0, 260, 300));
        s.setSpec(d, false);
        double right = 0;
        for (const auto &i : drawn(s)) if (auto t = std::get_if<Text>(&i); t && t->text.startsWith("A ser")) right = t->at.x() + QFontMetricsF(t->font).horizontalAdvance(t->text);
        s.move(s.position("s", 4));
        double value = 0;
        for (const auto &i : ::over(s)) if (auto t = std::get_if<Text>(&i); t && t->text == "3" && t->align == (Qt::AlignLeft | Qt::AlignTop)) value = t->at.x();
        check(right > 0 && right < value && value < 250, QString("low: a long name along the top is cut short, and has its value after it, %1 and %2").arg(right).arg(value));
    }
}

inline void testLinked()
{
    std::vector<double> secs, watts, rpm, back;
    for (int i = 0; i < 100; i++) {
        if (i >= 40 && i < 60) continue;
        secs.push_back(i);
        watts.push_back(100 + i);
        rpm.push_back(90 - (i * 37) % 50);
        back.push_back(i);
    }
    const Dataset::Handle data = Dataset::make({ Column::make(std::move(secs)), Column::make(std::move(watts)), Column::make(std::move(rpm)), Column::make(std::move(back)) });
    const auto spec = [&](SeriesSpec::Type type, int x, int y, const QString &along) {
        ChartSpec c;
        c.legend = ChartSpec::Bottom;
        AxisSpec ax, ay;
        ax.id = along; ax.vertical = false;
        ay.id = "y"; ay.vertical = true;
        c.axes = { ax, ay };
        SeriesSpec s;
        s.id = "s"; s.name = "s"; s.type = type; s.data = data; s.x = x; s.y = y; s.xaxis = along; s.yaxis = "y"; s.moment = 3; s.color = Qt::red;
        if (type == SeriesSpec::Scatter) { s.symbol = Symbol::Circle; s.line = Qt::NoPen; }
        c.series = { s };
        return c;
    };
    ChartGroup g;
    std::optional<ChartScene::Linked> said;
    int what = 0;
    QObject::connect(&g, &ChartGroup::linked, &g, [&](ChartScene::Linked l) { said = l; });
    QObject::connect(&g, &ChartGroup::changed, &g, [&](int w) { what |= w; });
    for (int i = 0; i < 4; i++) g.add();
    g.share(QRectF(0, 0, 800, 1200), false);
    ChartScene &line = *g.scene(0), &beside = *g.scene(1), &dots = *g.scene(2), &apart = *g.scene(3);
    line.setSpec(spec(SeriesSpec::Line, 0, 1, "time"), false);
    beside.setSpec(spec(SeriesSpec::Line, 0, 2, "time"), false);
    dots.setSpec(spec(SeriesSpec::Scatter, 2, 1, "rpm"), false);
    apart.setSpec(spec(SeriesSpec::Line, 0, 1, "other"), false);
    const auto at = [&](const ChartScene &c, int i) { return QPointF(c.position("s", i).x(), c.plot().center().y()); };
    const auto ellipses = [](const DrawList &l) { int n = 0; for (const auto &d : l) if (const Shape *s = std::get_if<Shape>(&d)) n += s->kind == Shape::Ellipse; return n; };
    const auto curve = [](const DrawList &l) { for (const auto &d : l) if (const Curve *c = std::get_if<Curve>(&d)) return *c; return Curve(); };

    // a moment
    what = 0;
    g.move(at(line, 30));
    check(said && said->moment && near(*said->moment, 30) && !said->stretch, "linked: pointing at a line says when that was");
    check(what == ChartScene::Overlay, "linked: and only what is over the charts is drawn again");
    check(beside.readout("s").toDouble() == (*data->column(2))[30], "linked: one beside it with the same axis has its value then, " + beside.readout("s"));
    check(ellipses(over(dots)) == 2, "linked: which on a scatter is one dot, with an edge");
    check(!apart.readout("s").isEmpty() && ellipses(over(apart)) == 1, "linked: and a chart with another axis has it by the time");
    g.move(at(line, 30) + QPointF(line.position("s", 59).x() - line.position("s", 20).x(), 0) / 2);
    g.leave();
    check(said && !said->moment && beside.readout("s").isEmpty() && ellipses(over(dots)) == 0 && ellipses(over(apart)) == 0, "linked: nothing is left of it when the pointer leaves");
    g.setLinked({ 50.0, {}, false });
    check(ellipses(over(dots)) == 0 && line.readout("s").isEmpty(), "linked: a moment in a gap is on none of them");
    g.setLinked({ 5000.0, {}, false });
    check(ellipses(over(dots)) == 0 && line.readout("s").isEmpty(), "linked: nor is one after the end");
    g.setLinked({});

    // whoever has the group says what others have, each time it hears from this one
    const QMetaObject::Connection echo = QObject::connect(&g, &ChartGroup::linked, &g, [&]() { g.setLinked({ {}, Range { 70, 80 }, false }); });
    const auto colored_ = [&]() { int n = 0; for (const auto &d : drawn(dots)) if (const Points *p = std::get_if<Points>(&d)) if (!p->selecting) n += p->x->count(); return n; };
    g.move(at(line, 30));
    check(ellipses(over(dots)) == 2 && ellipses(over(apart)) == 1, "linked: what one points at in the others stays when they are told of a stretch from elsewhere");
    check(near(colored_(), 11, 1), "linked: which they show as well");
    g.press(at(line, 10)); g.move(at(line, 30)); g.release(at(line, 30));
    check(near(colored_(), 21, 1), QString("linked: but a selection in here comes before one from elsewhere, %1").arg(colored_()));
    g.leave();
    check(near(colored_(), 21, 1), "linked: also when the pointer has left");
    std::optional<ChartScene::Linked> last;
    const QMetaObject::Connection heard = QObject::connect(&g, &ChartGroup::linked, &g, [&](ChartScene::Linked l) { last = l; });
    g.press(at(apart, 45)); g.move(at(apart, 70)); g.release(at(apart, 70));
    g.move(at(line, 35));
    check(last && last->stretch && last->stretch->from > 50, "linked: of two selections the last counts, wherever the pointer goes");
    const QPointF middle = dots.plot().center();
    g.press(middle); g.move(middle + QPointF(60, 60)); g.release(middle + QPointF(60, 60));
    check(dots.selecting() && last && last->stretch && last->stretch->from > 50, "linked: and a box on a scatter does not take it away");
    g.press(dots.plot().topLeft() + QPointF(3, 3)); g.release(dots.plot().topLeft() + QPointF(3, 3));
    g.press(at(apart, 55)); g.release(at(apart, 55));
    for (int i = 0; i < 2; i++) g.key(Qt::Key_Escape, false);
    QObject::disconnect(heard);
    QObject::disconnect(echo);
    g.press(at(line, 70)); g.release(at(line, 70));
    check(line.pinned() && beside.pinned() && near(*beside.pinned(), *line.pinned()) && near(*line.pinned(), 90, 1) && !apart.pinned(), "linked: one beside it is pinned with it");
    for (int i = 0; i < 2; i++) g.key(Qt::Key_Escape, false);
    check(!line.pinned() && !beside.pinned() && !line.selecting() && !beside.selecting(), "linked: and lets go with it");
    g.setLinked({});
    g.leave();

    // the keyboard goes from one to the next, and what it points at is linked as well
    g.press(at(line, 50)); g.release(at(line, 50));
    for (int i = 0; i < 3; i++) g.key(Qt::Key_Escape, false);
    g.key(Qt::Key_Right, false);
    check(!line.readout("s").isEmpty() && !beside.readout("s").isEmpty(), "linked: a pointer that is moved with the keyboard is on those beside it");
    g.key(Qt::Key_Down, false);
    g.key(Qt::Key_Down, false);
    g.key(Qt::Key_Right, false);
    check(dots.picked().sample >= 0 && g.sentence() == dots.sentence(), "linked: down goes on to the next chart");
    g.key(Qt::Key_Down, false);
    check(!g.key(Qt::Key_Down, false), "linked: until the last");
    for (int i = 0; i < 4; i++) { g.key(Qt::Key_Escape, false); g.key(Qt::Key_Up, false); }
    for (int i = 0; i < 4; i++) for (ChartScene *c : { &line, &beside, &dots, &apart }) c->letGo();
    g.setLinked({});
    g.leave();

    // from a scatter
    g.move(dots.position("s", 70));
    check(said && said->moment && near(*said->moment, (*data->column(3))[dots.picked().sample]), "linked: pointing at a dot says when it was");
    check(!line.readout("s").isEmpty(), "linked: and the lines show it");
    g.leave();

    // a stretch
    g.press(at(line, 10)); g.move(at(line, 20)); g.release(at(line, 20));
    check(said && said->stretch && near(said->stretch->from, 10, 1) && near(said->stretch->to, 20, 1), "linked: a selection is a stretch of time");
    check(beside.selecting() && near(beside.selection().left(), beside.position("s", 10).x(), 1) && near(beside.selection().right(), beside.position("s", 20).x(), 1), "linked: one beside it has the same selection");
    int grey = 0, colored = 0;
    for (const auto &d : drawn(dots)) if (const Points *p = std::get_if<Points>(&d)) (p->selecting ? grey : colored) += p->x->count();
    check(grey == 80 && near(colored, 11, 1), QString("linked: a scatter is grey but for the dots of that time, %1 of %2").arg(colored).arg(grey));
    const Curve c = curve(drawn(apart));
    check(!apart.selecting() && c.selecting && near(c.from, apart.position("s", 10).x(), 10) && near(c.to, apart.position("s", 20).x(), 10), "linked: and a line with another axis is but for that part");
    ChartScene::Linked hover { {}, Range { 70, 80 }, true };
    line.setLinked(hover);
    check(near(curve(drawn(line)).from, line.position("s", 50).x(), 1) && line.selecting(), "linked: an interval that is pointed at comes before the selection");
    g.press(at(line, 25)); g.move(at(line, 35)); g.release(at(line, 35));
    check(near(curve(drawn(line)).from, line.position("s", 25).x(), 1) && near(curve(drawn(line)).to, line.position("s", 35).x(), 1), "linked: but not before one that is made since");
    g.key(Qt::Key_Escape, false);
    g.press(at(line, 10)); g.move(at(line, 20)); g.release(at(line, 20));
    line.setLinked({});
    check(near(curve(drawn(line)).from, line.selection().left(), 1), "linked: which is there again after it");
    dots.setLinked({ {}, Range { 41, 59 }, true });
    colored = 0;
    for (const auto &d : drawn(dots)) if (const Points *p = std::get_if<Points>(&d)) colored += p->selecting ? 0 : p->x->count();
    check(colored == 0, "linked: nothing is in a stretch where nothing was recorded");
    apart.setLinked({ {}, Range { 41, 59 }, true });
    check(curve(drawn(apart)).selecting && curve(drawn(apart)).to < 0, "linked: nor is any of a line");

    // shown and moved together
    g.doubleClick(line.selection().center());
    for (int i = 0; i < 100 && g.advance(16); i++) {}
    check(near(line.range("time").from, beside.range("time").from) && near(line.range("time").to, beside.range("time").to) && line.range("time").span() < 20, "linked: one beside it is zoomed with it");
    check(apart.range("other").span() > 90, "linked: and one with another axis is not");
    g.doubleClick(line.plot().center());
    check(beside.range("time").span() > 90, "linked: and back");

    // another activity
    dots.setLinked({ 30.0, Range { 10, 20 }, false });
    SeriesSpec extra;
    extra.id = "extra";
    extra.xaxis = "rpm";
    extra.yaxis = "y";
    extra.steps = true;
    extra.data = Dataset::make({ Column::make({ 50, 60, 70 }), Column::make({ 110, 120, 130 }) });
    dots.setOver({ extra });
    check(curve(drawn(dots)).x && curve(drawn(dots)).x->count() == 5, "linked: a curve can be drawn over one, in steps");
    ChartSpec again = spec(SeriesSpec::Scatter, 2, 1, "rpm");
    dots.setSpec(again, false);
    grey = 0;
    for (const auto &d : drawn(dots)) if (const Points *p = std::get_if<Points>(&d)) grey += p->selecting;
    check(!grey && ellipses(over(dots)) == 0 && !curve(drawn(dots)).x, "linked: nothing of it is there once the chart is told of another");
    again.series[0].moment = -1;
    dots.setSpec(again, false);
    dots.setLinked({ 30.0, Range { 10, 20 }, false });
    for (const auto &d : drawn(dots)) if (const Points *p = std::get_if<Points>(&d)) grey += p->selecting;
    check(!grey && ellipses(over(dots)) == 0, "linked: nor on one that does not say when its samples were");

    // one sample
    ChartSpec one = spec(SeriesSpec::Scatter, 0, 1, "rpm");
    one.series[0].data = Dataset::make({ Column::make({ 5 }), Column::make({ 7 }), Column::make({ 1 }), Column::make({ 12 }) });
    dots.setSpec(one, false);
    dots.setLinked({ 12.0, Range { 12, 12 }, false });
    check(ellipses(over(dots)) == 2, "linked: one sample is enough");
    dots.setLinked({ 30.0, {}, false });
    check(ellipses(over(dots)) == 0, "linked: and is only at its own time");
}

#include "legendtests.h"

inline int runTests(const Rides &rides, const QString &only)
{
    const QVector<QPair<QString, std::function<void()>>> tests {
        { "text", []() { testText(); } }, { "thinning", [&]() { testThinning(rides); } }, { "copies", [&]() { testColumns();
    testCopies(rides); } },
        { "shapes", []() { testShapes(); } }, { "pictures", []() { testPictures(); } }, { "colors", []() { testPointColors(); } }, { "clips", [&]() { testClips(rides); } }, { "placed", [&]() { testPlaced(rides); } }, { "kinds", []() { testKinds(); } }, { "mouse", [&]() { testMouse(rides); } }, { "transitions", [&]() { testTransitions(rides); } },
        { "widget", [&]() { testWidget(rides); } }, { "export", [&]() { testExport(rides); } }, { "compared", []() { testCompared(); } }, { "linked", []() { testLinked(); testUneven(); } }, { "stretch", [&]() { testStretch(rides); } }, { "lines", [&]() { testLines(rides); testTimeOfDay(rides); testBehind(rides); testNoisyColors(rides); } }, { "lanes", [&]() { testLanes(rides); } }, { "edges", [&]() { testEdges(rides); } }, { "legend", [&]() { testLegend(rides); } } };
    for (const auto &t : tests) if (only.isEmpty() || t.first == only) t.second();
    printf("%d of %d checks failed\n", gl_failed, gl_checked);
    return gl_failed || !gl_checked ? 1 : 0;
}

inline int saveImages(const Rides &rides, const QString &folder)
{
    QDir().mkpath(folder);
    Offscreen gpu;
    gpu.size(QSize(1100, 560), 2);
    const QVector<QPair<QString, ChartSpec>> all { { "ride", rideSpec(rides.typical, 7, true) }, { "stress", rideSpec(rides.stress) }, { "scatter", scatterSpec(rides.typical) },
                                                   { "zones", zonesSpec(rides.typical) }, { "shapes", shapesSpec() }, { "stacked", barsSpec(ChartSpec::Stacked) }, { "pie", pieSpec() }, { "marked", markedSpec() }, { "bests", bestsSpec() }, { "compared", comparedSpec() }, { "pinned", rideSpec(rides.typical, 7, true) }, { "named", rideSpec(rides.typical, 7, true) }, { "along", rideSpec(rides.typical, 7, true) }, { "stretch", rideSpec(rides.typical, 7, true) }, { "piled", scatterSpec(rides.typical) } };
    for (const auto &c : all) {
        ChartScene s;
        s.setRect(QRectF(0, 0, 1100, 560));
        s.setSpec(c.second, false);
        if (c.first == "stress" || c.first == "scatter") {
            const QPointF at = s.plot().center();
            s.press(at - QPointF(150, 100)); s.move(at + QPointF(80, 90)); s.release(at + QPointF(80, 90));
        }
        if (c.first == "pinned") { const QPointF at(s.plot().left() + s.plot().width() * 0.3, s.plot().center().y()); s.press(at); s.release(at); }
        s.move(s.plot().center() + QPointF(-30, 20));
        if (c.first == "named") { s.setHidden("CAD", true); s.setAnimated(false); s.move(s.nameRect("HR").center() + QPointF(20, 0)); }
        if (c.first == "stretch") {
            const QPointF at = s.plot().center();
            s.setActions({ { "keep", "Keep as interval", 0 } });
            s.zoomTo("time", { 1500, 4500 }, false);
            s.press(at); s.move(at + QPointF(200, 0)); s.release(at + QPointF(200, 0));
        }
        if (c.first == "along" || c.first == "piled") s.move(QPointF(s.axisRect(s.inFront()->yaxis).center().x(), s.plot().center().y()));
        DrawList l = drawn(s);
        s.drawOverlay(l);
        gpu.image(l, gl_ground).save(folder + "/" + c.first + "-gpu.png");
        gpu.reference(l, gl_ground).save(folder + "/" + c.first + "-qpainter.png");
    }
    // lanes, rows, and lanes in rows
    ChartSpec c = rideSpec(rides.typical, 4);
    for (SeriesSpec &s : c.series) s.moment = s.x;
    const auto lane = [&](int i) { return laneOf(c, i); };
    const auto save = [&](const char *name, int rows, int lanes) {
        gpu.size(QSize(1100, 900), 2);
        ChartGroup g;
        g.setCount(rows * lanes);
        g.setShape(rows, lanes > 1);
        g.setActions({ { "keep", "Keep as interval", 0 } });
        g.share(QRectF(0, 0, 1100, 900), false);
        for (int k = 0; k < lanes; k++) {
            const QList<ChartSpec> all = rows > 1 ? rowsOf(lanes > 1 ? lane(k) : c, rows, 7200.0 / rows) : QList<ChartSpec>{ lane(k) };
            for (int r = 0; r < rows; r++) g.scene(r * lanes + k)->setSpec(all[r], false);
        }
        g.arrange();
        const QPointF a = g.scene(0)->plot().center(), b = g.scene(rows * lanes - 1)->plot().center() + QPointF(150, 0);
        g.press(a); g.move(a + QPointF(20, 0)); g.move(b); g.release(b);
        g.leave();
        DrawList l;
        g.draw(l, QRectF(0, 0, 1100, 900));
        g.drawOverlay(l, QRectF(0, 0, 1100, 900));
        gpu.image(l, gl_ground).save(folder + "/" + name + ".png");
    };
    save("lanes", 1, 4);
    save("rows", 4, 1);
    save("lanesinrows", 3, 3);
    return 0;
}

#endif
