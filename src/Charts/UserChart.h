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

#ifndef _GC_UserChart_h
#define _GC_UserChart_h 1

#include "GoldenCheetah.h"
#include "Settings.h"
#include "Context.h"
#include "Athlete.h"
#include "Colors.h"
#include "RCanvas.h"

#include "GenericChart.h"
#include "ChartOptions.h"
#include "ColorButton.h"
#include "DataFilter.h"

// the chart
class ChartSpace;
class UserChartSettings;
class UserChartOverviewItem;
class UserChartWindow;
class ChartHost;
class DataFilterEdit;
class SearchFilterBox;
class UserChart : public QWidget {

    Q_OBJECT

    Q_PROPERTY (Perspective* perspective READ getPerspective WRITE setPerspective USER false)

    friend class ::Leaf; // data filter eval accessing our curve data
    friend class ::UserChartOverviewItem; // get chartinfo.bgcolor
    friend class ::UserChartWindow; // get chartinfo.bgcolor

    public:

        // A formula can take the place of the data that a parameter chooses, for what is not a data series
        struct Instead {
            QString parameter, get, set, name, axis;    // set is the statements, in place of get
            bool operator==(const Instead &) const = default;
        };

        // What is a setting of the chart or its axes, and not of its data
        struct Look {
            int type;                                   // GC_CHART_BAR etc., or 0 for that of its kind
            bool log;                                   // the y axis
            QString color;                              // of the first series, or that of its data
            bool plain;                                 // without a y axis or a legend, as a small tile is
        };

        UserChart(QWidget *parent, Context *context, bool rangemode, QString bg="");

        // config widget, for user to configure the chart
        UserChartSettings *settingsTool() { return settingsTool_; }

        // for read and write of settings via chart properties
        QString settings() const;
        void applySettings(QString);
        static void read(const QString &settings, GenericChartInfo &chart, QList<GenericSeriesInfo> &series, QList<GenericAxisInfo> &axes);

        Perspective *getPerspective() const { return perspective_; }
        void setPerspective(Perspective *x) { perspective_ = x; }
        bool followsPage() const { return chartinfo.pagefilter; } // it leaves out what the page it is on does

        // set background for all charts, legends etc
        void setBackgroundColor(QColor bgcolor);

        // It is for a tile, which draws the charts itself and says whether it can be seen. This widget is
        // then never shown. What it misses meanwhile it is told of again when catchUp() says so
        void setTile(ChartEngine::ChartGroup *group, std::function<bool()> seen);
        void setTileSize(QSizeF size) { chart->setTileSize(size); }
        bool catchUp() { const bool was = missed; missed = false; stale |= was; return was; }

        // of the window it is in, which says what is being compared
        void setHost(const ChartHost *x) { host = x; }
        bool comparing() const;                 // is this chart to show what is being compared?
        bool compared() const { return compared_; } // and does it now?

        // draw again next time a ride is set, even if it is the same one
        void setStale() { stale = true; }

        // number the days, weeks, months or years, and back to the first day of one
        long groupForDate(int groupby, QDate date);
        QDate dateForGroup(int groupby, long);

    signals:
        void userChartConfigChanged();
        void kindChanged(QString from, QString to); // their names. From is empty if it was a new chart

    public slots:

        // runtime - ride item changed
        void setRide(const RideItem*);

        // runtime - date range was selected
        void setDateRange(DateRange);

        // intervals changed, maybe we refresh
        void intervalRefresh();

        // redraw
        void refresh();

        // global config changed?
        void configChanged(qint32);

        // chart config changed?
        void chartConfigChanged();

        // another kind of chart, see ChartKinds.h
        void setKind(const QString &id);
        void undoKind();

        // the same, for one that was never a User Chart, so there is nothing to undo
        void become(const QString &id, const QHash<QString, QVariant> &values, const QList<Instead> &instead = {}, const Look &look = { 0, false, QString(), false });
        void limit(const DateSetting &dates, const QString &filter); // to those of its own

        // catch annotations from program
        void annotate(GenericAnnotationInfo&);

    protected:

        // the actual config
        QList<Instead> instead_;    // see become()
        GenericChartInfo chartinfo;
        QList<GenericSeriesInfo> seriesinfo; // also contain annotations.
        QList<GenericAxisInfo> axisinfo;
        QHash<QString, QStringList> zoneLabels; // of those that are compared, see DataFilterRuntime

        // annotations generated by the program (not the user)
        QList<QStringList> annotations;

    private:

        // what programs are run for
        struct Subject {
            Context *context;
            RideItem *ride;
            DateRange range;
            const FilterSet *only;              // the filters it has, or NULL for those of the window
            QString id, name;
            QColor color;
        };
        void compute(GenericSeriesInfo &series, const Subject &subject);
        QString sliceColor(const GenericSeriesInfo &series, int i, int count) const;
        static void place(GenericSeriesInfo &series, const QVector<int> &at, int count, bool part);
        QStringList categories(const GenericSeriesInfo &series, const GenericAxisInfo &axis) const;
        int drawnAs(const GenericSeriesInfo &series) const;
        int kind() const;
        static void skipZeros(GenericSeriesInfo &series);
        QHash<QString, QStringList> lineUp(QList<GenericSeriesInfo> &all) const;
        void draw(const Subject &subject);
        void draw(const QVector<Subject> &subjects);

        Perspective *perspective_;
        Context *context;
        bool rangemode;
        bool stale;

        const RideItem *last; // the last ride we plotted
        const RideItem *ride;
        DateRange dr, selected; // what it is of, and what is selected
        int intervals; // remember how many intervals were selected when we last refreshed

        const ChartHost *host;
        bool compared_;                         // it shows what is in the compare pane, even if that is one thing or none

        QString undo; // settings before the last change of kind
        GenericChart *chart;
        std::function<bool()> seen;
        bool missed = false;
        FormulaParameters shared;               // that the programs have in common
        bool shown() const { return seen ? seen() : isVisible(); }
        UserChartSettings *settingsTool_;
};

// The series of a chart, for the user to change. Their formulas are only shown if asked for
class UserChartSeriesList : public QWidget
{
    Q_OBJECT

    public:
        UserChartSeriesList(bool formulas, QWidget *parent);

        void refresh(const QList<GenericSeriesInfo> &series, int type);
        int current() const; // or -1
        void select(int index);

    signals:
        void added();
        void edited(int index);
        void removed(int index);
        void moved(int from, int to);
        void duplicated(int index);

    private:
        bool formulas;
        QTableWidget *table;
};

class ChartKindPicker;
class UserChartSettings : public QWidget {

    Q_OBJECT

    public:
        UserChartSettings(Context *, bool rangemode, GenericChartInfo &, QList<GenericSeriesInfo> &, QList<GenericAxisInfo> &);

        // we want some additional config?
        void insertLayout(QLayout *);

        void setSaid(const QString &text);
        void showFormulas();
        bool isBlank() const; // no kind is chosen yet
        void valuesChanged(); // by something else. The pages wait until they are seen

    protected:
        void showEvent(QShowEvent *) override;

    private:
        Context *context;
        bool rangemode;

        // settings maintained here
        GenericChartInfo &chartinfo;
        QList<GenericSeriesInfo> &seriesinfo;
        QList<GenericAxisInfo> &axisinfo;

        // layout widget, can have other stuff inserted...
        QVBoxLayout *layout;

        // tabs
        QTabWidget *tabs;
        QWidget *chartpage;

        // the kind of chart
        QWidget *pages, *chooser; // one or the other is shown
        QWidget *saidRow;
        QLabel *said, *warning;
        ChartKindPicker *kinds;

        // data tab, made from what the programs declare
        UserChartSeriesList *curves;
        ChartOptions *options;
        QLabel *nothing;

        // formula tab
        UserChartSeriesList *all;

        // axes, on the layout tab
        QTableWidget *axisTable;

        FormulaParameters shared() const;
        void nameSeries();
        void nameApart(GenericSeriesInfo &series, int index) const;
        bool edit(GenericSeriesInfo &series, int index);

    public slots:

        // configuration - chart
        void refreshChartInfo(); // update gui with loaded config
        void updateChartInfo();

        // configuration - data series
        void refreshSeriesTab(); // update gui with current config
        void addSeries();
        void addCurve();
        void editSeries(int index);
        void duplicateSeries(int index);
        void deleteSeries(int index);
        void moveSeries(int from, int to);

        // configuration - parameters
        void refreshOptionsTab(); // update gui with what the programs declare
        void optionsChanged();
        void editShared();

        // configuration - axes
        void refreshAxesTab(); // update gui with current config
        void editAxis();
        void axisClicked(int,int);
        void addAxis();
        void deleteAxis();

    signals:

        void chartConfigChanged();
        void kindChosen(QString id);
        void choosingKind(bool); // from pictures, and nothing else is shown
        void undoWanted();

    private:

        bool updating;
        bool behind = false; // the pages are not as the values are

        // chart page
        QLineEdit *title;
        QTextEdit *description;
        QCheckBox *animate;
        QComboBox *type;
        QComboBox *legpos;
        QCheckBox *stack;
        QComboBox *orientation;
        QSlider *scale;
        ColorButton *bgcolor;
        QCheckBox *intervalrefresh;
        DateSettingsEdit *dates; // in trends
        SearchFilterBox *filter; // as above

        bool blocked;
};

class EditUserSeriesDialog : public QDialog
{
    Q_OBJECT

    public:
        // the colors taken are those of the others. Grouped is when its axis does that
        EditUserSeriesDialog(Context *, bool rangemode, GenericSeriesInfo &, const FormulaParameters &shared, const QStringList &taken = QStringList(), bool grouped = false);

    public slots:
        void okClicked();
        void cancelClicked();

        void setErrors(QStringList &errors);

    private:
        Context *context;
        bool rangemode;
        GenericSeriesInfo &original;
        GenericSeriesInfo series; // as it is so far
        FormulaParameters shared;
        QStringList taken;
        QList<FormulaParameter> declares;
        QString shown; // what it was of, the last time that was asked

        void declared(bool first);
        void follow();
        void look();
        void show(QWidget *what, QPushButton *button, bool on);

        ChartOptions *options;
        QWidget *formula, *more;
        QLineEdit *name, *xname, *yname, *groupname;
        DataFilterEdit *program;
        QLabel *errors;

        QComboBox *draw, *aggregate;
        QComboBox *line, *symbol;
        QDoubleSpinBox *size;
        ColorButton *color;
        QSpinBox *opacity;
        QCheckBox *fill, *legend, *datalabels, *skipzeros;

        QPushButton *okButton, *cancelButton, *moreButton, *formulaButton, *ownButton;

};

// what all the programs of a chart may use
class EditSharedParametersDialog : public QDialog
{
    Q_OBJECT

    public:
        EditSharedParametersDialog(Context *, QString &);

    private:
        QString &original;
        DataFilterEdit *program;
        QLabel *errors;
};

class EditUserAxisDialog : public QDialog
{
    Q_OBJECT

    public:
        EditUserAxisDialog(Context *,GenericAxisInfo &);

    public slots:

        void setWidgets();

        void okClicked();
        void cancelClicked();

    private:
        Context *context;
        GenericAxisInfo &original;

        // axes page
        QLineEdit *axisname;
        QComboBox *axistype;
        QCheckBox *log, *visible;
        QCheckBox *fixed;
        QDoubleSpinBox *min, *max;
        ColorButton *axiscolor;
        QLineEdit *categories;
        QComboBox *groupby;
        QSlider *smooth;
        QLabel *smoothlabel, *groupbylabel;
        bool hadGroups = false;

        QPushButton *okButton, *cancelButton;
};
#endif
