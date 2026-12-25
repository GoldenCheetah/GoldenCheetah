// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_hrpw_h
#define GC_baseline_hrpw_h

// Heart rate v power, as a kind of User Chart: it says and draws what the old chart does, for as long as there
// is one, and what is worked out from the ride itself. Included by baseline.cpp, after scatter.h.

#include "HrPwPlot.h"
#include "HrPwWindow.h"

namespace {

void testHrPw(Context *context, RideItem *ride, Results &results)
{
    const auto open = [&](const QList<QStringList> &saved) {
        std::unique_ptr<GcChartWindow> chart(GcWindowRegistry::newGcWindow(static_cast<GcWinID>(20), context));
        for (const QStringList &p : saved) ChartProperty::write(chart.get(), p[0], p[1], p[2]);
        return chart;
    };
    const auto old = [](const char *shade, const char *join) {
        return QList<QStringList> { { "title", "QString", "Old" }, { "shadeZones", "bool", shade }, { "joinLine", "int", join }, { "fullplot", "int", "0" } };
    };
    const auto is = [](GcChartWindow *chart) {
        const QJsonObject all = QJsonDocument::fromJson(chart->property("settings").toString().toUtf8()).object(), v = all["values"].toObject();
        return QString("%1 by %2 join %3").arg(all["kind"].toString().trimmed()).arg(v["$by"].toDouble(1)).arg(v["$join"].toDouble(0));
    };
    const struct { const char *what; QList<QStringList> saved; QString want; } conversions[] = {
        { "as from the menu", {}, "hrpw by 2 join 0" }, { "as we ship it", old("0", "0"), "hrpw by 1 join 0" }, { "with zones, and joined", old("1", "2"), "hrpw by 2 join 1" } };
    for (const auto &one : conversions) {
        const auto chart = open(one.saved);
        results.check(qPrintable(QString("the old chart, %1").arg(one.what)), chart->type() == GcWindowTypes::UserAnalysis && is(chart.get()) == one.want && (one.saved.isEmpty() || chart->title() == "Old"), is(chart.get()));
        QStringList names;
        for (const ChartProperty &p : ChartProperty::read(chart.get())) names << p.name;
        results.check("is saved as any User Chart", names.contains("settings") && !names.contains("joinLine"), names.join(" "));
    }

    std::unique_ptr<GcChartWindow> holds;
    UserChart *chart = NULL;
    const auto draw = [&](const QList<QStringList> &saved, const QHash<QString, double> &values = {}) {
        holds = open(saved);
        holds->resize(700, 450);
        if (!values.isEmpty()) {
            QJsonObject all = QJsonDocument::fromJson(holds->property("settings").toString().toUtf8()).object(), v = all["values"].toObject();
            for (auto i = values.begin(); i != values.end(); ++i) v[i.key()] = i.value();
            all["values"] = v;
            holds->setProperty("settings", QString::fromUtf8(QJsonDocument(all).toJson()));
        }
        holds->show();
        chart = holds->findChild<UserChart*>();
        chart->setRide(ride);
        settle(50);
    };
    const auto series = [&](int i) { return (chart->*get(UserChartSeries())).value(i); };
    const auto said = [&]() {
        QStringList all;
        for (const GenericAnnotationInfo &a : series(2).annotations) if (a.type == GenericAnnotationInfo::Label) all << a.labels.join(" ").simplified();
        return all.join(" | ");
    };
    const auto lines = [&](GenericAnnotationInfo::AnnotationType type) { for (const GenericAnnotationInfo &a : series(2).annotations) if (a.type == type) return a.value; return -1.0; };

    // the old one draws only with its window
    struct Window : public HrPwWindow { Window(Context *context) : HrPwWindow(context) {} HrPwPlot *plot() { return hrPwPlot; } };
    struct Plot : public HrPwPlot { using HrPwPlot::hrCurves; using HrPwPlot::regCurve; using HrPwPlot::wattsStepCurve; using HrPwPlot::hrStepCurve; };
    Window was(context);
    was.setData(ride);
    HrPwPlot *plot = was.plot();
    const QVector<QwtPlotCurve*> curves = plot->*(&Plot::hrCurves);
    const QwtPlotCurve *reg = plot->*(&Plot::regCurve), *watts = plot->*(&Plot::wattsStepCurve), *beats = plot->*(&Plot::hrStepCurve);

    draw(old("0", "0"));
    chart->grab().save(out.filePath("hrpw-shipped.png"));
    const QStringList text = plot->r_mrk1->label().text().split(QRegularExpression("[*x+ :()\\n]+"), Qt::SkipEmptyParts); // slope, intercept, R, r, delay, ...
    const QString want = QString("%1 x + %2 R %3").arg(text.value(0).toDouble()).arg(text.value(1).toDouble()).arg(text.value(3).toDouble());
    results.check("the best fit is the same", said().startsWith(want), said() + ", and it was " + plot->r_mrk1->label().text().simplified());
    results.check("with the same delay, and power at 150 bpm", said().contains(" " + text.value(4) + " s ") && said().contains(" " + plot->r_mrk1->label().text().section(':', -1).remove('W').trimmed() + " W"), said());
    results.check("the averages are the same", std::abs(lines(GenericAnnotationInfo::VLine) - plot->r_mrk1->xValue()) < 0.05 && std::abs(lines(GenericAnnotationInfo::HLine) - plot->r_mrk2->yValue()) < 0.05,
                  QString("%1 and %2, %3 and %4").arg(lines(GenericAnnotationInfo::VLine)).arg(plot->r_mrk1->xValue()).arg(lines(GenericAnnotationInfo::HLine)).arg(plot->r_mrk2->yValue()));
    {
        const GenericSeriesInfo fit = series(2);
        const double a = reg->sample(0).y(), b = (reg->sample(1).y() - a) / 500;
        double off = fit.xseries.count() == 2 ? 0 : 1e99;
        for (int i=0; i<fit.xseries.count(); i++) off = qMax(off, std::abs(a + b*fit.xseries[i] - fit.yseries[i]));
        results.check("and its line", off < 0.05, QString::number(off));

        // the old one had 36 curves, and went back one more point for each
        const GenericSeriesInfo dots = series(3);
        int seen = 0, wrong = 0, before = 0;
        for (int c=0; c<curves.count(); c++) {
            if (!curves[c]->isVisible()) continue;
            for (size_t i=0; i<curves[c]->dataSize(); i++, seen++) {
                const QPointF p = curves[c]->sample(int(i));
                const int at = before + int(i) - c;
                if (at < 0 || at >= dots.xseries.count() || std::abs(dots.xseries[at]-p.x()) > 1e-6 || std::abs(dots.yseries[at]-p.y()) > 1e-6) wrong++;
            }
            before += int(curves[c]->dataSize());
        }
        results.check("the points are the same", seen > 100 && wrong == 0, QString("%1, %2 wrong, and %3 now").arg(seen).arg(wrong).arg(dots.xseries.count()));
        results.check("in as many colors", QSet<double>(dots.pointcolors.begin(), dots.pointcolors.end()).count() == 36, QString::number(QSet<double>(dots.pointcolors.begin(), dots.pointcolors.end()).count()));
    }
    {
        // pointing at one says what both are, and that is all there is in the legend
        const Engine engine = engines(holds.get()).value(0);
        const ChartEngine::ChartScene &s = *engine.scene();
        QString id;
        int named = 0;
        for (const ChartEngine::SeriesSpec &one : s.spec().series) if (one.legend) { id = one.id; named++; }
        EngineMouse mouse(engine);
        const int at = series(3).xseries.count() / 2;
        mouse.move(s.position(id, at));
        const auto pick = s.picked();
        results.check("the legend has the heart rate and power of a point", named == 1 && series(3).name == "Heart Rate" && pick.series == id && std::abs(s.readout(id).toDouble() - series(3).yseries.value(pick.sample)) < 1,
                      QString("%1 named, %2 for %3").arg(named).arg(s.readout(id)).arg(series(3).yseries.value(pick.sample)));
        settle(50);
        chart->grab().save(out.filePath("hrpw-hover.png"));
    }
    // each bin, at the middle of its step
    const auto height = [](const QVector<double> &along, const QVector<double> &up, double at, double none) {
        for (int i=1; i<along.count(); i++) if (along[i-1] < at && along[i] > at) return up[i];
        return none;
    };
    double off = 0;
    int bins = 0;
    for (size_t i=1; i+1<watts->dataSize(); i++) {
        const QPointF p = watts->sample(int(i));
        off = qMax(off, std::abs(height(series(1).xseries, series(1).yseries, p.x()+5, 50) - p.y()));
        bins += p.y() > 50;
    }
    results.check("the time at each power is the same", bins > 5 && off < 0.5, QString("%1 bins, off by %2").arg(bins).arg(off));
    off = bins = 0;
    for (size_t i=25; i+1<beats->dataSize(); i++) {
        const QPointF p = beats->sample(int(i));
        off = qMax(off, std::abs(height(series(0).yseries, series(0).xseries, p.y()+1, 0) - p.x()));
        bins += p.x() > 0;
    }
    results.check("the time at each heart rate is the same", bins > 5 && off < 0.5, QString("%1 bins, off by %2").arg(bins).arg(off));

    // options
    draw(old("1", "2"));
    chart->grab().save(out.filePath("hrpw-zones.png"));
    const Zones *zones = context->athlete->zones(ride->sport);
    const int range = zones ? zones->whichRange(ride->dateTime.date()) : -1;
    QMap<double, QSet<int>> shades;
    for (int i=0; range >= 0 && i<series(3).xseries.count(); i++) shades[series(3).pointcolors.value(i)] << zones->whichZone(range, series(3).xseries[i]);
    bool one = shades.count() > 1;
    for (const QSet<int> &in : shades) one &= in.count() == 1;
    results.check("by power zone, each has a color", one, QString::number(shades.count()));
    results.check("the points are joined", series(4).xseries == series(3).xseries && series(4).yseries == series(3).yseries && !series(4).xseries.isEmpty());
    draw(old("0", "0"), { { "$delay", 30 }, { "$smooth", 60 }, { "$by", 0 } });
    results.check("or not, with no colors, and a delay of its own", series(4).xseries.isEmpty() && series(3).pointcolors.isEmpty() && said().contains(" 30 s"), said());
    // of the ride itself
    {
        const QVector<RideFilePoint*> &p = ride->ride()->dataPoints();
        QVector<double> x, y;
        for (int i=60; i<p.count(); i++) {
            double w = 0, h = 0;
            for (int j=i-60; j<=i; j++) { w += p[j]->watts; h += p[j]->hr; }
            if (h/61 >= 50 && w/61 < 500) { x << w/61; y << h/61; }
        }
        double most = 0;
        const GenericSeriesInfo dots = series(3);
        // the last ends where the original did, so allow for one
        for (int i=0; i<dots.xseries.count(); i++) most = qMax(most, qMax(std::abs(dots.xseries[i] - x.value(i*10)), std::abs(dots.yseries[i] - y.value(i*10))));
        results.check("smooth by a minute, as from the ride", dots.xseries.count() > 100 && std::abs(dots.xseries.count() - x.count()/10) <= 1 && most < 1e-6, QString("%1 of %2, off by %3").arg(dots.xseries.count()).arg(x.count()/10).arg(most));
    }

    // a ride without heart rate has nothing, and no errors
    QVector<double> kept;
    for (RideFilePoint *p : ride->ride()->dataPoints()) { kept << p->hr; p->hr = 0; }
    draw(old("0", "2"));
    int drawn = 0;
    for (int i=0; i<5; i++) drawn += series(i).xseries.count() + series(i).annotations.count();
    results.check("nothing without heart rate", drawn == 0, QString::number(drawn));
    for (int i=0; i<kept.count(); i++) ride->ride()->dataPoints()[i]->hr = kept[i];
}

} // namespace

#endif
