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
inline DrawList over(const ChartScene &s) { DrawList l; s.drawOverlay(l); return l; }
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
    check(s.spec().series.size() == 7 && s.legendRect("").isValid(), "the legend has the x axis and 7 series");

    // hover on a line chart
    s.move(p.center());
    check(near(s.readout("").split(':')[0].toInt(), 1), "hover: the legend shows the time, " + s.readout(""));
    bool all = true;
    for (const SeriesSpec &x : s.spec().series) all &= !s.readout(x.id).isEmpty();
    check(all, "hover: and a value for every series");
    const double at = 3600;
    check(s.readout("WATTS").toDouble() == (*rides.typical.data->column(rides.typical.column("WATTS")))[int(at)], "hover: which is that of the nearest sample");
    int marks = 0, texts = 0;
    for (const auto &i : over(s)) { if (auto e = std::get_if<Shape>(&i)) marks += e->kind == Shape::Ellipse; if (std::get_if<Text>(&i)) texts++; }
    check(marks == 7, "hover: with a marker on each");
    check(texts >= 8 + 8, "hover: the pointer's value is on every axis");
    s.leave();
    check(s.readout("WATTS").isEmpty(), "leave: the values are cleared");

    // over an axis
    check(s.move(s.axisRect("HR").center()) == ChartScene::Everything && s.isolated() == "HR", "axis: hover isolates its series");
    s.advance(50);
    check(s.opacity("WATTS") > 0 && s.opacity("WATTS") < 1, "axis: the others fade");
    finish(s);
    check(s.opacity("WATTS") == 0 && s.opacity("HR") == 1, "axis: and are gone");
    s.move(p.center());
    finish(s);
    check(s.opacity("WATTS") == 1 && s.isolated().isEmpty(), "axis: they return when the pointer leaves");

    // the legend
    s.press(s.legendRect("CAD").center());
    s.release(s.legendRect("CAD").center());
    finish(s);
    check(s.hidden("CAD") && s.opacity("CAD") == 0, "legend: a click hides a series");
    s.move(p.center());
    check(s.readout("CAD").isEmpty(), "legend: and it has no value");
    s.press(s.legendRect("CAD").center());
    s.release(s.legendRect("CAD").center());
    finish(s);
    check(!s.hidden("CAD"), "legend: another shows it");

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
    s.press(p.topLeft() + QPointF(5, 5)); s.release(p.topLeft() + QPointF(5, 5));
    check(!s.selecting(), "select: a click clears it");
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
    check(!c.readout(pick.series).isEmpty() && !c.readout("").isEmpty(), "scatter: and its values are in the legend");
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
    check(z.readout("") == "Z3" && !z.readout("first").isEmpty() && !z.readout("second").isEmpty(), "bars: the legend shows every bar of the category");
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
    check(stack.readout("") == "4" && stack.readout("b0") == "10" && stack.readout("b1").isEmpty() && stack.readout("b2") == "5", "stacked bars: the legend has each value, and none where it is missing");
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
    m.press(QPointF(m.position("p", 6).x() - 3, 100)); m.move(QPointF(m.position("p", 12).x() + 3, 200)); m.release(QPointF(m.position("p", 12).x() + 3, 200));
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
    check(bands == 2 && clear && words(stepped).contains("Low") && words(stepped).contains("High") && !words(stepped).contains("Beyond"), QString("bands: %1 are drawn, as far as the axis goes, and one beyond it is not").arg(bands));

    // minutes are written with their seconds, and marked at whole ones
    ChartSpec pace = markedSpec();
    for (AxisSpec &axis : pace.axes) if (axis.vertical) { axis.kind = AxisSpec::Minutes; axis.from = 4; axis.to = 6; }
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
        if (!(t->align & Qt::AlignHCenter)) continue; // it is in the legend too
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

    // the places for a legend
    for (auto where : { ChartSpec::Left, ChartSpec::Right, ChartSpec::Bottom, ChartSpec::Top }) {
        ChartScene l;
        show(l, markedSpec(where));
        const QRectF r = l.legendRect("p"), p = l.plot();
        const bool ok = where == ChartSpec::Left ? r.right() < p.left() : where == ChartSpec::Right ? r.left() > p.right() : where == ChartSpec::Top ? r.bottom() < p.top() : r.top() > p.bottom();
        check(ok && l.rect().contains(r), QString("legend: at the %1").arg(where == ChartSpec::Left ? "left" : where == ChartSpec::Right ? "right" : where == ChartSpec::Top ? "top" : "bottom"));
    }
    ChartScene none;
    show(none, markedSpec(ChartSpec::Nowhere));
    check(!none.legendRect("p").isValid(), "legend: or nowhere");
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
    check(!v.scene()->selecting(), "a click clears it");
    QTest::mousePress(&v, Qt::LeftButton, {}, p.toPoint());
    QTest::qWait(500);
    check(v.cursor().shape() == Qt::ClosedHandCursor, "holding the button still starts a pan");
    QTest::mouseRelease(&v, Qt::LeftButton, {}, p.toPoint());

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
    v.saveSvg(dir.filePath("chart.svg"));
    QFile f(dir.filePath("chart.svg"));
    if (!f.open(QIODevice::ReadOnly)) { check(false, "the SVG was written"); return; }
    const QByteArray svg = f.readAll();
    check(QSvgRenderer(svg).isValid(), QString("the SVG is valid, %1 KB").arg(svg.size() / 1024));
    check(!svg.contains("<image"), "it has no pictures in it");
    check(svg.count("<text") > 20, "its text is text");
    const int most = [&]() { int n = 0; for (const QByteArray &l : svg.split('\n')) if (l.contains("<polyline")) n = std::max(n, int(l.count(','))); return n; }();
    check(most >= 7201, QString("its lines have every sample, %1 points").arg(most));
}

// several subjects: the legend has a row for each, with values and real dates
inline void testCompared()
{
    auto text = [](const DrawList &l, const QString &what) { return std::any_of(l.begin(), l.end(), [&](const auto &d) { const Text *t = std::get_if<Text>(&d); return t && t->text == what; }); };
    for (auto place : { ChartSpec::Top, ChartSpec::Bottom, ChartSpec::Left, ChartSpec::Right }) {
        ChartScene s;
        s.setAnimated(false);
        s.setRect(QRectF(0, 0, 1400, 500));
        s.setSpec(comparedSpec(place), false);
        const QRectF spring = s.legendRowRect("s1"), autumn = s.legendRowRect("s3"), distance = s.legendColumnRect("Distance"), longest = s.legendColumnRect("Longest"), cell = s.legendRect("1/s3");
        check(spring.isValid() && autumn.top() > spring.bottom() && longest.left() > distance.right() && near(cell.top(), autumn.top()) && near(cell.left(), longest.left())
              && !s.plot().intersects(autumn) && !s.plot().intersects(cell), QString("compared: a row for each subject and a column for each series, legend place %1").arg(int(place)));

        s.move(s.position("0/s1", 30));
        check(s.readout("0/s1").endsWith(" (02 Apr 26)") && s.readout("0/s2").endsWith(" (03 Jul 26)") && s.readout("").toDouble() == 30 && text(over(s), s.readout("1/s3")),
              QString("compared: values say which day they are from, as %1").arg(s.readout("0/s1")));
        s.move(s.position("0/s1", 80));
        check(!s.readout("0/s2").isEmpty() && s.readout("0/s3").isEmpty(), "compared: one that has ended has no value");

        auto click = [&](QRectF r) { s.press(r.center()); s.release(r.center()); };
        click(autumn);
        check(s.hidden("0/s3") && s.hidden("1/s3") && !s.hidden("0/s1"), "compared: a click on a subject hides it");
        click(autumn);
        click(longest);
        check(!s.hidden("0/s3") && s.hidden("1/s1") && s.hidden("1/s2") && s.hidden("1/s3") && !s.hidden("0/s1"), "compared: a click on a series hides it for them all");
        click(s.legendRect("1/s2"));
        check(!s.hidden("1/s2") && s.hidden("1/s1"), "compared: a click on a value is for that one alone");
        click(longest);
        click(longest);
        check(!s.hidden("1/s1") && !s.hidden("1/s2"), "compared: and then on the series is for them all again");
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
    check(lines.size() == 3 && lines.first() == 2 && lines.last() == 2 && lines.firstKey() > s.legendRowRect("s3").bottom() && lines.lastKey() < s.plot().top(), "compared: what is said of each subject is on a line of its own under the table");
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
    check(s.legendColumnRect("Distance").isEmpty() && text(drawn(s), "Summer") && !text(drawn(s), "Distance") && s.legendRect("0/s2").isValid(), "compared: with one series there is an entry for each subject");
    s.setSpec(comparedSpec(), false);
    s.setRect(QRectF(0, 0, 260, 500));
    check(s.legendColumnRect("Distance").isEmpty() && text(drawn(s), "Summer Distance"), "compared: and for each of both when there is no room for a table");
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
    QObject::disconnect(heard);
    QObject::disconnect(echo);
    g.press(at(line, 70)); g.release(at(line, 70));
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
    g.press(at(line, 10)); g.move(at(line, 10)); g.release(at(line, 10));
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
    dots.setTraces({ { "rpm", "y", { 50, 60, 70 }, { 110, 120, 130 }, true } });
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

inline int runTests(const Rides &rides, const QString &only)
{
    const QVector<QPair<QString, std::function<void()>>> tests {
        { "text", []() { testText(); } }, { "thinning", [&]() { testThinning(rides); } }, { "copies", [&]() { testColumns();
    testCopies(rides); } },
        { "shapes", []() { testShapes(); } }, { "pictures", []() { testPictures(); } }, { "colors", []() { testPointColors(); } }, { "clips", [&]() { testClips(rides); } }, { "placed", [&]() { testPlaced(rides); } }, { "kinds", []() { testKinds(); } }, { "mouse", [&]() { testMouse(rides); } }, { "transitions", [&]() { testTransitions(rides); } },
        { "widget", [&]() { testWidget(rides); } }, { "export", [&]() { testExport(rides); } }, { "compared", []() { testCompared(); } }, { "linked", []() { testLinked(); testUneven(); } } };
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
                                                   { "zones", zonesSpec(rides.typical) }, { "shapes", shapesSpec() }, { "stacked", barsSpec(ChartSpec::Stacked) }, { "pie", pieSpec() }, { "marked", markedSpec() }, { "bests", bestsSpec() }, { "compared", comparedSpec() } };
    for (const auto &c : all) {
        ChartScene s;
        s.setRect(QRectF(0, 0, 1100, 560));
        s.setSpec(c.second, false);
        if (c.first == "stress" || c.first == "scatter") {
            const QPointF at = s.plot().center();
            s.press(at - QPointF(150, 100)); s.move(at + QPointF(80, 90)); s.release(at + QPointF(80, 90));
        }
        s.move(s.plot().center() + QPointF(-30, 20));
        DrawList l = drawn(s);
        s.drawOverlay(l);
        gpu.image(l, gl_ground).save(folder + "/" + c.first + "-gpu.png");
        gpu.reference(l, gl_ground).save(folder + "/" + c.first + "-qpainter.png");
    }
    return 0;
}

#endif
