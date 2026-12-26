// SPDX-License-Identifier: GPL-2.0-or-later
//
// The results of checks, and the checks of pages drawn by R. Those of charts drawn by the
// engine are in engine.h. Included by baseline.cpp, and run by baseline.py --test

struct Results {
    QString chart;
    int failed = 0, passed = 0;
    void check(QString what, bool ok, QString detail = "") {
        (ok ? passed : failed)++;
        fprintf(stdout, "%s\t%s\t%s\t%s\n", ok ? "pass" : "FAIL", chart.toUtf8().constData(), what.toUtf8().constData(), detail.toUtf8().constData());
        fflush(stdout);
    }
} results;

#ifdef GC_WANT_R
READER(RChartContext, Context *RChart::*, &RChart::context)

// a chart that can be asked the name of its recording
struct RecordedChart : public RChart {
    RecordedChart(Context *context) : RChart(context, false) {}
    QString name() const { return recording(); }
};

void testRRemoved(Context *context)
{
    auto kept = [](QString name) {
        rtool->messages.clear();
        rtool->R->parseEvalNT(QString("cat(exists('%1', envir=globalenv()))\n").arg(name));
        QString said = rtool->messages.join("");
        rtool->messages.clear();
        rtool->R->program.clear();
        return said;
    };
    RecordedChart *chart = new RecordedChart(context);
    chart->resize(600, 400);
    chart->show();
    settle(100);
    chart->setScript("plot(1:10)\n");
    chart->runScript();
    QString name = chart->name(), before = kept(name);
    delete chart;
    QString after = kept(name);
    results.check("removing a chart lets go of what R recorded", before.contains("TRUE") && after.contains("FALSE"), before + " then " + after);
}

void testRResize(RChart *chart, QString name)
{
    QString script = chart->getScript();
    auto runs = [&]() { return int(chart->console->toPlainText().count("RAN")); };
    auto picture = [&]() { return chart->canvas->grab().toImage(); };
    chart->setConsole(true);
    settle(500);
    QSplitter *splitter = NULL;
    foreach (QSplitter *s, chart->findChildren<QSplitter*>()) if (s->orientation() == Qt::Horizontal) splitter = s;
    int w = splitter->width();
    auto divide = [&](double part) { splitter->setSizes({ int(w*part), w - int(w*part) }); };

    // wide to start with, so that a page arranged by its shape would change
    divide(0.1);
    settle(500);
    chart->setScript(script + "\ncat('RAN')\n");
    chart->runScript();
    settle(300);
    int before = runs();

    // R has one device for every chart, so draw something else on it first
    RCanvas other(chart->*get(RChartContext()), NULL);
    other.resize(300, 300);
    rtool->canvas = &other;
    rtool->R->parseEvalNT("plot(1:3, main='Other')\n");
    rtool->canvas = NULL;
    rtool->messages.clear();

    bool all = name.endsWith("R_text");
    divide(0.5);
    settle(500);
    QImage replayed = picture();
    results.check("resize lays the page out again, without running the script", !chart->canvas->pageIsStale() && runs() == before);
    chart->runScript();
    settle(300);
    if (name.endsWith("R_base") || name.endsWith("R_grid"))
        results.check("R keeps its first legend or arrangement of panels, until the script runs", replayed != picture());
    else results.check("and as the script would have, whatever else has been drawn", replayed == picture());
    if (!all) { chart->setScript(script); chart->setConsole(false); settle(500); return; }

    before = runs();
    bool waited = true;
    for (int i=0; i<20; i++) { divide(0.2 + i*0.01); settle(30); if (!chart->canvas->pageIsStale()) waited = false; }
    settle(500);
    results.check("it waits while the size is still changing", waited && !chart->canvas->pageIsStale() && runs() == before);

    rtool->R->parseEvalNT("for (n in ls(all.names=TRUE, pattern='^[.]GC[.]page')) assign(n, NULL)\n");
    rtool->messages.clear();
    divide(0.3);
    settle(700);
    results.check("without a recording it runs the script, once", runs() == before+1 && !chart->canvas->pageIsStale(), QString("%1 runs").arg(runs()-before));

    chart->setScript("GC.page(400,300)\n" + script + "\ncat('RAN')\n");
    chart->runScript();
    before = runs();
    divide(0.5);
    settle(500);
    results.check("a script that set its own page size is left alone", runs() == before && chart->canvas->sceneRect().size() == QSizeF(400,300));

    chart->setScript(script);
    chart->setConsole(false);
    settle(500);
}
#endif

void test(QString name, GcChartWindow *chart, Context *context)
{
    settle(500);
    results.chart = name;
#ifdef GC_WANT_R
    if (QRegularExpression("R_(base|text|raster|grid)$").match(name).hasMatch()) {
        testRResize(qobject_cast<RChart*>(chart), name);
        if (name.endsWith("R_text")) testRRemoved(context);
        return;
    }
#endif
    Q_UNUSED(context)
    results.check("has a plot to test", false);
}
