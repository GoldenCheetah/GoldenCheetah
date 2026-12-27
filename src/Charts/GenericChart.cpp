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
#include "RideCache.h"
#include "ChartHost.h"
#include "ChartOptions.h"
#include "ChartWidget.h"
#include "Voronoi.h"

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
    connect(tile, &ChartGroup::clicked, this, [this](ChartScene *scene, QString series, int sample) {
        for (int i=0; i<tile->count(); i++) if (tile->scene(i) == scene) { sampleClicked(i, series, sample); return; }
    });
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

// configure axis, after curves added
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
    Column::Handle x;
    for (const Column::Handle &c : shared)
        if (c->count() == count && std::equal(c->values().begin(), c->values().end(), series.xseries.constBegin())) { x = c; break; }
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
    return Dataset::make(std::move(columns), keys, series.fseries);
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
            int look = !scatter ? info.line : info.symbol <= 0 ? 0 : info.symbol == 2 ? 2 : 1;
            for (int i=1; look > 0 && used.contains(look) && i <= 5; i++) if (!used.contains(i)) look = i; // solid to dash dot dot, or circle to cross
            used << look;
            looks[name] = look;
        }
    }

    foreach (const GenericSeriesInfo &info, all) {

        // standard colors are encoded 1,1,x - where x is the index into the colorset
        const QColor color = RGBColor(QColor(info.color));

        // axes alternate from side to side as we see them. Each y axis has the colour
        // of the first series on it, and all x axes the same one
        foreach (const QString &name, QStringList({ info.xname, info.yname })) {
            if (find(name)) continue;
            AxisSpec axis;
            axis.id = name;
            axis.name = name == "x" || name == "y" ? "" : name; // equivalent to being blank
            axis.vertical = name != info.xname;
            int before = 0;
            for (const AxisSpec &a : spec.axes) if (a.vertical == axis.vertical) before++;
            axis.opposite = before % 2;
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
        series.symbol = info.symbol <= 0 ? Symbol::None : info.symbol == 2 ? Symbol::Square : Symbol::Circle;
        series.width = int(info.size * scale); // whole pixels
        series.size = info.size * scale;
        series.legend = info.legend;
        series.values = info.datalabels && (info.barlabels || !(bars && isBar(info)));

        QStringList keys;
        const bool bar = bars && isBar(info);
        if (bar) {
            series.type = SeriesSpec::Bar;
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
            if (info.fill) {
                series.type = SeriesSpec::Area;
                series.fill = 64 / 255.0;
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
        else if (!compared && info.dates.isEmpty() && series.data->columns() == 3) series.tint = 2; // or it has that of its subject

        // Two bars may have the same name. Otherwise the last to be added wins
        if (spec.find(series.id)) {
            if (bar) series.id += QString("#%1").arg(spec.series.count());
            else spec.series.removeIf([&](const SeriesSpec &s) { return s.id == series.id; });
        }
        spec.series << series;
        spec.markers << markers(info, series.id, overlaid ? color : spec.theme.marker);
        if (spec.bands.isEmpty()) spec.bands = bands(info); // they are the same for all, or can't be told apart
    }

    // now what was said about the axes, if anything was. The first to be set wins
    for (AxisSpec &axis : spec.axes) {
        const int index = GenericAxisInfo::findAxis(newAxes, axis.id);
        if (index < 0) continue;
        const GenericAxisInfo &info = newAxes[index];

        // -1 if not passed, for all of these
        axis.zero = false;
        if (info.minx != -1 && std::isfinite(info.minx)) axis.from = info.minx;
        if (info.maxx != -1 && std::isfinite(info.maxx)) axis.to = info.maxx;
        if (axis.vertical && (info.align == 1 || info.align == 3)) axis.opposite = info.align == 3;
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
    if (!s || sample >= s->data->origins().count()) return;

    // click thru. We may be told to draw something else before this returns
    RideItem *ride = context->athlete->rideCache->getRide(s->data->origins().at(sample));
    if (ride) context->notifyRideSelected(ride);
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

    if (tile) {
        tile->setCount(plots.count());
        setTileSize(tileSize);
        for (int i=0; i<plots.count(); i++) {
            ChartSpec spec = plots[i];
            spec.title.clear(); // the tile has it already
            tile->scene(i)->setSpec(spec, spec.animate && seen());
        }
        emit tile->changed(ChartScene::Everything);
    } else engine->setSpecs(plots, orientation != Qt::Vertical);

    // set current and wipe rest
    currentPlots = plots;
    newAxes.clear();
    newSeries.clear();
    setUpdatesEnabled(true);

    // happy to do again now
    blocked = false;
}
