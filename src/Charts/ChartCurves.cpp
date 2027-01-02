// SPDX-License-Identifier: GPL-2.0-or-later

#include "ChartCurves.h"

#include "Athlete.h"
#include "ChartKinds.h"
#include "ChartOptions.h"
#include "Context.h"
#include "DataFilter.h"
#include "Measures.h"
#include "RideFileCache.h"
#include "RideFile.h"

#include <QCoreApplication>
#include <algorithm>

static QString tr(const char *text) { return QCoreApplication::translate("ChartCurve", text); }

// some text in a program
static QString quoted(QString text) { return "\"" + text.remove("\"").remove("\\") + "\""; }

// what can be picked, by what it is in the program. The first is what it is to begin with
typedef QList<QPair<QString, QString>> Options;

static QString
pick(const QString &name, const QString &label, const Options &options)
{
    QStringList given { quoted(label), options.value(0).first };
    for (const auto &one : options) given << one.first << quoted(one.second);
    return QString("        %1 <- pick(%2);\n").arg(name, given.join(", "));
}

static QString line(const QString &name, const QString &what) { return QString("        %1 <- %2;\n").arg(name, what); }

QString
ChartCurve::program(const QString &period, const QString &parameters, const QString &y, const QString &before)
{
    return "{\n" + (parameters.isEmpty() ? QString() : "    parameters {\n" + parameters + "    }\n") + before +
           (parameters.isEmpty() ? "" : "\n") + "    x { trend(date, " + period + "); }\n    y { " + y + "; }\n}\n";
}

static QString
duration(double first, const QString &unit)
{
    Options units { { "1", tr("second") }, { "60", tr("minute") }, { "3600", tr("hour") } };
    for (int i=0; i<units.count(); i++) if (units[i].first == unit) units.move(i, 0);
    return line("$duration", QString("number(%1, %2, 0, 99999)").arg(quoted(tr("Duration"))).arg(first)) + pick("$per", tr("In"), units);
}

// Each has its first day and its last. By day it is there for all of those between, and for longer an average is of the first
static QString
estimates(const QString &period, const QString &of)
{
    return "\n    finalise {\n"
           "        v <- estimates($model, " + of + ", $kg);\n"
           "        d <- estimates($model, date, $kg);\n"
           "        n <- length(v);\n"
           "        days <- trend(date, day);\n"
           "        daily <- length(trend(date, " + period + ")) = length(days);\n"
           "        if (daily) {\n"
           "            at <- sapply(days, lowerbound(d, x));\n"
           "            at <- at + bool(at<0)*(n+1);\n"
           "            v <- c(v, 0);\n"
           "            d <- c(d, 0);\n"
           "            is <- bool(d[at]=days) + bool(at-2*floor(at/2)=1);\n"
           "        } else {\n"
           "            at <- seq(0, n-2, 2);\n"
           "        }\n"
           "    }\n";
}

static QString
models(Context *context)
{
    return pick("$model", tr("Model"), DataFilter::models(context));
}

GenericSeriesInfo
ChartCurve::make(Kind kind, Context *context, const QString &period, const QStringList &taken, int group)
{
    GenericSeriesInfo series = ChartKind::curve(true, "BikeStress", period, taken);
    if (kind == Metric) return ChartKind::curve(true, "Distance", period, taken);

    // a line, whatever it is of
    series.values.clear();
    series.draw = GC_CHART_LINE;
    series.drawfollows = false;
    series.colorfollows = kind == Stress || kind == Banister;
    if (!series.colorfollows) series.color = ChartNames::color(FormulaParameter::Field, "", taken);

    const QString perkg = pick("$kg", tr("Units"), { { "total", tr("Total") }, { "perkg", tr("Per kg (/kg)") } });
    switch (kind) {
    case Metric: break;

    case Best: {
        Options data;
        for (RideFile::SeriesType x : RideFileCache::meanMaxList()) if (!DataFilter::bestName(x).isEmpty())
            data << qMakePair(DataFilter::bestName(x), QString("%1 (%2)").arg(RideFile::seriesName(x), RideFile::unitName(x, NULL)));
        series.string1 = program(period, pick("$series", tr("Data"), data) + duration(5, "60"), "trend(bests($series, $duration*$per)*conversion($series), bests(date), " + period + ", peak)");
        series.nameis = tr("Peak %1").arg("$duration $per $series");
        series.yis = "$series.unit";
        series.color = QColor(1,1,CPOWER).name();
        if (taken.contains(series.color)) series.color = ChartNames::color(FormulaParameter::Field, "", taken);
        break;
    }

    case Stress:
        series.string1 = program(period, line("$metric", QString("metric(%1, BikeStress)").arg(quoted(tr("Metric")))) +
                                         pick("$show", tr("Show"), { { "lts", tr("Long Term Stress (LTS/CTL)") }, { "sts", tr("Short Term Stress (STS/ATL)") }, { "sb", tr("Stress Balance (SB/TSB)") }, { "rr", tr("Stress Ramp Rate (RR)") } }) +
                                         pick("$from", tr("Activities"), { { "actual", tr("Done") }, { "planned", tr("Planned") }, { "expected", tr("Done, then planned") } }) +
                                         pick("$rule", tr("Each period"), { { "average", tr("Average") }, { "sum", tr("Sum") } }),
                                 "trend(pmc($metric, $show, $from), pmc($metric, date), " + period + ", $rule)");
        series.nameis = "$metric $show";
        series.yis = tr("Stress");
        series.peaks = true;
        break;

    case Estimate:
        series.string1 = program(period, models(context) +
                                         pick("$what", tr("Show"), { { "cp", tr("CP (watts)") }, { "w'", tr("W' (J)") }, { "ftp", tr("FTP (watts)") }, { "pmax", tr("p-Max (watts)") }, { "ei", tr("Endurance Index (EI)") }, { "vo2max", tr("Vo2Max Estimate (ml/min/kg)") } }) +
                                         perkg + "        needs($kg, $what, cp, w', ftp, pmax);\n",
                                 "daily ? v[at]*bool(is>0) : trend(v[at], d[at], " + period + ", average)", estimates(period, "$what"));
        series.nameis = "$what ($model)";
        series.yis = "$what.unit$kg.unit";
        series.gaps = true;
        break;

    case Power:
        series.string1 = program(period, models(context) + duration(60, "60") + perkg,
                                 "daily ? v[at]*bool(is>0) : trend(v[at], d[at], " + period + ", average)", estimates(period, "$duration*$per"));
        series.nameis = tr("Estimate %1 Power").arg("$duration $per");
        series.yis = RideFile::unitName(RideFile::watts, NULL) + "$kg.unit";
        series.gaps = true;
        break;

    case Performance: {
        const auto kinds = [&](const QString &name, const QString &label, const QString &is, bool on) {
            Options options { { is, tr("Yes") }, { "none", tr("No") } };
            if (!on) options.move(1, 0);
            return pick(name, label, options);
        };
        series.string1 = program(period, kinds("$tests", tr("Performance Tests"), "tests", true) + kinds("$weekly", tr("Weekly Best Performances"), "weekly", true) + kinds("$submax", tr("Submaximal Weekly Best"), "submaximal", false),
                                 "trend(performances(index, $tests, $weekly, $submax), performances(date, $tests, $weekly, $submax), " + period + ", average)");
        series.nameis = tr("Performances");
        series.yis = tr("Power Index");
        series.draw = GC_CHART_SCATTER;
        series.size = 6;
        break;
    }

    case Banister:
        series.string1 = program(period, line("$metric", QString("metric(%1, BikeStress)").arg(quoted(tr("Impulse Metric")))) + line("$performance", QString("metric(%1, Power_Index)").arg(quoted(tr("Perf. Metric")))) +
                                         pick("$show", tr("Show"), { { "perf", tr("Performance (Power Index)") }, { "cp", tr("Predicted CP (watts)") }, { "longload", tr("Positive Training Effect (PTE)") }, { "shortload", tr("Negative Training Effect (NTE)") } }),
                                 "trend(banister($metric, $performance, $show), banister($metric, $performance, date), " + period + ", average)");
        series.nameis = "$show";
        series.yis = "$show.unit";
        series.gaps = true;
        break;

    case Measure: {
        // by the fields there are, as a user can have more
        const Measures *measures = context->athlete->measures;
        const QString of = quoted(measures->getGroupSymbols().value(group));
        const QStringList symbols = measures->getFieldSymbols(group), names = measures->getFieldNames(group);
        Options fields;
        for (int i=0; i<symbols.count(); i++) {
            const QString unit = measures->getFieldUnits(group, i, GlobalContext::context()->useMetricUnits);
            fields << qMakePair(quoted(symbols[i]), names.value(i) + (unit.isEmpty() ? QString() : QString(" (%1)").arg(unit)));
        }
        series.string1 = program(period, pick("$field", tr("Measure"), fields), "trend(measures(" + of + ", $field, readings, units), measures(" + of + ", \"date\", readings), " + period + ", average)");
        series.nameis = "$field";
        series.yis = "$field.axis";
        series.gaps = true;
        break;
    }
    }

    const FormulaParameters own { FormulaParameters::in(series.string1), series.values };
    series.name = ChartNames::resolve(series.nameis, own, FormulaParameters());
    series.yname = ChartNames::resolve(series.yis, own, FormulaParameters());
    return series;
}

QList<ChartCurve>
ChartCurve::all(Context *context, const QString &period, const QStringList &taken)
{
    QList<ChartCurve> list;
    const auto add = [&](Kind kind, const QString &name, int group = 0) { list << ChartCurve { kind, name, make(kind, context, period, taken, group) }; };
    add(Metric, tr("Metric"));
    add(Best, tr("Best"));
    add(Stress, tr("Stress"));
    add(Estimate, tr("Estimate"));
    add(Power, tr("Estimated power"));
    add(Performance, tr("Performance"));
    add(Banister, tr("Banister"));
    const QStringList groups = context->athlete->measures->getGroupNames();
    for (int i=0; i<groups.count(); i++) if (context->athlete->measures->getFieldSymbols(i).count()) add(Measure, tr("Measure: %1").arg(groups[i]), i);
    return list;
}

// whether two programs are the same but for the labels of what they declare
static bool
sameButLabels(const QString &one, const QString &other)
{
    // before and after what is declared
    const auto around = [](const QString &program) {
        const int from = program.indexOf("parameters {"), to = from < 0 ? -1 : program.indexOf("\n    }\n", from);
        return to < 0 ? QStringList(program) : QStringList { program.left(from), program.mid(to) };
    };
    const QStringList rest = around(one);
    if (rest.count() != 2 || rest != around(other)) return false;

    const QList<FormulaParameter> a = FormulaParameters::in(one), b = FormulaParameters::in(other);
    return !a.isEmpty() && std::equal(a.constBegin(), a.constEnd(), b.constBegin(), b.constEnd(), [](const FormulaParameter &p, const FormulaParameter &q) {
        return p.name == q.name && p.kind == q.kind && p.value == q.value && p.least == q.least && p.most == q.most && p.picks == q.picks &&
               p.choices.count() == q.choices.count() && p.needs == q.needs && p.when == q.when;
    });
}

int
ChartCurve::find(const QList<ChartCurve> &all, const QString &program)
{
    for (int i=0; i<all.count(); i++) if (all[i].series.string1 == program) return i;
    for (int i=0; i<all.count(); i++) if (sameButLabels(all[i].series.string1, program)) return i;
    return -1;
}

void
ChartCurve::relabel(QList<GenericSeriesInfo> &series, Context *context, const QString &period)
{
    if (std::none_of(series.constBegin(), series.constEnd(), [](const GenericSeriesInfo &s) { return s.string1.contains("parameters {"); })) return;
    const QList<ChartCurve> kinds = all(context, period);
    for (GenericSeriesInfo &s : series) {
        const int is = find(kinds, s.string1);
        if (is >= 0) s.string1 = kinds[is].series.string1;
    }
}
