// SPDX-License-Identifier: GPL-2.0-or-later

#include "ActivityChart.h"
#include "Athlete.h"
#include "ChartRows.h"
#include "Context.h"
#include "IntervalItem.h"
#include "RideItem.h"
#include "UserData.h"
#include "Zones.h"

#include <algorithm>
#include <cmath>

using namespace ChartEngine;

namespace {

constexpr int gl_filled = 100, gl_area = 200, gl_selected = 128; // of 255, as they have always been
constexpr double gl_whole = -std::numeric_limits<double>::infinity(); // for a base, until it is known where the axis ends

QString axisId(const ActivitySeries &entry) { return entry.axis == ActivitySeries::Own ? entry.id : QString("axis %1").arg(int(entry.axis)); }
QString laneId(const ActivitySeries &entry) { return entry.lane.isEmpty() ? entry.id : entry.lane; }

// when something was, in what the x axis is in
double
place(const RideItem *ride, double secs, const ActivityChart::Options &options)
{
    if (options.along != ActivityChart::Distance) return secs;
    return RideFile::converted(const_cast<RideItem*>(ride)->ride()->timeToDistance(secs), RideFile::km, options.metric);
}

}

ActivitySeries
ActivityChart::entry(const UserData *data, int number)
{
    ActivitySeries entry;
    entry.id = entryId(number);
    entry.axis = ActivitySeries::Own;
    entry.shown = true;
    entry.positive = false;
    entry.pauses = true;
    entry.name = data->name;
    entry.unit = data->units;
    entry.chosen = data->color;
    entry.read = [values = data->vector](const RideFile *, int i) { return i < values.count() ? values[i] : 0; }; // it is shared, not copied
    // it may begin with the metric that they are of
    for (const QString &zone : data->zstring.split(":").value(data->zstring.contains(":") ? 1 : 0).split(";")) {
        const QStringList words = zone.split(",");
        bool ok = false;
        const double limit = words[0].toDouble(&ok);
        const QColor color = words.count() == 2 ? QColor::fromString(words[1]) : QColor();
        if (ok && color.isValid()) entry.zones.push_back({ limit, color });
    }
    return entry;
}

SeriesSpec
ActivityChart::series(const ActivitySeries &entry, const Subject &subject, const Options &options, bool overlaid)
{
    SeriesSpec s;
    s.id = overlaid ? entry.id + "/" + subject.id : entry.id;
    s.name = entry.title();
    s.xaxis = "x";
    s.yaxis = axisId(entry);
    s.color = overlaid ? subject.color : entry.drawn();
    s.data = subject.data->samples(entry, alongType(options.along), options.smoothing);
    s.drawn = entry.own ? nullptr : subject.data->drawn(entry, alongType(options.along), options.smoothing);
    if (entry.also && subject.ride) s.also = entry.also(subject.ride, options.metric);
    s.moment = overlaid ? -1 : 2;
    s.passes = true;
    s.fades = false;
    s.base = entry.whole ? gl_whole : entry.base;
    s.behind = entry.style == ActivitySeries::Area || entry.style == ActivitySeries::Slopes;
    s.steps = entry.style == ActivitySeries::Steps;
    if (overlaid) {
        s.subject = subject.id;
        s.who = subject.name;
    }

    switch (entry.style) {
    case ActivitySeries::Area:
        s.type = SeriesSpec::Area;
        s.fill = gl_area / 255.0;
        if (!overlaid) s.under = entry.filled();
        break;
    case ActivitySeries::Dots:
        s.line = Qt::NoPen;
        s.symbol = Symbol::Square;
        s.passes = false;
        break;
    case ActivitySeries::Slopes:
        if (!overlaid) slopes(s, options); // or they would cover each other
        break;
    default:
        if (options.filled || !entry.zones.empty()) {
            s.type = SeriesSpec::Area;
            s.fill = gl_filled / 255.0;
        }
        break;
    }

    // the area has the color of the zone that each value is in
    if (!entry.zones.empty() && !overlaid) {
        const Column &values = *s.data->column(s.y);
        std::vector<double> tints;
        tints.reserve(size_t(values.count()));
        for (double v : values.values()) {
            const auto in = std::find_if(entry.zones.begin(), entry.zones.end(), [v](const auto &zone) { return v < zone.first; });
            tints.push_back(in == entry.zones.end() ? std::nan("") : double(in->second.rgb()));
        }
        s.tint = s.data->columns();
        s.data = s.data->with(Column::make(std::move(tints)));
    }
    return s;
}

// Under the line is the color of how steep each part of it is: a stretch of distance by its slope, or of time by how much
// is climbed in an hour
void
ActivityChart::slopes(SeriesSpec &s, const Options &options)
{
    const bool distance = options.along == Distance;
    const double each = distance ? (options.slopes == LongSlopes ? 1 : options.slopes == MediumSlopes ? 0.5 : 0.1)
                                 : (options.slopes == LongSlopes ? 600 : options.slopes == MediumSlopes ? 300 : 60);
    const Column &x = *s.data->column(0), &y = *s.data->column(1);
    const double up = RideFile::unconverted(1, RideFile::alt, options.metric), on = RideFile::unconverted(1, RideFile::km, options.metric);

    // what is not as steep as this has the color, going up and then down
    static const std::pair<double, QColor> hills[] = { { 4, QColor(0,255,0) }, { 7, QColor(0,0,255) }, { 10, QColor(255,255,0) } };
    static const std::pair<double, QColor> climbs[] = { { 100, QColor(0,255,0) }, { 200, QColor(0,0,255) }, { 300, QColor(255,255,0) } };
    auto color = [&](double steep) {
        if (steep < 0) return QColor(127,127,127);
        for (const auto &level : distance ? hills : climbs) if (steep < level.first) return level.second;
        return QColor(255,0,0);
    };

    std::vector<double> tints(size_t(x.count()), std::nan(""));
    int start = 0;
    while (start < y.count() && !std::isfinite(y[start])) start++;
    for (int i = start + 1; i < std::min(x.count(), y.count()); i++) {
        if (x[i] < x[start] + each) continue;
        const double climbed = (y[i] - y[start]) * up, went = x[i] - x[start];
        const double steep = distance ? 100 * climbed / (went * on * 1000) : 3600 * climbed / went;
        std::fill(tints.begin() + start, tints.begin() + i, double(color(steep).rgb()));
        start = i;
    }
    s.type = SeriesSpec::Area;
    s.fill = 1;
    s.color = options.theme.text;
    s.under = Qt::transparent; // the last is not as long as the others, and has none
    s.tint = s.data->columns();
    s.data = s.data->with(Column::make(std::move(tints)));
}

RideFile::SeriesType
ActivityChart::lineOf(const QString &axis)
{
    if (axis == "x" || axis.startsWith("x#")) return RideFile::secs; // which each row has its own of
    for (const ActivitySeries &entry : ActivitySeries::table())
        if (entry.lines == ActivitySeries::Dragged && axisId(entry) == axis) return entry.type;
    return RideFile::none;
}

double
ActivityChart::exhausted(const RideFile *ride, double at, const Options &options)
{
    return options.along == Distance ? ride->distanceToTime(RideFile::unconverted(at, RideFile::km, options.metric)) : at;
}

MarkerSpec
ActivityChart::exhaustion(double at)
{
    MarkerSpec m;
    m.axis = "x";
    m.at = at;
    m.color = GColor(CWBAL);
    m.line = Qt::SolidLine;
    m.width = 5;
    return m;
}

MarkerSpec
ActivityChart::reference(const ActivitySeries &entry, double at)
{
    MarkerSpec m;
    m.axis = axisId(entry);
    m.at = at;
    m.color = entry.drawn();
    return m;
}

// The ends of each y axis, and what it is called. A lane fits what is in it, and others have room for what may be there
void
ActivityChart::scale(ChartSpec &spec, const QList<const ActivitySeries*> &lane, const Options &options)
{
    for (AxisSpec &axis : spec.axes) {
        if (!axis.vertical) continue;
        double low = std::numeric_limits<double>::infinity(), high = -low;
        for (const SeriesSpec &s : spec.series) {
            if (s.yaxis != axis.id) continue;
            for (int c : { s.y, s.low }) {
                if (c < 0 || !s.data->column(c)->count()) continue;
                low = std::min(low, s.data->column(c)->lowest());
                high = std::max(high, s.data->column(c)->highest());
            }
        }

        // whose axis it is, in the order they are in
        QStringList units;
        const ActivitySeries *owner = nullptr;
        bool percent = false, fits = true, alike = true;
        for (const ActivitySeries *entry : lane) {
            if (axisId(*entry) != axis.id) continue;
            const QString unit = entry->unitName(options.metric);
            if (!unit.isEmpty() && !units.contains(unit)) units << unit;
            if (!owner) owner = entry;
            alike = alike && owner->from == entry->from && owner->to == entry->to;
            fits = fits && entry->fits;
            percent = percent || (entry->axis == ActivitySeries::Percent && entry->positive) || entry->base > 0;
        }
        axis.name = units.join(" / ");
        if (!owner || !(high >= low)) continue; // there is nothing

        const bool least = alike && owner->from < owner->to; // it is known how far it goes
        if (options.layout == Lanes && owner->axis != ActivitySeries::WBal) {
            axis.from = low;
            axis.to = high + 0.1 * std::abs(high);
        } else switch (owner->axis) {
        case ActivitySeries::Power:
        case ActivitySeries::Heart:
        case ActivitySeries::Stress:
        case ActivitySeries::Own:
            if (least) {
                axis.from = low;
                axis.to = high * 1.05;
            } else axis.zero = true;
            break;
        case ActivitySeries::Speed:
            axis.from = fits ? low : std::min(low, -10.0);
            axis.to = fits ? high + 0.1 : std::max(0.0, high * 1.05);
            break;
        case ActivitySeries::Altitude:
            axis.from = (low < 0 ? -100 : 0) + (qRound(low) / 100) * 100;
            axis.to = std::max(500.0, 1.05 * high);
            break;
        case ActivitySeries::Percent:
            axis.from = percent ? std::min(0.0, low) : std::min(0.0, low * 1.1);
            axis.to = least ? high : percent ? std::max(100.0, high) : std::max(0.0, high * 1.1);
            break;
        case ActivitySeries::WBal:
            axis.from = std::min(low - 1, 0.0);
            axis.to = std::max(high + 1, 0.0);
            break;
        }
        if (least) {
            axis.from = std::min(*axis.from, owner->from);
            axis.to = std::max(*axis.to, owner->to);
        }
        for (SeriesSpec &s : spec.series) if (s.yaxis == axis.id && s.base == gl_whole) s.base = *axis.from;
    }
    for (SeriesSpec &s : spec.series) if (s.base == gl_whole) s.base = 0;
}

// Zones, intervals, calibrations, and the lines that the user has put there
void
ActivityChart::mark(ChartSpec &spec, const QList<const ActivitySeries*> &lane, const Subject &subject, const Options &options, bool first)
{
    const RideItem *ride = subject.ride;
    if (!ride || !const_cast<RideItem*>(ride)->ride()) return;
    auto put = [&](MarkerSpec m) {
        m.id = QString("line %1").arg(spec.markers.count());
        spec.markers << m;
    };
    auto line = [&](const QString &axis, double at, const QColor &color, Qt::PenStyle style, const QString &label = QString()) {
        MarkerSpec m;
        m.axis = axis;
        m.at = at;
        m.color = color;
        m.line = style;
        m.label = label;
        put(m);
    };

    const auto zoned = std::find_if(lane.begin(), lane.end(), [](const ActivitySeries *entry) { return entry->zoned; });
    if (options.zones && zoned != lane.end()) {
        const Zones *zones = ride->context->athlete->zones(ride->sport);
        const int range = zones ? zones->whichRange(ride->dateTime.date()) : -1;
        if (range >= 0) for (const Zones::Band &zone : zones->getZoneBands(range)) {
            BandSpec band;
            band.id = QString("zone %1").arg(spec.bands.count());
            band.axis = axisId(**zoned);
            band.from = zone.from;
            band.to = zone.to;
            band.color = zone.shade;
            band.label = zone.name;
            band.text = zone.color;
            band.text.setAlpha(gl_filled);
            spec.bands << band;
        }
    }

    if (!subject.id.isEmpty()) return; // none of these are there when comparing
    if (options.lines) for (AxisSpec &axis : spec.axes) {
        const RideFile::SeriesType type = lineOf(axis.id);
        axis.lines = type == RideFile::secs || std::any_of(lane.begin(), lane.end(), [type](const ActivitySeries *entry) { return entry->type == type && entry->lines == ActivitySeries::Dragged; });
    }

    RideItem *item = const_cast<RideItem*>(ride); // neither its intervals nor its file can be had from a const one
    for (const IntervalItem *interval : item->intervals()) {
        auto at = [&](double secs, double km) { return options.along == Distance ? RideFile::converted(km, RideFile::km, options.metric) : secs; };
        const double from = at(interval->start, interval->startKM);
        if (interval->selected) {
            BandSpec band;
            band.id = QString("interval %1").arg(spec.bands.count());
            band.axis = "x";
            band.from = from;
            band.to = at(interval->stop, interval->stopKM);
            band.color = GColor(CINTERVALHIGHLIGHTER);
            band.color.setAlpha(gl_selected);
            spec.bands << band;
        }
        if (options.intervals) {
            const bool made = interval->type == RideFileInterval::USER;
            line("x", from, made ? GColor(CPLOTMARKER) : QColor(127,127,127,65), Qt::DashLine, made && first ? interval->name : QString());
        }
    }

    RideFile *file = item->ride();
    if (options.layout == Together || std::any_of(lane.begin(), lane.end(), [](const ActivitySeries *entry) { return entry->calibrated; })) {
        QColor color = GColor(CPOWER);
        color.setAlpha(15); // there can be very many
        for (const RideFileCalibration *calibration : file->calibrations()) line("x", place(ride, calibration->start, options), color, Qt::SolidLine);
    }
    for (const RideFilePoint *point : file->referencePoints()) {
        if (point->secs > 0) put(exhaustion(place(ride, point->secs, options)));
        for (const ActivitySeries *entry : lane) {
            const double at = entry->lines != ActivitySeries::NoLines ? point->value(entry->type) : 0;
            if (!at) continue;
            put(reference(*entry, at));
            break; // it is of one thing
        }
    }

    for (const ActivitySeries *entry : lane) {
        MarkerSpec m;
        m.kind = MarkerSpec::Note;
        m.label = entry->note ? entry->note(file) : QString();
        m.color = entry->drawn();
        if (!m.label.isEmpty()) put(m);
    }
}

ChartSpec
ActivityChart::plot(const QList<ActivitySeries> &table, const QList<const ActivitySeries*> &lane, const QList<const Subject*> &subjects, const Options &options, double end, bool first, bool overlaid)
{
    ChartSpec spec;
    if (!overlaid) spec.panel = subjects[0]->name; // of several, there is nothing else that says which this is
    spec.theme = options.theme;
    if (!options.grid) spec.theme.grid = Qt::transparent;

    AxisSpec x;
    x.id = "x";
    x.vertical = false;
    x.margin = 0;
    x.kind = options.along == Distance ? AxisSpec::Linear : AxisSpec::Time;
    if (options.along == Distance) x.name = RideFile::convertedUnit(RideFile::km, options.metric);
    if (options.along == TimeOfDay && !overlaid && subjects[0]->data->activity()) x.clock = QTime(0, 0).secsTo(subjects[0]->data->activity()->startTime().time());
    x.from = 0;
    if (end > 0) x.to = end; // which is the same for all of them
    x.color = x.labels = options.theme.marker;
    spec.axes << x;

    for (const ActivitySeries *entry : lane) {
        if (!spec.axis(axisId(*entry))) {
            AxisSpec y;
            y.id = axisId(*entry);
            y.decimals = entry->type == RideFile::none ? 2 : RideFile::decimalsFor(entry->type);
            y.color = y.labels = overlaid ? options.theme.marker : entry->drawn();
            spec.axes << y;
        }
        for (const Subject *subject : subjects) {
            // what the user has made has the values of each, and one may have none, or not that sensor
            const ActivitySeries *its = ActivitySeries::find(table, entry->id) ? entry : ActivitySeries::find(subject->own, entry->id);
            if (!its || !its->in(subject->data->activity())) continue;
            SeriesSpec s = series(*its, *subject, options, overlaid);
            if (entry->style == ActivitySeries::Between) {
                if (const ActivitySeries *to = ActivitySeries::find(table, entry->other)) { // which may be in the chart or not
                    s.low = s.data->columns();
                    s.data = s.data->with(subject->data->values(*to, options.smoothing));
                    s.type = SeriesSpec::Area;
                    s.fill = gl_area / 255.0;
                    s.line = Qt::NoPen;
                }
            }
            spec.series << s;
            if (entry->style == ActivitySeries::Dots && !overlaid) {
                MarkerSpec m;
                m.id = s.id + " values";
                m.kind = MarkerSpec::Points;
                m.series = s.id;
                m.color = m.text = s.color;
                m.size = 0;
                const Column &values = *s.data->column(s.y);
                for (int i = 0; i < values.count(); i++) {
                    m.samples << i;
                    m.texts << QString::number(values[i], 'f', 1);
                }
                spec.markers << m;
            }
        }
    }
    scale(spec, lane, options);
    mark(spec, lane, *subjects[0], options, first);
    return spec;
}

QList<ChartSpec>
ActivityChart::part(QList<ChartSpec> specs, double from, double to)
{
    for (ChartSpec &spec : specs) for (AxisSpec &axis : spec.axes) if (!axis.vertical) {
        axis.from = from;
        axis.to = to;
    }
    return specs;
}

ActivityChart::Plots
ActivityChart::describe(const QList<ActivitySeries> &table, const QList<Subject> &subjects, const Options &options)
{
    Plots plots;
    QList<const Subject*> about;
    double end = 0;
    for (const Subject &subject : subjects) {
        if (!subject.data->has(alongType(options.along))) continue;
        about << &subject;
        if (const Column::Handle along = subject.data->along(alongType(options.along), options.smoothing); along->count()) end = std::max(end, along->highest());
    }
    if (about.isEmpty()) return plots;
    const bool comparing = !about[0]->id.isEmpty(), overlaid = comparing && !options.apart;

    // each group of subjects has plots of its own
    QList<QList<const Subject*>> groups;
    for (const Subject *subject : about) {
        if (groups.isEmpty() || !overlaid) groups << QList<const Subject*>();
        groups.last() << subject;
    }

    for (const QList<const Subject*> &group : groups) {
        QList<const ActivitySeries*> entries;
        for (const ActivitySeries &entry : table)
            if (std::any_of(group.begin(), group.end(), [&](const Subject *s) { return entry.in(s->data->activity()); })) entries << &entry;
        // what the user has made, which not all of them may have, in the order that it is numbered in
        QList<const ActivitySeries*> made;
        for (const Subject *subject : group) for (const ActivitySeries &entry : subject->own)
            if (std::none_of(made.begin(), made.end(), [&](const ActivitySeries *had) { return had->id == entry.id; })) made << &entry;
        std::sort(made.begin(), made.end(), [](const ActivitySeries *a, const ActivitySeries *b) { return a->id.size() != b->id.size() ? a->id.size() < b->id.size() : a->id < b->id; });

        QList<QList<const ActivitySeries*>> lanes;
        QStringList ids;
        for (const ActivitySeries *entry : entries + made) {
            if (!options.shown.contains(entry->id) || entry->style == ActivitySeries::End) continue;
            const QString id = options.layout == Lanes ? laneId(*entry) : QString();
            if (!ids.contains(id)) { ids << id; lanes << QList<const ActivitySeries*>(); }
            lanes[ids.indexOf(id)] << entry;
        }
        if (lanes.isEmpty()) lanes << QList<const ActivitySeries*>(); // there is still the time it took, for what is marked on it
        for (const QList<const ActivitySeries*> &lane : lanes) plots.specs << plot(table, lane, group, options, end, &lane == &lanes.first(), overlaid);
    }

    if (comparing) return plots;
    plots.lanes = plots.specs.count() > 1 && laned(plots.specs);
    if (options.rows > 0 && !plots.specs[0].series.isEmpty() && (plots.lanes || plots.specs.count() == 1))
        plots.specs = inRows(plots.specs, options.along == Distance ? std::max(1, options.rows / 3) : options.rows * 60, plots.rows, true);
    return plots;
}
