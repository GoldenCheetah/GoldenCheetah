// SPDX-License-Identifier: GPL-2.0-or-later

#include "ChartKinds.h"

#include "ChartOptions.h"
#include "Colors.h"
#include "GoldenCheetah.h"
#include "RideMetric.h"
#include "UserChart.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QPainter>
#include <QRegularExpression>

static QString tr(const char *text) { return QCoreApplication::translate("ChartKind", text); }

// a data series, and the metric that is nearest to it. The first of each is what the other becomes
static const QList<QPair<QString, QString>> nearest {
    { "Average_Power", "POWER" }, { "IsoPower", "POWER" }, { "Average_Heart_Rate", "HEARTRATE" }, { "Max_Heartrate", "HEARTRATE" },
    { "Average_Cadence", "CADENCE" }, { "Average_Speed", "SPEED" }
};

// The words of the charts in Resources/charts, as lupdate doesn't read those. One that is not here is not translated
[[maybe_unused]] static const char *words[] = {
    QT_TRANSLATE_NOOP("ChartKind", " /100m"),
    QT_TRANSLATE_NOOP("ChartKind", " /100yd"),
    QT_TRANSLATE_NOOP("ChartKind", " /km"),
    QT_TRANSLATE_NOOP("ChartKind", " /mi"),
    QT_TRANSLATE_NOOP("ChartKind", " Delay"),
    QT_TRANSLATE_NOOP("ChartKind", " J/kg"),
    QT_TRANSLATE_NOOP("ChartKind", " W"),
    QT_TRANSLATE_NOOP("ChartKind", " W/kg"),
    QT_TRANSLATE_NOOP("ChartKind", " kJ"),
    QT_TRANSLATE_NOOP("ChartKind", " m"),
    QT_TRANSLATE_NOOP("ChartKind", " yd"),
    QT_TRANSLATE_NOOP("ChartKind", "$y v $x"),
    QT_TRANSLATE_NOOP("ChartKind", "2 parameter"),
    QT_TRANSLATE_NOOP("ChartKind", "3 parameter"),
    QT_TRANSLATE_NOOP("ChartKind", "A metric shared out by sport, or any other field"),
    QT_TRANSLATE_NOOP("ChartKind", "Activities by"),
    QT_TRANSLATE_NOOP("ChartKind", "Activities by the value of a metric"),
    QT_TRANSLATE_NOOP("ChartKind", "Activity"),
    QT_TRANSLATE_NOOP("ChartKind", "Average Effective Pedal Force (N)"),
    QT_TRANSLATE_NOOP("ChartKind", "Best efforts"),
    QT_TRANSLATE_NOOP("ChartKind", "Best fit"),
    QT_TRANSLATE_NOOP("ChartKind", "Bests"),
    QT_TRANSLATE_NOOP("ChartKind", "Bests for each duration, with a model of them"),
    QT_TRANSLATE_NOOP("ChartKind", "Bin width"),
    QT_TRANSLATE_NOOP("ChartKind", "Breakdown"),
    QT_TRANSLATE_NOOP("ChartKind", "CP"),
    QT_TRANSLATE_NOOP("ChartKind", "CP "),
    QT_TRANSLATE_NOOP("ChartKind", "CV "),
    QT_TRANSLATE_NOOP("ChartKind", "Circumferential Pedal Velocity (m/s)"),
    QT_TRANSLATE_NOOP("ChartKind", "Color by"),
    QT_TRANSLATE_NOOP("ChartKind", "D' "),
    QT_TRANSLATE_NOOP("ChartKind", "Data"),
    QT_TRANSLATE_NOOP("ChartKind", "Date"),
    QT_TRANSLATE_NOOP("ChartKind", "Distribution"),
    QT_TRANSLATE_NOOP("ChartKind", "Envelope"),
    QT_TRANSLATE_NOOP("ChartKind", "Extended"),
    QT_TRANSLATE_NOOP("ChartKind", "Fit"),
    QT_TRANSLATE_NOOP("ChartKind", "Fit to"),
    QT_TRANSLATE_NOOP("ChartKind", "Fitted to"),
    QT_TRANSLATE_NOOP("ChartKind", "Fitted to bests, not tests"),
    QT_TRANSLATE_NOOP("ChartKind", "Gear ratio"),
    QT_TRANSLATE_NOOP("ChartKind", "Group by"),
    QT_TRANSLATE_NOOP("ChartKind", "Heart Rate"),
    QT_TRANSLATE_NOOP("ChartKind", "Heart Rate (bpm)"),
    QT_TRANSLATE_NOOP("ChartKind", "Heart rate"),
    QT_TRANSLATE_NOOP("ChartKind", "Heart rate delay (seconds), 0 to find it"),
    QT_TRANSLATE_NOOP("ChartKind", "Heart rate v power"),
    QT_TRANSLATE_NOOP("ChartKind", "Histogram"),
    QT_TRANSLATE_NOOP("ChartKind", "Ignore zeros"),
    QT_TRANSLATE_NOOP("ChartKind", "Include zeros"),
    QT_TRANSLATE_NOOP("ChartKind", "Interval averages"),
    QT_TRANSLATE_NOOP("ChartKind", "Join points"),
    QT_TRANSLATE_NOOP("ChartKind", "Joined"),
    QT_TRANSLATE_NOOP("ChartKind", "Least squares"),
    QT_TRANSLATE_NOOP("ChartKind", "Metric"),
    QT_TRANSLATE_NOOP("ChartKind", "Metrics over days, weeks or months"),
    QT_TRANSLATE_NOOP("ChartKind", "Minutes"),
    QT_TRANSLATE_NOOP("ChartKind", "Model"),
    QT_TRANSLATE_NOOP("ChartKind", "Months of bests before the activity"),
    QT_TRANSLATE_NOOP("ChartKind", "No model fits these bests"),
    QT_TRANSLATE_NOOP("ChartKind", "None"),
    QT_TRANSLATE_NOOP("ChartKind", "Nothing"),
    QT_TRANSLATE_NOOP("ChartKind", "One data series against another"),
    QT_TRANSLATE_NOOP("ChartKind", "One metric against another"),
    QT_TRANSLATE_NOOP("ChartKind", "Only the best efforts"),
    QT_TRANSLATE_NOOP("ChartKind", "P-max"),
    QT_TRANSLATE_NOOP("ChartKind", "Pace"),
    QT_TRANSLATE_NOOP("ChartKind", "Pedal Force"),
    QT_TRANSLATE_NOOP("ChartKind", "Pedal force v velocity"),
    QT_TRANSLATE_NOOP("ChartKind", "Percent"),
    QT_TRANSLATE_NOOP("ChartKind", "Performance tests"),
    QT_TRANSLATE_NOOP("ChartKind", "Performance tests, when there are 3"),
    QT_TRANSLATE_NOOP("ChartKind", "Pmax "),
    QT_TRANSLATE_NOOP("ChartKind", "Polarized, in three zones"),
    QT_TRANSLATE_NOOP("ChartKind", "Power"),
    QT_TRANSLATE_NOOP("ChartKind", "Power (watts)"),
    QT_TRANSLATE_NOOP("ChartKind", "Power Duration"),
    QT_TRANSLATE_NOOP("ChartKind", "Power zone"),
    QT_TRANSLATE_NOOP("ChartKind", "Quadrants, by gear ratio or power zone"),
    QT_TRANSLATE_NOOP("ChartKind", "Scatter"),
    QT_TRANSLATE_NOOP("ChartKind", "Selected intervals"),
    QT_TRANSLATE_NOOP("ChartKind", "Shade zones"),
    QT_TRANSLATE_NOOP("ChartKind", "Share of time in each zone"),
    QT_TRANSLATE_NOOP("ChartKind", "Shared out by"),
    QT_TRANSLATE_NOOP("ChartKind", "Show"),
    QT_TRANSLATE_NOOP("ChartKind", "Show points outside intervals"),
    QT_TRANSLATE_NOOP("ChartKind", "Show the limits of each zone"),
    QT_TRANSLATE_NOOP("ChartKind", "Smooth (samples)"),
    QT_TRANSLATE_NOOP("ChartKind", "Smooth (seconds)"),
    QT_TRANSLATE_NOOP("ChartKind", "Tests of this activity"),
    QT_TRANSLATE_NOOP("ChartKind", "Time"),
    QT_TRANSLATE_NOOP("ChartKind", "Time at heart rate"),
    QT_TRANSLATE_NOOP("ChartKind", "Time at power"),
    QT_TRANSLATE_NOOP("ChartKind", "Time spent at each value"),
    QT_TRANSLATE_NOOP("ChartKind", "Total of"),
    QT_TRANSLATE_NOOP("ChartKind", "Trend"),
    QT_TRANSLATE_NOOP("ChartKind", "Trend line"),
    QT_TRANSLATE_NOOP("ChartKind", "Vmax "),
    QT_TRANSLATE_NOOP("ChartKind", "W' "),
    QT_TRANSLATE_NOOP("ChartKind", "W'bal"),
    QT_TRANSLATE_NOOP("ChartKind", "With heart rate delay and best fit"),
    QT_TRANSLATE_NOOP("ChartKind", "X axis"),
    QT_TRANSLATE_NOOP("ChartKind", "Y axis"),
    QT_TRANSLATE_NOOP("ChartKind", "Zone"),
    QT_TRANSLATE_NOOP("ChartKind", "Zones"),
    QT_TRANSLATE_NOOP("ChartKind", "Zones of"),
    QT_TRANSLATE_NOOP("ChartKind", "other"),
    QT_TRANSLATE_NOOP("ChartKind", "s  Power at 150 bpm"),
};

static QString
translated(const QString &text)
{
    return text.isEmpty() ? text : tr(text.toUtf8().constData());
}

// what is in quotes, and nothing else
static QString
translatedWords(const QString &program)
{
    static const QRegularExpression quoted("\"([^\"\n]*)\"");
    QString out;
    int from = 0;
    for (auto i = quoted.globalMatch(program); i.hasNext(); ) {
        const QRegularExpressionMatch m = i.next();
        out += program.mid(from, m.capturedStart(1) - from) + translated(m.captured(1));
        from = m.capturedEnd(1);
    }
    return out + program.mid(from);
}

ChartKind
ChartKind::read(const QString &source)
{
    ChartKind kind;
    const QJsonObject chart = GcChartWindow::shippedChart(source), how = chart["KIND"].toObject();
    if (how.isEmpty()) return kind;

    GenericChartInfo info;
    UserChart::read(chart["PROPERTIES"].toObject()["settings"].toString(), info, kind.made.series, kind.made.axes);
    kind.id = info.kind;
    kind.name = translated(info.title);
    kind.about = translated(info.description);
    kind.rangemode = chart["VIEW"].toString() == "trends";
    kind.order = how["order"].toInt();
    static const QStringList pictures { "Bars", "Steps", "Dots", "Fit", "Ring", "Code", "Quadrants", "Spread", "Shares", "Durations" };
    kind.picture = static_cast<Picture>(qMax(0, int(pictures.indexOf(how["picture"].toString()))));
    for (const QJsonValue &name : how["data"].toArray()) kind.data << name.toString();
    kind.curves = how["curves"].toString();
    kind.choice = how["choice"].toString();
    for (const QJsonValue &series : how["of"].toArray()) kind.of << series.toString();

    kind.made.type = info.type;
    kind.made.intervals = info.intervalrefresh;
    kind.made.parameters = translatedWords(info.parameters);
    kind.made.values = info.values;
    for (GenericSeriesInfo &series : kind.made.series) {
        series.string1 = translatedWords(series.string1);
        for (QString *text : { &series.name, &series.nameis, &series.xname, &series.yname }) *text = translated(*text);
    }
    for (GenericAxisInfo &axis : kind.made.axes) axis.name = translated(axis.name);
    return kind;
}

// those we ship, read once, as the settings look at them each time that something is changed
static QList<ChartKind> shipped;

void
ChartKind::initialize()
{
    shipped.clear();
    for (const QFileInfo &file : QDir(":/charts").entryInfoList({ "*.gchart" })) {
        const ChartKind kind = read(file.filePath());
        if (!kind.id.isEmpty()) shipped << kind;
    }
    std::stable_sort(shipped.begin(), shipped.end(), [](const ChartKind &a, const ChartKind &b) { return a.order < b.order; });
}

QList<ChartKind>
ChartKind::all(bool rangemode)
{

    QList<ChartKind> kinds;
    for (const ChartKind &kind : shipped) if (kind.rangemode == rangemode) kinds << kind;

    ChartKind own;
    own.name = tr("Your own formula");
    own.about = tr("Start from a formula you write");
    own.picture = Code;
    own.rangemode = rangemode;
    return kinds << own;
}

ChartKind
ChartKind::find(const QString &id, bool rangemode)
{
    const QList<ChartKind> kinds = all(rangemode);
    for (const ChartKind &kind : kinds) if (kind.id == id) return kind;
    return kinds.last();
}

//
// What each is made of
//
QString
ChartKind::program(bool rangemode)
{
    return rangemode ? "{\n"
                       "    finalise {\n"
                       "        # we just fetch metrics at the end\n"
                       "        xx <- metrics(date);\n"
                       "        yy <- metrics(BikeStress);\n"
                       "    }\n"
                       "\n"
                       "    x { xx; }\n"
                       "    y { yy; }\n"
                       "}\n"
                     : "{\n"
                       "    finalise {\n"
                       "        # we just fetch samples at end\n"
                       "        xx <- samples(SECS);\n"
                       "        yy <- samples(POWER);\n"
                       "    }\n"
                       "\n"
                       "    x { xx; }\n"
                       "    y { yy; }\n"
                       "}\n";
}

static GenericSeriesInfo
series(const QString &program, const QString &color)
{
    GenericSeriesInfo info;
    info.string1 = program;
    info.color = color;
    info.line = Qt::SolidLine;
    info.symbol = 0;
    info.size = 2;
    info.opacity = 100;
    info.legend = true;
    return info;
}

static GenericAxisInfo
axis(const QString &name, GenericAxisInfo::AxisInfoType type, Qt::Orientation orientation)
{
    GenericAxisInfo info;
    info.name = name;
    info.type = type;
    info.orientation = orientation;
    return info;
}

GenericSeriesInfo
ChartKind::curve(bool rangemode, const QString &of, const QString &period, const QStringList &taken)
{
    const FormulaParameter::Kind kind = rangemode ? FormulaParameter::Metric : FormulaParameter::Series;
    const QString name = rangemode ? "$metric" : "$series";
    GenericSeriesInfo info = series(rangemode ? QString("{\n"
                                                        "    parameters {\n"
                                                        "        $metric <- metric(\"%1\", Distance);\n"
                                                        "    }\n"
                                                        "\n"
                                                        "    x { trend(date, %2); }\n"
                                                        "    y { trend($metric, %2); }\n"
                                                        "}\n").arg(tr("Metric"), period)
                                              : QString("{\n"
                                                        "    parameters {\n"
                                                        "        $series <- series(\"%1\", POWER);\n"
                                                        "    }\n"
                                                        "\n"
                                                        "    x { samples(SECS); }\n"
                                                        "    y { samples($series)*conversion($series); }\n"
                                                        "}\n").arg(tr("Data")), ChartNames::color(kind, of, taken));
    if (of != (rangemode ? "Distance" : "POWER")) info.values.insert(name, of);
    info.nameis = name;
    info.yis = name + ".unit";
    info.name = ChartNames::title(kind, of);
    info.yname = ChartNames::unit(kind, of);
    info.xname = rangemode ? tr("Date") : RideMetric::tr("Time");
    info.colorfollows = info.drawfollows = true;
    info.draw = rangemode ? ChartNames::draw(kind, of) : GC_CHART_LINE;
    if (rangemode) { // each period is seen, though the next is empty
        info.skipzeros = true;
        info.symbol = 1;
        info.size = 3;
    }
    return info;
}

ChartMade
ChartKind::make() const
{
    if (id != "") return made;

    ChartMade own;
    GenericSeriesInfo info = series(program(rangemode), QColor(1, 1, CPOWER).name());
    info.name = rangemode ? ChartNames::title(FormulaParameter::Metric, "BikeStress") : ChartNames::title(FormulaParameter::Series, "POWER");
    info.xname = rangemode ? tr("Date") : RideMetric::tr("Time");
    info.yname = rangemode ? info.name : ChartNames::unit(FormulaParameter::Series, "POWER");
    if (rangemode) {
        info.symbol = 1;
        info.size = 3;
    }
    own.series << info;
    own.axes << axis(info.xname, rangemode ? GenericAxisInfo::DATERANGE : GenericAxisInfo::TIME, Qt::Horizontal);
    return own;
}

//
// Changing one to another
//
static QStringList
dataOf(const ChartMade &made)
{
    QStringList data;
    const auto add = [&](const FormulaParameters &from) {
        for (const FormulaParameter &p : from.declared) {
            if (p.kind != FormulaParameter::Metric && p.kind != FormulaParameter::Series) continue;
            const QString value = p.allowed(from.values.value(p.name)).toString();
            if (!data.contains(value)) data << value;
        }
    };
    add(FormulaParameters { FormulaParameters::in(made.parameters), made.values });
    for (const GenericSeriesInfo &info : made.series) add(FormulaParameters { FormulaParameters::in(info.string1), info.values });
    return data;
}

QStringList
ChartKind::chosen(const ChartMade &now) const
{
    QStringList data = dataOf(now);
    // a choice of what it is of is not data, but says which it is
    if (const int which = choice != "" ? now.values.value(choice).toInt() : 0) if (which < of.count()) data << of[which];

    const QStringList fresh = dataOf(make());
    if (data == fresh) return QStringList();
    QStringList own;
    for (const QString &x : data) if (!fresh.contains(x)) own << x;
    return own;
}

QStringList
ChartKind::use(ChartMade &made, const QStringList &from) const
{
    const FormulaParameters declared { FormulaParameters::in(made.parameters), {} };
    const FormulaParameter *first = data.isEmpty() ? NULL : declared.find(data[0]);

    // as this kind has them
    const bool metrics = rangemode && (curves != "" || (first && first->kind == FormulaParameter::Metric));
    QStringList fits;
    for (const QString &x : from) {
        QString found;
        const bool metric = x != x.toUpper();
        if (metric == metrics) found = x;
        else for (const auto &pair : nearest) if ((metric ? pair.first : pair.second) == x) { found = metric ? pair.second : pair.first; break; }
        if (found != "" && !fits.contains(found)) fits << found;
    }
    QStringList kept;
    if (fits.isEmpty()) return kept;

    if (curves != "") {
        QStringList taken;
        made.series.clear();
        for (const QString &x : fits) {
            made.series << curve(rangemode, x, curves, taken);
            taken << made.series.last().color;
        }
        kept = fits;
    } else if (choice != "") {
        for (int i=0; i<of.count() && kept.isEmpty(); i++) {
            if (!fits.contains(of[i])) continue;
            if (i) made.values.insert(choice, double(i));
            kept << of[i];
        }
    } else if (first) {
        kept = fits.mid(0, data.count());
        for (int i=0; i<kept.count(); i++) made.values.insert(data[i], kept[i]);
        // the others keep what they begin with, unless that has just been used. Then they have what it took the place of
        for (int i=kept.count(); i<data.count(); i++) {
            const FormulaParameter *p = declared.find(data[i]);
            if (p) made.values.insert(data[i], kept.contains(p->value.toString()) ? first->value : p->value);
        }
    }
    for (QString &x : kept) x = ChartNames::title(metrics ? FormulaParameter::Metric : FormulaParameter::Series, x);
    return kept;
}

bool
ChartKind::written(const ChartMade &now) const
{
    const ChartMade fresh = make();
    if (now.parameters.simplified() != fresh.parameters.simplified()) return true;
    for (const GenericSeriesInfo &info : now.series) {
        bool found = false;
        for (const GenericSeriesInfo &is : fresh.series) found |= is.string1.simplified() == info.string1.simplified();
        if (!found) return true;
    }
    return false;
}

//
// Choosing one from pictures
//
ChartKindButton::ChartKindButton(const ChartKind &kind, QWidget *parent) : QAbstractButton(parent), kind(kind)
{
    setText(kind.name);
    setAccessibleDescription(kind.about);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setCheckable(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QSize
ChartKindButton::sizeHint() const
{
    const QFontMetrics fm(font());
    return QSize(200 *dpiXFactor, 72 *dpiYFactor + fm.height()*3.5);
}

void
ChartKindButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QColor text = palette().color(QPalette::WindowText), mark = palette().color(QPalette::Highlight);
    const bool on = isChecked() || hasFocus() || underMouse();
    QColor edge = on ? mark : text;
    if (!on) edge.setAlphaF(0.25);
    painter.setPen(QPen(edge, (isChecked() ? 2 : 1) *dpiXFactor));
    painter.setBrush(palette().color(isDown() ? QPalette::AlternateBase : QPalette::Base));
    painter.drawRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), 6 *dpiXFactor, 6 *dpiXFactor);

    // the pictures are 90 by 48
    painter.save();
    const QFontMetrics fm(font());
    const double picture = height() - fm.height()*3.5; // what the words leave
    const double scale = (picture - 16 *dpiYFactor) / 48;
    painter.translate((width() - 90*scale)/2, 10 *dpiYFactor);
    painter.scale(scale, scale);
    const QStringList &colors = ChartNames::palette();
    const QColor first(colors[0]), second(colors[1]);
    const auto bars = [&](const QVector<double> &heights, double w, double gap) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(first);
        for (int i=0; i<heights.count(); i++) painter.drawRect(QRectF(8 + i*(w+gap), 44-heights[i], w, heights[i]));
    };
    const auto line = [&](const QPolygonF &points) {
        painter.setPen(QPen(second, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPolyline(points);
    };
    const auto dots = [&](const QPolygonF &points) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(first);
        for (const QPointF &p : points) painter.drawEllipse(p, 2.2, 2.2);
    };
    switch (kind.picture) {
    case ChartKind::Bars:
        bars({ 14, 22, 18, 30, 24 }, 10, 6);
        line({ {13,22}, {29,17}, {45,19}, {61,8}, {77,11} });
        break;
    case ChartKind::Steps: bars({ 6, 18, 34, 28, 14, 5 }, 11, 1); break;
    case ChartKind::Spread: bars({ 12, 30, 22, 36, 10, 18 }, 11, 1); break;
    case ChartKind::Dots:
        dots({ {14,36}, {22,30}, {27,38}, {34,25}, {39,31}, {46,20}, {52,27}, {57,14}, {66,21}, {74,10}, {45,36}, {63,32} });
        break;
    case ChartKind::Fit:
        dots({ {14,38}, {23,30}, {31,32}, {42,22}, {50,25}, {60,14}, {70,15} });
        line({ {8,41}, {82,7} });
        break;
    case ChartKind::Quadrants:
        dots({ {30,16}, {37,22}, {43,18}, {39,30}, {48,28}, {54,33}, {60,30}, {51,38}, {66,37} });
        painter.setPen(QPen(text, 0.7));
        painter.drawLine(QPointF(46, 4), QPointF(46, 44));
        painter.drawLine(QPointF(8, 25), QPointF(82, 25));
        line({ {18,4}, {24,13}, {33,20}, {46,25}, {62,29}, {82,32} });
        break;
    case ChartKind::Ring: {
            painter.setBrush(Qt::NoBrush);
            const QColor of[] = { first, second, QColor(colors[2]), QColor(colors[3]) };
            const int share[] = { 40, 28, 20, 12 };
            int from = 90*16;
            for (int i=0; i<4; i++) {
                const int span = share[i]*360*16/100;
                painter.setPen(QPen(of[i], 10, Qt::SolidLine, Qt::FlatCap));
                painter.drawArc(QRectF(29, 8, 32, 32), from, -span + 3*16);
                from -= span;
            }
        }
        break;
    case ChartKind::Shares: {
            painter.setPen(Qt::NoPen);
            const QColor of[] = { QColor(colors[4]), first, second };
            const int share[] = { 60, 25, 15 };
            int from = 90*16;
            for (int i=0; i<3; i++) {
                const int span = share[i]*360*16/100;
                painter.setBrush(of[i]);
                painter.drawPie(QRectF(25, 4, 40, 40), from, -span + 3*16);
                from -= span;
            }
        }
        break;
    case ChartKind::Durations:
        dots({ {10,6}, {16,13}, {23,20}, {32,26}, {43,31}, {56,34}, {69,36}, {80,37} });
        line({ {8,4}, {14,14}, {24,23}, {38,30}, {58,35}, {82,38} });
        break;
    case ChartKind::Code:
        line({ {22,10}, {10,25}, {22,40} });
        line({ {68,10}, {80,25}, {68,40} });
        line({ {52,6}, {38,44} });
        break;
    }
    painter.restore();

    QRectF room(8 *dpiXFactor, picture, width() - 16 *dpiXFactor, fm.height());
    QFont bold = font();
    bold.setBold(true);
    painter.setFont(bold);
    painter.setPen(text);
    painter.drawText(room, Qt::AlignHCenter | Qt::AlignTop, this->text());
    painter.setFont(font());
    QColor soft = text;
    soft.setAlphaF(0.7);
    painter.setPen(soft);
    room = QRectF(room.x(), room.bottom(), room.width(), fm.height()*2.2);
    painter.drawText(room, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, isChecked() ? tr("What it is now") : kind.about);
}

ChartKindPicker::ChartKindPicker(bool rangemode, QWidget *parent) : QWidget(parent)
{
    for (const ChartKind &kind : ChartKind::all(rangemode)) {
        ChartKindButton *button = new ChartKindButton(kind, this);
        buttons << button;
        connect(button, &QAbstractButton::clicked, this, [this, button]() { emit chosen(button->kind.id); });
    }
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

// two beside the chart, and three with bigger pictures when there is a window for them
int ChartKindPicker::columns(int width) const { return width >= 3.5 * buttons[0]->sizeHint().width() ? 3 : 2; }
int ChartKindPicker::high(int width) const { return buttons[0]->sizeHint().height() + (columns(width) == 3 ? 60 *dpiYFactor : 0); }

int
ChartKindPicker::heightForWidth(int width) const
{
    const int across = columns(width), rows = (buttons.count() + across - 1) / across;
    return rows * (high(width) + 8 *dpiYFactor);
}

QSize
ChartKindPicker::sizeHint() const
{
    const int width = 2.2 * buttons[0]->sizeHint().width();
    return QSize(width, heightForWidth(width));
}

void
ChartKindPicker::resizeEvent(QResizeEvent *)
{
    const int across = columns(width()), gap = 8 *dpiXFactor, high = this->high(width()), wide = (width() + gap) / across - gap;
    for (int i=0; i<buttons.count(); i++) buttons[i]->setGeometry((i%across) * (wide+gap), (i/across) * (high + 8 *dpiYFactor), wide, high);
}

void
ChartKindPicker::setCurrent(const QString &id)
{
    for (ChartKindButton *button : buttons) button->setChecked(!id.isNull() && button->kind.id == id);
}
