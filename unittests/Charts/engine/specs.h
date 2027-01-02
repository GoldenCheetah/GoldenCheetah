// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_engine_specs_h
#define GC_engine_specs_h

#include "ChartSpec.h"
#include "ride.h"

#include <QApplication>
#include <algorithm>
#include <cmath>

// The charts used by the demo and its tests
using namespace ChartEngine;

struct Look { const char *column, *name; const char *color; };
inline const Look gl_looks[] = { { "WATTS", "Power", "#ffaa00" }, { "HR", "Heart Rate", "#ff4040" }, { "KPH", "Speed", "#30b050" }, { "CAD", "Cadence", "#00cccc" },
    { "ALT", "Altitude", "#909090" }, { "SLOPE", "Slope", "#aa55ff" }, { "NM", "Torque", "#4080ff" }, { "TEMP", "Temperature", "#ff80c0" },
    { "SMO2", "SmO2", "#c0c040" }, { "THB", "tHb", "#a06030" } };

inline Theme darkTheme()
{
    Theme t;
    t.background = QColor(30, 30, 30);
    t.text = QColor(230, 230, 230);
    t.marker = QColor(255, 220, 120);
    t.grid = QColor(255, 255, 255, 28);
    t.unselected = QColor(120, 120, 120);
    t.labels = QApplication::font();
    t.labels.setPointSizeF(10);
    t.legend = QApplication::font();
    t.legend.setPointSizeF(12);
    return t;
}

// 7 series for the typical ride and 10 for the stress ride, each with an axis of its own
inline ChartSpec rideSpec(const Ride &ride, int most = 10, bool filled = false)
{
    ChartSpec c;
    c.theme = darkTheme();
    c.axes << AxisSpec { "time", "Time", AxisSpec::Time, false, false, QColor("#a0a0a0") };
    int n = 0;
    for (const Look &l : gl_looks) {
        const int column = ride.column(l.column);
        if (column < 0 || n >= most) continue;
        const QColor color(l.color);
        c.axes << AxisSpec { l.column, l.name, AxisSpec::Linear, true, n % 2 == 1, color };
        SeriesSpec s { l.column, l.name, SeriesSpec::Line, "time", l.column, ride.data, 0, column };
        s.color = color;
        if (filled && n == 0) { s.type = SeriesSpec::Area; s.fill = 0.5; }
        c.series << s;
        n++;
    }
    return c;
}

inline ChartSpec scatterSpec(const Ride &ride)
{
    ChartSpec c;
    c.theme = darkTheme();
    c.axes << AxisSpec { "power", "Power", AxisSpec::Linear, false, false, QColor("#a0a0a0") } << AxisSpec { "hr", "HR", AxisSpec::Linear, true, false, QColor("#a0a0a0") };
    SeriesSpec power { "power", "Power", SeriesSpec::Scatter, "power", "hr", ride.data, ride.column("WATTS"), ride.column("HR"), -1, QColor("#ffaa00") };
    power.opacity = 0.3;
    power.size = 6;
    power.symbol = Symbol::Circle;
    SeriesSpec cadence { "cadence", "Cadence", SeriesSpec::Scatter, "power", "hr", ride.data, ride.column("CAD"), ride.column("HR"), -1, QColor("#ff4040") };
    cadence.opacity = 0.3;
    cadence.size = 6;
    cadence.symbol = Symbol::Triangle;
    c.series << power << cadence;
    return c;
}

// minutes in each power zone, which mean the same from one ride to the next and so may morph
inline ChartSpec zonesSpec(const Ride &ride)
{
    static const double limits[] = { 0, 138, 188, 225, 263, 300, 1e9 };
    static const char *colours[] = { "#4080ff", "#ffaa00" };
    ChartSpec c;
    c.theme = darkTheme();
    c.axes << AxisSpec { "zone", "Zone", AxisSpec::Category, false, false, QColor("#a0a0a0") } << AxisSpec { "minutes", "Minutes", AxisSpec::Linear, true, false, QColor("#a0a0a0") };
    const QStringList keys { "Z1", "Z2", "Z3", "Z4", "Z5", "Z6" };
    for (int half = 0; half < 2; half++) {
        std::vector<double> minutes(6, 0.0);
        const auto watts = ride.data->column(ride.column("WATTS"))->values();
        for (size_t i = watts.size() / 2 * size_t(half); i < watts.size() / 2 * size_t(half + 1); i++)
            for (size_t z = 0; z < 6; z++) if (watts[i] >= limits[z] && watts[i] < limits[z + 1]) minutes[z] += 1 / 60.0;
        SeriesSpec s { half ? "second" : "first", half ? "Second half" : "First half", SeriesSpec::Bar, "zone", "minutes",
                       Dataset::make({ Column::make(std::move(minutes)) }, keys), 0, 0, -1, QColor(colours[half]) };
        s.change = SeriesSpec::Morph;
        c.series << s;
    }
    return c;
}

// everything the engine can draw, in one chart
inline ChartSpec shapesSpec()
{
    std::vector<double> x, wave, low, high, steps, gappy, noise;
    for (int i = 0; i <= 600; i++) {
        const double t = i;
        x.push_back(t);
        wave.push_back(60 + 25 * std::sin(t / 40));
        low.push_back(20 + 8 * std::sin(t / 60));
        high.push_back(34 + 12 * std::sin(t / 45));
        steps.push_back((i / 50) % 2 ? 95 : 80);
        gappy.push_back((i / 60) % 3 == 1 ? std::nan("") : 50 + 10 * std::cos(t / 15));
        noise.push_back(std::fmod(t * 7919, 23) / 2);
    }
    std::vector<double> px, py;
    for (int i = 0; i < 12; i++) { px.push_back(25 + i * 50); py.push_back(110 + 6 * (i % 3)); }
    std::vector<Column::Handle> columns;
    for (auto *v : { &x, &wave, &low, &high, &steps, &gappy, &noise }) columns.push_back(Column::make(std::move(*v)));
    const auto data = Dataset::make(std::move(columns));
    const auto dots = Dataset::make({ Column::make(std::move(px)), Column::make(std::move(py)) });

    ChartSpec c;
    c.theme = darkTheme();
    c.title = "Shapes";
    c.axes << AxisSpec { "x", "Time", AxisSpec::Time, false, false, QColor("#a0a0a0") } << AxisSpec { "y", "Value", AxisSpec::Linear, true, false, QColor("#a0a0a0"), 0, 130 };
    c.bands << BandSpec { "z1", "y", 40, 75, QColor(80, 160, 255, 30), "Zone 2" } << BandSpec { "i1", "x", 200, 300, QColor(255, 160, 80, 40), "Effort" };
    c.markers << MarkerSpec { "cp", "y", 72, QColor("#ff8080"), "CP" } << MarkerSpec { "lap", "x", 450, QColor("#80ff80"), "Lap" };
    auto add = [&](const char *id, SeriesSpec::Type type, int y, const char *color, double width) -> SeriesSpec & {
        SeriesSpec s { id, id, type, "x", "y", data, 0, y, -1, QColor(color) };
        s.width = width;
        c.series << s;
        return c.series.last();
    };
    add("Area", SeriesSpec::Area, 6, "#40a0ff", 1).fill = 0.7;
    SeriesSpec &band = add("Band", SeriesSpec::Area, 3, "#50c878", 1);
    band.low = 2;
    band.fill = 0.4;
    add("Dashed", SeriesSpec::Line, 1, "#ffaa00", 3).line = Qt::DashLine;
    add("Joins", SeriesSpec::Line, 4, "#ff5050", 8);
    add("Gaps", SeriesSpec::Line, 5, "#e0e0e0", 2);
    const Symbol symbols[] = { Symbol::Circle, Symbol::Square, Symbol::Triangle, Symbol::Diamond, Symbol::Cross };
    for (int i = 0; i < 5; i++) {
        SeriesSpec s { QString("dots%1").arg(i), "", SeriesSpec::Scatter, "x", "y", nullptr, 0, 1, -1, QColor::fromHsv(i * 70, 180, 240) };
        // each a little lower than the last
        std::vector<double> lower;
        for (double v : dots->column(1)->values()) lower.push_back(v - i * 4);
        s.data = Dataset::make({ dots->column(0), Column::make(std::move(lower)) });
        s.symbol = symbols[i];
        s.size = 11;
        s.name = QString(QChar('A' + i));
        c.series << s;
    }
    return c;
}

inline Dataset::Handle numbers(std::vector<std::vector<double>> columns, QStringList keys = QStringList())
{
    std::vector<Column::Handle> all;
    for (auto &c : columns) all.push_back(Column::make(std::move(c)));
    return Dataset::make(std::move(all), keys);
}

// three bars in each of four categories. One has a value missing from the end, and one goes below zero
inline ChartSpec barsSpec(ChartSpec::Bars how)
{
    ChartSpec c;
    c.theme = darkTheme();
    c.bars = how;
    c.axes << AxisSpec { "zone", "Zone", AxisSpec::Category, false, false, QColor("#a0a0a0") } << AxisSpec { "minutes", "Minutes", AxisSpec::Linear, true, false, QColor("#a0a0a0") };
    c.axes[0].categories = QStringList { "Z1", "", "Z3" };
    c.axes[1].margin = 0;
    const std::vector<std::vector<double>> values { { 30, 50, 25, 10 }, { 35, 42, 28 }, { 20, 8, -5, 5 } };
    const char *colors[] = { "#4080ff", "#ffaa00", "#30b050" };
    for (int i = 0; i < 3; i++)
        c.series << SeriesSpec { QString("b%1").arg(i), QString("Bar %1").arg(i), SeriesSpec::Bar, "zone", "minutes", numbers({ values[size_t(i)] }), 0, 0, -1, QColor(colors[i]) };
    return c;
}

inline ChartSpec pieSpec(std::vector<double> values = { 30, 50, 0, 20 })
{
    ChartSpec c;
    c.theme = darkTheme();
    SeriesSpec s { "pie", "Zones", SeriesSpec::Pie, "", "", numbers({ values }, { "Z1", "Z2", "Z3", "Z4" }), 0, 0 };
    s.colors << QColor("#4080ff") << QColor("#30b050") << QColor("#ffaa00") << QColor("#ff5050");
    s.change = SeriesSpec::Morph;
    c.series << s;
    return c;
}

// Two series for each of three subjects, lined up from the day each began. One is shorter than the rest
inline ChartSpec comparedSpec(ChartSpec::Legend legend = ChartSpec::Top, int most = 2)
{
    const struct { const char *id, *name, *color; double began; int days; } subjects[] = {
        { "s1", "Spring", "#4080ff", 46082, 90 }, { "s2", "Summer", "#ffaa00", 46174, 90 }, { "s3", "Autumn", "#30b050", 46266, 45 } };
    ChartSpec c;
    c.theme = darkTheme();
    c.legend = legend;
    c.axes << AxisSpec { "days", "Days", AxisSpec::Linear, false, false, QColor("#a0a0a0") } << AxisSpec { "km", "km", AxisSpec::Linear, true, false, QColor("#a0a0a0") };
    for (int k = 0; k < most; k++) for (const auto &s : subjects) {
        std::vector<double> x, y, dates;
        for (int i = 0; i < s.days; i++) { x.push_back(i); dates.push_back(s.began + i); y.push_back(40 + k * 20 + 10 * std::sin(i / 9.0 + s.began)); }
        SeriesSpec l { QString("%1/%2").arg(k).arg(s.id), k ? "Longest" : "Distance", SeriesSpec::Line, "days", "km", numbers({ x, y, dates }), 0, 1, -1, QColor(s.color) };
        l.subject = s.id;
        l.who = s.name;
        l.dates = 2;
        l.line = k ? Qt::DashLine : Qt::SolidLine;
        l.width = 2;
        c.series << l;
    }
    return c;
}

// a log axis, a date axis, symbols, values, and one of each marker
inline ChartSpec markedSpec(ChartSpec::Legend legend = ChartSpec::Top)
{
    std::vector<double> days, power, flat;
    for (int i = 0; i < 25; i++) { days.push_back(46100 + i * 7); power.push_back(std::pow(10, i / 6.0)); flat.push_back(3 + 2 * i); }
    power[4] = 0; // which a log axis has no place for
    ChartSpec c;
    c.theme = darkTheme();
    c.legend = legend;
    c.axes << AxisSpec { "date", "Date", AxisSpec::Date, false, false, QColor("#a0a0a0") } << AxisSpec { "log", "Log", AxisSpec::Linear, true, false, QColor("#ffaa00") }
           << AxisSpec { "flat", "Flat", AxisSpec::Linear, true, true, QColor("#4080ff") };
    for (AxisSpec &a : c.axes) a.margin = 0;
    c.axes[1].log = true;
    const auto data = numbers({ days, power, flat });
    SeriesSpec l { "p", "Power", SeriesSpec::Line, "date", "log", data, 0, 1, -1, QColor("#ffaa00") };
    l.symbol = Symbol::Circle;
    l.size = 9;
    l.line = Qt::DashDotLine;
    l.width = 2;
    SeriesSpec f { "f", "Flat", SeriesSpec::Line, "date", "flat", data, 0, 2, -1, QColor("#4080ff") };
    f.values = true;
    f.symbol = Symbol::Square;
    f.line = Qt::DashDotDotLine;
    f.width = 2;
    c.series << l << f;
    MarkerSpec level { "level", "log", 100, QColor("#ff8080"), "Hundred" }, trend { "trend", "", 0, QColor("#ffffff") }, lines { "lines", "", 0, QColor(Qt::lightGray) }, note { "note", "", 0, QColor("#ffaa00"), "A note" };
    level.series = "p";
    trend.kind = MarkerSpec::Trend;
    trend.series = "f";
    trend.line = Qt::SolidLine;
    lines.kind = MarkerSpec::Segments;
    lines.series = "f";
    lines.segments << QLineF(46100, 10, 46200, 40) << QLineF(46200, 40, 46268, 5);
    note.kind = MarkerSpec::Note;
    c.markers << level << trend << lines << note;
    return c;
}

// The best power for each time up to an hour, on a log axis: shaded by zone with the name of each, and two that were tests
inline ChartSpec bestsSpec()
{
    std::vector<double> secs, watts, zone;
    const double red = 0xff0000, blue = 0x0000ff;
    for (int t = 1; t <= 3600; t++) { secs.push_back(t); watts.push_back(250 + 20000.0 / (t + 25)); zone.push_back(t < 600 ? red : blue); }
    ChartSpec c;
    c.theme = darkTheme();
    c.axes << AxisSpec { "secs", "Time", AxisSpec::Time, false, false, QColor("#a0a0a0") } << AxisSpec { "watts", "Power", AxisSpec::Linear, true, false, QColor("#ffaa00") };
    c.axes[0].log = true;
    c.axes[0].margin = 0;
    c.axes[1].zero = true;
    SeriesSpec best { "best", "Best", SeriesSpec::Area, "secs", "watts", numbers({ secs, watts, zone }), 0, 1, -1, QColor("#ffaa00") };
    best.tint = 2;
    best.fill = 0.5;
    best.fades = false;
    SeriesSpec names { "names", "Zones", SeriesSpec::Line, "secs", "watts", numbers({ { 24.5, 1470 }, { 120, 110 }, { red, blue } }), 0, 1, -1, QColor("#ffffff") };
    names.tint = 2;
    names.line = Qt::NoPen;
    names.legend = false;
    SeriesSpec tests { "tests", "Tests", SeriesSpec::Line, "secs", "watts", numbers({ { 300, 3600 }, { 330, 280 } }), 0, 1, -1, QColor("#00ff00") };
    tests.line = Qt::NoPen;
    tests.symbol = Symbol::Diamond;
    tests.size = 12;
    c.series << best << names << tests;
    for (const char *of : { "names", "tests" }) {
        MarkerSpec m { of, "", 0, QColor("#00ff00") };
        m.kind = MarkerSpec::Points;
        m.series = of;
        m.samples = { 0, 1 };
        m.size = 0;
        m.texts = m.series == "names" ? QStringList { "Hard", "Easy" } : QStringList { "First\n330 watts", "Last\n280 watts" };
        c.markers << m;
    }
    return c;
}

#endif
