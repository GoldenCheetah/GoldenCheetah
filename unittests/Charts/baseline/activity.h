// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_activity_h
#define GC_baseline_activity_h

// The chart of the samples of an activity: the table of series it has, its layouts and what is saved. Included by
// baseline.cpp, after linked.h.

#include "ActivityChart.h"
#include "ActivityChartWindow.h"
#include "AllPlot.h"
#include "AllPlotWindow.h"
#include "RangeSlider.h"
#include "ReferenceLineDialog.h"
#include "RideMapWindow.h"
#include "SmallPlot.h"
#include "UserData.h"

#include <QScrollBar>

READER(OldAllPlot, AllPlot *AllPlotWindow::*, &AllPlotWindow::allPlot)
READER(OldCurves, AllPlotObject *AllPlot::*, &AllPlot::standard)
READER(MapBridge, MapWebBridge *RideMapWindow::*, &RideMapWindow::webBridge)
READER(MapPlot, SmallPlot *RideMapWindow::*, &RideMapWindow::smallPlot)
READER(MapBar, QWidget *RideMapWindow::*, &RideMapWindow::bar)
READER(MapSelected, std::optional<ChartEngine::Range> RideMapWindow::*, &RideMapWindow::selected)
READER(MapReady, bool RideMapWindow::*, &RideMapWindow::ready)
READER(MapLit, std::optional<ChartEngine::Range> RideMapWindow::*, &RideMapWindow::lit)

namespace {

// by when or where each was, to 1/100 of a second or a metre
QMap<qint64, double> sampled(const QwtPlotCurve *curve, double by)
{
    QMap<qint64, double> all;
    if (curve && curve->isVisible()) for (size_t i = 0; i < curve->dataSize(); i++) if (const QPointF p = curve->sample(int(i)); std::isfinite(p.y())) all.insert(qRound64(p.x() * by), p.y());
    return all;
}

// one that is between two has how far apart they are added, as it is not known which was the lower
QMap<qint64, double> sampled(const QwtPlotIntervalCurve *curve, double by)
{
    QMap<qint64, double> all;
    if (curve && curve->isVisible()) for (size_t i = 0; i < curve->dataSize(); i++) {
        const QwtIntervalSample s = curve->sample(int(i));
        all.insert(qRound64(s.value * by), 1000 * std::abs(s.interval.maxValue() - s.interval.minValue()) + s.interval.minValue() + s.interval.maxValue());
    }
    return all;
}

QMap<qint64, double> sampled(const ChartEngine::SeriesSpec &s, double by)
{
    QMap<qint64, double> all;
    for (int i = 0; i < s.data->column(s.y)->count(); i++) if (double y = (*s.data->column(s.y))[i]; std::isfinite(y)) {
        if (s.low >= 0) { const double low = (*s.data->column(s.low))[i]; y = 1000 * std::abs(y - low) + y + low; }
        all.insert(qRound64((*s.data->column(s.x))[i] * by), y);
    }
    return all;
}

// What is described, of activities that are made here
void testDescribed(Context *context, RideItem *ride)
{
    using namespace ChartEngine;
    const auto check = [](const QString &what, bool ok, const QString &got = QString()) { results.check(qPrintable(what), ok, got); };
    const auto n = [](double v) { return QString::number(v); };
    const double none = std::nan("");
    const QList<ActivitySeries> &table = ActivitySeries::table();

    // one point each second, unless it is moved
    const auto make = [context](int count, const QList<RideFile::SeriesType> &has, auto change) {
        auto file = std::make_shared<RideFile>();
        file->setRecIntSecs(1); // or it is smoothed
        file->context = context; // which W'bal needs
        for (int i = 0; i < count; i++) {
            RideFilePoint p;
            p.secs = i;
            change(p, i);
            file->appendPoint(p);
        }
        for (RideFile::SeriesType type : has) file->setDataPresent(type, true);
        return file;
    };
    std::vector<std::shared_ptr<RideFile>> files; // which have to outlive what is made of them
    const auto subject = [&](std::shared_ptr<RideFile> file, bool metric = true) {
        files.push_back(file);
        ActivityChart::Subject s;
        s.data = std::make_shared<ActivityData>(file.get(), metric);
        return s;
    };
    const auto named = [](ActivityChart::Subject s, const QString &id, const QColor &color) { s.id = id; s.name = id.toUpper(); s.color = color; return s; };
    const auto options = [](const QSet<QString> &shown) { ActivityChart::Options o; o.shown = shown; o.theme = GCColor::chartTheme(Qt::black, 1); return o; };
    const auto find = [](const ActivityChart::Plots &p, const QString &id) -> const SeriesSpec* { for (const ChartSpec &spec : p.specs) for (const SeriesSpec &s : spec.series) if (s.id == id) return &s; return nullptr; };
    const auto axisOf = [&](const ActivityChart::Plots &p, const QString &id) -> const AxisSpec* { const SeriesSpec *s = find(p, id); if (s) for (const ChartSpec &spec : p.specs) for (const SeriesSpec &one : spec.series) if (one.id == id) return spec.axis(s->yaxis); return nullptr; };
    const auto at = [](const SeriesSpec *s, int i) { return s && i < s->data->column(s->y)->count() ? (*s->data->column(s->y))[i] : std::nan(""); };
    const auto riding = [](RideFilePoint &p, int i) { p.km = i * 0.01; p.kph = 36; p.watts = 200; p.hr = 120 + i % 20; p.alt = 100 + i * 0.1; p.cad = 90; };
    const QList<RideFile::SeriesType> usual = { RideFile::km, RideFile::kph, RideFile::watts, RideFile::hr, RideFile::alt, RideFile::cad };

    // units
    {
        const auto warm = make(100, { RideFile::temp, RideFile::nm, RideFile::headwind, RideFile::kph, RideFile::km }, [&](RideFilePoint &p, int i) { riding(p, i); p.temp = 10; p.nm = 10; p.headwind = 16.09344; });
        const ActivityChart::Options o = options({ "temp", "nm", "headwind", "kph" });
        const auto metric = ActivityChart::describe(table, { subject(warm) }, o);
        ActivityChart::Options miles = o;
        miles.metric = false;
        miles.along = ActivityChart::Distance;
        const auto imperial = ActivityChart::describe(table, { subject(warm, false) }, miles);
        check("temperature is in the unit that is written", closeTo(at(find(metric, "temp"), 5), 10) && std::abs(at(find(imperial, "temp"), 5) - 50) < 1e-4, n(at(find(imperial, "temp"), 5)));
        const AxisSpec *c = axisOf(metric, "nm"), *f = axisOf(imperial, "nm");
        check("and torque is", c && f && c->name.contains("Nm") && !f->name.contains("Nm") && std::abs(at(find(imperial, "nm"), 5) - 7.3756) < 0.001, (c ? c->name : "") + ", " + (f ? f->name : ""));
        check("and what is along it", !imperial.specs.isEmpty() && std::abs(*imperial.specs[0].axes[0].to - 0.99 * 0.621371) < 1e-4, imperial.specs.isEmpty() ? "nothing" : n(imperial.specs[0].axes[0].to.value_or(-1)));
        const auto burn = make(1200, usual, riding), burnt = make(1200, usual, riding);
        ActivityChart::Options distant = options({ "wbal" });
        distant.along = ActivityChart::Distance;
        const auto inKm = ActivityChart::describe(table, { subject(burn) }, distant);
        distant.metric = false;
        const auto inMiles = ActivityChart::describe(table, { subject(burnt, false) }, distant);
        const SeriesSpec *km = find(inKm, "wbal"), *mi = find(inMiles, "wbal");
        check("W'bal is along the same distance as the others", km && mi && km->data->column(0)->count() > 100 && std::abs(km->data->column(0)->highest() * 0.621371 - mi->data->column(0)->highest()) < 0.01, km && mi ? n(km->data->column(0)->highest()) + " and " + n(mi->data->column(0)->highest()) : "none");
        check("there and back again", closeTo(RideFile::unconverted(RideFile::converted(12.5, RideFile::temp, false), RideFile::temp, false), 12.5));
    }

    // with nothing along it
    {
        const auto still = make(100, { RideFile::watts }, [](RideFilePoint &p, int) { p.watts = 100; });
        ActivityChart::Options o = options({ "watts" });
        check("by time it has a plot", ActivityChart::describe(table, { subject(still) }, o).specs.count() == 1);
        o.along = ActivityChart::Distance;
        check("and by distance, of which it has none, it does not", ActivityChart::describe(table, { subject(still) }, o).specs.isEmpty());
        check("nor does one with no samples", ActivityChart::describe(table, { subject(make(0, {}, [](RideFilePoint &, int) {})) }, options({ "watts" })).specs.isEmpty());
        const auto one = ActivityChart::describe(table, { subject(make(1, { RideFile::watts }, [](RideFilePoint &p, int) { p.watts = 100; p.secs = 1; })) }, options({ "watts" }));
        check("one sample is in a plot of its own", one.specs.count() == 1 && find(one, "watts") && at(find(one, "watts"), 0) == 100);
        check("with no series there is still the time it took", ActivityChart::describe(table, { subject(make(100, usual, riding)) }, options({})).specs.value(0).axes.count() == 1);
    }

    // one that is longer than can be drawn, with sections of slope
    {
        const auto weeks = make(4, usual, [&](RideFilePoint &p, int i) { riding(p, i); p.secs = i * 300000.0; });
        ActivityChart::Options o = options({ "altslope", "alt", "watts" });
        o.slopes = ActivityChart::ShortSlopes;
        for (int smoothing : { 1, 30 }) { o.smoothing = smoothing; check(QString("nothing is drawn of more than a week, smoothed over %1 s").arg(smoothing), !find(ActivityChart::describe(table, { subject(weeks) }, o), "watts") || !find(ActivityChart::describe(table, { subject(weeks) }, o), "watts")->data->column(0)->count()); }
    }

    // slopes
    QString slopes;
    for (const ActivitySeries &entry : table) if (entry.style == ActivitySeries::Slopes) slopes = entry.id;
    {
        // 1 km at 4.5%
        const auto hill = make(100, usual, [&](RideFilePoint &p, int i) { riding(p, i); p.alt = 100 + i * 0.45; });
        ActivityChart::Options o = options({ slopes });
        o.along = ActivityChart::Distance;
        o.slopes = ActivityChart::ShortSlopes;
        const auto plain = ActivityChart::describe(table, { subject(hill) }, o);
        const SeriesSpec *s = find(plain, slopes);
        check("a slope of 4.5% is blue", s && s->tint >= 0 && QColor(QRgb((*s->data->column(s->tint))[5])) == QColor(0,0,255));
        check("and nothing is under a section that has not ended", s && s->under.isValid() && !s->under.alpha() && std::isnan((*s->data->column(s->tint))[99]));
        check("its area is down to the end of its axis", s && axisOf(plain, slopes) && s->base == *axisOf(plain, slopes)->from, s ? n(s->base) : "");
        const auto both = ActivityChart::describe(table, { named(subject(hill), "a", Qt::red), named(subject(hill), "b", Qt::blue) }, o);
        const SeriesSpec *a = find(both, slopes + "/a"), *b = find(both, slopes + "/b");
        check("compared, it is a line in the color of each", a && b && a->color == QColor(Qt::red) && b->color == QColor(Qt::blue) && a->tint < 0 && a->type == SeriesSpec::Line);
    }

    // where areas go down to, and what is drawn first
    {
        ActivityChart::Options o = options({ "watts", "kphd", "alt", "hr" });
        o.filled = true;
        const auto both = ActivityChart::describe(table, { subject(make(1000, usual, riding)) }, o);
        const SeriesSpec *alt = find(both, "alt"), *watts = find(both, "watts"), *kphd = find(both, "kphd");
        check("altitude is behind the others", alt && watts && alt->behind && !watts->behind);
        check("in the color of its area", alt && alt->under == GColor(CALTITUDEBRUSH));
        check("and only that goes down to the end of its axis", alt && axisOf(both, "alt") && alt->base == *axisOf(both, "alt")->from && watts && watts->base == 0 && (!kphd || kphd->base == 0));
        o.layout = ActivityChart::Lanes;
        const auto lanes = ActivityChart::describe(table, { subject(make(1000, usual, riding)) }, o);
        check("a lane starts where its data does", axisOf(lanes, "hr") && *axisOf(lanes, "hr")->from == 120 && *axisOf(lanes, "hr")->to > 139, axisOf(lanes, "hr") ? n(axisOf(lanes, "hr")->from.value_or(-1)) : "no lane");
    }

    // compared
    {
        const auto longer = make(1200, usual, riding), shorter = make(300, { RideFile::km, RideFile::watts }, [&](RideFilePoint &p, int i) { riding(p, i); p.hr = 0; });
        UserData user("Twice", "W", "2*POWER", "", Qt::green);
        user.vector = QVector<double>(1200, 7);
        ActivityChart::Subject a = named(subject(shorter), "a", Qt::red), b = named(subject(longer), "b", Qt::blue);
        b.own << ActivityChart::entry(&user, 0);
        ActivityChart::Options o = options({ "watts", "hr", "user 0" });
        o.layout = ActivityChart::Lanes;
        const auto lanes = ActivityChart::describe(table, { a, b }, o);
        check("compared, a sensor that one has not got is left out for it", !find(lanes, "hr/a") && find(lanes, "hr/b"));
        check("and a series of the user that it has nothing for", !find(lanes, "user 0/a") && at(find(lanes, "user 0/b"), 9) == 7);
        o.layout = ActivityChart::Together;
        o.apart = true;
        const auto apart = ActivityChart::describe(table, { a, b }, o);
        check("with a plot for each, all are as long", apart.specs.count() == 2 && apart.specs[0].axes[0].to == apart.specs[1].axes[0].to && *apart.specs[0].axes[0].to == 1199, n(apart.specs.value(0).axes.value(0).to.value_or(-1)));
        check("and say whose they are", apart.specs.value(0).panel == "A" && apart.specs.value(1).panel == "B");
    }

    // rows, by distance: 20 minutes are 6 km
    {
        ActivityChart::Options o = options({ "watts" });
        o.along = ActivityChart::Distance;
        o.rows = 20;
        const auto rows = ActivityChart::describe(table, { subject(make(1301, usual, riding)) }, o);
        check("a row along distance is a whole number", rows.rows == 3, n(rows.rows)); // of 13 km, and 2 would do if they were of 6.67
    }

    // pauses, and the first seconds of what is smoothed
    {
        const auto paused = make(200, usual, [&](RideFilePoint &p, int i) { riding(p, i); p.watts = 100 + i; if (i >= 100) p.secs += 200; });
        ActivityChart::Options o = options({ "watts", "cad" });
        const auto plain = ActivityChart::describe(table, { subject(paused) }, o);
        const SeriesSpec *s = find(plain, "watts");
        const auto gaps = [&](const Column &c) { int k = 0; for (double v : c.values()) k += std::isnan(v); return k; };
        check("no line goes across a pause of more than 3 minutes", s && s->drawn && gaps(*s->drawn->column(1)) == 1 && s->drawn->column(1)->count() == 201 && s->data->column(1)->count() == 200);
        check("but those of what is not power do", find(plain, "cad") && !find(plain, "cad")->drawn);
        o.smoothing = 10;
        const auto smooth = ActivityChart::describe(table, { subject(paused) }, o);
        s = find(smooth, "watts");
        check("nor when it is smoothed", s && std::isnan(at(s, 200)) && std::isfinite(at(s, 99)) && std::isfinite(at(s, 300)));
        check("the first seconds are the mean of what there was so far", s && closeTo(at(s, 0), 100) && closeTo(at(s, 4), 102), n(at(s, 0)) + ", " + n(at(s, 4)));
    }

    // zones of what the user has made, which may have the metric before them
    {
        UserData user("Zoned", "W", "POWER", "Power:150,#00ff00;250,#ff0000", Qt::green);
        check("zones are read after a name", ActivityChart::entry(&user, 0).zones.size() == 2, n(double(ActivityChart::entry(&user, 0).zones.size())));
    }

    // what is marked. Of a run, with a pace
    {
        ActivityChart::Subject s;
        s.ride = ride;
        s.data = std::make_shared<ActivityData>(ride->ride(), true);
        ActivityChart::Options o = options({ "watts", "kph", "wbal" });
        o.intervals = false;
        IntervalItem *interval = ride->intervals().value(0);
        const auto shaded = [&]() { QList<BandSpec> of; for (const BandSpec &b : ActivityChart::describe(table, { s }, o).specs.value(0).bands) if (b.axis == "x") of << b; return of; };
        if (interval) {
            const bool was = interval->selected;
            QList<bool> all;
            for (IntervalItem *i : ride->intervals()) { all << i->selected; i->selected = false; }
            const bool before = shaded().isEmpty();
            interval->selected = true;
            const QList<BandSpec> after = shaded();
            check("an interval that is selected is shaded, with their lines off too", before && after.count() == 1 && after[0].from == interval->start && after[0].to == interval->stop, n(after.count()));
            for (int i = 0; i < all.count(); i++) ride->intervals()[i]->selected = all[i];
            interval->selected = was;
        }
        QStringList notes;
        for (const MarkerSpec &m : ActivityChart::describe(table, { s }, o).specs.value(0).markers) if (m.kind == MarkerSpec::Note) notes << m.label;
        check("W'bal has its Tau and CP", notes.count() == 1 && notes[0].contains("Tau") && notes[0].contains("CP"), notes.join("; "));
        const bool run = ride->isRun;
        ride->isRun = true;
        const auto running = ActivityChart::describe(table, { s }, o);
        ride->isRun = false;
        const auto cycling = ActivityChart::describe(table, { s }, o);
        ride->isRun = run;
        const QString pace = find(running, "kph") && find(running, "kph")->also ? find(running, "kph")->also(12) : QString();
        check("the speed of a run has its pace", pace.contains("5:00") || pace.contains("8:0"), pace);
        check("and that of a ride has not", find(cycling, "kph") && !find(cycling, "kph")->also);
    }
    Q_UNUSED(none);
}

void testActivity(Context *context, RideItem *ride)
{
    using namespace ChartEngine;
    typedef QList<QStringList> Saved;
    results.chart = "activity";
    const auto check = [](const QString &what, bool ok, const QString &got = QString()) { results.check(qPrintable(what), ok, got); };
    context->ride = ride;
    testDescribed(context, ride);

    const auto open = [&](const Saved &saved, bool old = false) {
        if (old) qputenv("GC_ALLPLOT_BEFORE", "1");
        std::unique_ptr<GcChartWindow> window = openSaved(context, 2, saved);
        qunsetenv("GC_ALLPLOT_BEFORE");
        window->resize(900, 600);
        window->show();
        window->setProperty("ride", QVariant::fromValue<RideItem*>(ride));
        settle(80);
        return window;
    };
    const auto group = [](GcChartWindow *window) -> ChartGroup& { return window->findChild<ChartWidget*>()->view()->charts(); };
    const auto n = [](double v) { return QString::number(v); };

    // one that no code knows of
    {
        QList<ActivitySeries> table = ActivitySeries::table();
        table << ActivitySeries { .id = "made up", .type = RideFile::watts, .axis = ActivitySeries::Own, .positive = false,
                                  .read = [](const RideFile *r, int i) { return 2 * r->dataPoints()[i]->watts + 1; }, .name = "Made up", .unit = "x" };
        ActivityChart::Subject s;
        s.ride = ride;
        s.data = std::make_shared<ActivityData>(ride->ride(), true);
        ActivityChart::Options o;
        o.shown = { "watts", "made up" };
        const ActivityChart::Plots plain = ActivityChart::describe(table, { s }, o);
        o.smoothing = 30;
        const ActivityChart::Plots smooth = ActivityChart::describe(table, { s }, o);
        const auto twice = [&](const ActivityChart::Plots &p) {
            if (p.specs.count() != 1 || p.specs[0].series.count() != 2) return false;
            const SeriesSpec &a = p.specs[0].series[0], &b = p.specs[0].series[1];
            const Column &x = *a.data->column(a.y), &y = *b.data->column(b.y);
            for (int i = 0; i < x.count(); i++) if (std::isfinite(x[i]) && !(std::abs(2 * x[i] + 1 - y[i]) < 1e-6)) return false;
            return x.count() > 1000 && b.name == "Made up" && p.specs[0].axis(b.yaxis) && p.specs[0].axis(b.yaxis)->name == "x";
        };
        check("a series that is added to the table is read and described", twice(plain));
        check("and smoothed", twice(smooth) && smooth.specs[0].series[1].data->column(1) != plain.specs[0].series[1].data->column(1));
        o.layout = ActivityChart::Lanes;
        check("and has a lane", ActivityChart::describe(table, { s }, o).specs.count() == 2);
        ActivityChart::Subject other = s;
        s.id = "a"; s.name = "A"; s.color = Qt::red;
        other.id = "b"; other.name = "B"; other.color = Qt::blue;
        const ActivityChart::Plots both = ActivityChart::describe(table, { s, other }, o);
        check("and is compared", both.specs.count() == 2 && both.specs[1].series.count() == 2 && both.specs[1].series[1].who == "B" && both.specs[1].series[1].color == QColor(Qt::blue));
        check("its samples are not copied", plain.specs[0].series[0].data->column(0) == plain.specs[0].series[1].data->column(0));
    }

    // What the old one has. The sensors that the activity has not got are filled in, as it is not saved
    int filled = 0;
    for (const ActivitySeries &entry : ActivitySeries::table()) {
        if (entry.type == RideFile::none || ride->ride()->isDataPresent(entry.type)) continue;
        if (!QSet<int> { RideFile::tcore, RideFile::smo2, RideFile::thb, RideFile::temp, RideFile::headwind, RideFile::slope, RideFile::nm, RideFile::rvert, RideFile::rcad, RideFile::rcontact, RideFile::gear,
                         RideFile::lrbalance, RideFile::lte, RideFile::rte, RideFile::lps, RideFile::rps, RideFile::lpco, RideFile::rpco, RideFile::lppb, RideFile::rppb, RideFile::lppe, RideFile::rppe,
                         RideFile::lpppb, RideFile::rpppb, RideFile::lpppe, RideFile::rpppe }.contains(entry.type)) continue; // the others are worked out
        filled++;
        for (int i = 0; i < ride->ride()->dataPoints().count(); i++) ride->ride()->setPointValue(i, entry.type, 40 + filled + 10 * std::sin(i / 50.0 + filled));
        ride->ride()->setDataPresent(entry.type, true);
    }
    ride->ride()->recalculateDerivedSeries(true);
    Saved every = { { "showPower", "int", "0" } };
    QSet<QString> named;
    for (const ActivitySeries &entry : ActivitySeries::table()) if (!entry.setting.isEmpty() && entry.setting != "showPower" && entry.setting != "showAltSlope" && !named.contains(entry.setting)) { named << entry.setting; every << Saved { { entry.setting, "int", "2" } }; }
    const std::pair<const char*, QwtPlotCurve *AllPlotObject::*> curves[] = {
        { "watts", &AllPlotObject::wattsCurve }, { "wbal", &AllPlotObject::wCurve }, { "matches", &AllPlotObject::mCurve }, { "wattsd", &AllPlotObject::wattsDCurve },
        { "hr", &AllPlotObject::hrCurve }, { "tcore", &AllPlotObject::tcoreCurve }, { "hrd", &AllPlotObject::hrDCurve }, { "smo2", &AllPlotObject::smo2Curve }, { "thb", &AllPlotObject::thbCurve },
        { "o2hb", &AllPlotObject::o2hbCurve }, { "hhb", &AllPlotObject::hhbCurve }, { "kph", &AllPlotObject::speedCurve }, { "kphd", &AllPlotObject::accelCurve }, { "cad", &AllPlotObject::cadCurve },
        { "cadd", &AllPlotObject::cadDCurve }, { "nm", &AllPlotObject::torqueCurve }, { "nmd", &AllPlotObject::nmDCurve }, { "alt", &AllPlotObject::altCurve }, { "slope", &AllPlotObject::slopeCurve },
        { "temp", &AllPlotObject::tempCurve }, { "np", &AllPlotObject::npCurve }, { "rvert", &AllPlotObject::rvCurve }, { "rcad", &AllPlotObject::rcadCurve }, { "rcontact", &AllPlotObject::rgctCurve },
        { "gear", &AllPlotObject::gearCurve }, { "atiss", &AllPlotObject::atissCurve }, { "antiss", &AllPlotObject::antissCurve }, { "xp", &AllPlotObject::xpCurve }, { "apower", &AllPlotObject::apCurve },
        { "balanceleft", &AllPlotObject::balanceLCurve }, { "balanceright", &AllPlotObject::balanceRCurve }, { "lte", &AllPlotObject::lteCurve }, { "rte", &AllPlotObject::rteCurve },
        { "lps", &AllPlotObject::lpsCurve }, { "rps", &AllPlotObject::rpsCurve }, { "lpco", &AllPlotObject::lpcoCurve }, { "rpco", &AllPlotObject::rpcoCurve } };
    const std::pair<const char*, QwtPlotIntervalCurve *AllPlotObject::*> between[] = { { "headwind", &AllPlotObject::windCurve }, { "lppb", &AllPlotObject::lppCurve }, { "rppb", &AllPlotObject::rppCurve },
        { "lpppb", &AllPlotObject::lpppCurve }, { "rpppb", &AllPlotObject::rpppCurve } };
    for (const char *distance : { "0", "1" }) for (const char *smoothing : { "1", "10", "30" }) {
        const Saved saved = every + Saved { { "byDistance", "int", distance }, { "smoothing", "int", smoothing } };
        const auto was = open(saved, true), is = open(saved);
        const AllPlotObject *old = qobject_cast<AllPlotWindow*>(was.get())->*get(OldAllPlot())->*get(OldCurves());
        const bool distant = *distance == '1';
        int compared = 0;
        QStringList wrong;
        const auto same = [&](const QString &id, const QMap<qint64, double> &a) {
            QMap<qint64, double> b;
            for (int i = 0; i < group(is.get()).count(); i++) for (const SeriesSpec &s : group(is.get()).scene(i)->spec().series) if (s.id == id) b = sampled(s, distant ? 1000 : 100);
            if (a.count() < 2 && b.count() < 2) return;
            compared++;
            const double unit = id == "wbal" || id == "matches" ? 0.001 : 1; // which were in J
            int differ = 0, missing = 0;
            double most = 0;
            for (auto i = a.constBegin(); i != a.constEnd(); ++i) {
                if (!b.contains(i.key())) { if (i.value()) missing++; continue; } // a pause was at 0, and has no line now
                const double by = std::abs(b.value(i.key()) - i.value() * unit);
                if (by > 1e-6 * qMax(1.0, std::abs(i.value() * unit))) { differ++; most = qMax(most, by); }
            }
            if (differ || missing || b.count() > a.count() + 1 || b.count() < a.count() / 2) wrong << QString("%1: %2 differ by up to %3, %4 are missing, of %5 and %6").arg(id).arg(differ).arg(most).arg(missing).arg(a.count()).arg(b.count());
        };
        for (const auto &curve : curves) same(curve.first, sampled(old->*curve.second, distant ? 1000 : 6000));
        for (const auto &curve : between) if (*smoothing != '1' || smoothing[1] || qstrcmp(curve.first, "lppb")) same( // the left went to the end of the right one when it was not smoothed
            curve.first, sampled(old->*curve.second, distant ? 1000 : 6000));
        check(QString("the curves are what they were, by %1 and smoothed over %2 s").arg(distant ? "distance" : "time", smoothing), compared >= 36 && wrong.isEmpty(), QString("%1 compared. ").arg(compared) + wrong.join("; "));
    }

    // what is saved
    {
        const auto was = open({}, true), is = open({});
        QStringList differ;
        const QStringList gone = { "showIntervalNavigator", "hovering", "showHelp", "widthFactor" }; // and a width that is that of the page
        for (int i = 0; i < was->metaObject()->propertyCount(); i++) {
            const QMetaProperty p = was->metaObject()->property(i);
            if (!p.isUser() || gone.contains(p.name())) continue;
            if (is->metaObject()->indexOfProperty(p.name()) < 0 || is->property(p.name()) != p.read(was.get())) differ << QString("%1 %2 not %3").arg(p.name(), is->property(p.name()).toString(), p.read(was.get()).toString());
        }
        check("a new one has the settings that it always had", differ.isEmpty(), differ.join(", "));
        const QString user = "<userdata name=\"Twice\" units=\"W\" color=\"#ff0000\" zstring=\"\">2*POWER</userdata>";
        const auto with = open({ { "userData", "QString", user }, { "stackWidth", "int", "30" }, { "showHr", "int", "0" } });
        const auto again = open({ { "userData", "QString", with->property("userData").toString() } });
        check("what the user has made is read and saved", !again->property("userData").toString().isEmpty() && again->property("userData") == with->property("userData") && with->property("stackWidth").toInt() == 30, with->property("userData").toString());
        QStringList ids;
        for (const SeriesSpec &s : group(with.get()).scene()->spec().series) ids << s.id;
        check("and is shown, without what is turned off", ids.contains("user 0") && !ids.contains("hr") && ids.contains("watts"), ids.join(", "));
    }

    // layouts
    {
        const auto rows = open({ { "stacked", "bool", "1" }, { "stackWidth", "int", "15" } }), lanes = open({ { "stacked", "bool", "1" }, { "byseries", "bool", "1" } }),
                   distant = open({ { "stacked", "bool", "1" }, { "stackWidth", "int", "15" }, { "byDistance", "int", "1" } });
        check("stacks are rows", group(rows.get()).rows() > 1 && !group(rows.get()).lanes(), n(group(rows.get()).rows()));
        check("along distance too", group(distant.get()).rows() > 1, n(group(distant.get()).rows()));
        check("and by series they are lanes", group(lanes.get()).lanes() && group(lanes.get()).count() > 2, n(group(lanes.get()).count()));
    }

    // lines from the axes
    {
        const auto window = open({});
        ChartGroup &g = group(window.get());
        const ChartScene *s = g.scene();
        const int had = ride->ride()->referencePoints().count();
        const bool dirty = ride->isDirty();
        const auto drag = [&](const QString &axis, QPointF to, auto answer) {
            const QPointF from = s->axisRect(axis).center();
            bool asked = false;
            QTimer::singleShot(100, window.get(), [&]() { if (QWidget *dialog = QApplication::activeModalWidget()) { asked = true; answer(dialog); } });
            const bool pressed = g.press(from);
            g.move((from + to) / 2);
            g.move(to);
            g.release(to);
            settle(150);
            return pressed && asked;
        };
        const auto add = [](QWidget *dialog) { for (QPushButton *b : dialog->findChildren<QPushButton*>()) if (b->text().trimmed() == "+") { b->click(); return; } };
        const auto count = [&]() { int k = 0; for (const MarkerSpec &m : s->spec().markers) k += m.id.startsWith("line"); return k; };
        const int marks = count();
        const QPointF to = s->plot().center();
        QString power;
        for (const SeriesSpec &one : s->spec().series) if (one.id == "watts") power = one.yaxis;
        g.scene()->setFront("watts");
        const double want = s->xAt(to);
        const bool first = drag("x", to, add);
        const RideFilePoint *p = ride->ride()->referencePoints().count() == had + 1 ? ride->ride()->referencePoints().last() : nullptr;
        check("a line from the time axis is where the rider was exhausted", first && p && std::abs(p->secs - want) <= 1, p ? n(p->secs) + " not " + n(want) : QString("asked %1").arg(first));
        check("and it is drawn", count() == marks + 1, n(count() - marks));
        const bool second = drag(power, to, add);
        p = ride->ride()->referencePoints().count() == had + 2 ? ride->ride()->referencePoints().last() : nullptr;
        check("and one from the power axis is a reference", second && p && p->watts > 0 && p->secs == 0, p ? n(p->watts) : QString("asked %1").arg(second));
        const bool third = drag(power, to, [](QWidget *dialog) { dialog->close(); });
        check("one that is not kept is not there", third && ride->ride()->referencePoints().count() == had + 2 && count() == marks + 2, n(count() - marks));
        const bool fourth = drag(power, s->axisRect(power).center() + QPointF(0, 20), add);
        check("nor is one that is let go of on the axis", !fourth && ride->ride()->referencePoints().count() == had + 2);
        while (ride->ride()->referencePoints().count() > had) ride->ride()->removeReference(ride->ride()->referencePoints().count() - 1);
        ride->setDirty(dirty);
    }

    // the part that is shown
    if (!ride->intervals().isEmpty()) {
        const auto window = open({});
        IntervalItem *interval = ride->intervals().last();
        for (IntervalItem *one : ride->intervals()) if (one->stop - one->start < interval->stop - interval->start) interval = one;
        const Range all = group(window.get()).scene()->range("x");
        context->notifyIntervalZoom(interval);
        settle(300);
        const Range in = group(window.get()).scene()->range("x");
        context->notifyZoomOut();
        settle(300);
        const Range out = group(window.get()).scene()->range("x");
        check("it zooms in to an interval", std::abs(in.from - interval->start) <= 1 && std::abs(in.to - interval->stop) <= 1, n(in.from) + " to " + n(in.to));
        check("and out again", std::abs(out.from - all.from) < 1 && std::abs(out.to - all.to) < 1, n(out.from) + " to " + n(out.to));
    }

    // zoomed in, when something else is changed, and for another activity that is as long
    {
        const auto window = open({});
        RangeSlider *slider = window->findChild<RangeSlider*>();
        const auto range = [&]() { return group(window.get()).scene()->range("x"); };
        const Range all = range();
        slider->setSpan(slider->maximum() / 4, slider->maximum() / 2);
        settle(300);
        const Range part = range();
        window->setProperty("showGrid", false);
        settle(300);
        check("it stays zoomed in when a setting changes", part.span() < all.span() / 2 && std::abs(range().from - part.from) < 1 && std::abs(range().to - part.to) < 1, n(range().from) + " to " + n(range().to));
        const QString file = ride->fileName;
        ride->fileName = "another.json";
        emit window->host()->changed(ChartHost::Ride);
        settle(300);
        check("but not for another activity", std::abs(range().span() - all.span()) < 1, n(range().from) + " to " + n(range().to));
        ride->fileName = file;

        const ChartWidget *low = nullptr;
        for (const ChartWidget *one : window->findChildren<ChartWidget*>()) if (one->height() <= 100 * dpiYFactor + 1) low = one;
        check("the plot of all of it has all of its height in view", low && low->view()->height() <= low->viewport()->height() && low->view()->charts().scene()->plot().bottom() <= low->viewport()->height(), low ? n(low->view()->height()) : "none");
        const Range whole = low ? low->view()->charts().scene()->range("x") : Range();
        if (low) {
            ChartGroup &g = low->view()->charts();
            const QRectF p = g.scene()->plot();
            g.press(QPointF(p.left() + 20, p.center().y()));
            g.move(QPointF(p.right() - 20, p.center().y()));
            g.release(QPointF(p.right() - 20, p.center().y()));
            check("and nothing in it is selected, as its slider does that", !g.scene()->selecting() && g.scene()->range("x").from == whole.from);
        }
    }

    // what other charts are told of, and tell
    const auto drag = [&](GcChartWindow *window, double from, double to) {
        ChartGroup &g = group(window);
        const QRectF p = g.scene()->plot();
        const auto y = p.center().y();
        g.press(QPointF(p.left() + p.width() * from, y));
        g.move(QPointF(p.left() + p.width() * to, y));
        g.release(QPointF(p.left() + p.width() * to, y));
        settle(20);
    };
    {
        const auto one = open({}), other = open({});
        drag(one.get(), 0.2, 0.4);
        const bool was = other->host()->linked(other.get()).stretch.has_value();
        one->setProperty("showGrid", false);
        settle(300);
        check("what is drawn again has nothing selected, here or on others", was && !group(one.get()).scene()->selecting() && !other->host()->linked(other.get()).stretch);

        // the shortest interval at the pointer
        QList<bool> selected;
        for (IntervalItem *i : ride->intervals()) { selected << i->selected; i->selected = false; }
        const RideFile *file = ride->ride();
        IntervalItem *shortest = nullptr;
        for (IntervalItem *i : ride->intervals()) if (i->type != RideFileInterval::ALL && i->type != RideFileInterval::PEAKPOWER && i->stop - i->start > 10
            && i->stop - i->start < file->dataPoints().last()->secs - file->dataPoints().first()->secs && (!shortest || i->stop - i->start < shortest->stop - shortest->start)) shortest = i;
        if (shortest) {
            ChartGroup &g = group(one.get());
            const ChartScene *s = g.scene();
            const Range x = s->range("x");
            g.move(QPointF(s->plot().left() + s->plot().width() * ((shortest->start + shortest->stop) / 2 - x.from) / x.span(), s->plot().center().y()));
            settle(20);
            check("pointing at the plot points at the shortest interval there", other->host()->pointedAt() == shortest, other->host()->pointedAt() ? other->host()->pointedAt()->name : "none");
            g.leave();
            settle(20);
            check("until the pointer leaves", !other->host()->pointedAt());

            const QString name = shortest->name;
            const auto type = shortest->type;
            shortest->type = RideFileInterval::USER; // whose names are written
            shortest->name = "Renamed here";
            context->notifyIntervalsChanged();
            settle(300);
            bool found = false;
            for (const MarkerSpec &m : s->spec().markers) found = found || m.label == "Renamed here";
            check("an interval that is renamed has its new name", found);
            shortest->type = type;
            shortest->name = name;
            context->notifyIntervalsChanged();
            settle(20);
        }
        for (int i = 0; i < selected.count(); i++) ride->intervals()[i]->selected = selected[i];
    }

    // the map. Its page is not waited for, as it may not be there: what it is told is
    {
        const bool placed = ride->ride()->isDataPresent(RideFile::lat) && ride->ride()->isDataPresent(RideFile::lon);
        QVector<RideFilePoint*> points = ride->ride()->dataPoints();
        if (!placed) for (int i = 0; i < points.count(); i++) { points[i]->lat = 51 + i * 1e-5; points[i]->lon = -1 - i * 1e-5; }
        ride->ride()->setDataPresent(RideFile::lat, true);
        ride->ride()->setDataPresent(RideFile::lon, true);

        const auto other = open({});
        std::unique_ptr<GcChartWindow> window = openSaved(context, 37, { { "showfullplot", "bool", "1" } });
        window->resize(700, 500);
        window->show();
        window->setProperty("ride", QVariant::fromValue<RideItem*>(ride));
        settle(300);
        RideMapWindow *map = qobject_cast<RideMapWindow*>(window.get());
        MapWebBridge *bridge = map->*get(MapBridge());
        map->*get(MapReady()) = false;
        drag(other.get(), 0.6, 0.8);
        const bool early = (map->*get(MapLit())).has_value();
        map->pageReady(); // which its page says once it has loaded
        check("map: what is selected while its page loads is drawn once it has", !early && (map->*get(MapLit())).has_value() && map->*get(MapLit()) == other->host()->linked(map, false).stretch);
        group(other.get()).deselect();
        group(other.get()).leave();
        settle(20);
        const auto bar = [&]() { return !(map->*get(MapBar()))->isHidden(); };
        const auto selected = [&]() { return map->*get(MapSelected()); };
        const auto lit = [&]() { return map->*get(MapLit()); };
        const auto told = [&]() { return other->host()->linked(other.get()).stretch; };
        const int from = points.count() / 4, to = points.count() / 2;
        const auto sweep = [&](int buttons) {
            bridge->clickPath(points[from]->lat, points[from]->lon);
            bridge->hoverPath(points[to]->lat, points[to]->lon, 1);
            if (buttons) bridge->mouseup(); else bridge->hoverPath(points[to]->lat, points[to]->lon, 0);
            settle(20);
        };
        const qsizetype had = ride->intervals().count();
        bridge->clickPath(points[from]->lat, points[from]->lon);
        bridge->hoverPath(points[to]->lat, points[to]->lon, 1);
        check("map: a drag along the route is drawn", lit() && selected() && lit() == selected() && !bar());
        bridge->mouseup();
        settle(20);
        check("map: then it is selected, and others are told", bar() && told() && told() == selected() && std::abs(selected()->span() - std::abs(points[to]->secs - points[from]->secs)) < 60, selected() ? n(selected()->span()) : "none");
        check("map: and no interval is made", ride->intervals().count() == had);
        bridge->clickPath(points[from]->lat, points[from]->lon);
        bridge->hoverPath(points[to]->lat, points[to]->lon, 1);
        bridge->hoverPath(points[from]->lat, points[from]->lon, 1);
        bridge->mouseup();
        check("map: nor one that goes back to where it began", !selected() && !bar());
        bridge->clickPath(points[from]->lat, points[from]->lon);
        bridge->mouseup();
        settle(20);
        check("map: a click selects nothing", !selected() && !bar() && !lit() && !told());
        sweep(0);
        const auto ended = selected();
        bridge->hoverPath(points[to + 50]->lat, points[to + 50]->lon, 1);
        check("map: a button that was let go of elsewhere ends it", ended && bar() && selected() == ended);

        if (IntervalItem *interval = ride->intervals().value(0)) {
            context->notifyIntervalHover(interval);
            settle(20);
            check("map: an interval that is pointed at is drawn, and the selection stays", lit() && lit()->from == interval->start && selected() == ended && bar());
            context->notifyIntervalHover(nullptr);
            settle(20);
            check("map: and is drawn after it", lit() == ended);
        }
        drag(other.get(), 0.6, 0.8);
        check("map: one that is selected on another chart takes its place", !selected() && !bar() && lit() && other->host()->linked(map, false).stretch == lit() && !other->host()->pointedAt());
        group(other.get()).deselect();
        group(other.get()).leave();
        settle(20);
        check("map: until that has none", !lit());

        sweep(1);
        emit map->host()->changed(ChartHost::Ride);
        map->forceReplot();
        settle(100);
        check("map: the same activity drawn again has nothing selected, and others know", !selected() && !bar() && !told());
        sweep(1);
        compareWhole(context->tab->view(1), context, false, ride, ride);
        context->notifyCompareIntervals(true);
        settle(100);
        check("map: nor when comparing", !bar() && !selected());
        context->notifyCompareIntervals(false);
        context->compareIntervals.clear();
        context->notifyCompareIntervalsChanged();
        settle(100);

        const SmallPlot *plot = map->*get(MapPlot());
        check("map: its plot has all of its height in view", plot->view()->charts().scene()->plot().bottom() <= plot->viewport()->height() && !plot->verticalScrollBar()->maximum(), n(plot->verticalScrollBar()->maximum()));
        check("map: and no grid", !plot->view()->charts().scene()->spec().theme.grid.alpha());
        window.reset();
        if (!placed) {
            for (RideFilePoint *p : points) p->lat = p->lon = 0;
            ride->ride()->setDataPresent(RideFile::lat, false);
            ride->ride()->setDataPresent(RideFile::lon, false);
        }
    }

    // the plot of the Split wizard, of an activity with none of what it shows
    {
        RideFile swim;
        for (int i = 0; i < 600; i++) { RideFilePoint p; p.secs = i; p.km = i * 0.001; swim.appendPoint(p); }
        swim.setDataPresent(RideFile::km, true);
        SmallPlot plot;
        plot.resize(500, 120);
        plot.show();
        plot.setData(&swim);
        plot.setMarks({ SmallPlot::band(100, 200, Qt::red) }, { SmallPlot::line(300, Qt::blue) });
        settle(50);
        const ChartScene *s = plot.view()->charts().scene();
        check("with nothing to draw there is still the time, and what is marked on it", s && s->spec().axis("x") && s->spec().bands.count() == 1 && s->spec().markers.count() == 1 && std::abs(s->range("x").to - 599) < 1, s ? n(s->range("x").to) : "no plot");
    }

    check("a TreeMap that was saved opens as nothing", GcWindowRegistry::newGcWindow(GcWindowTypes::TreeMap, context) == nullptr);
}

}
#endif
