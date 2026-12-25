// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_parameters_h
#define GC_baseline_parameters_h

// The checks of the parameters of a program, see 4.5 of CHARTING.md: what may be declared, that a
// value gives what writing it in the program would, and the controls for them. Included by baseline.cpp.

#include "FormulaParameters.h"
#include "UserChart.h"
#include "UserChartData.h"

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
    same("a parameter is not the variable of that name", run("{ parameters { " + n + " } init { n <- 3; } y { c($n, n); } }"), QString::number(0.05, 'g', 17) + " 3");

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
    results.check("a program that does not parse declares nothing", FormulaParameters::in("{ parameters { " + n + " } y { ((; } }").isEmpty());

    // the editor of what is shared has nothing else in it
    DataFilter df(NULL, context);
    results.check("declarations alone are not an error", df.check("{ parameters { " + s + n + " } }").isEmpty(), df.getErrors().join("; "));

    // the controls, and what is saved
    UserChart chart(NULL, context, false);
    const auto json = [](QString s) { return s.replace("\"", ":qu:"); };
    chart.applySettings(QString("{\"title\":\"T\",\"type\":1,\"parameters\":\"%1\",\"values\":{\"$n\":0.5},\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"%2\",\"values\":{\"$s\":\"CADENCE\"}},{\"name\":\"B\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"%2\"}]}")
                        .arg(json("{ parameters { " + n + "$t <- tick(\"On\", 0); } }"), json(with(s + m, "samples($s);"))));
    QTabWidget *tabs = chart.settingsTool()->findChild<QTabWidget*>();
    QWidget *options = tabs->widget(0);
    results.check("options are the first thing in the settings", tabs->isTabVisible(0) && tabs->currentIndex() == 0);
    const auto combos = options->findChildren<QComboBox*>();
    auto *number = options->findChild<QDoubleSpinBox*>();
    auto *tick = options->findChild<QCheckBox*>();
    results.check("there is a control for each", combos.count() == 4 && number && tick, QString("%1 lists").arg(combos.count()));
    if (combos.count() == 4 && number && tick) {
        results.check("they show what was saved, or the default", combos[0]->currentData() == "CADENCE" && combos[2]->currentData() == "POWER"
                                                                  && combos[1]->currentData() == "Average_Power" && number->value() == 0.5 && !tick->isChecked());
        results.check("a number has the decimals it needs", number->decimals() == 2);
        int told = 0;
        QObject::connect(&chart, &UserChart::userChartConfigChanged, &chart, [&]() { told++; });
        combos[2]->setCurrentIndex(combos[2]->findData("SPEED"));
        tick->setChecked(true);
        results.check("the chart is told of a change", told == 2, QString::number(told));
        const QJsonObject saved = QJsonDocument::fromJson(chart.settings().toUtf8()).object();
        const auto value = [&](int i) { return Utils::jsonunprotect2(saved["SERIES"].toArray()[i].toObject()["values"].toObject()["$s"].toString()); };
        results.check("each series has its own value", value(0) == "CADENCE" && value(1) == "SPEED", value(0) + " " + value(1));
        results.check("and the chart has those they share", saved["values"].toObject()["$t"].toDouble() == 1 && saved["values"].toObject()["$n"].toDouble() == 0.5);
        combos[2]->setCurrentIndex(combos[2]->findData("POWER"));
        results.check("one put back to the default is not saved", !QJsonDocument::fromJson(chart.settings().toUtf8()).object()["SERIES"].toArray()[1].toObject().contains("values"));
        const QString before = chart.settings();
        chart.applySettings(before);
        results.check("settings are the same once read back", chart.settings() == before);
    }
    chart.applySettings("{\"title\":\"T\",\"type\":1}");
    results.check("a chart without any has no such tab", !tabs->isTabVisible(0));
}

}
#endif
