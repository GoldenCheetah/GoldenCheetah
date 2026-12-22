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

#include "GenericPlot.h"
#include "GenericChart.h"

#include "Colors.h"
#include "AbstractView.h"
#include "RideFileCommand.h"
#include "RideCache.h"
#include "Utils.h"

#include "ChartSpace.h"
#include "UserChartOverviewItem.h"

#include "GenericAnnotations.h"

#include "gsl/gsl_fit.h"
#include <limits>

using namespace ChartEngine;

// used to format dates/times on axes
QString GenericPlot::gl_dateformat = QString("dd MMM yy");
QString GenericPlot::gl_timeformat = QString("hh:mm:ss");

GenericPlot::GenericPlot(QWidget *parent, Context *context, QGraphicsItem *item) : QWidget(parent), context(context), item(item)
{
    setAutoFillBackground(true);

    // set a minimum height
    setMinimumHeight(gl_minheight *dpiXFactor);

    // intitialise state info
    charttype=0;
    chartview=NULL;
    barseries=NULL;
    stackbarseries=NULL;
    percentbarseries=NULL;

    mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(0);
    mainLayout->setContentsMargins(0,0,0,0);
    leftLayout = new QHBoxLayout();

    // setup the chart
    qchart = new QChart();
    qchart->setBackgroundVisible(false); // draw on canvas
    qchart->legend()->setVisible(false); // no legends --> custom todo
    qchart->setTitle("No title set"); // none wanted
    qchart->setAnimationOptions(QChart::NoAnimation);
    qchart->setFont(QFont());

    // set theme, but for now use a std one TODO: map color scheme to chart theme
    qchart->setTheme(QChart::ChartThemeDark);

    chartview = new QChartView(qchart, this);
    chartview->setRenderHint(QPainter::Antialiasing);

    // watch mouse hover etc on the chartview and scene
    if (item == NULL) {
        chartview->setMouseTracking(true);
        chartview->scene()->installEventFilter(this);
        installEventFilter(this);
    } else {

        // we get events from the chartspace becuase
        // when we are embedded via QGraphicsProxyWidget
        // mouse events go missing.
        item->scene()->installEventFilter(this);
    }

    // add selector
    selector = new GenericSelectTool(this);
    chartview->scene()->addItem(selector);

    // add annotations controller (which attaches to the plot)
    annotationController = new GenericAnnotationController(this);

    // the legend at the top for now
    legend = new GenericLegend(context, this);

    // add all widgets to the view
    mainLayout->addWidget(legend);
    holder=mainLayout;
    mainLayout->addLayout(leftLayout);
    leftLayout->addWidget(chartview);

    // watch for colors changing
    connect(context, SIGNAL(configChanged(qint32)), this, SLOT(configChanged(qint32)));

    // get notifications when values change
    connect(selector, SIGNAL(seriesClicked(QAbstractSeries*,GPointF)), this, SLOT(seriesClicked(QAbstractSeries*,GPointF)));
    connect(selector, SIGNAL(hover(GPointF,QString,QAbstractSeries*)), legend, SLOT(setValue(GPointF,QString)));
    connect(selector, SIGNAL(unhover(QString)), legend, SLOT(unhover(QString)));
    connect(selector, SIGNAL(unhoverx()), legend, SLOT(unhoverx()));
    connect(legend, SIGNAL(clicked(QString,bool)), this, SLOT(setSeriesVisible(QString,bool)));
    connect(qchart, SIGNAL(plotAreaChanged(QRectF)), this, SLOT(plotAreaChanged()));

    // config changed...
    configChanged(0);
}

void
GenericPlot::seriesClicked(QAbstractSeries*series, GPointF point)
{
    if (point.index >= 0) emit clicked(curves.key(series), point.index);
}

// we can intercept events from the QT Chart's chartview or a chartspace
bool GenericPlot::eventFilter(QObject *obj, QEvent *e)
{

    if (item == NULL)  return eventHandler(0, obj, e);

    // space is non null and not busy dragging and resizing etc
    if ((e->type() == QEvent::GraphicsSceneMousePress ||
         e->type() == QEvent::GraphicsSceneMouseRelease ||
         e->type() == QEvent::GraphicsSceneMouseMove) &&

        // the line below is naughty- it assumes we are embedded via a userchartoverview item- if we
        // embed R or Python charts on the overview in the future this line will cause a SEGV- I took the
        // decision that the performance improvement on screen when dragging and moving
        // overview items was worth the filthy code. if you just delete it (or comment it out)
        // the code will still be fine, its just here to optimise out unneccessary event processing.
        static_cast<UserChartOverviewItem*>(static_cast<QGraphicsProxyWidget*>(item)->parent())->chartspace()->state == ChartSpace::NONE &&

        item->sceneBoundingRect().contains(static_cast<QGraphicsSceneMouseEvent*>(e)->scenePos())) {

        // send, as-is, they will have to map co-ordinates
        return eventHandler(1, obj, e);
    }

    return false;
}

// source 0=chart scene, 1= chart space scene
bool
GenericPlot::eventHandler(int source, void *, QEvent *e)
{
    static bool block=false;

    // don't want to get interuppted
    if (block) return false;
    else block=true;

    // where is the cursor?
    QPointF spos;
    if ((e->type() == QEvent::GraphicsSceneMousePress ||
         e->type() == QEvent::GraphicsSceneMouseRelease ||
         e->type() == QEvent::GraphicsSceneMouseMove)) {

        // map to the proxy coordinates
        if (source == 0) { // chartview coordinates already
            spos = static_cast<QGraphicsSceneMouseEvent*>(e)->scenePos();
        } else {

            // map to proxy
            spos = item->mapFromScene(static_cast<QGraphicsSceneMouseEvent*>(e)->scenePos());

            // now add in our relative coordinates wthin the item (our topleft is relative to the proxy topleft)
            spos -= chartview->geometry().topLeft();
        }
    }

    // so we want to trigger a scene update?
    bool updatescene = false;

    //
    // HANDLE EVENTS AND UPDATE STATE
    //
    switch(e->type()) {

    // mouse clicked
    case QEvent::GraphicsSceneMousePress:
    {
        updatescene = selector->clicked(spos);
    }
    break;

    // mouse released
    case QEvent::GraphicsSceneMouseRelease:
    {
        updatescene = selector->released(spos);
    }
    break;

    // mouse move
    case QEvent::GraphicsSceneMouseMove:
    {
        updatescene = selector->moved(spos);
    }
    break;

    case QEvent::GraphicsSceneWheel:
    {
        QGraphicsSceneWheelEvent *w = static_cast<QGraphicsSceneWheelEvent*>(e);
        updatescene = selector->wheel(w->delta());
    }
    break;

    // resize
    case QEvent::Resize:
        break;

    // tooltip, paused for a moment..
    case QEvent::GraphicsSceneHoverEnter:
    case QEvent::GraphicsSceneHelp:
    case QEvent::GraphicsSceneHoverMove:
        break;

    // tooltip, paused for a moment..
    case QEvent::GraphicsSceneHoverLeave:
        break;

    // tooltip, paused for a moment..
    case QEvent::ToolTip:
        break;


    default:
        //fprintf(stderr,"%s: some event %d for obj=%u\n", source ? "widget" : "scene", e->type(), (void*)obj); fflush(stderr);
        break;
    }

    //
    // UPDATE SCENE TO REFLECT STATE
    //
    if (updatescene)   selector->updateScene(); // really only do selection right now.. more to come

    // all done.
    block = false;
    return false;
}

void
GenericPlot::configChanged(qint32)
{
    // tinted palette for headings etc
    QPalette palette;
    palette.setBrush(QPalette::Window, QBrush(bgcolor_));
    palette.setColor(QPalette::WindowText, GColor(CPLOTMARKER));
    palette.setColor(QPalette::Text, GColor(CPLOTMARKER));
    palette.setColor(QPalette::Base, GCColor::alternateColor(bgcolor_));
    setPalette(palette);

    // chart colors
    chartview->setBackgroundBrush(QBrush(bgcolor_));
    qchart->setBackgroundBrush(QBrush(bgcolor_));
    qchart->setBackgroundPen(QPen(GColor(CPLOTMARKER)));
}

void
GenericPlot::setBackgroundColor(QColor bgcolor)
{
    this->bgcolor_ = bgcolor;
    configChanged(0);
}

void
GenericPlot::setSeriesVisible(QString name, bool visible)
{
    // find the curve
    QAbstractSeries *series = curves.value(name, NULL);
    QAbstractSeries *dec = series ? decorations.value(series) : NULL;

    // does it exist and did it change?
    if (series && series->isVisible() != visible) {

        // show/hide along with any decoration
        series->setVisible(visible);
        if (dec) dec->setVisible(visible);

        // tell selector we hid/show a series so it can respond.
        selector->setSeriesVisible(name, visible);
    }
}

// annotations


void
GenericPlot::pieHover(QPieSlice *slice, bool state)
{
    foreach (QString l, havelegend) {
        if (state)  legend->setValue(GPointF(0, l.endsWith(" %") ? round(slice->percentage()*1000)/10 : slice->value(), -1), l);
        else legend->unhover(l);
    }
}

// handle hover on barset
void GenericPlot::barsetHover(bool status, int index, QBarSet *)
{
    QString category;
    if (categories.count() > index) category = categories[index];

    foreach(QBarSet *barset, barsets) {
        if (status)  legend->setValue(GPointF(0, barset->at(index), -1), barset->label(), category);
        else {
            legend->unhover(barset->label());
            legend->unhoverx();
        }
    }
}

struct axisrect {
    bool operator< (axisrect right) const { return rect.x() < right.rect.x(); }
    axisrect(QAbstractAxis *ax, QRectF ar) : rect(ar), axis(ax) {}
    QRectF rect;
    QAbstractAxis *axis;
};

// for sorting rectangles
static bool myqRectLess(const QRectF left, const QRectF right)
{
    return (left.x() < right.x());
}

// resizing, so plot area changed and likely all the scene moved
void
GenericPlot::plotAreaChanged()
{
    // we need to recalculate the axis geometries
    // since the qchart methods do not make any of
    // this public we have to search through the
    // graphic items in the axis areas and associate
    // them with an axis. Fortunately all label items
    // have a common parentItem() and are actually
    // added to the scene as QGraphicsTextItem so we
    // find them safely and group them together.
    //
    // Sadly, there is not direct link between the parentItem
    // and the axisitem but the title text is available
    // so we use that.
    //

    // Step One: Hunt for labels and turn into bounding rectangles
    QList<axisrect> ar; // axis + title rect
    QList <QRectF> lr;  // consolidated label rects

    static Qt::AlignmentFlag sides[2]= { Qt::AlignLeft, Qt::AlignRight };
    for(int i=0; i<2; i++) {

        // create a rectangle that covers the area
        // in the scene where labels will be located
        QRectF zone;
        switch (sides[i]) {
        case Qt::AlignLeft:
                zone =QRectF(QPointF(0, -10),
                      QPointF(qchart->plotArea().x(), qchart->scene()->height()));
            break;
        case Qt::AlignRight:
                zone =QRectF(QPointF(qchart->plotArea().x()+qchart->plotArea().width(), -10),
                             QPointF(qchart->scene()->width(), qchart->scene()->height()));
            break;
        default:
            break;
        }

        // temporarily keep track of label rectangles
        QMap<QGraphicsItem*, QRectF> bounds;
        foreach(QGraphicsItem *item, qchart->scene()->items(zone, Qt::ItemSelectionMode::ContainsItemShape)) {
            if (item->type() != QGraphicsTextItem::Type) continue;

            // for some reason 5.10 or earlier has errant text items we should ignore
            if (static_cast<QGraphicsTextItem*>(item)->toPlainText() == "") continue;

            // is this an axis title?
            QAbstractAxis *found=NULL;
            foreach(QAbstractAxis *axis, qchart->axes()) {
                if (axis->titleText() == static_cast<QGraphicsTextItem*>(item)->toPlainText()) {
                    found=axis;
                    break;
                }
            }

            // update the maps
            if (found) {
                ar.append(axisrect(found, QRectF(item->scenePos().x(), item->scenePos().y(),
                                            item->boundingRect().width(), item->boundingRect().height())));
            } else {
                QRectF bound = bounds.value(item->parentItem(), QRectF());
                QRectF ir = QRectF(item->scenePos().x(), item->scenePos().y(),
                                   item->boundingRect().width(), item->boundingRect().height());
                if (bound == QRectF()) bound=ir;
                else bound = bound.united(ir);
                bounds.insert(item->parentItem(), bound);
            }
        }

        // take united label rects and make a list
        QMapIterator<QGraphicsItem*, QRectF> rr(bounds);
        while(rr.hasNext()) {
            rr.next();
            lr.append(rr.value());
        }
    }

    // Step two: Sort both lists by ascending x values- both will match 1:1 by index
    //           because we're only doing y-axis- label rects and title rects have
    //           same sort order left to right (x-axis) so we can then associate
    //           the label rect at position [i] with the axisrect at position [i]
    std::sort(ar.begin(), ar.end());
    std::sort(lr.begin(), lr.end(), myqRectLess);

    axisRect.clear(); // class member that tracks axis->scene rectangle
    for(int i=0; i< ar.count() && i <lr.count(); i++) {
        axisRect.insert(ar[i].axis, lr[i]);
    }
}

// QtCharts wants a time as a time today and a date as midnight at its start, both in ms
// since 1970, where a spec has seconds and days
static double toPlot(AxisSpec::Kind kind, double value)
{
    switch (kind) {
    case AxisSpec::Time: return QDateTime(QDate::currentDate(), QTime(0,0,0), QTimeZone::LocalTime).addSecs(value).toMSecsSinceEpoch(); // we always use LocalTime due to qt-bug 62285
    case AxisSpec::Date: return QDateTime(QDate(1900,01,01), QTime(0,0,0), QTimeZone::LocalTime).addDays(value).toMSecsSinceEpoch();
    default: return value;
    }
}

// The samples of a series as QtCharts wants them, one at a time. Only dates are copied:
// QDateTime looks up the time zone each time it is used, too slow to do more than once
class PlotSamples
{
    public:
        PlotSamples(const ChartSpec &spec, const SeriesSpec &series) :
            x(series.data->column(series.x)->values()), y(series.data->column(series.y)->values()), midnight(0)
        {
            // times on a y axis have never been converted, so that they are drawn as they always were
            const AxisSpec::Kind kind = spec.axis(series.xaxis)->kind;
            time = kind == AxisSpec::Time;
            if (time) midnight = toPlot(kind, 0);
            if (kind == AxisSpec::Date) {
                const QDateTime earliest(QDate(1900,01,01), QTime(0,0,0), QTimeZone::LocalTime);
                dates.reserve(x.size());
                for (double day : x) dates.push_back(earliest.addDays(day).toMSecsSinceEpoch());
                x = dates;
            }
        }
        PlotSamples(const PlotSamples &) = delete;

        int count() const { return int(x.size()); }
        QPointF at(int i) const { return QPointF(time ? midnight + qint64(x[i]) * 1000 : x[i], y[i]); }

    private:
        std::span<const double> x, y;
        std::vector<double> dates;
        double midnight;
        bool time;
};

static int chartType(const ChartSpec &spec)
{
    switch (spec.series.isEmpty() ? SeriesSpec::Line : spec.series[0].type) {
    case SeriesSpec::Scatter: return GC_CHART_SCATTER;
    case SeriesSpec::Pie: return GC_CHART_PIE;
    case SeriesSpec::Bar: return spec.bars == ChartSpec::Stacked ? GC_CHART_STACK : spec.bars == ChartSpec::Percent ? GC_CHART_PERCENT : GC_CHART_BAR;
    default: return GC_CHART_LINE;
    }
}

void
GenericPlot::setSpec(const ChartSpec &spec)
{
    spec_ = spec;
    setBackgroundColor(spec.theme.background);
    beginChart();
    for (const SeriesSpec &series : spec_.series) addSeries(series);
    for (PlotAxis &axis : axes) fitAxis(axis);
    finaliseChart();
}

void
GenericPlot::beginChart()
{
    clearAnnotations();

    // if we changed the type, all series must go
    const int type = chartType(spec_);
    if (charttype != type) {
        qchart->removeAllSeries();
        curves.clear();
        barseries=NULL;
        stackbarseries=NULL;
        percentbarseries=NULL;
    }

    foreach(Quadtree *tree, quadtrees) delete tree;
    quadtrees.clear();

    axes.clear();
    for (const AxisSpec &a : spec_.axes) axes[a.id].spec = a;

    barsets.clear();
    havelegend.clear();
    scale_ = spec_.scale;

    // reset selections etc
    selector->reset();

    // remember type
    charttype=type;

    // title is allowed to be blank
    qchart->setTitle(spec_.title);

    // would avoid animations as they get very tiresome and are not
    // generally transition animations, so add very little value
    // by default they are disabled anyway
    qchart->setAnimationOptions(spec_.animate ? QChart::SeriesAnimations : QChart::NoAnimation);

    // lets move the legend
    holder->removeWidget(legend);
    const bool beside = spec_.legend == ChartSpec::Left || spec_.legend == ChartSpec::Right;
    const bool before = spec_.legend == ChartSpec::Left || spec_.legend == ChartSpec::Top;
    if (spec_.legend == ChartSpec::Nowhere) legend->hide();
    else {
        legend->setOrientation(beside ? Qt::Vertical : Qt::Horizontal);
        holder = beside ? static_cast<QBoxLayout*>(leftLayout) : mainLayout;
        holder->insertWidget(before ? 0 : -1, legend);
        legend->show();
    }

    // what kind of selector do we use?
    if (charttype==GC_CHART_LINE) selector->setMode(GenericSelectTool::XRANGE);
    else selector->setMode(GenericSelectTool::RECTANGLE);
}

// rendering to qt chart
void
GenericPlot::addSeries(const SeriesSpec &series)
{
    // a curve can have a decoration associated with it
    // on a line chart the decoration is the symbols
    // on a scatter chart the decoration is the line
    const QString name = series.id, dname = QString("d_%1").arg(name);
    const QColor applyColor = series.color;
    const bool line = series.line != Qt::NoPen;

    // if curve already exists, remove it
    if (charttype==GC_CHART_LINE || charttype==GC_CHART_SCATTER || charttype==GC_CHART_PIE) {
        QAbstractSeries *existing = curves.value(name);
        if (existing) {
            qchart->removeSeries(existing);
            delete existing;
            curves.remove(name);

            QAbstractSeries *decor = decorations.value(existing);
            if (decor) {
                qchart->removeSeries(decor);
                delete decor;
                decorations.remove(existing);
            }
        }
    }

    // want a legend?
    if (series.legend) havelegend << name;

    PlotAxis *xaxis = axes.contains(series.xaxis) ? &axes[series.xaxis] : NULL;
    PlotAxis *yaxis = axes.contains(series.yaxis) ? &axes[series.yaxis] : NULL;
    if (!series.data || !xaxis || !yaxis) return;

    // an axis with nothing said about it runs from zero to whatever we see
    auto include = [](PlotAxis *axis, double value) {
        if (!axis->spec.zero) return;
        if (value > axis->max) axis->max = value;
        if (value < axis->min) axis->min = value;
    };

    switch (charttype) {
    default:

    case GC_CHART_LINE:
        {
            const PlotSamples samples(spec_, series);

            // set up the curves
            QLineSeries *add = new QLineSeries();
            add->setName(name);

            // get setup for click thru
            connect(add, SIGNAL(clicked(QPointF)), selector, SLOT(seriesClicked())); // catch series clicks

            // aesthetics
            add->setBrush(Qt::NoBrush);
            QPen pen(applyColor);
            pen.setStyle(series.line);
            pen.setWidth(series.width);
            add->setPen(pen);
            add->setOpacity(series.opacity); // which an area does not show

            // data
            for (int i=0; i<samples.count(); i++) {
                const QPointF p = samples.at(i);
                add->append(p);

                // tell axis about the data
                include(xaxis, p.x());
                include(yaxis, p.y());
            }

            // hardware support?
            chartview->setRenderHint(QPainter::Antialiasing);
            qchart->setDropShadowEnabled(false);

            // no line, we are invisible
            if (!line) add->setVisible(false);
            else {
                if (series.values) {
                    add->setPointLabelsFont(spec_.theme.legend);
                    add->setPointLabelsVisible(true);    // is false by default
                    add->setPointLabelsColor(applyColor);
                    add->setPointLabelsFormat("@yPoint");
                }
            }

            if (series.type == SeriesSpec::Area) {

                // for fill effect we create an area series
                QAreaSeries *area = new QAreaSeries(add);
                area->setName(name);
                area->setPen(pen);

                QColor col(applyColor);
                col.setAlphaF(series.fill);
                QBrush brush(col, Qt::SolidPattern);
                area->setBrush(brush);

                qchart->addSeries(area);
                curves.insert(name,area);
                xaxis->series.append(area);
                yaxis->series.append(area);

            } else {

                // normal line series
                qchart->addSeries(add);
                curves.insert(name,add);
                xaxis->series.append(add);
                yaxis->series.append(add);
            }


            // so do we need to decorate with a symbol?
            if (series.symbol != Symbol::None) {

                // set up the curves
                QScatterSeries *dec = new QScatterSeries();
                dec->setName(dname);

                // data
                for (int i=0; i<samples.count(); i++) dec->append(samples.at(i));

                // if no line, but we still want labels then show
                // for our data points
                if (!line && series.values) {
                    add->setPointLabelsFont(spec_.theme.legend);
                    dec->setPointLabelsVisible(true);    // is false by default
                    dec->setPointLabelsColor(applyColor);
                    dec->setPointLabelsFormat("@yPoint");
                }

                // aesthetics
                if (series.symbol == Symbol::Circle) dec->setMarkerShape(QScatterSeries::MarkerShapeCircle);
                else if (series.symbol == Symbol::Square)  dec->setMarkerShape(QScatterSeries::MarkerShapeRectangle);
                dec->setMarkerSize(series.size);
                dec->setBrush(QBrush(applyColor));
                dec->setPen(Qt::NoPen);
                dec->setOpacity(series.opacity);

                // hardware support?
                chartview->setRenderHint(QPainter::Antialiasing);
                qchart->setDropShadowEnabled(false);

                // chart
                qchart->addSeries(dec);

                // add to list of curves
                decorations.insert(add,dec);
                xaxis->decorations.append(dec);
                yaxis->decorations.append(dec);
            }
        }
        break;

    case GC_CHART_SCATTER:
        {
            const PlotSamples samples(spec_, series);

            // set up the curves
            QScatterSeries *add = new QScatterSeries();
            add->setName(name);

            // handle click thru
            connect(add, SIGNAL(clicked(QPointF)), selector, SLOT(seriesClicked())); // catch series clicks

            // aesthetics
            if (series.symbol == Symbol::None) add->setVisible(false); // no marker !
            else if (series.symbol == Symbol::Circle) add->setMarkerShape(QScatterSeries::MarkerShapeCircle);
            else if (series.symbol == Symbol::Square)  add->setMarkerShape(QScatterSeries::MarkerShapeRectangle);
            add->setMarkerSize(series.size);
            add->setBrush(QBrush(applyColor));
            add->setPen(Qt::NoPen);
            add->setOpacity(series.opacity);

            // data
            GenericCalculator calc; // watching as we add
            for (int i=0; i<samples.count(); i++) {
                const QPointF p = samples.at(i);
                add->append(p);

                // tell axis about the data
                include(xaxis, p.x());
                include(yaxis, p.y());

                // calculate stuff
                calc.addPoint(p);
            }

            if (series.values) {
                add->setPointLabelsFont(spec_.theme.legend);
                add->setPointLabelsVisible(true);    // is false by default
                add->setPointLabelsColor(applyColor);
                add->setPointLabelsFormat("@yPoint");
            }

            // set the quadtree up - now we know the ranges...
            Quadtree *tree = new Quadtree(QPointF(calc.x.min, calc.y.min), QPointF(calc.x.max, calc.y.max));
            for (int i=0; i<samples.count(); i++) {
                const QPointF p = samples.at(i);
                if (p.x() != 0 && p.y() != 0) // 0,0 is common and lets ignore (usually means no data)
                    tree->insert(GPointF(p.x(), p.y(), i));
            }

            if (tree->nodes.count() || tree->root->contents.count()) quadtrees.insert(add, tree);

            // hardware support?
            chartview->setRenderHint(QPainter::Antialiasing);
            qchart->setDropShadowEnabled(false);

            // chart
            qchart->addSeries(add);

            // add to list of curves
            curves.insert(name,add);
            xaxis->series.append(add);
            yaxis->series.append(add);

            if (line) {
                // set up the curves
                QLineSeries *dec = new QLineSeries();
                dec->setName(dname);

                // aesthetics
                dec->setBrush(Qt::NoBrush);
                QPen pen(applyColor);
                pen.setStyle(series.line);
                pen.setWidth(series.width);
                dec->setPen(pen);
                dec->setOpacity(series.opacity);

                // data
                for (int i=0; i<samples.count(); i++) dec->append(samples.at(i));

                // hardware support?
                chartview->setRenderHint(QPainter::Antialiasing);
                qchart->setDropShadowEnabled(false);

                // chart
                qchart->addSeries(dec);

                // add to list of curves
                decorations.insert(add,dec);
                xaxis->decorations.append(dec);
                yaxis->decorations.append(dec);
            }
        }
        break;

    case GC_CHART_BAR:
    case GC_CHART_STACK:
    case GC_CHART_PERCENT:
        {
            // set up the barsets
            QBarSet *add= new QBarSet(series.name);

            // aesthetics
            add->setBrush(QBrush(applyColor));
            if (charttype == GC_CHART_STACK) {
                QPen outline(bgcolor_);
                outline.setWidth(4 * scale_); // space between blocks
                add->setPen(outline);
            } else {
                add->setPen(Qt::NoPen);
            }

            // data and min/max values- works fine for bar chart
            // but for stacked bar we need to get max of sum so
            // we do that in the finaliseChart section
            int i=0;
            for (double value : series.data->column(series.y)->values()) {
                *add << value;

                // don't try and calculate here in a stack chart- we need
                // all the barsets to have been defined first
                if (charttype != GC_CHART_STACK && charttype != GC_CHART_PERCENT) include(yaxis, value);
                include(xaxis, i++);
            }

            // shadows on bar charts
            qchart->setDropShadowEnabled(false);

            // add to list of barsets
            barsets << add;
        }
        break;

    case GC_CHART_PIE:
        {
            // set up the curves
            QPieSeries *add = new QPieSeries();
            havelegend << name + " %";
            connect(add, SIGNAL(hovered(QPieSlice*,bool)), this, SLOT(pieHover(QPieSlice*,bool)));
            add->setPieSize(0.7);
            add->setHoleSize(0.5);

            // setup the slices
            const Column &values = *series.data->column(series.y);
            for(int i=0; i<values.count(); i++) {
                QPieSlice *slice = add->append(series.data->keys().value(i), values[i]);
                slice->setExploded();
                slice->setLabelVisible();
                slice->setLabelBrush(QBrush(spec_.theme.marker));
                slice->setPen(Qt::NoPen);
                slice->setLabelFont(spec_.theme.legend);
                slice->setBrush(series.colors.value(i, Qt::red));
            }

            // shadows on pie
            qchart->setDropShadowEnabled(false);

            // set the pie chart
            qchart->addSeries(add);

            // add to list of curves
            curves.insert(name,add);
        }
        break;

    }
}

// the axes and the legend, once every series is there
void
GenericPlot::finaliseChart()
{
    if (!qchart) return;

    // clear ALL axes
    foreach(QAbstractAxis *axis, qchart->axes(Qt::Vertical)) {
        qchart->removeAxis(axis);
        delete axis;
    }
    foreach(QAbstractAxis *axis, qchart->axes(Qt::Horizontal)) {
        qchart->removeAxis(axis);
        delete axis;
    }

    // clear the legend
    legend->removeAllSeries();

    // basic aesthetics
    qchart->legend()->setMarkerShape(QLegend::MarkerShapeRectangle);
    qchart->setDropShadowEnabled(false);

    // no more than 1 category axis since barsets are all assigned.
    bool donecategory=false;

    // only now can we calculate the max height for a stack chart
    double maxystack=0;
    if (charttype == GC_CHART_STACK && barsets.count()) {

        bool havemore=true;
        for(int index=0; havemore; index++) {
            double maxcalc=0;
            // calculate height of stack from constituent parts
            foreach(QBarSet *bs, barsets) {
                if (bs->count() > index) maxcalc += bs->at(index);
                else {
                    havemore=false;
                    break;
                }
            }
            if (maxcalc > maxystack) maxystack = maxcalc;
        }
    }

    // Create axes - for everyone except pie charts that don't have any
    if (charttype != GC_CHART_PIE) {
        // create desired axis
        for (PlotAxis &axis : axes) {
            const AxisSpec &a = axis.spec;
            const Qt::Alignment side = a.vertical ? (a.opposite ? Qt::AlignRight : Qt::AlignLeft) : (a.opposite ? Qt::AlignTop : Qt::AlignBottom);
            QAbstractAxis *add=NULL;
            switch (a.kind) {
            case AxisSpec::Date:
                {

                    QDateTimeAxis *vaxis = new QDateTimeAxis(qchart);
                    add=vaxis; // gets added later

                    vaxis->setMin(QDateTime::fromMSecsSinceEpoch(axis.min));
                    vaxis->setMax(QDateTime::fromMSecsSinceEpoch(axis.max));

                    // attach to the chart
                    qchart->addAxis(add, side);
                    vaxis->setFormat(GenericPlot::gl_dateformat);
                }
                break;
            case AxisSpec::Time:
                {
                    QDateTimeAxis *vaxis = new QDateTimeAxis(qchart);
                    add=vaxis; // gets added later

                    vaxis->setMin(QDateTime::fromMSecsSinceEpoch(axis.min));
                    vaxis->setMax(QDateTime::fromMSecsSinceEpoch(axis.max));

                    // attach to the chart
                    qchart->addAxis(add, side);
                    vaxis->setFormat(GenericPlot::gl_timeformat);
                }
                break;
            case AxisSpec::Linear:
                {
                    QAbstractAxis *vaxis=NULL;
                    if (a.log) vaxis= new QLogValueAxis(qchart);
                    else vaxis= new QValueAxis(qchart);
                    add=vaxis; // gets added later

                    // we finally get to set the max value for stacked charts
                    // but only of not already passed by user
                    if (charttype == GC_CHART_STACK && axis.max <maxystack) vaxis->setMax(maxystack);
                    else vaxis->setMax(axis.max);
                    vaxis->setMin(axis.min);

                    if (charttype == GC_CHART_PERCENT) {
                        vaxis->setMax(100);
                        vaxis->setMin(0);
                    }

                    // attach to the chart
                    qchart->addAxis(add, side);
                }
                break;
            case AxisSpec::Category:
                {
                    if (!donecategory) {

                        donecategory=true;

                        QBarCategoryAxis *caxis = new QBarCategoryAxis(qchart);
                        add=caxis;

                        // add the bar series
                        if (charttype == GC_CHART_STACK) {

                            if (!stackbarseries) {
                                stackbarseries = new QStackedBarSeries();
                                qchart->addSeries(stackbarseries);

                                // connect hover events
                                connect(stackbarseries, SIGNAL(hovered(bool,int,QBarSet*)), this, SLOT(barsetHover(bool,int,QBarSet*)));

                            } else stackbarseries->clear();

                            // add the new barsets
                            foreach (QBarSet *bs, barsets)
                                stackbarseries->append(bs);

                            // attach before addig barseries
                            qchart->addAxis(add, side);

                            // attach to category axis
                            stackbarseries->attachAxis(caxis);

                        } else if (charttype == GC_CHART_PERCENT) {

                            if (!percentbarseries) {
                                percentbarseries = new QPercentBarSeries();
                                qchart->addSeries(percentbarseries);

                                // connect hover events
                                connect(percentbarseries, SIGNAL(hovered(bool,int,QBarSet*)), this, SLOT(barsetHover(bool,int,QBarSet*)));

                            } else percentbarseries->clear();

                            // add the new barsets
                            foreach (QBarSet *bs, barsets)
                                percentbarseries->append(bs);

                            // attach before addig barseries
                            qchart->addAxis(add, side);

                            // attach to category axis
                            percentbarseries->attachAxis(caxis);

                        } else {

                            // Bar and Pie
                            if (!barseries) {
                                barseries = new QBarSeries();
                                qchart->addSeries(barseries);

                                // connect hover events
                                connect(barseries, SIGNAL(hovered(bool,int,QBarSet*)), this, SLOT(barsetHover(bool,int,QBarSet*)));

                            } else barseries->clear();

                            // add the new barsets
                            foreach (QBarSet *bs, barsets)
                                barseries->append(bs);

                            // attach before addig barseries
                            qchart->addAxis(add, side);

                            // attach to category axis
                            barseries->attachAxis(caxis);
                        }

                        // category labels
                        categories = a.categories;
                        for(int i=categories.count(); i<=axis.max; i++)
                            categories << QString("%1").arg(i+1);
                        // set blank to "(blank)"
                        for(int i=0; i<categories.count(); i++)
                            if (categories.at(i) == "") categories[i]="(blank)";
                        caxis->setCategories(categories);
                    }
                }
                break;
            }

            // at this point the basic settngs have been done and the axis
            // is attached to the chart, so we can go ahead and apply common settings
            if (add) {

                // once we've done the basics, lets do the aesthetics
                add->setTitleFont(spec_.theme.labels);
                add->setLabelsFont(spec_.theme.labels);

                if (a.name != "") add->setTitleText(a.name);
                add->setLinePenColor(a.color);
                if (a.vertical) // we never have y axis lines
                    add->setLineVisible(false);
                add->setLabelsColor(a.labels);
                add->setTitleBrush(QBrush(a.labels));

                // grid lines, just color for now xxx todo: ticks (sigh)
                add->setGridLineColor(spec_.theme.grid);
                if (charttype != GC_CHART_SCATTER && add->orientation()==Qt::Horizontal) // no x grids unless a scatter
                    add->setGridLineVisible(false);

                foreach(QAbstractSeries *series, axis.series)
                    series->attachAxis(add);
                foreach(QAbstractSeries *series, axis.decorations)
                    series->attachAxis(add);
            }
        }
    }

    if (charttype == GC_CHART_SCATTER || charttype == GC_CHART_LINE
        || charttype == GC_CHART_BAR || charttype == GC_CHART_STACK || charttype == GC_CHART_PERCENT) {

        bool havexaxis=false;
        foreach(QAbstractSeries *series, qchart->series()) {
            // manufactured series to show X axis values
            // pick the first X-axis we find and add it
            // using the axis units
            if (havexaxis == false) {

                // look for first series with a horizontal axis (we will use this later)
                foreach(QAbstractAxis *axis, series->attachedAxes()) {
                    if (axis->orientation() == Qt::Horizontal) {
                        if (axis->type()==QAbstractAxis::AxisTypeValue)  legend->addX(static_cast<QValueAxis*>(axis)->titleText(), false, "");
                        else if (axis->type()==QAbstractAxis::AxisTypeLogValue)  legend->addX(static_cast<QLogValueAxis*>(axis)->titleText(), false, "");
                        else if (axis->type()==QAbstractAxis::AxisTypeDateTime)  {
                            QDateTimeAxis *dta = static_cast<QDateTimeAxis*>(axis);
                            legend->addX(dta->titleText(), true, dta->format());
                        }
                        havexaxis=true;
                        break;
                    }
                }
            }

            // add to the legend
            if (havelegend.contains(series->name())) legend->addSeries(series->name(), GenericPlot::seriesColor(series));

        }

    }

    if (charttype== GC_CHART_PIE) {
        foreach(QString name, havelegend)  legend->addSeries(name, GColor(CPLOTMARKER));
        legend->setClickable(false);
    }


    // barseries special case - Bar chart
    if (charttype==GC_CHART_BAR && barseries) {

        // need to attach barseries to the value axes
        foreach(QAbstractAxis *axis, qchart->axes(Qt::Vertical))
            barseries->attachAxis(axis);

        // add first X axis we find
        foreach(QAbstractAxis *axis, qchart->axes(Qt::Horizontal)) {
            legend->addX(static_cast<QCategoryAxis*>(axis)->titleText(), false, "");
            break;
        }

        // and legend
        foreach(QBarSet *set, barsets)
            legend->addSeries(set->label(), set->color());

        legend->setClickable(false);
    }
    // stacked bar uses stackbarseries, but otherwise very similar
    if (charttype==GC_CHART_STACK && stackbarseries) {

        // add first X axis we find
        foreach(QAbstractAxis *axis, qchart->axes(Qt::Horizontal)) {
            legend->addX(static_cast<QCategoryAxis*>(axis)->titleText(), false, "");
            break;
        }

        // need to attach stackbarseries to the value axes
        foreach(QAbstractAxis *axis, qchart->axes(Qt::Vertical))
            stackbarseries->attachAxis(axis);

        // and legend
        foreach(QBarSet *set, barsets)
            legend->addSeries(set->label(), set->color());

        legend->setClickable(false);
    }

    // percent bar uses stackbarseries, but otherwise very similar
    if (charttype==GC_CHART_PERCENT && percentbarseries) {

        // add first X axis we find
        foreach(QAbstractAxis *axis, qchart->axes(Qt::Horizontal)) {
            legend->addX(static_cast<QCategoryAxis*>(axis)->titleText(), false, "");
            break;
        }

        // need to attach stackbarseries to the value axes
        foreach(QAbstractAxis *axis, qchart->axes(Qt::Vertical))
            percentbarseries->attachAxis(axis);

        // and legend
        foreach(QBarSet *set, barsets)
            legend->addSeries(set->label(), set->color());

        legend->setClickable(false);
    }

    // install event filters on thes scene objects for Pie and Bar
    // charts only, since for line/scatter we select and interact via
    // collision detection (and don't want the double number of events).
    if (charttype == GC_CHART_STACK || charttype == GC_CHART_STACK || charttype == GC_CHART_BAR || charttype == GC_CHART_PIE) {

        // largely we just want the hover events coz they're handy
        foreach(QGraphicsItem *item, chartview->scene()->items())
            item->installSceneEventFilter(selector); // XXX create sceneitem to help us here!

    }

    // now finally we can add annotations to the top
    plotMarkers();

    plotAreaChanged(); // make sure get updated before paint
}

// an end of the axis that was not given is the lowest or highest of the series on it
void
GenericPlot::fitAxis(PlotAxis &axis)
{
    const AxisSpec &a = axis.spec;
    if (a.zero) return; // done as the samples were added

    // bars are not among an axis's series, and nor does an area count
    double lowest=0, highest=0;
    bool any=false;
    if (!a.from || !a.to) {
        foreach(QAbstractSeries *series, axis.series) {
            if (series->type() != QAbstractSeries::SeriesTypeScatter && series->type() != QAbstractSeries::SeriesTypeLine) continue;
            QXYSeries *s = static_cast<QXYSeries*>(series);
            for(int i=0; i<s->count(); i++) {
                const double value = a.vertical ? s->at(i).y() : s->at(i).x();
                if (!any || value < lowest) lowest=value;
                if (!any || value > highest) highest=value;
                any=true;
            }
        }
    }
    axis.min = a.from ? toPlot(a.kind, *a.from) : lowest;
    axis.max = a.to ? toPlot(a.kind, *a.to) : highest;
}

QColor
GenericPlot::seriesColor(QAbstractSeries* series)
{
    switch (series->type()) {
    case QAbstractSeries::SeriesTypeScatter: return static_cast<QScatterSeries*>(series)->color(); break;
    case QAbstractSeries::SeriesTypeLine: return static_cast<QLineSeries*>(series)->color(); break;
    case QAbstractSeries::SeriesTypeArea: return static_cast<QAreaSeries*>(series)->color(); break;
    default: return GColor(CPLOTMARKER);
    }
}

void
GenericPlot::plotMarkers()
{
    // text goes with the legend, in the colour of its series
    auto addLabel = [this](const QString &text, const QColor &color) {
        QFontMetrics fm(spec_.theme.legend);
        QLabel *add = new QLabel(this);
        add->setFont(spec_.theme.legend);
        add->setText(text);
        add->setStyleSheet(QString("color: %1").arg(color.name()));
        add->setFixedWidth(fm.boundingRect(text).width() + (25*dpiXFactor));
        add->setAlignment(Qt::AlignCenter);
        legend->addLabel(add);
        labels << add;
    };

    QString skip; // a series that has no more of its markers drawn
    for (const MarkerSpec &marker : spec_.markers) {

        if (skip != "" && marker.series == skip) continue;
        const SeriesSpec *series = spec_.find(marker.series);
        QAbstractSeries *curve = curves.value(marker.series, NULL);

        switch(marker.kind) {

        case MarkerSpec::Note:
            addLabel(marker.label, marker.color);
            break;

        case MarkerSpec::Trend:
        {
            if (!series || curve == NULL || !curve->isVisible()) { skip = marker.series; break; } // big nope

            // what can we see?
            double minx=0, maxx=0, miny=0,maxy=0;
            QAbstractAxis *xaxis=NULL, *yaxis=NULL;
            foreach(QAbstractAxis *axis, curve->attachedAxes()) {
                if (axis->orientation() == Qt::Horizontal) { xaxis = axis; minx = qtchartaxismin(axis); maxx = qtchartaxismax(axis); }
                else { yaxis = axis; miny = qtchartaxismin(axis); maxy = qtchartaxismax(axis); }
            }

            // fit, first to the points as they are on the plot, and then
            // converting from the chart "units", which calc does if it has the axes
            GenericCalculator fit, calc;
            calc.xaxis = xaxis;
            calc.yaxis = yaxis;
            if (series->type != SeriesSpec::Pie) {
                const PlotSamples samples(spec_, *series);
                for (int i=0; i<samples.count(); i++) {
                    const QPointF p = samples.at(i);
                    if (p.x() < minx || p.x() > maxx || p.y() < miny || p.y() > maxy) continue;
                    fit.addPoint(p);
                    calc.addPoint(p);
                }
            }
            fit.finalise();
            calc.finalise();

            // find the x-axis
            GenericLR *lr = new GenericLR(this->annotationController);
            annotationController->addAnnotation(lr);
            lr->setColor(marker.color);
            lr->setStyle(marker.line);
            lr->setParms(fit.m, fit.b); // in chart "units" from first pass
            lr->setText(QString("y= %2x + %1 R2= %3").arg(calc.b, 0, 'f', 3).arg(calc.m, 0, 'f', 3).arg(calc.r2, 0, 'f', 3));
            lr->setCurve(curve);
            annotations << lr;

            // add a label for the stats
            addLabel(lr->text(), series->color);
        }
        break;

        case MarkerSpec::Segments:
        {
            GenericLines *lines = new GenericLines(this->annotationController);
            annotationController->addAnnotation(lines);
            lines->setCurve(curve);
            lines->setLines(marker.segments);
            annotations << lines;
        }
        break;

        case MarkerSpec::Level:
        {
            const AxisSpec *axis = spec_.axis(marker.axis);
            if (!axis) break;

            StraightLine *line = new StraightLine(this->annotationController);
            annotationController->addAnnotation(line);
            line->setCurve(curve);
            line->setValue(toPlot(axis->kind, marker.at));
            line->setText(marker.label);
            line->setOrientation(axis->vertical ? Qt::Horizontal : Qt::Vertical);
            line->setStyle(marker.line);
            annotations << line;
        }
        break;
        }
    }
}

void
GenericPlot::clearAnnotations()
{
    // labels are a form of annotation, but are placed in the
    // legend not drawn on the plot
    foreach(QLabel *label, labels) {
        legend->removeLabel(label);
        delete label;
    }
    labels.clear();

    // annotations are painted onto the chart scene
    // we zap all here
    foreach(GenericAnnotation *annotation, annotations) {
        annotationController->removeAnnotation(annotation);
        delete annotation;
    }
    annotations.clear();
}
