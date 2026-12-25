// SPDX-License-Identifier: GPL-2.0-or-later

#include "ChartKinds.h"

#include "ChartOptions.h"
#include "Colors.h"
#include "RideMetric.h"

#include <QCoreApplication>
#include <QPainter>

static QString tr(const char *text) { return QCoreApplication::translate("ChartKind", text); }

// a data series, and the metric that is nearest to it. The first of each is what the other becomes
static const QList<QPair<QString, QString>> nearest {
    { "Average_Power", "POWER" }, { "IsoPower", "POWER" }, { "Average_Heart_Rate", "HEARTRATE" }, { "Max_Heartrate", "HEARTRATE" },
    { "Average_Cadence", "CADENCE" }, { "Average_Speed", "SPEED" }
};

QList<ChartKind>
ChartKind::all(bool rangemode)
{
    QList<ChartKind> kinds;
    if (rangemode) kinds << ChartKind { "trend", tr("Trend"), tr("Metrics over days, weeks or months"), Bars };
    kinds << ChartKind { "histogram", tr("Histogram"), tr("Time spent at each value"), Steps };
    kinds << ChartKind { "scatter", tr("Scatter"), rangemode ? tr("One metric against another") : tr("One data series against another"), Dots };
    if (!rangemode) kinds << ChartKind { "hrpw", tr("Heart rate v power"), tr("With heart rate delay and best fit"), Fit };
    kinds << ChartKind { "zones", tr("Zones"), tr("Share of time in each zone"), Ring };
    kinds << ChartKind { "", tr("Your own formula"), tr("Start from a formula you write"), Code };
    return kinds;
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
                                                        "    y { samples($series); }\n"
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
ChartKind::make(bool rangemode) const
{
    ChartMade made;
    const QString blue = "#4c93f0", red = "#e05050";

    if (id == "trend") {
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $group <- period(\"%1\", week);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Group by"));
        QStringList taken;
        for (const char *metric : { "Distance", "Average_Power" }) {
            made.series << curve(rangemode, metric, "$group", taken);
            taken << made.series.last().color;
        }

    } else if (id == "histogram") {
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $series <- series(\"%1\", POWER);\n"
                                  "        $bin    <- number(\"%2\", 10, 1, 50);\n"
                                  "        $show   <- choice(\"%3\", 0, \"%4\", \"%5\");\n"
                                  "        $zeros  <- tick(\"%6\", 0);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Data"), tr("Bin width"), tr("Show"), tr("Minutes"), tr("Percent"), tr("Include zeros"));
        GenericSeriesInfo info = series(rangemode ? "{\n"
                                                    "    finalise {\n"
                                                    "        # seconds at each value there can be, and how far apart those are\n"
                                                    "        got <- dist($series, data);\n"
                                                    "        bins <- dist($series, bins);\n"
                                                    "        got <- $zeros = 1 ? got : c(0, tail(got, length(got)-1));\n"
                                                    "        got <- head(got, 1+max(nonzero(got)));\n"
                                                    "        step <- max(1, round($bin/bins[1]));\n"
                                                    "        n <- ceil(length(got)/step);\n"
                                                    "        sofar <- c(0, cumsum(got), rep(sum(got), step));\n"
                                                    "        at <- seq(0, n, 1)*step;\n"
                                                    "        time <- sofar[at[i>0]] - sofar[at[i<n]];\n"
                                                    "        time <- $show = 1 ? 100*time/sum(time) : time/60;\n"
                                                    "    }\n"
                                                    "\n"
                                                    "    x { seq(0, n, 1)*step*bins[1]; }\n"
                                                    "    y { c(time, 0); }\n"
                                                    "}\n"
                                                  : "{\n"
                                                    "    finalise {\n"
                                                    "        v <- samples($series);\n"
                                                    "        v <- $zeros = 1 ? v : v[nonzero(v)];\n"
                                                    "        got <- bin(v, seq(0, (ceil(max(v)/$bin)+1)*$bin, $bin));\n"
                                                    "        time <- $show = 1 ? 100*got/length(v) : got*RECINTSECS/60;\n"
                                                    "    }\n"
                                                    "\n"
                                                    "    x { seq(0, length(got)-1, 1)*$bin; }\n"
                                                    "    y { time; }\n"
                                                    "}\n", QColor(1, 1, CPOWER).name());
        info.nameis = "$series";
        info.xis = "$series.unit";
        info.yis = "$show";
        info.fill = true;
        info.opacity = 50;
        made.series << info;

    } else if (id == "scatter") {
        made.type = GC_CHART_SCATTER;
        const QString kind = rangemode ? "metric" : "series";
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $y <- %1(\"%2\", %3);\n"
                                  "        $x <- %1(\"%4\", %5);\n"
                                  "        $ignore <- tick(\"%6\", 1);\n"
                                  "    }\n"
                                  "}\n").arg(kind, tr("Y axis"), rangemode ? "Average_Heart_Rate" : "POWER", tr("X axis"), rangemode ? "Average_Power" : "CADENCE", tr("Ignore zeros"));
        const QString get = rangemode ? "metrics" : "samples";
        GenericSeriesInfo info = series(QString("{\n"
                                                "    finalise {\n"
                                                "        xx <- %1($x);\n"
                                                "        yy <- %1($y);\n"
                                                "        ok <- $ignore = 1 ? nonzero(bool(xx<>0)*bool(yy<>0)) : seq(0, length(xx)-1, 1);\n"
                                                "    }\n"
                                                "\n%2"
                                                "    x { xx[ok]; }\n"
                                                "    y { yy[ok]; }\n"
                                                "}\n").arg(get, rangemode ? "    f { filename()[ok]; }\n" : ""), blue);
        info.nameis = tr("%1 v %2").arg("$y", "$x");
        info.xis = "$x";
        info.yis = "$y";
        info.line = Qt::NoPen;
        info.symbol = 1;
        info.size = rangemode ? 8 : 4;
        made.series << info;

    } else if (id == "hrpw") {
        made.type = GC_CHART_SCATTER;
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $smooth <- number(\"%1\", 240, 1, 500);\n"
                                  "        $delay  <- number(\"%2\", 0, 0, 60);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Smooth (samples)"), tr("Heart rate delay, 0 to find it"));
        const QString smooth = "        # averages of power and heart rate, where there are both\n"
                               "        p <- samples(POWER);\n"
                               "        r <- samples(HEARTRATE);\n"
                               "        n <- length(p);\n"
                               "        k <- $smooth;\n"
                               "        cp <- c(0, cumsum(p));\n"
                               "        cr <- c(0, cumsum(r));\n"
                               "        w <- (mid(cp, k, n-k) - mid(cp, 0, n-k))/k;\n"
                               "        h <- (mid(cr, k, n-k) - mid(cr, 0, n-k))/k;\n"
                               "        ok <- nonzero(bool(h>=50)*bool(w>=0)*bool(w<500));\n"
                               "        w <- w[ok];\n"
                               "        h <- h[ok];\n"
                               "        m <- length(w);\n";
        GenericSeriesInfo points = series("{\n    finalise {\n" + smooth +
                                          "        ten <- 10*seq(0, floor(m/10)-1, 1);\n"
                                          "    }\n"
                                          "\n"
                                          "    x { w[ten]; }\n"
                                          "    y { h[ten]; }\n"
                                          "}\n", blue);
        points.name = tr("Points");
        points.line = Qt::NoPen;
        points.symbol = 1;
        points.size = 4;
        GenericSeriesInfo fit = series("{\n    finalise {\n" + smooth +
                                       "\n"
                                       "        # the delay that fits best\n"
                                       "        fits <- sapply(seq(10, 60, 1), lr(head(w, m-x), tail(h, m-x))[2]);\n"
                                       "        d <- $delay > 0 ? $delay : 10+argsort(descend, fits)[0];\n"
                                       "        fit <- lr(head(w, m-d), tail(h, m-d));\n"
                                       "        annotate(label, \"R\", round(sqrt(fit[2])*1000)/1000, \" delay\", d, \" power at 150 bpm\", floor((150-fit[1])/fit[0]));\n"
                                       "        ends <- c(0, max(w));\n"
                                       "    }\n"
                                       "\n"
                                       "    x { ends; }\n"
                                       "    y { fit[1] + ends*fit[0]; }\n"
                                       "}\n", red);
        fit.name = tr("Best fit");
        for (GenericSeriesInfo *info : { &points, &fit }) {
            info->xname = ChartNames::unit(FormulaParameter::Series, "POWER");
            info->yname = ChartNames::unit(FormulaParameter::Series, "HEARTRATE");
        }
        made.series << points << fit;

    } else if (id == "zones") {
        made.type = GC_CHART_PIE;
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $of <- choice(\"%1\", 0, \"%2\", \"%3\");\n"
                                  "    }\n"
                                  "}\n").arg(tr("Zones of"), tr("Power"), tr("Heart rate"));
        GenericSeriesInfo info = series("{\n"
                                        "    x { $of = 1 ? zones(hr, name) : zones(power, name); }\n"
                                        "    y { $of = 1 ? zones(hr, percent) : zones(power, percent); }\n"
                                        "}\n", blue);
        info.nameis = "$of";
        info.xname = tr("Zone");
        info.yname = tr("Percent");
        made.series << info;
        made.axes << axis(info.xname, GenericAxisInfo::CATEGORY, Qt::Horizontal);

    } else {
        GenericSeriesInfo info = series(program(rangemode), QColor(1, 1, CPOWER).name());
        info.name = rangemode ? ChartNames::title(FormulaParameter::Metric, "BikeStress") : ChartNames::title(FormulaParameter::Series, "POWER");
        info.xname = rangemode ? tr("Date") : RideMetric::tr("Time");
        info.yname = rangemode ? info.name : ChartNames::unit(FormulaParameter::Series, "POWER");
        if (rangemode) {
            info.symbol = 1;
            info.size = 3;
        }
        made.series << info;
        made.axes << axis(info.xname, rangemode ? GenericAxisInfo::DATERANGE : GenericAxisInfo::TIME, Qt::Horizontal);
    }
    return made;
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
ChartKind::chosen(const ChartKind &kind, const ChartMade &now, bool rangemode)
{
    QStringList data = dataOf(now);
    // the zones are a choice, not data, but they are of a data series
    if (kind.id == "zones" && now.values.value("$of").toInt() == 1) data << "HEARTRATE";

    const QStringList fresh = dataOf(kind.make(rangemode));
    if (data == fresh) return QStringList();
    QStringList own;
    for (const QString &x : data) if (!fresh.contains(x)) own << x;
    return own;
}

QStringList
ChartKind::use(ChartMade &made, const QStringList &data, bool rangemode) const
{
    // as this kind has them
    const bool metrics = rangemode && (id == "trend" || id == "scatter");
    QStringList fits;
    for (const QString &x : data) {
        QString found;
        const bool metric = x != x.toUpper();
        if (metric == metrics) found = x;
        else for (const auto &pair : nearest) if ((metric ? pair.first : pair.second) == x) { found = metric ? pair.second : pair.first; break; }
        if (found != "" && !fits.contains(found)) fits << found;
    }
    const FormulaParameter::Kind kind = metrics ? FormulaParameter::Metric : FormulaParameter::Series;
    QStringList kept;

    if (id == "trend" && fits.count()) {
        QStringList taken;
        made.series.clear();
        for (const QString &x : fits) {
            made.series << curve(rangemode, x, "$group", taken);
            taken << made.series.last().color;
        }
        kept = fits;
    } else if (id == "histogram" && fits.count()) {
        made.values.insert("$series", fits[0]);
        kept << fits[0];
    } else if (id == "scatter" && fits.count()) {
        const QList<FormulaParameter> declared = FormulaParameters::in(made.parameters);
        const QString y = declared[0].value.toString(), x = declared[1].value.toString();
        made.values.insert("$y", fits[0]);
        made.values.insert("$x", fits.count() > 1 ? fits[1] : fits[0] == x ? y : x);
        kept = fits.mid(0, 2);
    } else if (id == "zones") {
        for (const QString &of : { QString("POWER"), QString("HEARTRATE") }) {
            if (kept.count() || !fits.contains(of)) continue;
            if (of == "HEARTRATE") made.values.insert("$of", 1.0);
            kept << of;
        }
    }
    for (QString &x : kept) x = ChartNames::title(kind, x);
    return kept;
}

bool
ChartKind::written(const ChartKind &kind, const ChartMade &now, bool rangemode)
{
    const ChartMade fresh = kind.make(rangemode);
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
    const QColor first("#4c93f0"), second("#f2a030");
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
    case ChartKind::Dots:
        dots({ {14,36}, {22,30}, {27,38}, {34,25}, {39,31}, {46,20}, {52,27}, {57,14}, {66,21}, {74,10}, {45,36}, {63,32} });
        break;
    case ChartKind::Fit:
        dots({ {14,38}, {23,30}, {31,32}, {42,22}, {50,25}, {60,14}, {70,15} });
        line({ {8,41}, {82,7} });
        break;
    case ChartKind::Ring: {
            painter.setBrush(Qt::NoBrush);
            const QColor of[] = { first, second, QColor("#5fb8a5"), QColor("#b58cf0") };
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
