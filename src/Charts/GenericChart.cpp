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

#include "GenericChart.h"
#include "Trend.h"

#include "Colors.h"
#include "AbstractView.h"
#include "RideFileCommand.h"
#include "Utils.h"
#include "PaceZones.h"
#include "RideCache.h"
#include "ChartHost.h"
#include "ChartOptions.h"
#include "ChartView.h"
#include "ChartWidget.h"
#include "Voronoi.h"
#include "LTMOutliers.h"
#include "LTMTrend.h"

#include <gsl/gsl_math.h>
#include <gsl/gsl_multifit.h>
#include <gsl/gsl_poly.h>
#include <qwt_spline_curve_fitter.h>
#include <algorithm>
#include <limits>
#include <QVBoxLayout>

using namespace ChartEngine;

//
// If the stack option is selected we create a plot for
// each data series.
//
// If series do not have a common x-axis we create a
// separate plot, with series that share a common x-axis
// sharing the same plot
//
// The plots are side by side or one above the other, and
// scroll when there is no room for them all (see ChartWidget)
//
GenericChart::GenericChart(QWidget *parent, Context *context) : QWidget(parent), context(context), blocked(false)
{
    // a script may never say
    type = GC_CHART_LINE;
    animate = stack = false;
    legendpos = 2;
    orientation = Qt::Vertical;
    scale = 1;

    QVBoxLayout *main=new QVBoxLayout(this);
    main->setSpacing(0);
    main->setContentsMargins(0,0,0,0);
    engine = new ChartWidget(this);
    main->addWidget(engine);
    connect(engine, SIGNAL(clicked(int,QString,int)), this, SLOT(sampleClicked(int,QString,int)));
    connect(&engine->view()->charts(), &ChartGroup::linked, this, &GenericChart::linked);
    connect(&engine->view()->charts(), &ChartGroup::acted, this, &GenericChart::acted);

    // watch for color/themes change
    connect(context, SIGNAL(configChanged(qint32)), this, SLOT(configChanged(qint32)));

    // default bgcolor
    bgcolor = GColor(CPLOTBACKGROUND);
    configChanged(0);
}

void
GenericChart::configChanged(qint32)
{
    setUpdatesEnabled(false);

    setProperty("color", bgcolor);
    QPalette palette;
    palette.setBrush(QPalette::Window, QBrush(bgcolor));
    setPalette(palette); // propagates to children

    engine->setTheme(GCColor::chartTheme(bgcolor, scale));
    for (int i=0; tile && i<tile->count(); i++) tile->scene(i)->setTheme(GCColor::chartTheme(bgcolor, scale));
    if (tile) tile->arrange();
    setUpdatesEnabled(true);
}

void
GenericChart::setBackgroundColor(QColor bgcolor)
{
    if (bgcolor != this->bgcolor) {
        this->bgcolor = bgcolor;
        configChanged(0);
    }
}

void
GenericChart::setTile(ChartGroup *group, std::function<bool()> seen)
{
    tile = group;
    this->seen = seen;
    connect(tile, &ChartGroup::linked, this, &GenericChart::linked);
    connect(tile, &ChartGroup::acted, this, &GenericChart::acted);
    tile->setActions(actions);
    connect(tile, &ChartGroup::clicked, this, [this](ChartScene *scene, QString series, int sample) {
        for (int i=0; i<tile->count(); i++) if (tile->scene(i) == scene) { sampleClicked(i, series, sample); return; }
    });
}

ChartGroup *
GenericChart::charts() const
{
    return tile ? tile : &engine->view()->charts();
}

void
GenericChart::setActions(const QVector<ChartScene::Action> &list)
{
    actions = list;
    charts()->setActions(list);
}

bool
GenericChart::timed() const
{
    for (const ChartSpec &plot : currentPlots) for (const SeriesSpec &series : plot.series) if (series.moment >= 0) return true;
    return false;
}

void
GenericChart::setTileSize(QSizeF size)
{
    tileSize = size;
    if (!tile) return;
    if (type == GC_CHART_PIE && legendpos == ChartSpec::Nowhere) tile->spread(QRectF(QPointF(0, 0), size)); // as large as they can be
    else tile->share(QRectF(QPointF(0, 0), size), orientation != Qt::Vertical);
}

// set chart settings
bool
GenericChart::initialiseChart(QString title, int type, bool animate, int legendpos, bool stack, int orientation, double scale)
{
    // Remember the settings, we use them for every new plot
    this->title = title;
    this->type = type;
    this->animate = animate;
    this->legendpos = legendpos;
    this->stack = stack;
    this->orientation = orientation;
    this->scale = scale;

    // store info as its passed to us
    newSeries.clear();
    newAxes.clear();
    newLines.clear();
    newBands.clear();

    return true;
}

// add a curve, associating an axis
bool
GenericChart::addCurve(QString name, QVector<double> xseries, QVector<double> yseries, QVector<QString> fseries, QString xname, QString yname,
                      QStringList labels, QStringList colors, int line, int symbol, int size, QString color, int opacity, bool opengl,
                      bool legend, bool datalabels, bool fill, RideMetric::MetricType mtype, QList<GenericAnnotationInfo> annotations)
{

    newSeries << GenericSeriesInfo(name, xseries, yseries, fseries, xname, yname, labels, colors, line, symbol, size, color, opacity, opengl, legend, datalabels, fill, mtype, annotations);
    return true;
}

// helper for python - no aggregateby, no annotations
bool
GenericChart::addCurve(QString name, QVector<double> xseries, QVector<double> yseries, QStringList fseries, QString xname, QString yname,
                      QStringList labels, QStringList colors, int line, int symbol, int size, QString color, int opacity, bool opengl,
                      bool legend, bool datalabels, bool fill)
{
    QVector<QString> flist;
    for(int i=0; i<fseries.count(); i++) flist << fseries.at(i);
    newSeries << GenericSeriesInfo(name, xseries, yseries, flist, xname, yname, labels, colors, line, symbol, size, color, opacity,
                                   opengl, legend, datalabels, fill, RideMetric::Average, QList<GenericAnnotationInfo>());
    return true;
}

// configure axis, after curves added. Vertical ones are all on the left, so to align one to the right does nothing
bool
GenericChart::configureAxis(QString name, bool visible, int align, double min, double max,
                      int type, QString labelcolor, QString color, bool log, QStringList categories)
{
    newAxes << GenericAxisInfo(name, visible, align, min, max, type, labelcolor, color, log, categories);
    return true;
}

// is it drawn as bars, on a chart that has them?
static bool isBar(const GenericSeriesInfo &series) { return series.draw != GC_CHART_LINE && series.draw != GC_CHART_SCATTER && series.draw != GC_CHART_STEPS; }

// If we stack we have a plot for each series, otherwise for each x axis. When comparing, colors
// say whose a series is, so those that do not share a y axis have plots of their own, as do bars
QList<QList<GenericSeriesInfo>>
GenericChart::arrange() const
{
    auto together = [this](const GenericSeriesInfo &a, const GenericSeriesInfo &b) {
        if (b.subject.isEmpty()) return true;
        if (apart(type)) return a.subject == b.subject && (!stack || a.name == b.name);
        return stack || type == GC_CHART_BAR ? a.name == b.name : a.yname == b.yname;
    };
    QList<QList<GenericSeriesInfo>> plots;
    foreach (const GenericSeriesInfo &series, newSeries) {
        int index = -1;
        for(int i=0; (!stack || !series.subject.isEmpty()) && index<0 && i<plots.count(); i++)
            if (plots[i][0].xname == series.xname && together(plots[i][0], series)) index = i;
        if (index < 0) plots << QList<GenericSeriesInfo>{ series };
        else plots[index] << series;
    }
    return plots;
}

// The samples of a series are copied into columns here, and from then on only referred to.
// Those with the same x values, as all those of a ride have, share one column of them
static Dataset::Handle samples(const GenericSeriesInfo &series, bool onlyy, const QStringList &keys, QVector<Column::Handle> &shared)
{
    auto column = [](const QVector<double> &from, qsizetype count) { return Column::make(std::vector<double>(from.constBegin(), from.constBegin() + count)); };
    if (onlyy) return Dataset::make({ column(series.yseries, series.yseries.count()) }, keys, series.fseries);
    const qsizetype count = qMin(series.xseries.count(), series.yseries.count());
    const auto had = [&](const QVector<double> &values) -> Column::Handle {
        for (const Column::Handle &c : shared)
            if (c->count() == count && std::equal(c->values().begin(), c->values().end(), values.constBegin())) return c;
        return Column::Handle();
    };
    Column::Handle x = had(series.xseries);
    // one that is nowhere along x is missing. It takes the place of the one before, so they stay in order
    QVector<double> ys = series.yseries;
    if (!x) {
        QVector<double> xs = series.xseries; // which is only copied if there is one
        for (int i=0; i<count; i++) if (!std::isfinite(xs.at(i))) xs[i] = i ? xs.at(i-1) : 0;
        x = column(xs, count);
        shared << x;
    }
    for (int i=0; i<count; i++) if (!std::isfinite(series.xseries[i])) ys[i] = std::numeric_limits<double>::quiet_NaN();
    std::vector<Column::Handle> columns { x, column(ys, count) };
    if (series.dates.count() >= count && !series.dates.isEmpty()) columns.push_back(column(series.dates, count));
    else if (series.pointcolors.count() == count && count) columns.push_back(column(series.pointcolors, count)); // not when comparing, see describe()
    // and last, when they were. That may be what x is, and is the same for all the series of a ride
    if (series.subject.isEmpty() && count && series.moments.count() == count) {
        Column::Handle when = had(series.moments);
        if (!when) shared << (when = column(series.moments, count));
        columns.push_back(when);
    }
    return Dataset::make(std::move(columns), count && series.texts.count() == count ? series.texts : keys, series.fseries);
}

// Lines over the chart as it is, in the color of its text
void
GenericChart::setOver(const QList<GenericSeriesInfo> &all)
{
    QVector<SeriesSpec> list;
    QVector<Column::Handle> shared;
    for (const GenericSeriesInfo &info : all) {
        if (info.xseries.isEmpty() || info.yseries.isEmpty()) continue;
        SeriesSpec series;
        series.id = series.name = info.name;
        series.xaxis = info.xname;
        series.yaxis = info.yname;
        series.color = GCColor::chartTheme(bgcolor, scale).marker;
        series.steps = info.draw == GC_CHART_STEPS;
        series.data = samples(info, false, QStringList(), shared);
        list << series;
    }
    charts()->setOver(list);
}

// A line through what a series shows, from one end of the chart to the other where it can be
static QVector<QLineF> trendline(const GenericSeriesInfo &series, const QVector<double> &x, const QVector<double> &y, double from, double to)
{
    QVector<QLineF> lines;
    const int n = x.count();
    if (n < (series.trendline == GenericSeriesInfo::Moving ? 6 : series.trendline == GenericSeriesInfo::Quadratic ? 4 : 3)) return lines;

    // from the first, as days are large numbers to have the squares of
    QVector<double> at = x;
    for (double &v : at) v -= x[0];
    QPolygonF points;
    const auto along = [&](double from, double to, std::function<double(double)> of) {
        for (int i=0; i<=100; i++) {
            const double v = from + (to - from) * i / 100;
            points << QPointF(v + x[0], of(v));
        }
    };
    switch (series.trendline) {
    case GenericSeriesInfo::Linear:
    case GenericSeriesInfo::Mean: {
        LTMTrend fit(at.constData(), y.constData(), n);
        const double mean = fit.getYavg();
        along(from - x[0], to - x[0], [&](double v) { return series.trendline == GenericSeriesInfo::Mean ? mean : fit.getYforX(v); });
        break;
    }
    case GenericSeriesInfo::Quadratic: {
        // a + b*x + c*x^2, of x as a part of all there is
        const double all = at.last() > 0 ? at.last() : 1;
        gsl_matrix *in = gsl_matrix_alloc(n, 3), *cov = gsl_matrix_alloc(3, 3);
        gsl_vector *found = gsl_vector_alloc(3);
        for (int i=0; i<n; i++) for (int k=0; k<3; k++) gsl_matrix_set(in, i, k, gsl_pow_int(at[i] / all, k));
        const gsl_vector_const_view out = gsl_vector_const_view_array(y.constData(), n);
        gsl_multifit_linear_workspace *work = gsl_multifit_linear_alloc(n, 3);
        double chisq;
        gsl_multifit_linear(in, &out.vector, found, cov, &chisq, work);
        along(0, at.last(), [&](double v) { return gsl_poly_eval(found->data, 3, v / all); });
        gsl_multifit_linear_free(work);
        gsl_vector_free(found);
        gsl_matrix_free(cov);
        gsl_matrix_free(in);
        break;
    }
    case GenericSeriesInfo::Moving: {
        // Holt-Winters, over ten periods. One with nothing counts as the next that has something
        const double alpha = 2.0 / 11, beta = 0.15;
        double step = 0, s = y[0], b = 0;
        for (int i=1; i<n; i++) if (at[i] > at[i-1] && (step == 0 || at[i] - at[i-1] < step)) step = at[i] - at[i-1];
        if (step <= 0) return lines;
        points << QPointF(x[0], s);
        for (int i=1; i<n; i++) {
            const int periods = qBound(1, qRound((at[i] - at[i-1]) / step), 10000);
            for (int k=1; k<=periods; k++) {
                const double was = s;
                s = alpha * y[i] + (1 - alpha) * (s + b);
                b = beta * (s - was) + (1 - beta) * b;
                points << QPointF(x[i-1] + (x[i] - x[i-1]) * k / periods, s);
            }
        }
        break;
    }
    }
    for (int i=1; i<points.count(); i++) lines << QLineF(points[i-1], points[i]);
    return lines;
}

// The highest and then the lowest of a series, by where they are in it
QVector<int>
GenericChart::extremes(const GenericSeriesInfo &series, const QVector<double> &y)
{
    QMap<double, int> sorted;
    for (int i=0; i<y.count(); i++) {
        if (y[i] == 0) continue;
        const double before = y.value(i-1), after = y.value(i+1); // nothing comes after the last
        if (!series.peaks || (i && ((before < y[i] && after < y[i]) || (before > y[i] && after > y[i])))) sorted.insert(y[i], i);
    }
    const QList<int> all = sorted.values();
    QVector<int> found;
    for (int i=0; i<series.highest && i<all.count(); i++) found << all[all.count() - 1 - i];
    for (int i=0; i<series.lowest && i<all.count(); i++) if (!found.contains(all[i])) found << all[i];
    return found;
}

// A curve through all the points, between those that are missing. It is fitted where a unit is about a pixel, as it is
// made of lines that are as long as they can be without that being seen
static Dataset::Handle smoothed(const GenericSeriesInfo &series)
{
    const int count = qMin(series.xseries.count(), series.yseries.count());
    const auto there = [&](int i) { return std::isfinite(series.xseries[i]) && std::isfinite(series.yseries[i]); };
    QPolygonF points;
    for (int i=0; i<count; i++) if (there(i)) points << QPointF(series.xseries[i], series.yseries[i]);
    const QRectF all = points.boundingRect();
    const double w = all.width() > 0 ? 2000 / all.width() : 1, h = all.height() > 0 ? 2000 / all.height() : 1;
    const QwtSplineCurveFitter fitter;
    std::vector<double> x, y;
    QPolygonF run;
    const auto add = [&]() {
        if (run.isEmpty()) return;
        if (!x.empty()) { // there is a gap
            x.push_back(x.back());
            y.push_back(std::numeric_limits<double>::quiet_NaN());
        }
        for (const QPointF &p : run.count() > 2 ? fitter.fitCurve(run) : run) {
            x.push_back(p.x() / w + all.left());
            y.push_back(p.y() / h + all.top());
        }
        run.clear();
    };
    for (int i=0; i<count; i++) {
        if (there(i)) run << QPointF((series.xseries[i] - all.left()) * w, (series.yseries[i] - all.top()) * h);
        else add();
    }
    add();
    return Dataset::make({ Column::make(std::move(x)), Column::make(std::move(y)) });
}

// what the user wants on top of a series. The ends are those of all that share its x axis
static QVector<MarkerSpec> onTop(const GenericSeriesInfo &series, const QString &id, const QColor &color, bool bar, double from, double to)
{
    QVector<MarkerSpec> list;
    if (!series.trendline && series.highest <= 0 && series.lowest <= 0 && series.outliers <= 0) return list;
    QVector<double> x, y;
    QVector<int> places;
    for (int i=0; i<series.yseries.count() && (bar || i<series.xseries.count()); i++) {
        const double at = bar ? i : series.xseries[i];
        if (!std::isfinite(at) || !std::isfinite(series.yseries[i])) continue;
        x << at;
        y << series.yseries[i];
        places << i;
    }
    MarkerSpec marker;
    marker.series = id;
    marker.id = id + " trend";
    marker.kind = MarkerSpec::Segments;
    marker.color = color.darker(200);
    marker.width = 2;
    marker.segments = trendline(series, x, y, from, to);
    if (!marker.segments.isEmpty()) list << marker;

    const auto mark = [&](const QString &what, const QVector<int> &which, double size, int alpha, bool values) {
        if (which.isEmpty()) return;
        MarkerSpec some;
        some.series = id;
        some.id = id + " " + what;
        some.kind = MarkerSpec::Points;
        some.color = color;
        some.color.setAlpha(alpha);
        some.size = series.symbol > 0 ? size * 2 : size;
        some.values = values;
        for (int i : which) some.samples << places[i];
        list << some;
    };
    if (series.outliers > 0 && x.count() > 10 && series.outliers < x.count()) {
        LTMOutliers ranked(x.data(), y.data(), x.count(), 10);
        QVector<int> which;
        for (int i=0; i<series.outliers; i++) which << ranked.getIndexForRank(i);
        mark("outliers", which, 10, 50, false);
    }
    mark("extremes", GenericChart::extremes(series, y), 6, 200, !series.datalabels);
    return list;
}

// what a program had to say about a series with annotate()
static QVector<MarkerSpec> markers(const GenericSeriesInfo &series, const QString &id, const QColor &plain)
{
    QVector<MarkerSpec> list;
    foreach (const GenericAnnotationInfo &annotation, series.annotations) {
        MarkerSpec marker;
        marker.id = QString("%1 %2").arg(id).arg(list.count());
        marker.series = id;
        switch (annotation.type) {
        case GenericAnnotationInfo::Label:
            marker.kind = MarkerSpec::Note;
            marker.label = annotation.labels.join(" ");
            marker.color = RGBColor(QColor(series.color));
            break;
        case GenericAnnotationInfo::Corner:
            marker.kind = MarkerSpec::Corner;
            marker.label = annotation.labels.join("");
            marker.color = plain; // or that of whose it is
            marker.corner = annotation.corner;
            break;
        case GenericAnnotationInfo::LR:
            marker.kind = MarkerSpec::Trend;
            marker.color = QColor(annotation.color);
            marker.line = annotation.linestyle;
            break;
        case GenericAnnotationInfo::Voronoi:
        {
            if (annotation.vx.count() < 2) return list;
            Voronoi v;
            for(int i=0; i<annotation.vx.count(); i++) v.addSite(QPointF(annotation.vx[i],annotation.vy[i]));
            v.run(QRectF());
            marker.kind = MarkerSpec::Segments;
            marker.color = Qt::lightGray;
            marker.segments = v.lines();
            break;
        }
        case GenericAnnotationInfo::VLine:
        case GenericAnnotationInfo::HLine:
            marker.axis = annotation.type == GenericAnnotationInfo::VLine ? series.xname : series.yname;
            marker.at = annotation.value;
            marker.label = annotation.text;
            marker.color = plain;
            marker.line = annotation.linestyle;
            break;
        case GenericAnnotationInfo::Points:
            marker.kind = MarkerSpec::Points;
            marker.color = RGBColor(QColor(series.color));
            marker.size = 0; // the series has symbols, or none are wanted
            marker.texts = annotation.labels;
            for (int i=0; i<marker.texts.count(); i++) marker.samples << i;
            break;
        default: continue;
        }
        list << marker;
    }
    return list;
}

// parts of an axis that a program shaded. The colours are behind all else, so are faint
static QVector<BandSpec> bands(const GenericSeriesInfo &series)
{
    QVector<BandSpec> list;
    foreach (const GenericAnnotationInfo &note, series.annotations) {
        if (note.type != GenericAnnotationInfo::VBands && note.type != GenericAnnotationInfo::HBands) continue;
        const int count = qMin(note.starts.count(), note.colors.count());
        for (int i=0; i<count; i++) {
            BandSpec band;
            band.axis = note.type == GenericAnnotationInfo::VBands ? series.xname : series.yname;
            band.id = QString("%1 %2").arg(band.axis).arg(i);
            band.from = note.starts[i];
            band.to = i+1 < count ? note.starts[i+1] : std::numeric_limits<double>::infinity();
            if (!std::isfinite(note.colors[i])) continue;
            band.color = QColor(QRgb(note.colors[i]));
            band.color.setAlphaF(0.15);
            band.label = note.labels.value(i);
            list << band;
        }
    }
    return list;
}

// Everything we were told about these series and their axes, as a spec
ChartSpec
GenericChart::describe(const QList<GenericSeriesInfo> &all, QVector<Column::Handle> &shared) const
{
    const bool bars = barred(type);

    ChartSpec spec;
    spec.title = title;
    spec.theme = GCColor::chartTheme(bgcolor, scale);
    spec.scale = scale;
    spec.animate = animate;
    spec.tile = tile;
    spec.chart = number;
    spec.legend = legendpos < 0 || legendpos > 4 ? ChartSpec::Nowhere : static_cast<ChartSpec::Legend>(legendpos);
    spec.bars = type == GC_CHART_STACK ? ChartSpec::Stacked : type == GC_CHART_PERCENT ? ChartSpec::Percent : ChartSpec::Grouped;

    auto find = [&](const QString &name) -> AxisSpec* {
        for (AxisSpec &a : spec.axes) if (a.id == name) return &a;
        return NULL;
    };

    // the names of the series, when several subjects have each of them
    QStringList names;
    foreach (const GenericSeriesInfo &info, all) if (!info.subject.isEmpty() && !names.contains(info.name)) names << info.name;
    const bool compared = !names.isEmpty(), overlaid = compared && !apart(type);
    if (compared && !overlaid) spec.panel = stack ? QString("%1, %2").arg(all[0].who, names[0]) : all[0].who;
    else if (names.count() == 1 && !(tile && spec.legend == ChartSpec::Nowhere)) spec.panel = names[0]; // or the tile says enough

    // the names of its slices have to fit in a tile
    if (tile && type == GC_CHART_PIE && spec.legend == ChartSpec::Nowhere) {
        qsizetype most = 0;
        foreach (const GenericSeriesInfo &info, all) most = qMax(most, info.yseries.count());
        if (compared || most > 5) spec.theme.legend.setPointSizeF(spec.theme.legend.pointSizeF() * 0.6);
        spec.theme.marker = QColor(150,150,150);
    }

    // each has a line, or a symbol in a scatter chart, that no other has. Its own if it can
    QHash<QString, int> looks;
    if (overlaid) {
        const bool scatter = type == GC_CHART_SCATTER;
        QSet<int> used;
        foreach (const QString &name, names) {
            const GenericSeriesInfo &info = *std::find_if(all.begin(), all.end(), [&](const GenericSeriesInfo &i) { return i.name == name; });
            int look = !scatter ? info.line : qBound(0, info.symbol, 5);
            for (int i=1; look > 0 && used.contains(look) && i <= 5; i++) if (!used.contains(i)) look = i; // solid to dash dot dot, or circle to cross
            used << look;
            looks[name] = look;
        }
    }

    QHash<QString, QPair<double, double>> ends; // of each x axis
    foreach (const GenericSeriesInfo &info, all) {
        const bool bar = bars && isBar(info);
        const auto reach = [&](double v) {
            if (!std::isfinite(v)) return;
            const auto found = ends.find(info.xname);
            if (found == ends.end()) ends.insert(info.xname, { v, v });
            else *found = { qMin(found->first, v), qMax(found->second, v) };
        };
        if (bar && !info.yseries.isEmpty()) { reach(-0.5); reach(info.yseries.count() - 0.5); }
        if (!bar) for (double v : info.xseries) reach(v);
    }
    const bool none = std::all_of(all.begin(), all.end(), [](const GenericSeriesInfo &info) { return info.yseries.isEmpty(); });
    foreach (const GenericSeriesInfo &info, all) {

        // standard colors are encoded 1,1,x - where x is the index into the colorset
        const QColor color = RGBColor(QColor(info.color));

        // x axes alternate between bottom and top as we see them, and have the same colour. Each y axis has
        // that of the first series on it
        foreach (const QString &name, QStringList({ info.xname, info.yname })) {
            if (find(name)) continue;
            AxisSpec axis;
            axis.id = name;
            axis.name = name == "x" || name == "y" ? "" : name; // equivalent to being blank
            axis.vertical = name != info.xname;
            if (!axis.vertical) axis.opposite = std::count_if(spec.axes.constBegin(), spec.axes.constEnd(), [](const AxisSpec &a) { return !a.vertical; }) % 2;
            axis.color = axis.labels = axis.vertical && !overlaid ? color : spec.theme.marker;
            axis.zero = true;
            axis.margin = 0;
            spec.axes << axis;
        }
        if (bars) {
            // we are very particular regarding axis
            find(info.xname)->kind = AxisSpec::Category;
            find(info.yname)->kind = AxisSpec::Linear;
        }

        SeriesSpec series;
        series.id = series.name = info.name;
        series.xaxis = info.xname;
        series.yaxis = info.yname;
        series.color = color;
        series.opacity = double(info.opacity) / 100.0; // 0-100% to 0.0-1.0 values
        series.line = static_cast<Qt::PenStyle>(info.line);
        series.symbol = info.symbol <= 0 ? Symbol::None : static_cast<Symbol>(qMin(info.symbol, 5) - 1); // circle to cross
        series.width = int(info.size * scale); // whole pixels
        series.size = info.size * scale;
        series.legend = info.legend && (!info.yseries.isEmpty() || none); // what has nothing is not named, unless all have nothing
        series.base = info.base;
        series.hidden = info.hidden && info.legend; // or there is no way to see it
        series.values = info.datalabels && (info.barlabels || !(bars && isBar(info)));

        QStringList keys;
        const bool bar = bars && isBar(info);
        if (bar) {
            series.type = SeriesSpec::Bar;
            series.shaded = info.shaded;
        } else if (type == GC_CHART_PIE) {
            series.type = SeriesSpec::Pie;
            for (int i=0; i<info.yseries.count(); i++) {
                keys << (i >= info.labels.count() ? QString("%1").arg(i) : info.labels.at(i) == "" ? "(blank)" : info.labels.at(i));
                if (i < info.colors.count()) series.colors << QColor(info.colors.at(i));
            }
        } else if (type == GC_CHART_SCATTER) {
            series.type = SeriesSpec::Scatter;
        } else {
            series.size *= 6; // of the symbols on a line
            if (info.fill && (!info.tinted || !info.pointcolors.isEmpty())) {
                series.type = SeriesSpec::Area;
                series.fill = info.tinted ? 0.5 : 64 / 255.0;
                series.fades = false;
                if (info.draw == GC_CHART_STEPS && !overlaid) series.fill = 0.65; // it may be over bands
                series.width = int(info.size); // has never been scaled
            }
            series.steps = info.draw == GC_CHART_STEPS;
            if (info.draw == GC_CHART_SCATTER) { // only the points
                series.type = SeriesSpec::Line;
                series.line = Qt::NoPen;
                if (series.symbol == Symbol::None) series.symbol = Symbol::Circle;
            }
        }
        if (overlaid) {
            series.id = info.name + "/" + info.subject;
            series.subject = info.subject;
            series.who = info.who;
            if (!info.dates.isEmpty() && !bars) series.dates = 2; // see samples()
            if (type != GC_CHART_SCATTER) { if (info.draw != GC_CHART_SCATTER) series.line = static_cast<Qt::PenStyle>(looks[info.name]); }
            else if (info.symbol > 0) series.symbol = static_cast<Symbol>(looks[info.name] - 1);
        }
        if (bar && compared) keys = info.labels;
        const bool onlyy = bar || type == GC_CHART_PIE;
        series.data = samples(info, onlyy, keys, shared);
        if (onlyy) series.x = series.y = 0;
        else {
            const int count = series.data->column(1)->count();
            if (!compared && info.dates.isEmpty() && count && info.pointcolors.count() == count) series.tint = 2; // or it has that of its subject
            if (info.subject.isEmpty() && count && info.moments.count() == count) series.moment = series.data->columns() - 1;
            // one that says that it is along durations says it for all that are along them with it
            if (std::any_of(all.begin(), all.end(), [&](const GenericSeriesInfo &o) { return o.durations && o.xname == info.xname; })) series.passes = false;
            else if (ChartNames::isDistance(info.xname) || (count && info.moments.count() == count)) series.passes = true;
        }
        series.until = info.until;

        // Two bars may have the same name. Otherwise the last to be added wins
        if (spec.find(series.id)) {
            if (bar) series.id += QString("#%1").arg(spec.series.count());
            else spec.series.removeIf([&](const SeriesSpec &s) { return s.id == series.id; });
        }
        spec.series << series;
        spec.markers << markers(info, series.id, overlaid ? color : spec.theme.marker);
        if (info.smooth && !onlyy && type != GC_CHART_SCATTER && series.line != Qt::NoPen && !series.steps) {
            // what is read and selected is still the samples
            spec.series.last().drawn = smoothed(info);
        }
        if (type != GC_CHART_PIE) spec.markers << onTop(info, series.id, color, bar, ends[info.xname].first, ends[info.xname].second);
        if (spec.bands.isEmpty()) spec.bands = bands(info); // they are the same for all, or can't be told apart
    }

    for (const GenericBand &from : newBands) {
        if (!find(from.yaxis) || !find(from.xaxis)) continue;
        BandSpec band;
        band.id = QString("band %1").arg(spec.bands.count());
        band.axis = from.yaxis;
        band.from = from.from;
        band.to = from.to;
        band.along = from.xaxis;
        band.start = from.start;
        band.stop = from.stop;
        (from.text.isEmpty() ? band.color : band.text) = from.color;
        band.label = from.text;
        spec.bands << band;
    }
    for (const GenericLine &line : newLines) {
        if (!find(line.axis)) continue;
        MarkerSpec marker;
        marker.id = QString("line %1").arg(spec.markers.count());
        marker.axis = line.axis;
        marker.at = line.at;
        marker.label = line.text;
        marker.line = line.style;
        marker.color = spec.theme.marker;
        marker.text = line.color;
        spec.markers << marker;
    }

    // now what was said about the axes, if anything was. The first to be set wins
    for (AxisSpec &axis : spec.axes) {
        const int index = GenericAxisInfo::findAxis(newAxes, axis.id);
        if (index < 0) continue;
        const GenericAxisInfo &info = newAxes[index];

        // -1 if not passed, for all of these
        axis.zero = info.zero;
        axis.dated = info.dated;
        if (info.zero) axis.margin = 0.1; // for what is written over the highest
        if (info.minx != -1 && std::isfinite(info.minx)) axis.from = info.minx;
        if (info.maxx != -1 && std::isfinite(info.maxx)) axis.to = info.maxx;
        if (!axis.vertical && (info.align == 0 || info.align == 2)) axis.opposite = info.align == 2;
        switch (static_cast<int>(info.type)) {
        case GenericAxisInfo::CONTINUOUS: axis.kind = AxisSpec::Linear; break;
        case GenericAxisInfo::DATERANGE: axis.kind = AxisSpec::Date; break;
        case GenericAxisInfo::TIME: axis.kind = AxisSpec::Time; break;
        case GenericAxisInfo::MINUTES: axis.kind = AxisSpec::Minutes; break;
        case GenericAxisInfo::CATEGORY: axis.kind = AxisSpec::Category; break;
        default:
            // infer x-axis type from name, helps a little...
            if (!axis.vertical && !axis.id.compare(QCoreApplication::translate("GenericPlot", "date"), Qt::CaseInsensitive)) axis.kind = AxisSpec::Date;
            if (!axis.vertical && !axis.id.compare(QCoreApplication::translate("GenericPlot", "time"), Qt::CaseInsensitive)) axis.kind = AxisSpec::Time;
            break;
        }
        // bars are along names, and up a number or a time, whatever a script says
        if (bars && !axis.vertical) axis.kind = AxisSpec::Category;
        else if (bars && (spec.bars == ChartSpec::Percent || (axis.kind != AxisSpec::Time && axis.kind != AxisSpec::Minutes))) axis.kind = AxisSpec::Linear;
        axis.weekstart = GlobalContext::context()->firstDayOfWeek - Qt::Monday;
        if (info.labelcolorstring != "") axis.labels = RGBColor(QColor(info.labelcolorstring));
        if (info.axiscolorstring != "") axis.color = RGBColor(QColor(info.axiscolorstring));
        if (!info.title.isEmpty()) {
            axis.name = info.title;
            axis.decimals = 0;
        }
        axis.log = info.log;
        axis.categories = info.categories;
        axis.shown = info.visible;
        if (!axis.shown && !axis.log && ChartNames::isPercent(axis.id)) { // nothing else says so, or how much all of it is
            axis.unit = " %";
            if (!axis.to) axis.to = 100;
        }
    }

    // an axis is often called what it is in
    for (AxisSpec &axis : spec.axes) if (axis.vertical && ((axis.kind == AxisSpec::Linear && ChartNames::isUnits(axis.id.trimmed())) || PaceZones::isPaceUnit(axis.id.trimmed()))) axis.named = axis.id.trimmed();

    // bars without a scale beside them only need their names
    if (bars && std::none_of(spec.axes.constBegin(), spec.axes.constEnd(), [](const AxisSpec &a) { return a.vertical && a.shown; })) {
        spec.theme.labels = spec.theme.legend;
        for (AxisSpec &axis : spec.axes) {
            if (axis.vertical) continue;
            axis.name.clear();
            axis.color = Qt::transparent;
            axis.labels = QColor(100,100,100);
        }
    }
    return spec;
}

void
GenericChart::sampleClicked(int plot, QString series, int sample)
{
    if (plot >= currentPlots.count()) return;
    const SeriesSpec *s = currentPlots[plot].find(series);
    if (!s || sample < 0 || sample >= s->data->column(s->y)->count()) return;

    if (sample >= s->data->origins().count()) { // it is not of one activity
        emit pointClicked(series, sample, s->type == SeriesSpec::Bar ? sample : (*s->data->column(s->x))[sample]);
        return;
    }

    // click thru. We may be told to draw something else before this returns
    RideItem *ride = context->athlete->rideCache->getRide(s->data->origins().at(sample));
    if (ride) context->viewActivity(ride);
}

// Every series is of one activity, in the order it was recorded, and they have an x axis in common. What is compared has
// no moments, and nor has anything in Trends
bool
GenericChart::laned(const QList<ChartSpec> &plots)
{
    bool any = false; // or they are all empty
    for (const ChartSpec &plot : plots) {
        if (plot.series.isEmpty()) return false;
        for (const SeriesSpec &s : plot.series) {
            any |= s.moment >= 0;
            if ((s.moment < 0 && s.data->column(s.y)->count()) || (s.type != SeriesSpec::Line && s.type != SeriesSpec::Area) || s.xaxis != plots[0].series[0].xaxis || !s.data->column(s.x)->ascending()) return false;
        }
    }
    return any;
}

// The same plots for each part of the time, which have the same samples. An x axis has another name in each row, as those
// with the same are taken to show the same part
QList<ChartSpec>
GenericChart::inRows(const QList<ChartSpec> &plots, int &rows) const
{
    double each = rowminutes * 60;
    double low = 1e99, high = -1e99;
    for (const ChartSpec &plot : plots) for (const SeriesSpec &s : plot.series) {
        const Column::Handle &x = s.data->column(s.x);
        if (s.moment < 0) continue; // it has nothing
        if (x != s.data->column(s.moment)) return plots; // by distance
        if (x->count()) { low = qMin(low, x->lowest()); high = qMax(high, x->highest()); }
    }
    // or the part that the axis is of
    const AxisSpec *along = plots[0].axis(plots[0].series[0].xaxis);
    if (along && along->from) low = *along->from;
    if (along && along->to) high = *along->to;
    if (!(high > low)) return plots;
    while ((high - low) / each > 300) each *= 2; // days of it
    const double first = along && along->from ? low : std::floor(low / each) * each;
    rows = qMax(1, int(std::ceil((high - first) / each)));
    if (rows == 1) return plots;

    QList<ChartSpec> all;
    const QString id = plots[0].series[0].xaxis;
    for (int r=0; r<rows; r++) for (const ChartSpec &plot : plots) {
        ChartSpec spec = plot;
        const QString own = id + QString("#%1").arg(r);
        const auto rename = [&](QString &axis) { if (axis == id) axis = own; };
        for (AxisSpec &a : spec.axes) if (a.id == id) {
            a.id = own;
            a.from = first + r * each;
            a.to = first + (r + 1) * each;
            if (r < rows - 1) a.name.clear();
        }
        for (SeriesSpec &s : spec.series) rename(s.xaxis);
        for (BandSpec &b : spec.bands) { rename(b.axis); rename(b.along); }
        for (MarkerSpec &m : spec.markers) rename(m.axis);
        if (r) spec.markers.removeIf([](const MarkerSpec &m) { return m.kind == MarkerSpec::Note; }); // once is enough, see ChartSpec::row
        spec.row = r;
        spec.rowsFrom = low;
        spec.rowsTo = high;
        all << spec;
    }
    return all;
}

// everything has been set, so describe it and draw it
void
GenericChart::finaliseChart()
{
    if (blocked) return;

    blocked = true; // absolutely not reentrant or thread-safe

    setUpdatesEnabled(false); // lets not open our kimono here

    // one plot for each series if stacked, or otherwise for each x axis
    QList<ChartSpec> plots;
    QVector<Column::Handle> shared; // the x values, which series on different plots have in common too
    foreach (const QList<GenericSeriesInfo> &together, arrange()) plots << describe(together, shared);
    int rows = 1;
    const bool lined = laned(plots), lanes = lined && plots.count() > 1 && orientation == Qt::Vertical;
    if (lined && rowminutes > 0 && !tile && (lanes || plots.count() == 1)) plots = inRows(plots, rows);

    if (tile) {
        tile->setCount(plots.count());
        tile->setShape(1, lanes);
        setTileSize(tileSize);
        for (int i=0; i<plots.count(); i++) {
            ChartSpec spec = plots[i];
            spec.title.clear(); // the tile has it already
            tile->scene(i)->setSpec(spec, spec.animate && seen());
        }
        tile->arrange();
        emit tile->changed(ChartScene::Everything);
    } else engine->setSpecs(plots, orientation != Qt::Vertical, rows, lanes);

    // set current and wipe rest
    currentPlots = plots;
    newAxes.clear();
    newLines.clear();
    newBands.clear();
    newSeries.clear();
    setUpdatesEnabled(true);

    // happy to do again now
    blocked = false;
}
