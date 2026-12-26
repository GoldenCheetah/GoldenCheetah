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
    if (rangemode) kinds << ChartKind { "distribution", tr("Distribution"), tr("Activities by the value of a metric"), Spread };
    kinds << ChartKind { "scatter", tr("Scatter"), rangemode ? tr("One metric against another") : tr("One data series against another"), Dots };
    if (!rangemode) kinds << ChartKind { "hrpw", tr("Heart rate v power"), tr("With heart rate delay and best fit"), Fit };
    if (!rangemode) kinds << ChartKind { "pfpv", tr("Pedal force v velocity"), tr("Quadrants, by gear ratio or power zone"), Quadrants };
    if (rangemode) kinds << ChartKind { "breakdown", tr("Breakdown"), tr("A metric shared out by sport, or any other field"), Shares };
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

static GenericSeriesInfo
points(const QString &name, const QString &program, const QString &color, double size)
{
    GenericSeriesInfo info = series(program, color);
    info.name = name;
    info.line = Qt::NoPen;
    info.symbol = 1;
    info.size = size;
    return info;
}

// the power zone of each w as its shade, one of shades
static const QString byZone = "            low <- zones(power, low);\n"
                              "            shades <- color(c(\"none\", zones(power, color)));\n"
                              "            shade <- 0*w;\n"
                              "            i <- 0;\n"
                              "            while (i < length(low)) {\n"
                              "                shade <- shade + bool(w>=round(low[i]));\n"
                              "                i <- i+1;\n"
                              "            }\n";

// The points of the intervals that are selected. The program it is given sets px and py, for every sample
// of the ride, and keep, which is 1 for those that are drawn. It is not run when there are none
static GenericSeriesInfo
selectedIntervals(const QString &every, const QString &color)
{
    return points(tr("Selected intervals"), "{\n"
                                            "    finalise {\n"
                                            "        any <- 0;\n"
                                            "        if (sum(intervals(selected)) > 0) {\n"
                                            "    " + QString(every).replace("\n        ", "\n            ") +
                                            "            t <- samples(SECS);\n"
                                            "            a <- intervals(start);\n"
                                            "            b <- intervals(stop);\n"
                                            "            chosen <- intervals(selected);\n"
                                            "            shades <- color(intervalstrings(color));\n"
                                            "\n"
                                            "            # each begins with a 0 that is left out at the end\n"
                                            "            xx <- 0;\n"
                                            "            yy <- 0;\n"
                                            "            zz <- 0;\n"
                                            "            i <- 0;\n"
                                            "            while (i < length(chosen)) {\n"
                                            "                if (chosen[i] = 1) {\n"
                                            "                    from <- lowerbound(t, a[i]);\n"
                                            "                    n <- lowerbound(t, b[i])-from;\n"
                                            "                    some <- nonzero(mid(keep, from, n));\n"
                                            "                    if (length(some) > 0) {\n"
                                            "                        in <- from + some;\n"
                                            "                        xx <- c(xx, px[in]);\n"
                                            "                        yy <- c(yy, py[in]);\n"
                                            "                        zz <- c(zz, rep(shades[i], length(in)));\n"
                                            "                    }\n"
                                            "                }\n"
                                            "                i <- i+1;\n"
                                            "            }\n"
                                            "            any <- length(xx) > 1;\n"
                                            "            has <- seq(1, length(xx)-1, 1);\n"
                                            "        }\n"
                                            "    }\n"
                                            "\n"
                                            "    x { any ? xx[has] : c(); }\n"
                                            "    y { any ? yy[has] : c(); }\n"
                                            "    z { any ? zz[has] : c(); }\n"
                                            "}\n", color, 4);
}

// the average of each interval, from the same
static GenericSeriesInfo
intervalAverages(const QString &every, const QString &color)
{
    return points(tr("Interval averages"), "{\n"
                                           "    finalise {\n" + every +
                                           "\n"
                                           "        # from totals so far, at the first and last sample of each\n"
                                           "        t <- samples(SECS);\n"
                                           "        a <- intervals(start);\n"
                                           "        b <- intervals(stop);\n"
                                           "        a <- sapply(a, lowerbound(t, x));\n"
                                           "        b <- sapply(b, lowerbound(t, x+1/1000));\n"
                                           "        px <- px*keep;\n"
                                           "        py <- py*keep;\n"
                                           "        cn <- c(0, cumsum(keep));\n"
                                           "        cx <- c(0, cumsum(px));\n"
                                           "        cy <- c(0, cumsum(py));\n"
                                           "        n <- cn[b]-cn[a];\n"
                                           "        has <- nonzero(n);\n"
                                           "        any <- length(has) > 0;\n"
                                           "        n <- n[has];\n"
                                           "        a <- a[has];\n"
                                           "        b <- b[has];\n"
                                           "        shades <- color(intervalstrings(color));\n"
                                           "    }\n"
                                           "\n"
                                           "    x { any ? (cx[b]-cx[a])/n : c(); }\n"
                                           "    y { any ? (cy[b]-cy[a])/n : c(); }\n"
                                           "    z { any ? shades[has] : c(); }\n"
                                           "}\n", color, 8);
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
                                  "        $bin    <- number(\"%2\", 10, 0.01, 1000);\n"
                                  "        $show   <- choice(\"%3\", 0, \"%4\", \"%5\");\n"
                                  "        $zeros  <- tick(\"%6\", 0);\n"
                                  "        $shade  <- tick(\"%7\", 1);\n"
                                  "        needs($shade, $series, POWER, WATTSKG, APOWER, HEARTRATE, SPEED, WBAL);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Data"), tr("Bin width"), tr("Show"), tr("Minutes"), tr("Percent"), tr("Include zeros"), tr("Shade zones"));
        const QString shading = "        # the zones it has, if any\n"
                                "        if ($shade = 1) { annotate(vbands, zones($series, name), color(zones($series, color)), zones($series, from)*conversion($series)); }\n";
        // All are counted in the smallest steps there are, as those of a range of dates always are, and a bin has a number of them
        const QString count = "        v <- dist($series, values)*conversion($series);\n"
                              "        t <- dist($series, secs);\n"
                              "        unit <- dist($series, step);\n"
                              "        step <- max(1, round($bin/unit));\n"
                              "        at <- floor(v/unit);\n"
                              "        some <- %1;\n"
                              "        ok <- length(t) > 1 ? nonzero(bool(some)*($zeros+bool(at<>0))) : c();\n"
                              "        any <- length(ok) > 1;\n"
                              "        if (any) {\n"
                              "            at <- at[ok];\n"
                              "            from <- floor(min(at)/step);\n"
                              "            n <- floor(max(at)/step)-from+1;\n"
                              "            edges <- seq(from, from+n, 1)*step;\n"
                              "            got <- bin(at+1/2, edges);\n"
                              "            # W'bal has one for each second, however often the rest were recorded\n"
                              "            each <- min(RECINTSECS, median(tail(t, length(t)-1)-head(t, length(t)-1)));\n"
                              "            time <- $show = 1 ? 100*got/length(at) : got*each/60;\n"
                              "        }\n";
        const QString drawn = "\n"
                              "    x { any ? edges*unit : c(); }\n"
                              "    y { any ? time : c(); }\n"
                              "}\n";
        GenericSeriesInfo info = series(rangemode ? "{\n"
                                                    "    finalise {\n"
                                                    "        # seconds at each value there can be, and how far apart those are\n"
                                                    "        got <- dist($series, data);\n"
                                                    "        got <- $zeros = 1 ? got : c(0, tail(got, length(got)-1));\n"
                                                    "        has <- nonzero(got);\n"
                                                    "        any <- length(has) > 0;\n"
                                                    "        if (any) {\n"
                                                    "            unit <- dist($series, step)*conversion($series);\n"
                                                    "            width <- max($bin, unit);\n"
                                                    "            from <- floor(round(min(has)*unit/width*1000000)/1000000);\n"
                                                    "            n <- floor(round(max(has)*unit/width*1000000)/1000000)-from+1;\n"
                                                    "            edges <- seq(from, from+n, 1);\n"
                                                    "\n"
                                                    "            # what there is below each edge, so that all of it is in one bin\n"
                                                    "            sofar <- c(0, cumsum(got));\n"
                                                    "            most <- length(got);\n"
                                                    "            at <- round(edges*width/unit);\n"
                                                    "            at <- at*bool(at<most) + most*bool(at>=most);\n"
                                                    "            below <- sofar[at];\n"
                                                    "            time <- c(tail(below, n) - head(below, n), 0);\n"
                                                    "            time <- $show = 1 ? 100*time/sum(time) : time/60;\n"
                                                    "            unit <- width;\n"
                                                    "        }\n"
                                                    + shading +
                                                    "    }\n"
                                                    + drawn
                                                  : "{\n"
                                                    "    finalise {\n"
                                                    + count.arg("0*at+1")
                                                    + shading +
                                                    "    }\n"
                                                    + drawn, QColor(1, 1, CPOWER).name());
        info.nameis = "$series";
        info.xis = "$series.counted";
        info.yis = "$show";
        info.draw = GC_CHART_STEPS;
        info.colorfollows = true;
        info.fill = true;
        info.size = 1;
        made.series << info;

        // the same bins, of the intervals that are selected
        if (!rangemode) {
            const QString chosen = "        inside <- 0*t;\n"
                                   "        a <- intervals(start);\n"
                                   "        b <- intervals(stop);\n"
                                   "        chosen <- intervals(selected);\n"
                                   "        i <- 0;\n"
                                   "        while (i < length(chosen)) {\n"
                                   "            if (chosen[i] = 1) { inside <- inside + bool(t>=a[i])*bool(t<b[i]); }\n"
                                   "            i <- i+1;\n"
                                   "        }\n";
            QString only = count.arg("inside");
            only.insert(only.indexOf("        unit <-"), chosen);
            GenericSeriesInfo selected = info;
            selected.string1 = "{\n"
                               "    finalise {\n"
                               "        any <- 0;\n"
                               "        if (sum(intervals(selected)) > 0) {\n"
                               "    " + only.trimmed().prepend("        ").replace("\n        ", "\n            ") + "\n"
                               "        }\n"
                               "    }\n"
                               + drawn;
            selected.name = tr("Selected intervals");
            selected.nameis = "";
            selected.colorfollows = false;
            selected.color = blue;
            made.series << selected;
            made.intervals = true;
        }

    } else if (id == "distribution") {
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $x     <- metric(\"%1\", Average_Power);\n"
                                  "        $y     <- metric(\"%2\", Duration);\n"
                                  "        $bin   <- number(\"%3\", 10, 0.01, 1000);\n"
                                  "        $zeros <- tick(\"%4\", 0);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Activities by"), tr("Total of"), tr("Bin width"), tr("Include zeros"));
        GenericSeriesInfo info = series("{\n"
                                        "    finalise {\n"
                                        "        # one for each activity, without those that have no temperature\n"
                                        "        v <- metrics($x)*conversion($x);\n"
                                        "        w <- metrics($y)*conversion($y);\n"
                                        "        some <- length(v) > 0;\n"
                                        "        ok <- some ? nonzero(bool(v<>0-255)*bool(round(v)<>0-427)*($zeros+bool(v<>0))) : c();\n"
                                        "        any <- length(ok) > 0;\n"
                                        "        if (any) {\n"
                                        "            at <- floor(v[ok]/$bin+1/1000000);\n"
                                        "            from <- min(at);\n"
                                        "            edges <- seq(from, max(at)+1, 1);\n"
                                        "            # each in the middle of its bin, and one that adds nothing as it takes two\n"
                                        "            total <- bin(c(at, from)+1/2, edges, c(w[ok], 0));\n"
                                        "        }\n"
                                        "    }\n"
                                        "\n"
                                        "    x { any ? edges*$bin : c(); }\n"
                                        "    y { any ? total : c(); }\n"
                                        "}\n", QColor(1, 1, CPOWER).name());
        info.nameis = "$y";
        info.xis = "$x.counted";
        info.yis = "$y.counted";
        info.draw = GC_CHART_STEPS;
        info.fill = true;
        info.size = 1;
        made.series << info;

    } else if (id == "scatter" && !rangemode) {
        made.type = GC_CHART_SCATTER;
        made.intervals = true;
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $y      <- series(\"%1\", POWER);\n"
                                  "        $x      <- series(\"%2\", CADENCE);\n"
                                  "        $ignore <- tick(\"%3\", 1);\n"
                                  "        $smooth <- number(\"%4\", 1, 1, 60);\n"
                                  "        $trend  <- tick(\"%5\", 0);\n"
                                  "        $others <- tick(\"%6\", 1);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Y axis"), tr("X axis"), tr("Ignore zeros"), tr("Smooth (samples)"), tr("Trend line"), tr("Show points outside intervals"));
        const QString every = "        # every sample, and which to keep. -255 is one that was not recorded\n"
                              "        px <- samples($x)*conversion($x);\n"
                              "        py <- samples($y)*conversion($y);\n"
                              "        keep <- bool(px<>0-255)*bool(py<>0-255);\n";
        const QString averaged = every + "        keep <- keep*bool(sum(bool(px<>0))>0)*bool(sum(bool(py<>0))>0); # none without the data\n";
        const QString drawn = every + "        keep <- $ignore = 1 ? keep*bool(px<>0)*bool(py<>0) : keep;\n";
        GenericSeriesInfo dots = points("", "{\n"
                                            "    finalise {\n" + drawn +
                                            "        ok <- nonzero(keep);\n"
                                            "        n <- length(ok);\n"
                                            "        any <- n > 0 and ($others = 1 or sum(intervals(selected)) = 0);\n"
                                            "        xx <- px[ok];\n"
                                            "        yy <- py[ok];\n"
                                            "\n"
                                            "        # the average of each with those before it\n"
                                            "        if ($smooth > 1 and any) {\n"
                                            "            to <- seq(1, n, 1);\n"
                                            "            from <- bool(to>$smooth)*(to-$smooth);\n"
                                            "            cx <- c(0, cumsum(xx));\n"
                                            "            cy <- c(0, cumsum(yy));\n"
                                            "            xx <- (cx[to]-cx[from])/(to-from);\n"
                                            "            yy <- (cy[to]-cy[from])/(to-from);\n"
                                            "        }\n"
                                            "        if ($trend = 1 and any) { annotate(lr, solid, \"red\"); }\n"
                                            "    }\n"
                                            "\n"
                                            "    x { any ? xx : c(); }\n"
                                            "    y { any ? yy : c(); }\n"
                                            "}\n", blue, 4);
        dots.nameis = tr("%1 v %2").arg("$y", "$x");
        for (GenericSeriesInfo info : { dots, selectedIntervals(drawn, blue), intervalAverages(averaged, blue) }) {
            info.xis = "$x.axis";
            info.yis = "$y.axis";
            info.legend = !info.nameis.isEmpty();
            made.series << info;
        }

    } else if (id == "scatter") {
        made.type = GC_CHART_SCATTER;
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $y <- metric(\"%1\", Average_Heart_Rate);\n"
                                  "        $x <- metric(\"%2\", Average_Power);\n"
                                  "        $ignore <- tick(\"%3\", 1);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Y axis"), tr("X axis"), tr("Ignore zeros"));
        GenericSeriesInfo info = points("", "{\n"
                                            "    finalise {\n"
                                            "        xx <- metrics($x)*conversion($x);\n"
                                            "        yy <- metrics($y)*conversion($y);\n"
                                            "        ok <- $ignore = 1 ? nonzero(bool(xx<>0)*bool(yy<>0)) : seq(0, length(xx)-1, 1);\n"
                                            "    }\n"
                                            "\n"
                                            "    f { filename()[ok]; }\n"
                                            "    x { xx[ok]; }\n"
                                            "    y { yy[ok]; }\n"
                                            "}\n", blue, 8);
        info.nameis = tr("%1 v %2").arg("$y", "$x");
        info.xis = "$x.counted";
        info.yis = "$y.counted";
        made.series << info;

    } else if (id == "hrpw") {
        made.type = GC_CHART_SCATTER;
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $smooth <- number(\"%1\", 240, 1, 500);\n"
                                  "        $delay  <- number(\"%2\", 0, 0, 100);\n"
                                  "        $by     <- choice(\"%3\", 1, \"%4\", \"%5\", \"%6\");\n"
                                  "        $join   <- tick(\"%7\", 0);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Smooth (seconds)"), tr("Heart rate delay (seconds), 0 to find it"), tr("Color by"), tr("Nothing"), tr("Time"), tr("Power zone"), tr("Join points"));
        const QString smooth = "        # averages of power and heart rate, from 50 bpm and from 50 up to 500 watts\n"
                               "        p <- samples(POWER);\n"
                               "        r <- samples(HEARTRATE);\n"
                               "        n <- length(p);\n"
                               "        t <- samples(SECS);\n"
                               "        any <- n > 1 and sum(p) > 0 and sum(r) > 0;\n"
                               "        w <- 0;\n"
                               "        h <- 0;\n"
                               "        if (any) {\n"
                               "            cp <- c(0, cumsum(p));\n"
                               "            cr <- c(0, cumsum(r));\n"
                               "            # of those in the seconds before each, so not of any from before a gap\n"
                               "            to <- seq(1, n, 1);\n"
                               "            from <- c(0, head(cumsum(bin(t, t-$smooth-1/1000)), n-1));\n"
                               "            w <- (cp[to]-cp[from])/(to-from);\n"
                               "            h <- (cr[to]-cr[from])/(to-from);\n"
                               "            ok <- nonzero(bool(t>=$smooth)*bool(h>=50)*bool(w>=50)*bool(w<500));\n"
                               "            w <- w[ok];\n"
                               "            h <- h[ok];\n"
                               "            any <- length(ok) > 0;\n"
                               "        }\n"
                               "        m <- length(w);\n";
        const QString some = "        # one every 10 seconds\n"
                             "        step <- max(1, round(10/RECINTSECS));\n"
                             "        ten <- step*seq(0, max(1, floor(m/step))-1, 1);\n"
                             "        w <- w[ten];\n"
                             "        h <- h[ten];\n";
        QStringList hues;
        for (int i=0; i<36; i++) hues << "\"" + QColor::fromHsv((60 + i*10) % 360, 255, 255).name() + "\"";
        const GenericSeriesInfo dots = points(tr("Heart Rate"), "{\n    finalise {\n" + smooth + some +
                                              "\n"
                                              "        # each has a color by its time or power zone\n"
                                              "        if ($by = 1) {\n"
                                              "            shades <- color(" + hues.join(", ") + ");\n"
                                              "            shade <- floor(36*seq(0, length(w)-1, 1)/length(w));\n"
                                              "        }\n"
                                              "        if ($by = 2) {\n" + byZone +
                                              "        }\n"
                                              "    }\n"
                                              "\n"
                                              "    x { any ? w : c(); }\n"
                                              "    y { any ? h : c(); }\n"
                                              "    z { any and $by > 0 ? shades[shade] : c(); }\n"
                                              "}\n", blue, 5);
        GenericSeriesInfo join = series("{\n"
                                        "    x { $join = 1 ? curve(4, x) : c(); }\n"
                                        "    y { $join = 1 ? curve(4, y) : c(); }\n"
                                        "}\n", blue);
        join.name = tr("Joined");
        join.size = 1;
        GenericSeriesInfo fit = series("{\n    finalise {\n" + smooth +
                                       "\n"
                                       "        # the delay that fits best\n"
                                       "        any <- any and m > 1;\n"
                                       "        if (any) {\n"
                                       "            d <- $delay;\n"
                                       "            if (d = 0 and m*RECINTSECS > 60) {\n"
                                       "                fits <- sapply(seq(10, 60, 1), lr(head(w, m-round(x/RECINTSECS)), tail(h, m-round(x/RECINTSECS)))[2]);\n"
                                       "                d <- 10+argsort(descend, fits)[0];\n"
                                       "                late <- round(d/RECINTSECS);\n"
                                       "                if (lr(head(w, m-late), tail(h, m-late))[0] <= 0) {\n"
                                       "                    # only where heart rate goes up with power, or there is none\n"
                                       "                    fits <- sapply(seq(10, 60, 1), fits[i]*bool(lr(head(w, m-round(x/RECINTSECS)), tail(h, m-round(x/RECINTSECS)))[0]>0));\n"
                                       "                    d <- max(fits) > 0 ? 10+argsort(descend, fits)[0] : 0;\n"
                                       "                }\n"
                                       "            }\n"
                                       "            late <- min(round(d/RECINTSECS), m-2);\n"
                                       "            fit <- lr(head(w, m-late), tail(h, m-late));\n"
                                       "            annotate(vline, \"\", dash, mean(w));\n"
                                       "            annotate(hline, \"\", dash, mean(h));\n"
                                       "            annotate(label, round(fit[0]*1000)/1000, \"x +\", round(fit[1]*10)/10, \" R\", round((2*bool(fit[0]>=0)-1)*sqrt(fit[2])*1000)/1000,\n"
                                       "                     \" %1\", d, \"s  %2\", floor((150-fit[1])/fit[0]), \"W\");\n"
                                       "            ends <- c(0, max(w));\n"
                                       "        }\n"
                                       "    }\n"
                                       "\n"
                                       "    x { any ? ends : c(); }\n"
                                       "    y { any ? fit[1] + ends*fit[0] : c(); }\n"
                                       "}\n", red);
        fit.string1.replace("%1", tr("Delay")).replace("%2", tr("Power at 150 bpm"));
        fit.name = tr("Best fit");
        // the time at each power along the bottom, and at each heart rate up the side
        GenericSeriesInfo power = series("{\n    finalise {\n" + smooth +
                                         "\n"
                                         "        # how many of every 10 watts, as steps\n"
                                         "        t <- bin(round(w), seq(9.5, 499.5, 10));\n"
                                         "        t <- head(t, 49);\n"
                                         "        top <- max(nonzero(t))+1;\n"
                                         "        at <- floor(seq(0, 2*top+1, 1)/2);\n"
                                         "        t <- c(0, head(t, top), 0);\n"
                                         "        high <- floor(seq(1, 2*top+2, 1)/2);\n"
                                         "    }\n"
                                         "\n"
                                         "    x { any ? 10+10*at : c(); }\n"
                                         "    y { any ? 50+300*t[high]/m : c(); }\n"
                                         "}\n", QColor(1, 1, CPOWER).name());
        power.name = tr("Time at power");
        power.size = 1;
        GenericSeriesInfo rate = series("{\n    finalise {\n" + smooth +
                                        "\n"
                                        "        # how many of every 2 bpm, as steps\n"
                                        "        t <- bin(round(h), seq(49.5, 249.5, 2));\n"
                                        "        t <- head(t, 100);\n"
                                        "        top <- max(nonzero(t))+1;\n"
                                        "        at <- floor(seq(0, 2*top+1, 1)/2);\n"
                                        "        t <- c(0, head(t, top), 0);\n"
                                        "        high <- floor(seq(1, 2*top+2, 1)/2);\n"
                                        "    }\n"
                                        "\n"
                                        "    x { any ? 500*t[high]/m : c(); }\n"
                                        "    y { any ? 50+2*at : c(); }\n"
                                        "}\n", QColor(1, 1, CHEARTRATE).name());
        rate.name = tr("Time at heart rate");
        rate.size = 1;
        for (GenericSeriesInfo info : { rate, power, fit, dots, join }) {
            info.xname = tr("Power (watts)");
            info.yname = tr("Heart Rate (bpm)");
            info.legend = info.name == dots.name; // which has the heart rate of the point under the mouse
            made.series << info;
        }
        made.axes << axis(made.series[0].xname, GenericAxisInfo::CONTINUOUS, Qt::Horizontal) << axis(made.series[0].yname, GenericAxisInfo::CONTINUOUS, Qt::Vertical);
        for (GenericAxisInfo &info : made.axes) info.fixed = true; // to as far as there is something
        made.axes[1].minx = made.axes[1].miny = 50;

    } else if (id == "pfpv") {
        made.type = GC_CHART_SCATTER;
        made.intervals = true;
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $by     <- choice(\"%1\", 1, \"%2\", \"%3\", \"%4\");\n"
                                  "        $others <- tick(\"%5\", 1);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Color by"), tr("Nothing"), tr("Gear ratio"), tr("Power zone"), tr("Show points outside intervals"));
        // The other series use the points of the first, which is quicker than working them out again, unless they are not all there
        const QString all = "        # pedal velocity and force wherever there are both, up to 2500 newtons\n"
                            "        p <- samples(POWER);\n"
                            "        k <- config(cranklength)*2*const(pi)/60;\n"
                            "        v <- samples(CADENCE)*k;\n"
                            "        ok <- nonzero(bool(p*v<>0)*bool(p<=2500*v));\n";
        const QString some = "$others = 0 and sum(intervals(selected)) > 0";
        const QString again = "        some <- " + some + ";\n";
        const GenericSeriesInfo dots = points(tr("Pedal Force"), "{\n    finalise {\n" + all + again +
                                          "        any <- length(ok) > 0 and some = 0;\n"
                                          "        w <- p[ok];\n"
                                          "        v <- v[ok];\n"
                                          "\n"
                                          "        # each has a color by its gear ratio or power zone, or that of the series if it has none\n"
                                          "        if ($by = 1) {\n"
                                          "            g <- samples(GEARRATIO);\n"
                                          "            g <- g[ok];\n"
                                          "            shades <- color(\"none\", \"red\", \"yellow\", \"#00ff00\", \"blue\");\n"
                                          "            shade <- bool(g>0)+bool(g>1)+bool(g>2.5)+bool(g>4);\n"
                                          "        }\n"
                                          "        if ($by = 2) {\n" + byZone +
                                          "        }\n"
                                          "    }\n"
                                          "\n"
                                          "    x { any ? v : c(); }\n"
                                          "    y { any ? w/v : c(); }\n"
                                          "    z { any and $by > 0 ? shades[shade] : c(); }\n"
                                          "}\n", QColor(1, 1, CPLOTMARKER).name(), 3);
        const QString every = "        # pedal velocity and force of every sample, where there are both, up to 2500 newtons\n"
                              "        p <- samples(POWER);\n"
                              "        px <- samples(CADENCE)*(config(cranklength)*2*const(pi)/60);\n"
                              "        py <- p*bool(px<>0)/(px+bool(px=0));\n"
                              "        keep <- bool(py<>0)*bool(py<=2500);\n";
        const GenericSeriesInfo selected = selectedIntervals(every, "red"), marks = intervalAverages(every, "red");
        // lines of the same power, from the top of the chart
        const QString top = "        top <- max(600, max(y1));\n"
                            "        right <- max(3, max(x1));\n";
        const QString got = again +
                            "        if (some) {\n"
                            "    " + QString(all).replace("\n        ", "\n            ") +
                            "            x1 <- v[ok];\n"
                            "            y1 <- p[ok]/x1;\n"
                            "        } else {\n"
                            "            x1 <- curve(1, x);\n"
                            "            y1 <- curve(1, y);\n"
                            "            k <- config(cranklength)*2*const(pi)/60;\n"
                            "        }\n";
        GenericSeriesInfo cp = series("{\n    finalise {\n" + got + top +
                                      "        n <- length(x1);\n"
                                      "        cp <- config(cp);\n"
                                      "        at <- cp > 0 ? c(seq(cp/top, right, 3/100), right) : c();\n"
                                      "\n"
                                      "        # the time in each quadrant, about CP at the average cadence\n"
                                      "        if (n > 0 and cp > 0) {\n"
                                      "            v <- floor(mean(x1)/k+1/10000)*k;\n"
                                      "            fast <- bool(x1>v);\n"
                                      "            hard <- bool(y1>cp/v);\n"
                                      "            both <- sum(fast*hard);\n"
                                      "            f1 <- sum(fast);\n"
                                      "            h1 <- sum(hard);\n"
                                      "            annotate(topright, round(1000*both/n)/10, \"%\");\n"
                                      "            annotate(topleft, round(1000*(h1-both)/n)/10, \"%\");\n"
                                      "            annotate(bottomleft, round(1000*(n-f1-h1+both)/n)/10, \"%\");\n"
                                      "            annotate(bottomright, round(1000*(f1-both)/n)/10, \"%\");\n"
                                      "            annotate(vline, \"\", solid, v);\n"
                                      "            annotate(hline, \"\", solid, cp/v);\n"
                                      "        }\n"
                                      "    }\n"
                                      "\n"
                                      "    x { at; }\n"
                                      "    y { length(at) > 0 ? cp/at : c(); }\n"
                                      "}\n", QColor(1, 1, CCP).name());
        cp.name = tr("CP");
        GenericSeriesInfo pmax = series("{\n    finalise {\n" + got + top +
                                        "        most <- config(pmax);\n"
                                        "        at <- most > 0 and most < top*right ? c(seq(most/top, right, 3/100), right) : c();\n"
                                        "    }\n"
                                        "\n"
                                        "    x { at; }\n"
                                        "    y { length(at) > 0 ? most/at : c(); }\n"
                                        "}\n", QColor(1, 1, CCP).name());
        pmax.name = tr("P-max");
        pmax.line = Qt::DashLine;
        for (GenericSeriesInfo info : { dots, selected, marks, cp, pmax }) {
            info.xname = tr("Circumferential Pedal Velocity (m/s)");
            info.yname = tr("Average Effective Pedal Force (N)");
            info.legend = info.name == dots.name; // which has the force of the point under the mouse
            made.series << info;
        }
        // from 0 to as far as there is something
        made.axes << axis(made.series[0].xname, GenericAxisInfo::CONTINUOUS, Qt::Horizontal) << axis(made.series[0].yname, GenericAxisInfo::CONTINUOUS, Qt::Vertical);
        for (GenericAxisInfo &info : made.axes) info.fixed = true;

    } else if (id == "breakdown") {
        made.type = GC_CHART_PIE;
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $metric <- metric(\"%1\", Duration);\n"
                                  "        $field  <- field(\"%2\", \"Sport\");\n"
                                  "    }\n"
                                  "}\n").arg(tr("Metric"), tr("Shared out by"));
        GenericSeriesInfo info = series(QString("{\n"
                                        "    finalise {\n"
                                        "        name  <- breakdown($metric, $field, names);\n"
                                        "        share <- breakdown($metric, $field, values);\n"
                                        "        # the largest have a slice each, and the rest share one\n"
                                        "        rest <- length(share) - 8;\n"
                                        "        if (rest > 0) {\n"
                                        "            name  <- c(head(name, 8), \"%1\");\n"
                                        "            share <- c(head(share, 8), sum(tail(share, rest)));\n"
                                        "        }\n"
                                        "        # the largest that has a name stands out\n"
                                        "        named <- length(share) > 0 ? nonzero(name <> \"\") : c();\n"
                                        "        mark  <- rep(0-1, length(share));\n"
                                        "        if (length(named) > 0) { mark[named[0]] <- color(\"#800000\"); }\n"
                                        "    }\n"
                                        "\n"
                                        "    x { name; }\n"
                                        "    y { length(share) > 0 ? share : c(); }\n"
                                        "    z { mark; }\n"
                                        "}\n").arg(tr("other")), QColor(1, 1, CPLOTMARKER).name());
        info.nameis = "$metric";
        info.xis = "$field";
        info.yis = "$metric.unit";
        made.series << info;

    } else if (id == "zones") {
        made.type = GC_CHART_PIE;
        made.parameters = QString("{\n"
                                  "    parameters {\n"
                                  "        $of    <- choice(\"%1\", 0, \"%2\", \"%3\", \"%4\", \"%5\");\n"
                                  "        $show  <- choice(\"%6\", 1, \"%7\", \"%8\");\n"
                                  "        $three <- tick(\"%9\", 0);\n"
                                  "        $limits <- tick(\"%10\", 1);\n"
                                  "%11"
                                  "        needs($three, $of, 0, 1, 2);\n"
                                  "        needs($limits, $three, 0);\n"
                                  "    }\n"
                                  "}\n").arg(tr("Zones of"), tr("Power"), tr("Heart rate"), tr("Pace"), tr("W'bal"), tr("Show"), tr("Minutes"), tr("Percent"),
                                             tr("Polarized, in three zones"), tr("Show the limits of each zone"),
                                             QString("        $zeros <- tick(\"%1\", 1);\n"
                                                     "        needs($zeros, %2);\n").arg(tr("Include zeros"), rangemode ? "$three, 1" : "$of, 0, 1, 2"));
        const auto zones = [](const QString &of) {
            return QString("$of = 1 ? zones(hr, %1) : ($of = 2 ? zones(pace, %1) : ($of = 3 ? zones(fatigue, %1) : zones(power, %1)))").arg(of);
        };
        GenericSeriesInfo info = series("{\n"
                                        "    finalise {\n"
                                        "        three <- $three = 1 and $of < 3;\n"
                                        "        secs <- three ? (" + zones("polarized") + ") : (" + zones("seconds") + ");\n" +
                                        (rangemode ?
                                        "        if ($zeros = 0 and three and length(secs) > 1) {\n"
                                        "            # they are in the first\n"
                                        "            none <- $of = 1 ? dist(HEARTRATE, data)[0] : ($of = 2 ? dist(SPEED, data)[0] : dist(POWER, data)[0]);\n"
                                        "            secs <- secs - c(none, rep(0, length(secs)-1));\n"
                                        "        }\n" :
                                        "        # there is no pace unless it is a run or a swim, so this is the time at each speed\n"
                                        "        v <- $of = 2 and length(secs) = 0 ? dist(SPEED, values)*conversion(SPEED) : c();\n"
                                        "        speeds <- length(v) > 1;\n"
                                        "        if (speeds) {\n"
                                        "            at <- floor(v/5);\n"
                                        "            most <- max(at)+1;\n"
                                        "            three <- 0;\n"
                                        "            secs <- head(bin(at+1/2, seq(0, most, 1)), most)*RECINTSECS;\n"
                                        "            names <- string(5*seq(0, most-1, 1));\n"
                                        "        }\n"
                                        "        if ($zeros = 0 and $of < 3 and length(secs) > 1) {\n"
                                        "            # they are in the first\n"
                                        "            none <- $of = 1 ? dist(HEARTRATE, data)[0] : ($of = 2 ? sum(bool(dist(SPEED, values)=0))*RECINTSECS : dist(POWER, data)[0]);\n"
                                        "            secs <- secs - c(none, rep(0, length(secs)-1));\n"
                                        "        }\n") +
                                        "        all <- sum(secs);\n"
                                        "    }\n"
                                        "\n"
                                        "    x { " + (rangemode ? QString() : QString("speeds ? names : ")) + "(three ? c(\"I\", \"II\", \"III\") : ($limits = 1 ? (" + zones("label") + ") : (" + zones("name") + "))); }\n"
                                        "    y { all > 0 ? ($show = 1 ? round(1000*secs/all)/10 : round(secs/6)/10) : (length(secs) > 1 ? secs*0 : c()); }\n"
                                        "}\n", blue);
        info.nameis = "$of";
        info.xname = tr("Zone");
        info.yis = "$show";
        info.datalabels = info.barlabels = true;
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
    const bool metrics = rangemode && (id == "trend" || id == "scatter" || id == "distribution" || id == "breakdown");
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
    } else if (id == "distribution" && fits.count()) {
        made.values.insert("$x", fits[0]);
        kept << fits[0];
    } else if (id == "breakdown" && fits.count()) {
        made.values.insert("$metric", fits[0]);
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
    case ChartKind::Shares: {
            painter.setPen(Qt::NoPen);
            const QColor of[] = { QColor("#e05050"), first, second };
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
