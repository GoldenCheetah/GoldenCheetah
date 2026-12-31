// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_baseline_settings_h
#define GC_baseline_settings_h

// The checks of the settings of a User Chart, made as the user would. Included by baseline.cpp.

#include "ChartSettings.h"
#include "DataFilterEdit.h"
#include "UserChart.h"
#include "ChartCurves.h"
#include "ChartOptions.h"
#include "ChartKinds.h"
#include "UserChartWindow.h"
#include "AddTileWizard.h"
#include <QCommandLinkButton>

#include <QTimer>

READER(UserChartAxes, QList<GenericAxisInfo> UserChart::*, &UserChart::axisinfo)

namespace {

template <class T> T *labelled(QWidget *in, const QString &label)
{
    for (QFormLayout *form : in->findChildren<QFormLayout*>())
        for (T *w : in->findChildren<T*>())
            if (QLabel *l = qobject_cast<QLabel*>(form->labelForField(w))) if (l->text() == label) return w;
    return NULL;
}

template <class T> T *titled(QWidget *in, const QString &text)
{
    for (T *w : in->findChildren<T*>()) if (QString(w->text()).remove("&") == text) return w;
    return NULL;
}

// a control does this, and that is done with the window it opens
void inWindow(const std::function<void()> &control, const std::function<void(EditUserSeriesDialog*)> &that)
{
    QTimer::singleShot(0, qApp, [that]() {
        EditUserSeriesDialog *dialog = qobject_cast<EditUserSeriesDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        that(dialog);
        if (dialog->isVisible()) dialog->reject();
    });
    control();
}

void testSettings(Context *context, Results &results)
{
    const auto json = [](QString s) { return s.replace("\"", ":qu:"); };
    {
        QStringList differ;
        for (const QString &symbol : RideMetricFactory::instance().allMetrics()) {
            const RideMetric *metric = RideMetricFactory::instance().rideMetric(symbol);
            if (ChartNames::isTime(FormulaParameter::Metric, DataFilter::nameOf(metric)) != metric->isTime()) differ << symbol;
        }
        results.check("a chart takes the metrics that are times as times", differ.isEmpty(), differ.join(", "));
    }
    UserChart chart(NULL, context, true);
    chart.resize(500, 400);
    chart.show();
    UserChartSettings *settings = chart.settingsTool();
    QTabWidget *tabs = settings->findChild<QTabWidget*>();
    QStringList names;
    for (int i=0; i<tabs->count(); i++) names << tabs->tabText(i);
    results.check("the pages", names.join(" ") == "Chart Type Data Dates && Filter Axes && Layout Formula", names.join(" "));

    UserChartSeriesList *curves = settings->findChild<UserChartSeriesList*>("curves"), *all = NULL;
    for (UserChartSeriesList *list : settings->findChildren<UserChartSeriesList*>()) if (list != curves) all = list;
    const auto series = [&](int i) { return (chart.*get(UserChartSeries())).value(i); };
    const auto count = [&]() { return (chart.*get(UserChartSeries())).count(); };
    const auto axis = [&](const QString &name) {
        for (const GenericAxisInfo &a : chart.*get(UserChartAxes())) if (a.name == name) return int(a.type);
        return -1;
    };

    chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"parameters\":\"%2\"}").arg(GC_CHART_LINE).arg(json("{ parameters { $group <- period(\"Group by\", week); } }")));
    chart.setDateRange(DateRange(QDate(2026,6,22), QDate(2026,12,31), "Season"));
    results.check("a chart without a curve has the list, to add one", !curves->isHidden());

    // the first
    inWindow([&]() { emit curves->added(); }, [&](EditUserSeriesDialog *d) {
        settle(50);
        d->grab().save(out.filePath("add.png"));
        results.check("the list of metrics is open", d->findChild<DataPicker*>() && d->findChild<QTreeWidget*>()->isVisible());
        results.check("and the formula is not", !d->findChild<DataFilterEdit*>()->isVisible());
        results.check("the name is what it shows", labelled<QLineEdit>(d, "Name")->text() == "Distance", labelled<QLineEdit>(d, "Name")->text());
        titled<QPushButton>(d, "OK")->click();
    });
    results.check("a curve is added", count() == 1 && series(0).name == "Distance" && series(0).yname == "km" && series(0).draw == GC_CHART_BAR, series(0).name + ", " + series(0).yname);
    results.check("it groups as the chart does", series(0).string1.contains("$group"));

    // the second is something else, and is changed
    inWindow([&]() { emit curves->added(); }, [&](EditUserSeriesDialog *d) {
        DataPicker *picker = d->findChild<DataPicker*>();
        QLineEdit *name = labelled<QLineEdit>(d, "Name");
        results.check("another curve is not of the same", name->text() == "Duration", name->text());
        QLineEdit *search = picker->findChild<QLineEdit*>();
        search->setText("aver pow");
        int left = 0, wrong = 0;
        QTreeWidget *list = picker->findChild<QTreeWidget*>();
        for (int i=0; i<list->topLevelItemCount(); i++) {
            const QString metric = list->topLevelItem(i)->text(0).toLower();
            left += !list->topLevelItem(i)->isHidden();
            wrong += list->topLevelItem(i)->isHidden() == (metric.contains("aver") && metric.contains("pow"));
        }
        results.check("a search leaves those with the words", left > 0 && !wrong, QString::number(left));
        search->setText("average heart");
        emit search->returnPressed();
        results.check("name, units and drawing follow the metric", name->text() == "Average Heart Rate" && labelled<QLineEdit>(d, "Y units")->text() == "bpm"
                                                                    && labelled<QComboBox>(d, "Draw as")->currentData() == GC_CHART_LINE, name->text());
        settle(50);
        d->grab().save(out.filePath("search.png"));
        titled<QPushButton>(d, "OK")->click();
    });
    results.check("the second has its own axis", count() == 2 && series(1).yname == "bpm" && series(1).color != series(0).color && axis("bpm") >= 0);

    // whatever size it is, nothing on a tab is squashed, and the dialog of a tab may be made larger
    for (const QSize &size : { QSize(480, 500), QSize(660, 800) }) {
        settings->resize(size);
        QStringList low;
        for (int i=0; i<tabs->count(); i++) {
            tabs->setCurrentIndex(i);
            settle(50);
            foreach (QWidget *w, tabs->currentWidget()->findChildren<QWidget*>())
                if (w->isVisible() && (qobject_cast<QLineEdit*>(w) || qobject_cast<QCheckBox*>(w) || qobject_cast<QComboBox*>(w) || qobject_cast<QLabel*>(w)) && w->height() < w->minimumSizeHint().height())
                    low << QString("%1 on %2, %3 of %4").arg(w->metaObject()->className(), tabs->tabText(i)).arg(w->height()).arg(w->minimumSizeHint().height());
            settings->grab().save(out.filePath(QString("size%1-page%2.png").arg(size.width()).arg(i)));
        }
        results.check(QString("nothing is squashed at %1 by %2").arg(size.width()).arg(size.height()), low.isEmpty(), low.join(", "));
    }
    if (QSlider *slider = settings->findChild<QSlider*>()) {
        const int was = slider->value();
        QWheelEvent e(slider->rect().center(), slider->mapToGlobal(slider->rect().center()), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(slider, &e);
        results.check("scrolling a page of settings does not change them", slider->value() == was);
    }
    int dialogs = 0, capped = 0;
    foreach (QWidget *w, QApplication::allWidgets()) if (ChartSettings *one = qobject_cast<ChartSettings*>(w)) { dialogs++; capped += one->maximumHeight() < QWIDGETSIZE_MAX || one->maximumWidth() < QWIDGETSIZE_MAX; }
    results.check("the dialog can be made larger", dialogs && !capped, QString("%1 of %2 can't").arg(capped).arg(dialogs));

    // a curve of an old chart that can't be seen is drawn, and one that is made so now stays so
    for (const bool old : { true, false }) for (const int opacity : { 1, 2, 40, 100 }) {
        GenericChartInfo info;
        QList<GenericSeriesInfo> some;
        QList<GenericAxisInfo> none;
        UserChart::read(QString("{\"type\":1,\"SERIES\":[{\"name\":\"A\",\"opacity\":%1%2}]}").arg(opacity).arg(old ? ",\"opengl\":true" : ""), info, some, none);
        const QString saved = UserChart::write(info, some, none);
        const int was = some[0].opacity;
        UserChart::read(saved, info, some, none);
        const int expected = old && opacity == 1 ? 100 : opacity;
        results.check(QString("an opacity of %1 in %2 chart").arg(opacity).arg(old ? "an old" : "a new"), was == expected && some[0].opacity == expected && !saved.contains("opengl"), QString("%1, then %2").arg(was).arg(some[0].opacity));
    }

    settings->resize(480, 640);
    for (int i=0; i<tabs->count(); i++) {
        tabs->setCurrentIndex(i);
        settings->grab().save(out.filePath(QString("page%1.png").arg(i)));
    }
    chart.grab().save(out.filePath("chart.png"));

    // what is typed is kept
    inWindow([&]() { emit curves->edited(1); }, [&](EditUserSeriesDialog *d) {
        QLineEdit *name = labelled<QLineEdit>(d, "Name");
        name->setText("Heart");
        emit name->textEdited("Heart");
        d->findChild<DataPicker*>()->choose("Average_Power");
        results.check("a name that was typed is kept", name->text() == "Heart" && labelled<QLineEdit>(d, "Y units")->text() == "watts", name->text());
        titled<QPushButton>(d, "Undo My Style")->click();
        results.check("until it is undone", name->text() == "Average Power", name->text());
        emit name->textEdited("Mine");
        titled<QPushButton>(d, "OK")->click();
    });
    results.check("and saved", series(1).name == "Mine" && series(1).nameis == "" && series(1).yname == "watts", series(1).name);
    const QString saved = chart.settings();
    inWindow([&]() { emit curves->edited(1); }, [&](EditUserSeriesDialog *d) {
        d->findChild<DataPicker*>()->choose("Distance");
        titled<QPushButton>(d, "Cancel")->click();
    });
    results.check("cancel changes nothing", chart.settings() == saved);
    chart.applySettings(saved);
    results.check("settings are the same once read back", chart.settings() == saved);

    // The chart may be drawn again while the window is open, which makes another program. The one before goes
    // after that, or both could be at the same address
    void *drawn = NULL;
    inWindow([&]() { emit curves->edited(1); }, [&](EditUserSeriesDialog *d) {
        void *&data = (chart.*get(UserChartSeries()))[1].user1;
        UserChartData *before = static_cast<UserChartData*>(data);
        data = NULL;
        chart.refresh();
        drawn = data;
        delete before;
        chart.hide(); // so that it is not drawn once more
        titled<QPushButton>(d, "OK")->click();
    });
    results.check("a curve that was drawn while it was edited keeps what was drawn", drawn && series(1).user1 == drawn);
    (chart.*get(UserChartSeries()))[1].user1 = drawn;
    chart.show();
    chart.refresh();

    // times
    inWindow([&]() { emit curves->edited(0); }, [&](EditUserSeriesDialog *d) {
        d->findChild<DataPicker*>()->choose("Duration");
        titled<QPushButton>(d, "OK")->click();
    });
    results.check("a time is shown as one", axis("Time") == GenericAxisInfo::TIME, QString::number(axis("Time")));
    results.check("a pace is in minutes and seconds", ChartNames::isMinutes(FormulaParameter::Metric, "Pace") && !ChartNames::isMinutes(FormulaParameter::Metric, "Average_Power")
                                                       && !ChartNames::isMinutes(FormulaParameter::Series, "POWER"));

    emit all->duplicated(0);
    results.check("two of the same have two names", count() == 3 && series(2).name == "Duration (2)", series(2).name);
    emit all->moved(2, 0);
    results.check("one moved up is first", series(0).name == "Duration" && series(1).name == "Duration (2)", series(0).name + ", " + series(1).name);
    emit curves->removed(0);
    results.check("one is removed, and the other has its name", count() == 2 && series(0).name == "Duration", series(0).name);

    // what else a curve can be of, each as it is to begin with
    {
        const QString before = chart.settings();
        const QList<ChartCurve> kinds = ChartCurve::all(context, "$group");
        const auto choose = [&](EditUserSeriesDialog *d, int i) {
            QComboBox *kind = labelled<QComboBox>(d, "Curve of");
            kind->setCurrentIndex(i);
            emit kind->activated(i);
        };
        QStringList wrong, offered;
        for (int i=0; i<kinds.count(); i++) {
            chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"parameters\":\"%2\"}").arg(GC_CHART_LINE).arg(json("{ parameters { $group <- period(\"Group by\", week); } }")));
            offered << kinds[i].name;
            inWindow([&]() { emit curves->added(); }, [&](EditUserSeriesDialog *d) {
                choose(d, i);
                settle(50);
                d->grab().save(out.filePath(QString("kind%1.png").arg(i)));
                if (labelled<QLineEdit>(d, "Name")->text() != kinds[i].series.name) wrong << kinds[i].name + " is called " + labelled<QLineEdit>(d, "Name")->text();
                if (titled<QPushButton>(d, "Undo My Style")->isVisible()) wrong << kinds[i].name + " has a style to undo";
                titled<QPushButton>(d, "OK")->click();
            });
            settle(50);
            const GenericSeriesInfo s = series(0);
            UserChartData *data = static_cast<UserChartData*>(s.user1);
            const int some = std::count_if(s.yseries.constBegin(), s.yseries.constEnd(), [](double v) { return std::isfinite(v) && v != 0; });
            if (count() != 1 || s.string1 != kinds[i].series.string1 || s.name.contains("$") || s.yname.contains("$") || s.yname.isEmpty() || !data || data->program->getErrors().count())
                wrong << kinds[i].name + ": " + s.name + ", " + s.yname + ", " + (data ? data->program->getErrors().join(" ") : "no data");
            if (kinds[i].kind != ChartCurve::Measure && !some) wrong << kinds[i].name + " has nothing";
            const QString saved = chart.settings();
            chart.applySettings(saved);
            if (chart.settings() != saved) wrong << kinds[i].name + " is not saved as it was";
        }
        results.check("a curve can be of all that LTM had, without a formula", wrong.isEmpty() && kinds.count() >= 8, offered.join(", ") + ": " + wrong.join("; "));

        // the next one is a metric, whatever is there, and one of a kind has its own style
        chart.applySettings(QString("{\"title\":\"T\",\"type\":%1,\"parameters\":\"%2\"}").arg(GC_CHART_LINE).arg(json("{ parameters { $group <- period(\"Group by\", month); } }")));
        inWindow([&]() { emit curves->added(); }, [&](EditUserSeriesDialog *d) {
            choose(d, ChartCurve::Stress);
            QComboBox *show = labelled<QComboBox>(d, "Show");
            show->setCurrentIndex(show->findData("sb"));
            d->findChild<DataPicker*>()->choose("Duration");
            results.check("it is called what was chosen", labelled<QLineEdit>(d, "Name")->text() == "Duration Stress Balance", labelled<QLineEdit>(d, "Name")->text());
            results.check("and is still a line", labelled<QComboBox>(d, "Draw as")->currentData() == GC_CHART_LINE);
            emit labelled<QLineEdit>(d, "Name")->textEdited("Mine");
            const bool undo = titled<QPushButton>(d, "Undo My Style")->isVisible();
            titled<QPushButton>(d, "Undo My Style")->click();
            results.check("and goes back to that", undo && labelled<QLineEdit>(d, "Name")->text() == "Duration Stress Balance" && labelled<QLineEdit>(d, "Y units")->text() == "Stress", labelled<QLineEdit>(d, "Name")->text());
            titled<QPushButton>(d, "OK")->click();
        });
        results.check("an axis of stress is of numbers, whatever the metric", axis("Stress") == GenericAxisInfo::CONTINUOUS && series(0).values.value("$show") == "sb", QString::number(axis("Stress")));
        inWindow([&]() { emit curves->added(); }, [&](EditUserSeriesDialog *d) {
            results.check("another is of a metric", labelled<QComboBox>(d, "Curve of")->currentIndex() == ChartCurve::Metric && labelled<QLineEdit>(d, "Name")->text() == "Distance", labelled<QLineEdit>(d, "Name")->text());
            titled<QPushButton>(d, "OK")->click();
        });
        inWindow([&]() { emit curves->edited(0); }, [&](EditUserSeriesDialog *d) {
            results.check("what it is of is seen when it is edited", labelled<QComboBox>(d, "Curve of")->currentIndex() == ChartCurve::Stress && labelled<QComboBox>(d, "Show")->currentData() == "sb");
            choose(d, ChartCurve::Metric);
            titled<QPushButton>(d, "OK")->click();
        });
        results.check("and can be changed", count() == 2 && series(0).name.startsWith("Distance") && series(0).draw == GC_CHART_BAR, series(0).name);
        inWindow([&]() { emit all->added(); }, [&](EditUserSeriesDialog *d) {
            results.check("a formula of your own is none of them", !labelled<QComboBox>(d, "Curve of")->isVisible());
        });
        chart.applySettings(before);
    }

    // a formula that is changed
    inWindow([&]() { emit all->edited(0); }, [&](EditUserSeriesDialog *d) {
        DataFilterEdit *program = d->findChild<DataFilterEdit*>();
        titled<QPushButton>(d, "Formula")->click();
        results.check("the formula is shown when asked for", program->isVisible());
        program->setPlainText("{ parameters { $metric <- metric(\"Metric\", Distance); $n <- number(\"Number\", 5, 1, 9); } x { trend(date, $group); } y { trend($metric, $group) * $n; } }");
        settle(600);
        results.check("what it declares has a control at once", labelled<QDoubleSpinBox>(d, "Number") != NULL);
        d->grab().save(out.filePath("formula.png"));
    });

    // empty weeks
    const auto points = [&](bool skip, int draw) {
        chart.applySettings(QString("{\"title\":\"T\",\"type\":1,\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"line\":1,\"draw\":%1,\"skipzeros\":%2,\"program\":\"{ x { c(1,2,3); } y { c(5,0,7); } }\"}]}").arg(draw).arg(skip ? "true" : "false"));
        chart.setDateRange(DateRange(QDate(2026,6,22), QDate(2026,12,31), "Season"));
        settle(50);
        ChartEngine::ChartView *view = chart.findChild<ChartEngine::ChartView*>();
        return view ? int(view->scene(0)->spec().series.value(0).data->column(1)->count()) : -1;
    };
    results.check("a line can leave out zeros", points(true, GC_CHART_LINE) == 2 && points(false, GC_CHART_LINE) == 3);

    chart.applySettings("{\"title\":\"T\",\"type\":1,\"SERIES\":[{\"name\":\"A\",\"xname\":\"x\",\"yname\":\"y\",\"program\":\"{ x { 1; } y { 2; } }\"}]}");
    results.check("a chart whose series have no options lists them with the formulas", curves->isHidden() && !all->isHidden());
}

// says what it was asked for
class Marked : public QTranslator
{
    public:
        QString translate(const char *context, const char *text, const char *, int) const override { return !strcmp(context, "ChartKind") ? QString("~%1").arg(text) : QString(); }
        bool isEmpty() const override { return false; }
};

// the kinds of chart, chosen from pictures
void testKinds(Context *context, RideItem *ride, Results &results)
{
    // what they say is translated as they are read, and nothing else of their programs is
    {
        Marked marked;
        QCoreApplication::installTranslator(&marked);
        const ChartKind kind = ChartKind::read(":/charts/trends-breakdown.gchart"), scatter = ChartKind::read(":/charts/analysis-scatter.gchart");
        QCoreApplication::removeTranslator(&marked);
        const ChartMade made = kind.make();
        results.check("the words of a kind of chart are translated", kind.name == "~Breakdown" && kind.about.startsWith("~") && made.parameters.contains("metric(\"~Metric\", Duration)")
                                                                     && made.series[0].string1.contains("\"~other\"") && scatter.make().series[0].nameis == "~$y v $x", made.parameters);
        QString plain = made.series[0].string1;
        results.check("and the rest is as it was", plain.replace("~", "") == ChartKind::read(":/charts/trends-breakdown.gchart").make().series[0].string1 && made.series[0].nameis.endsWith("$metric"), made.series[0].nameis);
        results.check("a file that is not a kind of chart isn't one", ChartKind::read(":/charts/overview-trends.gchart").id == "" && ChartKind::read(":/charts/none.gchart").id == "");
    }
    const DateRange season(QDate(2026,6,22), QDate(2026,12,31), "Season");
    for (bool rangemode : { false, true }) {
        const QString view = rangemode ? "trends" : "activities";
        const auto check = [&](const QString &what, bool ok, const QString &got = QString()) { results.check(qPrintable(view + ": " + what), ok, got); };
        UserChart chart(NULL, context, rangemode);
        chart.resize(700, 450);
        chart.show();
        if (rangemode) chart.setDateRange(season);
        else chart.setRide(ride);
        UserChartSettings *settings = chart.settingsTool();
        settings->resize(560, 700);
        settings->show();
        QStringList told;
        QObject::connect(&chart, &UserChart::kindChanged, &chart, [&](const QString &from, const QString &to) { told << from + ">" + to; });
        const auto button = [&](const QString &id) {
            // on the first page, or the tab
            ChartKindButton *found = NULL;
            for (ChartKindButton *b : settings->findChildren<ChartKindButton*>()) if (b->kind.id == id && (!found || b->isVisible())) found = b;
            return found;
        };
        ChartKindPicker *picker = settings->findChild<ChartKindPicker*>("kinds");
        QTabWidget *tabs = settings->findChild<QTabWidget*>();
        const auto type = [&]() { tabs->setCurrentIndex(0); };
        const auto press = [&](const QString &text) { titled<QPushButton>(settings, text)->click(); };
        const auto series = [&]() { return chart.*get(UserChartSeries()); };
        const auto shown = [&](const QString &text) {
            for (QLabel *l : settings->findChildren<QLabel*>()) if (l->isVisible() && l->text().contains(text)) return true;
            return false;
        };

        chart.applySettings("{\"title\":\"\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1}");
        settle(50);
        check("a new chart asks what kind it is, and nothing else", !tabs->isVisible() && button("scatter")->isVisible());
        settings->grab().save(out.filePath(view + "-kinds.png"));

        // every kind draws something, and is the same when read back
        QStringList ids;
        for (const ChartKind &kind : ChartKind::all(rangemode)) ids << kind.id;
        for (const QString &id : ids) {
            chart.applySettings("{\"title\":\"\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1}");
            button(id)->click();
            settle(200);
            QStringList counts;
            bool drawn = true;
            for (const GenericSeriesInfo &s : series()) {
                counts << QString("%1 (%2) %3 of %4").arg(s.name, s.yname).arg(s.yseries.count()).arg(s.xname);
                double most = 0;
                for (double y : s.yseries) most = qMax(most, y);
                const bool nothing = s.name == "Selected intervals" || s.name == "Joined" || (id == "durations" && (s.name == "Best efforts" || s.name.contains(" tests") || s.name.startsWith("Tests "))); // as none is, they are not, and there are none
                drawn &= (nothing || (s.yseries.count() > (id == "breakdown" ? 0 : 1) && most > 0)) && !s.name.contains("$") && !s.xname.contains("$") && !s.yname.contains("$") && s.name != "";
            }
            const QString name = id == "" ? "own" : id;
            check(name + " draws", drawn && series().count() > 0, counts.join(", "));
            check(name + " goes on to its data, or formula", tabs->isVisible() && tabs->tabText(tabs->currentIndex()) == (id == "" ? "Formula" : "Data"), tabs->tabText(tabs->currentIndex()));
            chart.grab().save(out.filePath(view + "-" + name + ".png"));
            tabs->setCurrentIndex(1);
            settings->grab().save(out.filePath(view + "-" + name + "-data.png"));
            const QString saved = chart.settings();
            chart.applySettings(saved);
            check(name + " is the same once read back", chart.settings() == saved);
            const ChartKind kind = ChartKind::find(id, rangemode);
            check(name + " has no formula of the user's", !kind.written(kind.make()) && kind.chosen(kind.make()).isEmpty());
        }

        // from one to another, with what was chosen
        told.clear();
        chart.applySettings("{\"title\":\"\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1}");
        button("histogram")->click();
        check("it says what it is", told.value(0) == ">Histogram" && tabs->tabText(0) == "Chart Type", told.join(" "));
        type();
        check("the first tab has all of them, and marks it", picker->isVisible() && button("histogram")->isChecked() && !shown("are replaced"));
        settle(50);
        settings->grab().save(out.filePath(view + "-change.png"));
        button("histogram")->click();
        check("choosing it again does nothing", told.count() == 1 && button("histogram")->isChecked());
        button("scatter")->click();
        check("what was not chosen is not kept", shown("No data was kept"));
        press("Undo");
        check("undo puts it back", button("histogram")->isChecked() && !shown("Changed from") && told.last() == "Scatter>Histogram", told.last());

        tabs->setCurrentIndex(1);
        settings->findChild<ChartOptions*>()->findChild<DataPicker*>()->choose("HEARTRATE");
        const QString before = chart.settings();
        type();
        button("scatter")->click();
        settle(100);
        const QString heart = rangemode ? "Average Heart Rate (bpm)" : "Heartrate (bpm)"; // the axis has the units too
        check("what was chosen is", shown("Kept " + ChartNames::title(rangemode ? FormulaParameter::Metric : FormulaParameter::Series, rangemode ? "Average_Heart_Rate" : "HEARTRATE")), series()[0].name);
        check("on the y axis", series()[0].yname == heart, series()[0].yname);
        settings->grab().save(out.filePath(view + "-changed.png"));
        press("Undo");
        check("and undo has it too", chart.settings() == before);

        // zones, and back
        type();
        button("zones")->click();
        check("the zones are of it", series()[0].name == "Heart rate", series()[0].name);
        type();
        button("histogram")->click();
        check("and it is still there after", series()[0].name.startsWith("Heart"), series()[0].name);
        // one that is written is warned of
        chart.*get(UserChartSeries()) = QList<GenericSeriesInfo>();
        {
            // what would do nothing is off, and says why
            const QString blank = "{\"title\":\"\",\"type\":1,\"legendpos\":2,\"orientation\":2,\"scale\":1}";
            const auto box = [&](const QString &text) { for (QCheckBox *b : settings->findChildren<QCheckBox*>()) if (b->isVisible() && b->text() == text) return b; return (QCheckBox*)NULL; };
            const auto data = [&]() { for (int i=0; i<tabs->count(); i++) if (tabs->tabText(i) == "Data") tabs->setCurrentIndex(i); settle(50); };
            chart.applySettings(blank);
            button("zones")->click();
            data();
            const QString three = "Polarized, in three zones", limits = "Show the limits of each zone";
            QComboBox *of = NULL;
            for (QComboBox *c : settings->findChildren<QComboBox*>()) if (c->isVisible() && c->findText("W'bal") >= 0) of = c;
            const bool found = of && box(three) && box(limits);
            check("the options of zones are there", found);
            if (found) {
                check("all of them can be set to begin with", box(three)->isEnabled() && box(limits)->isEnabled() && !shown("Not for") && !shown("Not with"));
                of->setCurrentIndex(of->findText("W'bal"));
                settle(50);
                settings->grab().save(out.filePath(view + "-off.png"));
                check("those that would do nothing are off, and say why", !box(three)->isEnabled() && box(limits)->isEnabled() && shown("Not for W'bal") && !shown("Not with"));
                of->setCurrentIndex(of->findText("Power"));
                box(three)->setChecked(true);
                settle(50);
                check("and are on again when they would", box(three)->isEnabled() && !box(limits)->isEnabled() && box(limits)->isChecked() && !shown("Not for") && shown("Not with \"" + three + "\""));
                box(three)->setChecked(false);
            }
            chart.applySettings(blank);
            button("histogram")->click();
            data();
            DataPicker *picker = settings->findChild<DataPicker*>();
            for (DataPicker *p : settings->findChildren<DataPicker*>()) if (p->isVisible()) picker = p;
            QCheckBox *shade = box("Shade zones");
            check("power has zones to shade", shade && shade->isEnabled());
            if (shade && picker) {
                picker->choose("CADENCE");
                settle(50);
                shade = box("Shade zones");
                check("and cadence has none", shade && !shade->isEnabled() && shown("Not for Cadence"));
                settings->grab().save(out.filePath(view + "-shade.png"));
            }
        }

        chart.applySettings(QString(before).replace("any ? time", "any ? time*2"));
        type();
        check("a changed formula is warned of", shown("are replaced"));
    }

    // as the menu does it
    GcChartWindow *added = NULL;
    GcWindowDialog *dialog = new GcWindowDialog(GcWindowTypes::UserAnalysis, context, &added);
    QTimer::singleShot(0, dialog, [&]() {
        settle(100);
        dialog->grab().save(out.filePath("new-kinds.png"));
        results.check("the first page has only the kinds", !titled<QPushButton>(dialog, "OK")->isVisible() && !dialog->findChild<UserChartWindow*>()->isVisible());
        for (ChartKindButton *b : dialog->findChildren<ChartKindButton*>()) if (b->kind.id == "scatter" && b->isVisible()) b->click();
        settle(300);
        dialog->grab().save(out.filePath("new.png"));
        UserChart *made = dialog->findChild<UserChart*>();
        results.check("and then there is the chart, with something in it", made->isVisible() && (made->*get(UserChartSeries()))[0].yseries.count() > 1);
        titled<QPushButton>(dialog, "OK")->click();
    });
    dialog->exec();
    results.check("a new chart is called what it is", added && added->title() == "Scatter", added ? added->title() : "none");
    delete added;
    dialog->deleteLater();

    // the menu that leads there
    QMenu menu;
    context->mainWindow->setChartMenu(&menu);
    results.check("a chart is the first thing to add", menu.actions().count() > 1 && menu.actions()[0]->text().trimmed() == "Chart...", menu.actions().value(0) ? menu.actions()[0]->text() : "none");
    QStringList titles;
    for (GcWinID id : { GcWindowTypes::UserTrends, GcWindowTypes::UserAnalysis, GcWindowTypes::UserPlan }) titles << GcWindowRegistry::title(id);
    results.check("each view has its own", QSet<QString>(titles.begin(), titles.end()).count() == 3, titles.join("|"));

    // and a tile
    ChartSpace *space = NULL;
    for (ChartSpace *x : context->mainWindow->findChildren<ChartSpace*>()) if (x->scope & OverviewScope::ANALYSIS) space = x;
    ChartSpaceItem *tile = NULL;
    AddTileWizard *wizard = space ? new AddTileWizard(context, space, space->scope, tile) : NULL;
    if (wizard) {
        const int before = space->allItems().count();
        wizard->show();
        settle(100);
        for (QCommandLinkButton *b : wizard->findChildren<QCommandLinkButton*>()) if (b->text() == "User Chart") { b->click(); break; }
        settle(200);
        wizard->grab().save(out.filePath("tile-kinds.png"));
        results.check("a tile asks too, before going on", wizard->currentId() == 2 && !wizard->button(QWizard::NextButton)->isEnabled());
        for (ChartKindButton *b : wizard->findChildren<ChartKindButton*>()) if (b->kind.id == "histogram" && b->isVisible()) { b->click(); break; }
        settle(200);
        wizard->grab().save(out.filePath("tile.png"));
        results.check("and goes on once it has one", wizard->button(QWizard::NextButton)->isEnabled());
        wizard->next();
        settle(100);
        wizard->button(QWizard::FinishButton)->click();
        settle(400);
        const auto items = space->allItems();
        bool found = false;
        for (ChartSpaceItem *item : items) found |= item->type == OverviewItemType::USERCHART && item->name == "Histogram";
        results.check("the tile is added, and called what it is", items.count() == before+1 && found, QString("%1 to %2").arg(before).arg(items.count()));
    } else results.check("there is an Overview to add a tile to", false);
}

}
#endif
