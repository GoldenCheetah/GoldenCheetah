// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_host_h
#define GC_baseline_host_h

// Checks what ChartHost does for a chart, see section 10.3 of doc/agents/CHARTING.md.
// Included by baseline.cpp.

#include "ChartHost.h"
#include "UserChartWindow.h"

namespace {

// what a chart is about, before, while and after comparing
void testSubjects(Perspective *page, Context *context, bool dates, std::function<void()> compare)
{
    results.chart = dates ? "trends host" : "activities host";
    GcChartWindow *chart = page->findChild<UserChartWindow*>();
    ChartHost *host = chart->host();
    GcChartWindow *ignores = NULL;
    foreach (GcChartWindow *w, page->findChildren<GcChartWindow*>()) if (ChartHost::compares(int(w->type())) == (dates ? ChartHost::IgnoresDates : ChartHost::IgnoresIntervals)) ignores = w;
    if (!ignores) qFatal("there is no chart that ignores compare");
    if (dates) {
        QStringList titles;
        foreach (GcChartWindow *w, page->findChildren<GcChartWindow*>()) titles << w->property("title").toString();
        results.check("a chart that is gone is left out of a saved layout, and those after it are there", !titles.contains("Gone") && titles.contains("Ignores") && titles.contains("Zones"), titles.join(", "));
    }
    auto notice = [&]() { QLabel *l = ignores->findChild<QLabel*>("compareNotice"); return l && !l->isHidden(); };

    const SubjectSet one = host->subjects(dates);
    results.check("one subject when not comparing", !one.comparing && one.subjects.count() == 1 && one.baseline == one.subjects[0].id && one.subjects[0].row == -1
                  && one.subjects[0].athlete == context && (dates ? one.subjects[0].from == chart->dateRange().from : one.subjects[0].id == chart->rideItem()->fileName),
                  one.baseline);
    results.check("and no notice", !notice());

    compare();
    settle(300);
    const SubjectSet all = host->subjects(dates);
    const int count = dates ? context->compareDateRanges.count() : context->compareIntervals.count();
    bool same = all.comparing && all.subjects.count() == count;
    QSet<QString> ids;
    for (int i=0; same && i<count; i++) {
        const ChartSubject &s = all.subjects[i];
        ids << s.id;
        same = s.row == i && s.athlete && (dates ? s.label == context->compareDateRanges[i].name && s.color == context->compareDateRanges[i].color
                                                   && s.from == context->compareDateRanges[i].start && s.to == context->compareDateRanges[i].end
                                                 : s.label == context->compareIntervals[i].name && s.color == context->compareIntervals[i].color);
    }
    results.check("a subject for each row of the compare pane", same && ids.count() == count && all.baseline == all.subjects[0].id && all.generation > one.generation, QString("%1 subjects").arg(all.subjects.count()));
    results.check("a chart that ignores compare says so", notice());
    results.check("and has one subject still", ignores->host()->subjects(dates).subjects.count() <= 1 && !chart->findChild<QLabel*>("compareNotice"));

    auto tick = [&](bool on) { if (dates) context->compareDateRanges[0].setChecked(on); else context->compareIntervals[0].setChecked(on); };
    tick(false);
    results.check("but not for one that is not ticked", host->subjects(dates).subjects.count() == count-1);
    tick(true);

    context->notifyCompareIntervals(false);
    context->notifyCompareDateRanges(false);
    settle(300);
    results.check("one subject again, and no notice", host->subjects(dates).subjects.count() == 1 && !notice());
}

// a hidden chart hears about changes once, when it is shown
void testVisibility(Context *context)
{
    results.chart = "host";
    QWidget page;
    page.resize(300, 200);
    page.show();
    GcChartWindow *chart = new GcChartWindow(context);
    chart->setParent(&page);
    chart->host()->watch(ChartHost::Filters | ChartHost::PerspectiveFilter | ChartHost::PerspectiveChanged);
    QList<int> heard;
    QObject::connect(chart->host(), &ChartHost::changed, chart, [&](int what) { heard << what; });

    chart->show();
    settle(100);
    chart->notifyPerspectiveFilterChanged("");
    results.check("a chart that can be seen is told at once", heard == QList<int>{ ChartHost::PerspectiveFilter });
    chart->setDateRange(DateRange());
    results.check("and only of what it watches", heard.count() == 1);

    heard.clear();
    chart->hide();
    chart->notifyPerspectiveFilterChanged("");
    emit context->filterChanged();
    chart->notifyPerspectiveFilterChanged("");
    results.check("a hidden chart is not told", heard.isEmpty());
    chart->show();
    settle(100);
    const int both = ChartHost::Filters | ChartHost::PerspectiveFilter | ChartHost::Stale;
    results.check("until it is shown, and then once", heard == QList<int>{ both }, QString("told %1").arg(QDebug::toString(heard)));

    heard.clear();
    chart->hide();
    chart->notifyPerspectiveFilterChanged("");
    chart->show();
    chart->notifyPerspectiveChanged(NULL);
    settle(100);
    results.check("nor twice if something changes as it is shown", heard == QList<int>{ ChartHost::PerspectiveChanged | ChartHost::PerspectiveFilter | ChartHost::Stale }, QString("told %1").arg(QDebug::toString(heard)));

    heard.clear();
    chart->hide();
    chart->show();
    settle(100);
    results.check("nor at all when nothing changed", heard.isEmpty());

    // values change many times in a row
    heard.clear();
    chart->host()->watch(ChartHost::Values);
    chart->host()->setPause(1000); // so long that a busy computer is not late for what comes before it
    for (int i=0; i<20; i++) context->notifyRefreshUpdate(QDate());
    results.check("a chart is not told of values before all else has been", heard.isEmpty());
    settle(100);
    results.check("then of the first", heard == QList<int>{ ChartHost::Values }, QString("told %1").arg(QDebug::toString(heard)));
    for (int i=0; i<20; i++) context->notifyRefreshUpdate(QDate());
    settle(100);
    results.check("not of those that follow at once", heard.count() == 1);
    settle(1000);
    results.check("but once for all of them, after a pause", heard.count() == 2, QString("told %1").arg(QDebug::toString(heard)));
    context->notifyRefreshUpdate(QDate());
    context->notifyRefreshEnd();
    settle(50);
    results.check("and without one when it has ended", heard.count() == 3, QString("told %1").arg(QDebug::toString(heard)));
    settle(1100);
    results.check("which is the last", heard.count() == 3, QString("told %1").arg(QDebug::toString(heard)));
}

}

#endif
