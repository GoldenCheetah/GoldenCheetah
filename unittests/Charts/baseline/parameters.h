// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_parameters_h
#define GC_baseline_parameters_h

// The checks of the parameters of a program, see 4.5 of CHARTING.md: what may be declared, that a
// value gives what writing it in the program would, and the controls for them. Included by baseline.cpp.

#include "ChartOptions.h"
#include "FormulaParameters.h"
#include "UserChart.h"
#include "UserChartData.h"

READER(UserChartSeries, QList<GenericSeriesInfo> UserChart::*, &UserChart::seriesinfo)

#include "Measures.h"
#include "UserChartWindow.h"
#include <QThread>
#include <atomic>

#ifdef GC_HAS_CLOUD_DB
using HasUserMetricsCall = bool (GcChartWindow::*)();
READER(HasUserMetrics, HasUserMetricsCall, &GcChartWindow::chartHasUserMetrics)
#endif

namespace {

typedef QHash<QString, QVariant> Values;

void testParameters(Context *context, RideItem *ride, Results &results)
{
    // what a program gives, or why it gives nothing
    const auto run = [&](const QString &program, const Values &values = Values(), const FormulaParameters &shared = FormulaParameters()) {
        UserChartData data(context, NULL, program, false, shared, values);
        if (!data.root || data.program->getErrors().count()) return "not run: " + data.program->getErrors().join("; ");
        data.compute(ride, Specification());
        QStringList says;
        for (double v : data.y.asNumeric()) says << QString::number(v, 'g', 17);
        return says.isEmpty() ? QString::number(data.y.number(), 'g', 17) : says.join(" ");
    };
    const auto same = [&](const char *what, const QString &a, const QString &b) {
        results.check(what, a == b && !a.startsWith("not run") && a != "0", a.left(150) + " and " + b.left(150));
    };
    const auto fails = [&](const char *what, const QString &program, const QString &why) {
        const QString got = run(program);
        results.check(what, got.startsWith("not run") && got.contains(why), got.left(200));
    };
    const auto with = [](const QString &declared, const QString &y) { return "{ parameters { " + declared + " } y { " + y + " } }"; };

    const QString s = "$s <- series(\"Data\", POWER);", m = "$m <- metric(\"Metric\", Average_Power);", n = "$n <- number(\"Bin\", 0.05, 0.01, 100);";

    same("a series is used by name", run(with(s, "samples($s);")), run("{ y { samples(POWER); } }"));
    same("and another in its place", run(with(s, "samples($s);"), Values { { "$s", "CADENCE" } }), run("{ y { samples(CADENCE); } }"));
    same("best() takes a series and a number", run(with(s + "$d <- number(\"Secs\", 60, 1, 3600);", "best($s, $d);")), run("{ y { best(POWER, 60); } }"));
    same("tiz() and config() take a name", run(with(s, "tiz($s, 2);")), run("{ y { tiz(POWER, 2); } }"));
    same("a metric is used by name", run(with(m, "$m;")), run("{ y { Average_Power; } }"));
    same("metrics() takes a metric", run(with(m, "metrics($m);"), Values { { "$m", "Distance" } }), run("{ y { metrics(Distance); } }"));
    same("a metric with a sign in its name", run(with(m, "metrics($m);"), Values { { "$m", "BikeScore" } }), run("{ y { metrics(BikeScore); } }"));

    same("a number is what was written, not a float", run(with(n, "$n;")), QString::number(0.05, 'g', 17));
    same("a number that was saved", run(with(n, "$n * 2;"), Values { { "$n", 0.1 } }), QString::number(0.2, 'g', 17));
    same("a number beyond the limits", run(with(n, "$n;"), Values { { "$n", 1000 } }), "100");
    same("a number less than nothing", run(with("$z <- number(\"Offset\", -5, -10, 10);", "$z;")), "-5");
    same("a tick", run(with("$t <- tick(\"On\", 0);", "$t + 1;"), Values { { "$t", 1 } }), "2");
    same("a choice", run(with("$c <- choice(\"Show\", 1, \"Time\", \"Percent\");", "$c = 1 ? 10 : 20;")), "10");
    same("a choice there is no longer", run(with("$c <- choice(\"Show\", 1, \"Time\", \"Percent\");", "$c + 1;"), Values { { "$c", 7 } }), "2");
    {
        const QString name = "$k <- pick(\"Of\", POWER, HEARTRATE, \"Heart\", POWER, \"Power (watts)\");", number = "$k <- pick(\"In\", 60, 1, \"second\", 60, \"minute\");", text = "$k <- pick(\"By\", \"b\", \"a\", \"First\", \"b\", \"Second\");";
        same("one of some names", run(with(name, "samples($k);")), run("{ y { samples(POWER); } }"));
        same("and another of them", run(with(name, "samples($k);"), Values { { "$k", "HEARTRATE" } }), run("{ y { samples(HEARTRATE); } }"));
        same("one that is not among them", run(with(name, "samples($k);"), Values { { "$k", "CADENCE" } }), run("{ y { samples(POWER); } }"));
        same("one of some numbers", run(with(number, "$k*2;")) + run(with(number, "$k*2;"), Values { { "$k", 1 } }), "1202");
        same("one of some text", run(with(text, "$k = \"b\" ? 1 : 2;")) + run(with(text, "$k = \"b\" ? 1 : 2;"), Values { { "$k", "a" } }), "12");
        fails("one that starts as none of them", with("$k <- pick(\"Of\", CADENCE, POWER, \"Power\");", "samples($k);"), "$k is not declared as it should be");
        fails("one without a label", with("$k <- pick(\"Of\", POWER, POWER);", "samples($k);"), "$k is not declared as it should be");
        fails("one of names and numbers", with("$k <- pick(\"Of\", POWER, POWER, \"Power\", 5, \"Five\");", "samples($k);"), "$k is not declared as it should be");
        FormulaParameters p { FormulaParameters::in("{ parameters { " + name + " $z <- tick(\"Shade\", 1); needs($z, $k, POWER); } }"), {} };
        const bool on = p.isOn(p.declared.value(1));
        const QString says = ChartNames::resolve("$k, $k.unit", p, FormulaParameters());
        p.values.insert("$k", "HEARTRATE");
        results.check("it has a label and units, and another may need it", on && !p.isOn(p.declared.value(1)) && says == "Power, watts" && ChartNames::resolve("$k,$k.unit", p, FormulaParameters()) == "Heart,", says);
    }
    same("a parameter is not the variable of that name", run("{ parameters { " + n + " } init { n <- 3; } y { c($n, n); } }"), QString::number(0.05, 'g', 17) + " 3");

    // the first of Anscombe's four, and what is published for it. The engine is checked with the same
    {
        const QStringList is = run("{ y { lr(c(10,8,13,9,11,14,6,4,12,7,5), c(8.04,6.95,7.58,8.81,8.33,9.96,7.24,4.26,10.84,4.82,5.68)); } }").split(" ");
        const double want[] = { 0.500091, 3.000091, 0.666542, 1.236603 };
        bool ok = is.count() == 4;
        for (int i=0; ok && i<4; i++) ok = qAbs(is[i].toDouble() - want[i]) < 1e-6;
        results.check("lr() of points that are not on a line", ok, is.join(" "));
    }

    FormulaParameters shared;
    shared.declared = FormulaParameters::in("{ parameters { " + s + n + " } }");
    shared.values = { { "$s", "HEARTRATE" } };
    results.check("a chart declares what its series share", shared.declared.count() == 2 && shared.declared[0].name == "$s" && shared.declared[0].label == "Data");
    same("a series uses it", run("{ y { samples($s); } }", Values(), shared), run("{ y { samples(HEARTRATE); } }"));
    same("its own comes first", run(with("$s <- series(\"Mine\", SPEED);", "samples($s) * $n;"), Values(), shared), run(with(n, "samples(SPEED) * $n;")));

    fails("one that is not declared", "{ y { $nothing; } parameters { " + n + " } }", "$nothing is not declared");
    fails("one that is assigned to", "{ parameters { " + n + " } init { $n <- 2; } y { $n; } }", "assigned");
    fails("one declared twice", with(n + n, "$n;"), "twice");
    fails("a default beyond the limits", with("$n <- number(\"Bin\", 5, 10, 20);", "$n;"), "$n is not declared as it should be");
    fails("something else among them", with("x <- 5;", "x;"), "parameters { }");
    fails("a metric that does not exist", with("$m <- metric(\"Metric\", No_Such_Metric);", "$m;"), "No_Such_Metric");
    {
        // one that does nothing without another
        const QString of = "$of <- choice(\"Of\", 0, \"One\", \"Two\"); $on <- tick(\"On\", 1); $more <- tick(\"More\", 0); ";
        FormulaParameters p { FormulaParameters::in("{ parameters { " + of + "needs($on, $of, 0); needs($more, $on, 0); } }"), {} };
        const auto are = [&](const Values &values) { p.values = values; return QString::number(p.isOn(p.declared.value(1))) + QString::number(p.isOn(p.declared.value(2))); };
        results.check("one may need another", p.declared.count() == 3 && are({}) == "10" && are({ { "$on", 0 } }) == "11", are({}) + are({ { "$on", 0 } }));
        results.check("one that is off is not in the way", are({ { "$of", 1 } }) == "01", are({ { "$of", 1 } }));
        same("the program is the same", run(with(of + "needs($on, $of, 1);", "$on + 1;")), "2");
        fails("one that needs what is not there", with(of + "needs($on, $nothing, 1);", "$on;"), "needs(");
        fails("one that needs one after it", with(of + "needs($of, $on, 1);", "$on;"), "needs(");
        fails("one that needs a value of another sort", with(of + "needs($on, $of, POWER);", "$on;"), "needs(");
        FormulaParameters s { FormulaParameters::in("{ parameters { $s <- series(\"Data\", POWER); $z <- tick(\"Shade\", 1); needs($z, $s, POWER, HEARTRATE); } }"), { { "$s", "CADENCE" } } };
        results.check("or a data series", s.declared.count() == 2 && !s.isOn(s.declared[1]));
    }
    results.check("a program that does not parse declares nothing", FormulaParameters::in("{ parameters { " + n + " } y { ((; } }").isEmpty());

    // a color for each point is a number
    same("colors are numbers", run("{ y { color(\"red\", \"#123456\"); } }"), "16711680 1193046");
    same("as is each of several", run("{ y { color(c(\"red\", \"#123456\"), \"blue\"); } }"), "16711680 1193046 255");
    results.check("one that is not a color is missing", run("{ y { color(\"red\", \"nonsense\"); } }") == "16711680 nan", run("{ y { color(\"red\", \"nonsense\"); } }"));
    same("one of the theme is what it is there", run("{ y { color(\"" + StandardColor(CPOWER).name() + "\"); } }"), QString::number(GColor(CPOWER).rgb() & 0xffffff));
    same("every interval has one", run("{ y { length(color(intervalstrings(color))); } }"), QString::number(ride->intervals().count()));
    fails("no colors at all", "{ y { color(); } }", "at least one color");

    // the points of another series are the same as having worked them out again
    {
        UserChart both(NULL, context, false);
        both.applySettings("{\"title\":\"T\",\"type\":1,\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { samples(SECS); } y { samples(POWER); } }\"},"
                           "{\"name\":\"B\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { c(1,2); } y { c(mean(curve(A,y)), sum(curve(A,x))); } }\"}]}");
        both.show();
        both.setRide(ride);
        QStringList got;
        for (double v : (both.*get(UserChartSeries())).value(1).yseries) got << QString::number(v, 'g', 17);
        same("mean() and sum() of curve()", got.join(" "), run("{ y { c(mean(samples(POWER)), sum(samples(SECS))); } }"));
    }

    // programs share the names of the metrics, until there are others
    RideMetricFactory &factory = RideMetricFactory::instance();
    bool none = true;
    foreach (const QString &symbol, factory.allMetrics()) none &= !factory.rideMetric(symbol)->isUser();
    results.check("there is no metric of the user's yet", none);
    if (none) {
        fails("a metric that is yet to be made", "{ y { Made_For_This; } }", "Made_For_This");
        UserMetricSettings settings;
        settings.symbol = "made_for_this";
        settings.name = "Made For This";
        settings.type = 0;
        settings.precision = 0;
        settings.conversion = 1;
        settings.conversionSum = 0;
        settings.aggzero = settings.istime = false;
        settings.program = "{ value { 1; } }";
        factory.addMetric(UserMetric(context, settings));
        results.check("can be used once it is", !run("{ y { Made_For_This; } }").startsWith("not run"), run("{ y { Made_For_This; } }"));
#ifdef GC_HAS_CLOUD_DB
        // a chart that uses it can't be uploaded, wherever it says so
        {
            QStringList wrong;
            UserChartWindow window(context, true);
            for (int where=0; where<5; where++) {
                GenericChartInfo info;
                info.kind = "trend";
                GenericSeriesInfo one;
                one.name = "One";
                one.string1 = "{ x { 1; } y { 1; } }";
                if (where == 1) one.string1 = "{ x { 1; } y { Made_For_This; } }";
                if (where == 2) one.filter = "filter:Made_For_This > 0";
                if (where == 3) info.filter = "filter:Made_For_This > 0";
                if (where == 4) one.values.insert("$metric", "Made_For_This");
                window.applySettings(UserChart::write(info, { one }, {}));
                if ((static_cast<GcChartWindow&>(window).*get(HasUserMetrics()))() != (where > 0)) wrong << QString::number(where);
            }
            results.check("a chart with a metric of the user's is known, from its formulas, filters and settings", wrong.isEmpty(), wrong.join(", "));
        }
#endif
        factory.removeUserMetrics();
        fails("and not once it has gone", "{ y { Made_For_This; } }", "Made_For_This");
    }

    // a metric that is worked out reads the measures, while they may be edited
    {
        MeasuresGroup *group = context->athlete->measures->getGroup(0);
        const QList<Measure> had = group->measures();
        QList<Measure> all[2];
        const QDate day(2026, 1, 1);
        for (int k : { 0, 1 }) for (int i=0; i<100*(k+1); i++) {
            Measure one;
            one.when = QDateTime(day.addDays(-i), QTime(7, 0));
            one.values[0] = 70;
            all[k] << one;
        }
        group->setMeasures(all[0]);
        std::atomic<bool> done = false;
        std::atomic<int> read = 0, wrong = 0;
        std::unique_ptr<QThread> reader(QThread::create([&]() { while (!done) { read++; wrong += group->getFieldValue(day) != 70; } }));
        reader->start();
        for (int i=0; i<3000 || (read < 1000 && i < 1000000); i++) group->setMeasures(all[i % 2]);
        done = true;
        reader->wait();
        results.check("measures can be read while they are changed", read >= 1000 && !wrong, QString("%1 times, %2 wrong").arg(int(read)).arg(int(wrong)));
        QList<Measure> back = had;
        group->setMeasures(back);
    }

    // the editor of what is shared has nothing else in it
    DataFilter df(NULL, context);
    results.check("declarations alone are not an error", df.check("{ parameters { " + s + n + " } }").isEmpty(), df.getErrors().join("; "));

    // what is saved
    UserChart chart(NULL, context, false);
    const auto json = [](QString s) { return s.replace("\"", ":qu:"); };
    chart.applySettings(QString("{\"title\":\"T\",\"type\":1,\"parameters\":\"%1\",\"values\":{\"$n\":0.5},\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"%2\",\"values\":{\"$s\":\"CADENCE\"}},{\"name\":\"B\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"%2\"}]}")
                        .arg(json("{ parameters { " + n + "$t <- tick(\"On\", 0); } }"), json(with(s + m, "samples($s);"))));
    // the options of the chart are on the page, those of a series in its own window
    ChartOptions *options = chart.settingsTool()->findChild<ChartOptions*>();
    auto *number = options->findChild<QDoubleSpinBox*>();
    auto *tick = options->findChild<QCheckBox*>();
    results.check("there is a control for each", number && tick && !options->isHidden());
    if (number && tick) {
        results.check("they show what was saved, or the default", number->value() == 0.5 && !tick->isChecked());
        results.check("a number has the decimals it needs", number->decimals() == 2);
        int told = 0;
        const auto counting = QObject::connect(&chart, &UserChart::userChartConfigChanged, &chart, [&]() { told++; });
        const auto saved = [&]() { return QJsonDocument::fromJson(chart.settings().toUtf8()).object()["values"].toObject(); };
        tick->setChecked(true);
        results.check("the chart is told of a change", told == 1, QString::number(told));
        results.check("and it is saved", saved()["$t"].toDouble() == 1 && saved()["$n"].toDouble() == 0.5);
        tick->setChecked(false);
        results.check("one put back to the default is not", !saved().contains("$t"));
        const QString before = chart.settings();
        chart.applySettings(before);
        results.check("settings are the same once read back", chart.settings() == before);
        QObject::disconnect(counting); // what it counts in goes here
    }
    chart.applySettings("{\"title\":\"T\",\"type\":1}");
    results.check("a chart without any shows none", options->isHidden());
}

}
#endif
