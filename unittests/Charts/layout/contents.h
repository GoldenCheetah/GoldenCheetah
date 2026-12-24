// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_layout_contents_h
#define GC_layout_contents_h

#include "placing.h"
#include "specs.h"

#include <QPainter>
#include <QPainterPath>

// What stands in for the contents of tiles: made up, but as much of it as there would be, and of the same size
struct Colors
{
    QColor page, card, text, faint, value, accent, marker;
    int shadow;     // how dark, of 255

    static Colors light() { return { QColor("#e3e0e8"), Qt::white, QColor(70, 70, 70), QColor(190, 190, 190), QColor("#6066a8"), QColor("#ffaa00"), QColor("#5b6cff"), 70 }; }
    static Colors dark() { return { QColor("#131316"), QColor("#26262b"), QColor(205, 205, 205), QColor(95, 95, 100), QColor("#9aa2ff"), QColor("#ffaa00"), QColor("#8a96ff"), 190 }; }
};

inline const QColor gl_subjects[] = { QColor("#ffaa00"), QColor("#4080ff"), QColor("#d04080"), QColor("#30b050"), QColor("#a060e0") };

// a number between 0 and 1 that is always the same for the same tile, activity and place
inline double madeUp(int tile, int activity, int n)
{
    quint32 h = quint32(tile * 73856093) ^ quint32((activity + 1) * 19349663) ^ quint32((n + 1) * 83492791);
    h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
    return (h % 10000) / 10000.0;
}

enum class Kind { Value, Gauge, Text, Table, Chart };

inline Kind kindOf(const Tile &t)
{
    switch (t.type) {
    case 101: case 100: return Kind::Value;
    case 107: return Kind::Gauge;
    case 102: return Kind::Text;
    case 108: case 112: return Kind::Table;
    default: return Kind::Chart;
    }
}

inline int tableColumns(const Tile &t) { return t.type == 108 ? 2 : t.span == 1 ? 2 : t.span == 2 ? 5 : 8; }
inline int tableRows(const Tile &t) { return t.type == 108 ? 10 : t.span == 1 ? 6 : t.span == 2 ? 7 : 24; }

// how many rows of the page it would like, to show every subject
inline int wanted(const Tile &t, int subjects)
{
    if (subjects < 2) return t.deep;
    switch (kindOf(t)) {
    case Kind::Value: case Kind::Gauge: case Kind::Text: return std::max(t.deep, 3 + int(std::ceil(subjects * 1.6)));
    case Kind::Table: return t.span == 1 && subjects > 2 ? std::max(t.deep, 3 + int(std::ceil(tableRows(t) * (subjects + 1) * 0.95))) : t.deep;
    case Kind::Chart: return t.deep;
    }
    return t.deep;
}

inline QFont fontOf(double height) { QFont f; f.setPixelSize(int(height)); f.setHintingPreference(QFont::PreferNoHinting); return f; }

// from is the activity that was chosen before, and part how far it has got from there. In units, from the top left of the tile
inline void paintContents(QPainter &p, const Tile &t, QSizeF size, const Colors &c, int from, int to, double part, int subjects)
{
    const double w = size.width(), h = size.height(), left = 40;
    p.setPen(c.text);
    p.setFont(fontOf(74));
    p.drawText(QPointF(left, 88), p.fontMetrics().elidedText(t.name.trimmed(), Qt::ElideRight, int(w - 200)));

    auto number = [&](int n, double low, double high) {
        const double a = madeUp(t.id, from, n), b = madeUp(t.id, to, n);
        return low + (high - low) * (a + (b - a) * part);
    };
    auto drawn = [&](QRectF r, int align, const QString &s) { p.drawText(r, align | Qt::TextSingleLine, s); };
    const double top = 125;
    const Kind kind = kindOf(t);

    if (kind != Kind::Table && kind != Kind::Chart && subjects > 1) {
        // one below the other, with how much each differs from the first
        const double each = 1.6 * ROWHEIGHT;
        const int fit = std::max(1, int((h - top - 40) / each));
        const int shown = fit >= subjects ? subjects : std::max(1, fit - 1);
        const double first = number(0, 100, 400);
        for (int i = 0; i < shown; i++) {
            const QRectF row(left, top + i * each, w - 2 * left, each);
            const double v = number(i * 20, 100, 400);
            p.setFont(fontOf(56));
            p.setPen(gl_subjects[i % 5]);
            drawn(row, Qt::AlignLeft | Qt::AlignVCenter, QString("Ride %1").arg(i + 1));
            p.setFont(fontOf(84));
            if (kind == Kind::Text) {
                p.setFont(fontOf(56));
                drawn(row, Qt::AlignRight | Qt::AlignVCenter, t.name.startsWith("Sport") ? "Bike" : t.name.startsWith("Notes") ? "Heavy legs" : i % 2 ? "Long 5h" : "Typical 2h");
                continue;
            }
            drawn(row.adjusted(0, 0, -260, 0), Qt::AlignRight | Qt::AlignVCenter, QString::number(v, 'f', 0));
            p.setFont(fontOf(50));
            p.setPen(c.text);
            if (i) drawn(row, Qt::AlignRight | Qt::AlignVCenter, QString("%1%2").arg(v >= first ? "+" : "").arg(v - first, 0, 'f', 0));
        }
        if (shown < subjects) {
            p.setFont(fontOf(50));
            p.setPen(c.text);
            drawn(QRectF(left, top + shown * each, w - 2 * left, 70), Qt::AlignLeft | Qt::AlignVCenter, QString("and %1 more").arg(subjects - shown));
        }
        return;
    }

    switch (kind) {
    case Kind::Text:
        p.setFont(fontOf(t.deep > 10 ? 58 : 160));
        p.setPen(t.deep > 10 ? c.text : c.value);
        if (t.deep > 10) p.drawText(QRectF(left, top + 20, w - 2 * left, h - top - 60), Qt::TextWordWrap,
                                    "Legs were heavy for the first half hour, and came round after the second climb. Held back on the third, "
                                    "then went as hard as I could on the last two.\n\nWind from the west all the way home.");
        else drawn(QRectF(0, top - 20, w, 200), Qt::AlignCenter, t.name.startsWith("Sport") ? "Bike" : to % 2 ? "Long 5h" : "Typical 2h");
        break;
    case Kind::Value:
    case Kind::Gauge: {
        const double v = number(0, 100, 400);
        p.setFont(fontOf(170));
        p.setPen(c.value);
        drawn(QRectF(0, top - 25, w, 190), Qt::AlignCenter, QString::number(v, 'f', 0));
        if (h < 6 * ROWHEIGHT) break;
        if (kind == Kind::Gauge) {
            const QRectF bar(w * 0.18, top + 230, w * 0.64, 22);
            p.fillRect(bar, c.faint);
            p.fillRect(QRectF(bar.topLeft(), QSizeF(bar.width() * v / 400, bar.height())), c.value);
            p.setFont(fontOf(54));
            p.setPen(c.text);
            drawn(QRectF(bar.left(), bar.bottom() + 12, bar.width(), 70), Qt::AlignLeft, "0");
            drawn(QRectF(bar.left(), bar.bottom() + 12, bar.width(), 70), Qt::AlignRight, "400");
        } else {
            QPolygonF line;
            const QRectF at(w * 0.2, top + 200, w * 0.6, std::min(200.0, h - top - 250));
            for (int i = 0; i < 16; i++) line << QPointF(at.left() + at.width() * i / 15, at.bottom() - at.height() * madeUp(t.id, 0, 100 + i));
            p.setPen(QPen(c.faint, 9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(line);
            p.setPen(Qt::NoPen);
            p.setBrush(c.value);
            p.drawEllipse(line.last(), 18, 18);
        }
        break;
    }
    case Kind::Table: {
        const int cols = tableColumns(t), rows = tableRows(t);
        const bool beside = subjects > 1 && (t.span > 1 || subjects <= 2), stacked = subjects > 1 && !beside;
        const int lines = stacked ? rows * (subjects + 1) : rows;
        const double each = 76, across = (w - 160) / (cols + (cols == 2 ? 0.6 : 0) + (beside && cols == 2 ? subjects - 1 : 0));
        static const char *names[] = { "Duration", "Time Moving", "Distance", "Work", "W' Work", "Elevation Gain", "Speed", "Cadence" };
        p.setFont(fontOf(56));
        p.save();
        p.setClipRect(QRectF(0, top, w, h - top - 30));
        for (int r = 0; r < lines; r++) {
            const double y = top + 20 + r * each;
            if (y > h) break;
            const int what = stacked ? r / (subjects + 1) : r, who = stacked ? r % (subjects + 1) - 1 : 0;
            p.setPen(c.text);
            if (who < 0) { drawn(QRectF(80, y, w - 160, each), Qt::AlignLeft | Qt::AlignVCenter, names[what % 8]); continue; }
            drawn(QRectF(stacked ? 130 : 80, y, across * 1.6, each), Qt::AlignLeft | Qt::AlignVCenter,
                  stacked ? QString("Ride %1").arg(who + 1) : t.type == 108 ? QString("%1.  %2 Dec").arg(r + 1).arg(28 - r * 2) : names[what % 8]);
            const int values = cols == 2 ? (beside ? subjects : 1) : cols - 1;
            for (int i = 0; i < values; i++) {
                const QRectF cell(w - 80 - (values - i) * across, y, across, each);
                p.setPen(subjects > 1 && (cols == 2) ? gl_subjects[(stacked ? who : i) % 5] : c.text);
                drawn(cell, Qt::AlignRight | Qt::AlignVCenter, QString::number(number(what * 10 + i + who * 7, 20, 500), 'f', what % 3 ? 0 : 1));
            }
        }
        p.restore();
        break;
    }
    case Kind::Chart: break; // the engine draws it
    }
}

// charts are laid out in units too
inline ChartSpec chartOf(const Tile &t, const Colors &c, int activity, int subjects)
{
    ChartSpec s;
    s.theme.background = c.card;
    s.theme.text = c.text;
    s.theme.marker = c.marker;
    s.theme.grid = QColor(c.text.red(), c.text.green(), c.text.blue(), 28);
    s.theme.labels = fontOf(46);
    s.theme.legend = fontOf(52);
    s.theme.lineWidth = 5;
    const QColor axis = c.faint.darker(c.card.lightness() > 127 ? 130 : 80);
    const int n = std::max(1, subjects);

    if (t.type == 103 || t.name.startsWith("Monthly")) {
        const bool zones = t.type == 103;
        const QStringList keys = zones ? QStringList { "Z1", "Z2", "Z3", "Z4", "Z5", "Z6", "Z7" } : QStringList { "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
        s.axes << AxisSpec { "k", "", AxisSpec::Category, false, false, axis } << AxisSpec { "v", "", AxisSpec::Linear, true, false, axis };
        s.axes[1].shown = !zones;
        s.legend = ChartSpec::Nowhere;
        for (int i = 0; i < n; i++) {
            std::vector<double> v;
            for (int k = 0; k < keys.size(); k++) v.push_back(5 + std::round(30 * madeUp(t.id, activity, k + i * 10)));
            SeriesSpec b { QString::number(i), QString("Ride %1").arg(i + 1), SeriesSpec::Bar, "k", "v", numbers({ v }, keys), 0, 0, -1, n > 1 ? gl_subjects[i % 5] : c.accent };
            b.change = SeriesSpec::Morph;
            b.values = zones && n == 1;
            s.series << b;
        }
        return s;
    }
    if (t.type == 109) {
        std::vector<double> v;
        for (int k = 0; k < 4; k++) v.push_back(10 + 40 * madeUp(t.id, activity, k));
        SeriesSpec d { "pie", "", SeriesSpec::Pie, "", "", numbers({ v }, { "Easy", "Tempo", "Hills", "Race" }), 0, 0 };
        d.colors << gl_subjects[1] << gl_subjects[3] << gl_subjects[0] << gl_subjects[2];
        d.change = SeriesSpec::Morph;
        s.series << d;
        s.legend = ChartSpec::Nowhere;
        return s;
    }
    if (t.type == 104 || t.type == 110 || t.name.contains("Scatter")) {
        s.axes << AxisSpec { "x", "Duration", AxisSpec::Linear, false, false, axis } << AxisSpec { "y", "Power", AxisSpec::Linear, true, false, axis };
        s.axes[0].decimals = s.axes[1].decimals = 0;
        s.legend = ChartSpec::Nowhere;
        for (int i = 0; i < n; i++) {
            std::vector<double> x, y;
            for (int k = 0; k < 40; k++) { x.push_back(100 * madeUp(t.id, activity, 2 * k + i * 99)); y.push_back(120 + 200 * madeUp(t.id, activity, 2 * k + 1 + i * 99)); }
            SeriesSpec d { QString::number(i), QString("Ride %1").arg(i + 1), SeriesSpec::Scatter, "x", "y", numbers({ x, y }), 0, 1, -1, n > 1 ? gl_subjects[i % 5] : c.accent };
            d.symbol = Symbol::Circle;
            d.size = 42;
            d.line = Qt::NoPen;
            d.opacity = 0.6;
            s.series << d;
        }
        return s;
    }
    s.axes << AxisSpec { "t", "Elapsed Time", AxisSpec::Time, false, false, axis } << AxisSpec { "w", "Power", AxisSpec::Linear, true, false, c.accent } << AxisSpec { "b", "W' balance", AxisSpec::Linear, true, true, gl_subjects[4] };
    s.axes[1].zero = true;
    s.axes[1].decimals = s.axes[2].decimals = 0;
    for (int i = 0; i < n; i++) {
        std::vector<double> x, w, b;
        double left = 20;
        for (int k = 0; k <= 2400; k++) {
            const bool hard = (k / 200 + i + activity) % 3 == 1;
            const double v = (hard ? 320 : 180) + 45 * std::sin(k / 7.0 + i) + 50 * (madeUp(t.id, activity + i, k) - 0.5);
            left = hard ? left - left * 0.004 - 0.02 : left + (20 - left) * 0.005;
            x.push_back(k * 3);
            w.push_back(v);
            b.push_back(left);
        }
        const auto data = numbers({ x, w, b });
        SeriesSpec p { QString("p%1").arg(i), n > 1 ? QString("Ride %1").arg(i + 1) : "Power", n > 1 ? SeriesSpec::Line : SeriesSpec::Area, "t", "w", data, 0, 1, -1, n > 1 ? gl_subjects[i % 5] : c.accent };
        s.series << p;
        if (n > 1) continue;
        SeriesSpec l { "b", "W' balance", SeriesSpec::Line, "t", "b", data, 0, 2, -1, gl_subjects[4] };
        l.width = 9;
        s.series << l;
    }
    if (n > 1) s.axes.removeLast();
    return s;
}

#endif
