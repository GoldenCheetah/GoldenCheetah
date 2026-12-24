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

#include "Colors.h"
#include "AbstractView.h"
#include "RideFileCommand.h"
#include "Utils.h"
#include "RideCache.h"
#include "ChartHost.h"
#include "ChartWidget.h"
#include "GenericPlot.h"
#include "Voronoi.h"

#include <algorithm>
#include <limits>
#include <QScrollArea>

using namespace ChartEngine;

//
// The generic chart manages collections of genericplots
// if the stack option is selected we create a plot for
// each data series.
//
// If series do not have a common x-axis we create a
// separate plot, with series that share a common x-axis
// sharing the same plot
//
// The layout is horizontal or vertical in which case the
// generic chart will use vbox or hbox layouts. XXX TODO
//
// Charts have a minimum width and height that needs to be
// honoured too, since multiple series stacked can get
// cramped, so these are placed into a scroll area
//
GenericChart::GenericChart(QWidget *parent, Context *context) : QWidget(parent), context(context), blocked(false), engine(NULL)
{
    // a script may never say
    type = GC_CHART_LINE;
    animate = stack = false;
    legendpos = 2;
    orientation = Qt::Vertical;
    scale = 1;

    // for scrollarea, since we see a little of it.
    QPalette palette;
    palette.setBrush(QPalette::Window, QBrush(GColor(CRIDEPLOTBACKGROUND)));

    // main layout for widget
    QVBoxLayout *main=new QVBoxLayout(this);
    main->setSpacing(0);
    main->setContentsMargins(0,0,0,0);

    // main layout used for charts
    mainLayout = new QVBoxLayout();
    mainLayout->setSpacing(0);
    mainLayout->setContentsMargins(0,0,0,0);
    lrLayout = new QHBoxLayout();
    mainLayout->addLayout(lrLayout);

    // stack for scrolling
    QWidget *stackWidget = new QWidget(this);
    stackWidget->setAutoFillBackground(false);
    stackWidget->setLayout(mainLayout);
    stackWidget->setPalette(palette);

    // put everything inside a scrollarea
    stackFrame = new QScrollArea(this);
#ifdef Q_OS_WIN
    QStyle *cde = QStyleFactory::create(OS_STYLE);
    stackFrame->setStyle(cde);
#endif
    stackFrame->setAutoFillBackground(false);
    stackFrame->setWidgetResizable(true);
    stackFrame->setFrameStyle(QFrame::NoFrame);
    stackFrame->setContentsMargins(0,0,0,0);
    stackFrame->setPalette(palette);
    main->addWidget(stackFrame);
    stackFrame->setWidget(stackWidget);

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

    // set style sheets
#ifndef Q_OS_MACOS
    stackFrame->setStyleSheet(AbstractView::ourStyleSheet());
#endif
    if (engine) engine->setTheme(ChartHost::theme(bgcolor, scale));
    for (int i=0; tile && i<tile->count(); i++) tile->scene(i)->setTheme(ChartHost::theme(bgcolor, scale));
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
    if (tile) tile->share(QRectF(QPointF(0, 0), size), orientation != Qt::Vertical);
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

// can't be drawn on top of each other, so when comparing there is a plot for each subject
static bool apart(int type) { return type == GC_CHART_PIE || type == GC_CHART_STACK || type == GC_CHART_PERCENT; }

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
    if (!x) shared << (x = column(series.xseries, count));
    if (series.dates.count() >= count && !series.dates.isEmpty()) return Dataset::make({ x, column(series.yseries, count), column(series.dates, count) }, keys, series.fseries);
    return Dataset::make({ x, column(series.yseries, count) }, keys, series.fseries);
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

// Everything we were told about these series and their axes, as a spec
ChartSpec
GenericChart::describe(const QList<GenericSeriesInfo> &all) const
{
    const bool bars = type == GC_CHART_BAR || type == GC_CHART_STACK || type == GC_CHART_PERCENT;

    ChartSpec spec;
    spec.title = title;
    spec.theme = ChartHost::theme(bgcolor, scale);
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
    else if (names.count() == 1) spec.panel = names[0];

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

    QVector<Column::Handle> shared;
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
        series.values = info.datalabels && !bars;

        QStringList keys;
        if (bars) {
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
                series.width = int(info.size); // has never been scaled
            }
        }
        if (overlaid) {
            series.id = info.name + "/" + info.subject;
            series.subject = info.subject;
            series.who = info.who;
            if (!info.dates.isEmpty() && !bars) series.dates = 2; // see samples()
            if (type != GC_CHART_SCATTER) series.line = static_cast<Qt::PenStyle>(looks[info.name]);
            else if (info.symbol > 0) series.symbol = static_cast<Symbol>(looks[info.name] - 1);
        }
        if (bars && compared) keys = info.labels;
        const bool onlyy = bars || type == GC_CHART_PIE;
        series.data = samples(info, onlyy, keys, shared);
        if (onlyy) series.x = series.y = 0;

        // Two bars may have the same name. Otherwise the last to be added wins
        if (spec.find(series.id)) {
            if (bars) series.id += QString("#%1").arg(spec.series.count());
            else spec.series.removeIf([&](const SeriesSpec &s) { return s.id == series.id; });
        }
        spec.series << series;
        spec.markers << markers(info, series.id, overlaid ? color : spec.theme.marker);
    }

    // now what was said about the axes, if anything was. The first to be set wins
    for (AxisSpec &axis : spec.axes) {
        const int index = GenericAxisInfo::findAxis(newAxes, axis.id);
        if (index < 0) continue;
        const GenericAxisInfo &info = newAxes[index];

        // -1 if not passed, for all of these
        axis.zero = false;
        if (info.minx != -1) axis.from = info.minx;
        if (info.maxx != -1) axis.to = info.maxx;
        if (axis.vertical && (info.align == 1 || info.align == 3)) axis.opposite = info.align == 3;
        if (!axis.vertical && (info.align == 0 || info.align == 2)) axis.opposite = info.align == 2;
        switch (static_cast<int>(info.type)) {
        case GenericAxisInfo::CONTINUOUS: axis.kind = AxisSpec::Linear; break;
        case GenericAxisInfo::DATERANGE: axis.kind = AxisSpec::Date; break;
        case GenericAxisInfo::TIME: axis.kind = AxisSpec::Time; break;
        case GenericAxisInfo::CATEGORY: axis.kind = AxisSpec::Category; break;
        default:
            // infer x-axis type from name, helps a little...
            if (!axis.vertical && !axis.id.compare(GenericPlot::tr("date"), Qt::CaseInsensitive)) axis.kind = AxisSpec::Date;
            if (!axis.vertical && !axis.id.compare(GenericPlot::tr("time"), Qt::CaseInsensitive)) axis.kind = AxisSpec::Time;
            break;
        }
        if (info.labelcolorstring != "") axis.labels = RGBColor(QColor(info.labelcolorstring));
        if (info.axiscolorstring != "") axis.color = RGBColor(QColor(info.axiscolorstring));
        if (!info.title.isEmpty()) {
            axis.name = info.title;
            axis.decimals = 0;
        }
        axis.log = info.log;
        axis.categories = info.categories;
    }
    return spec;
}

void
GenericChart::sampleClicked(QString series, int sample)
{
    for (int i=0; i<currentPlots.count(); i++)
        if (currentPlots[i].plot == sender()) { sampleClicked(i, series, sample); return; }
}

void
GenericChart::sampleClicked(int plot, QString series, int sample)
{
    if (plot >= currentPlots.count()) return;
    const SeriesSpec *s = currentPlots[plot].spec.find(series);
    if (!s || sample >= s->data->origins().count()) return;

    // click thru. We may be told to draw something else before this returns
    RideItem *ride = context->athlete->rideCache->getRide(s->data->origins().at(sample));
    if (ride) context->notifyRideSelected(ride);
}

// The engine draws them. To compare it with what there was before, a chart with "(old)"
// in its title is drawn by QtCharts. The setting is for other text to look for, and * is every chart
bool
GenericChart::useEngine(const QString &title)
{
    const QString old = appsettings->value(NULL, GC_OLDCHARTS, "(old)").toString();
    return old != "*" && (old.isEmpty() || !title.contains(old));
}

// everything has been set, so describe it and draw it
void
GenericChart::finaliseChart()
{
    if (blocked) return;

    blocked = true; // absolutely not reentrant or thread-safe

    setUpdatesEnabled(false); // lets not open our kimono here

    // one plot for each series if stacked, or otherwise for each x axis
    QList<GenericPlotInfo> newPlots;
    foreach (const QList<GenericSeriesInfo> &together, arrange()) newPlots << GenericPlotInfo(describe(together));

    if (tile) {
        tile->setCount(newPlots.count());
        setTileSize(tileSize);
        for (int i=0; i<newPlots.count(); i++) {
            ChartSpec spec = newPlots[i].spec;
            spec.title.clear(); // the tile has it already
            tile->scene(i)->setSpec(spec, spec.animate && seen());
        }
        emit tile->changed(ChartScene::Everything);

        currentPlots = newPlots;
        newAxes.clear();
        newSeries.clear();
        setUpdatesEnabled(true);
        blocked = false;
        return;
    }

    if (useEngine(title) && (engine || newPlots.count())) {
        if (!engine) {
            engine = new ChartWidget(this);
            layout()->addWidget(engine);
            connect(engine, SIGNAL(clicked(int,QString,int)), this, SLOT(sampleClicked(int,QString,int)));
        }
        foreach (const GenericPlotInfo &info, currentPlots) delete info.plot;
        QList<ChartSpec> specs;
        foreach (const GenericPlotInfo &info, newPlots) specs << info.spec;
        engine->setSpecs(specs, orientation != Qt::Vertical);
        stackFrame->hide();
        engine->show();

        currentPlots = newPlots;
        newAxes.clear();
        newSeries.clear();
        setUpdatesEnabled(true);
        blocked = false;
        return;
    }
    if (engine) {
        // it was renamed, or the setting changed
        currentPlots.clear();
        delete engine;
        engine = NULL;
        stackFrame->show();
    }

    // lets find existing plots or create new ones
    // first we mark all existing plots as deleteme
    for(int i=0; i<currentPlots.count(); i++) currentPlots[i].state = GenericPlotInfo::deleteme;

    // source and target layouts
    QBoxLayout *source, *target;
    if (orientation == Qt::Vertical) {
        source = lrLayout;
        target = mainLayout;
    } else {
        source = mainLayout;
        target = lrLayout;
    }

    // match what we want with what we got
    for(int i=0; i<newPlots.count(); i++) {
        int index = GenericPlotInfo::findPlot(currentPlots, newPlots[i]);

        // don't reuse bar/pie charts, easier to rebuild
        if (type == GC_CHART_PIE || type == GC_CHART_BAR || type == GC_CHART_STACK || type == GC_CHART_PERCENT) index = -1;

        if (index <0) {
            // new one required
            newPlots[i].plot = new GenericPlot(this, context);
            connect(newPlots[i].plot, SIGNAL(clicked(QString,int)), this, SLOT(sampleClicked(QString,int)));

            target->addWidget(newPlots[i].plot);
            target->setStretchFactor(newPlots[i].plot, 10);// make them all the same
        } else {
            newPlots[i].plot = currentPlots[index].plot; // reuse
            newPlots[i].plot->clearAnnotations(); // zap annottions left behind
            currentPlots[index].state = GenericPlotInfo::matched; // don't deleteme !

            // make sure its in the right layout (might remove and add back to the same layout!)
            source->removeWidget(newPlots[i].plot);
            target->addWidget(newPlots[i].plot);
            target->setStretchFactor(newPlots[i].plot, 10);// make them all the same
        }
    }

    // delete all the deleteme plots
    for(int i=0; i<currentPlots.count(); i++) {
        if (currentPlots[i].state == GenericPlotInfo::deleteme) {
            delete currentPlots[i].plot; // will remove from layout too
        }
    }

    // update plot to stop the jarring effect as chart
    // is updated, especially when multiple series in
    // stack mode. I would expect this to make things
    // worse but for some reason, it solves the problem.
    // do not remove !!!
    //
    // **REMOVED 31/08/2021** as it is dangerous to do
    // whilst charts are being destroyed and also
    // led to a problem with events being ignored
    // commented out to fix:
    // https://github.com/GoldenCheetah/GoldenCheetah/issues/4029
    // Could not recreate the original issue with axis
    // being painted/repainted in different locations
    // that this originally "resolved" so seemed save to
    // remove for now.
    //QApplication::processEvents();

    // now draw all the newPlots
    for(int i=0; i<newPlots.count(); i++) {
        newPlots[i].plot->setSpec(newPlots[i].spec);
        newPlots[i].state = GenericPlotInfo::active;
    }

    // set current and wipe rest
    currentPlots=newPlots;

    // and zap the state
    newAxes.clear();
    newSeries.clear();

    // and display
    setUpdatesEnabled(true);

    // happy to do again now
    blocked=false;
}
