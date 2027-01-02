/*
 * Copyright (c) 2006 Sean C. Rhea (srhea@srhea.net)
 * Copyright (c) 2012 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_MainWindow_h
#define _GC_MainWindow_h 1
#include "GoldenCheetah.h"
#include "NewSideBar.h"

#include <memory>

#include <QDir>
#include <QSqlDatabase>
#include <QtGui>
#include <QMainWindow>
#include <QStackedWidget>
#include "RideItem.h"
#include "TimeUtils.h"
#include "DragBar.h"
#ifdef GC_HAS_CLOUD_DB
#include "CloudDBChart.h"
#include "CloudDBUserMetric.h"
#include "CloudDBVersion.h"
#include "CloudDBTelemetry.h"
#endif

#include "SplashScreen.h"

#ifdef Q_OS_MACOS
// What versions are supported by this SDK?
#include <AvailabilityMacros.h>
#endif

#if defined(WIN32)
// Macro to avoid Code Duplication in multiple files
// QtWebEngine puts it's cache into the User directory (only on Windows) - so do not show in list
# define SKIP_QTWE_CACHE \
   QStringList webEngineDirs; \
   webEngineDirs << "QtWebEngine" << "cache"; \
   if (webEngineDirs.contains(name)) continue;
#else
# define SKIP_QTWE_CACHE
#endif



class QTFullScreen;
class GcToolBar;
class Library;
class QtSegmentControl;
class SaveSingleDialogWidget;
class ChooseCyclistDialog;
class SearchFilterBox;
class WorkoutFilterBox;
class NewSideBar;
class AthleteView;


class MainWindow;
class Athlete;
class AthleteLoader;
class Context;
class AthleteTab;
class ChartPage;


extern QList<MainWindow *> mainwindows; // keep track of all the MainWindows we have open
extern QString gcroot;                  // root directory for gc

class MainWindow : public QMainWindow
{
    Q_OBJECT
    G_OBJECT

    public:

        MainWindow(const QDir &home);
        ~MainWindow(); // temp to zap db - will move to tab //

        void byebye() { close(); } // go bye bye for a restart
        bool init; // if constructor has completed set to true

        // currently selected tab
        AthleteTab *athleteTab() { return currentAthleteTab; }
        NewSideBar *newSidebar() { return sidebar; }

        // tab view keeps this up to date
        QAction *showhideSidebar;

        // switch perspective
        void switchPerspective(int index);

        bool isStarting() const;

        bool filenameWillChange(RideItem *rideItem, QString *newName = nullptr) const;

    protected:

        // used by ChooseCyclistDialog to see which athletes
        // have already been opened
        friend class ::ChooseCyclistDialog;
        friend class ::AthleteLoader;
        friend class ::ChartPage;
        QMap<QString,AthleteTab*> athletetabs;
        AthleteTab *currentAthleteTab;
        QList<AthleteTab*> tabList;

        virtual void resizeEvent(QResizeEvent*);
        virtual void moveEvent(QMoveEvent*);
        virtual void closeEvent(QCloseEvent*);

        // closing while a script runs
        bool release(Context *context, const QObject *key, std::function<void()> then);
        void wontStop(Context *context, const QObject *key);
        void quitAnyway();
        QPointer<QMessageBox> stuck;
        bool closingAll = false;
        static inline bool quitting = false; // all windows are being closed, and not only one
        virtual void dragEnterEvent(QDragEnterEvent *);
        virtual void dropEvent(QDropEvent *);

        // working with splash screens
        SplashScreen *splash;

    signals:
        void backClicked();
        void forwardClicked();
        void openingAthlete(QString, Context *);
        void closingAthlete(QString, Context *);
        void newAthlete(QString);
        void deletedAthlete(QString);
        void currentAthlete(QString);

    public slots:
        bool eventFilter(QObject*,QEvent*);

        // GUI
        void toggleFullScreen();
        void aboutDialog();
        void helpWindow();
        void helpView();
        void logBug();
        void support();

        void loadProgress(QString folder, double progress);


        // perspective selected
        void perspectiveSelected(int index);
        void perspectivesChanged(); // when the list of perspectives is updated in PerspectivesDialog
        void resetPerspective(int view, bool force=false); // reset when view changes

        // import and export perspectives
        void exportPerspective();
        void importPerspective(QString fileName="");

        // chart importing
        void importCharts(QStringList);

        // import images into the current ride
        void importImages(QStringList);

        // open and closing windows and tabs
        void closeWindow();

        void setOpenTabMenu(); // set the Open Tab menu
        void newCyclistTab();  // create a new Cyclist
        bool openAthleteTab(QString name);
        void loadCompleted(QString name, Context *context);
        bool closeTabClicked(int index); // user clicked to close tab
        bool closeAthleteTab(QString name); // close named athlete
        void switchAthleteTab(QString name); // athlete switching for change
        void tabbarAthleteChange(int index); // blockable tabbar generated athlete switching

        // sidebar selecting views and actions
        void sidebarClicked(GcSideBarBtnId id);
        void sidebarSelected(GcSideBarBtnId id);

        // Athlete Backup
        void setBackupAthleteMenu();
        void backupAthlete(QString name);

        // Athlete Delete
        void setDeleteAthleteMenu();
        void deleteAthlete(QString name);

        // Athlete Settings
        void athleteSettings();

        // Search / Filter
        void setFilter(QStringList);
        void clearFilter();
        void fillinFilter(const QString &filterText);
        void fillinSearch(const QString &searchText);

        void selectAthlete();
        void selectTrends();
        void selectPlan();
        void selectAnalysis();
        void selectTrain();

        void setSubChartMenu();
        void setChartMenu(QMenu *);
        void addChart(QAction*);
        void importChart();

        // menus to reflect cloud
        void setUploadMenu();
        void setSyncMenu();
        void checkCloud();
        void importCloud(); // used to setup and sync in one on first run (see BlankState.cpp)

        void showOptions();

        void toggleSidebar();
        void showViewbar(bool want);
        void showSidebar(bool want);
        void showToolbar(bool want);
        void showTabbar(bool want);
        void resetWindowLayout();
        void toggleStyle();
        void setToolButtons(); // set toolbar buttons to match tabview
        void toggleLowbar();
        void showLowbar(bool want);
        void enterWhatsThisMode();

        // Analysis View
        void showEstimateCP();
        void showSolveCP();
        void showRhoEstimator();
        void showVDOTCalculator();

        // Training View
        void addDevice();
        void downloadTrainerDay();
        void downloadTredictWorkouts();
        void downloadStravaRoutes();
        void manageLibrary();
        void showWorkoutWizard();
        void importWorkout();
        void clearWorkoutFilterBox();
        void fillinWorkoutFilterBox(const QString &filterText);

        // Measures
        void setMeasuresMenu();
        void downloadMeasures(QAction *);

        // cloud
        void uploadCloud(QAction *);
        void syncCloud(QAction *);

        // Activity Collection
        void addIntervals(); // pass thru to tab
        bool saveRideSingleDialog(Context *, RideItem *);
        void saveSilent(Context *, RideItem *);
        void saveAllFilesSilent(Context *);
        void downloadRide();
        void manualRide();
        void planActivity();
        void exportRide();
        void batchProcessing();
        void generateHeatMap();
        void exportMetrics();
        void addAccount();
        void manualProcess(QString);
        void importFile();
        void splitRide();
        void mergeRide();
        void deleteRide();
        void saveRide();                        // save current ride menu item
        void saveAllUnsavedRides(Context *);
        void revertRide();
        bool saveRideExitDialog(Context *);              // save dirty rides on exit dialog

        // autoload rides from athlete specific directory (preferences)
        void ridesAutoImport();

#ifdef GC_HAS_CLOUD_DB
        // CloudDB actions
        void cloudDBuserEditChart();
        void cloudDBcuratorEditChart();
        void cloudDBuserEditUserMetric();
        void cloudDBcuratorEditUserMetric();
        void cloudDBshowStatus();
        void addChartFromCloudDB();
        void exportChartToCloudDB();
#endif
        // save and restore state to context
        void saveGCState(Context *);
        void restoreGCState(Context *);

        void configChanged(qint32);
        void onEditMenuAboutToShow();

    protected:

        void switchAthleteTab(int index); // athlete switching for change & athlete closure
        void removeAthleteTab(AthleteTab*);  // remove without question

    private:

        // when loading athlete
        NewSideBar *sidebar;
        AthleteView *athleteView;

#ifndef Q_OS_MACOS
        QTFullScreen *fullScreen;
#endif

        QMenu *editMenu;

        QComboBox *perspectiveSelector;
        bool pactive; // when programmatically manipulating selector
        SearchFilterBox *searchBox;
        WorkoutFilterBox *workoutFilterBox;

        // Not on Mac so use other types
        QPushButton *sidelist, *lowbar, *tabtile, *whatsthis;
        QPushButton *back, *forward;
        GcToolBar *head;

        // the icons
        QIcon backIcon, forwardIcon, sidebarIcon, lowbarIcon, tiledIcon, whatIcon;

        // tab bar (that supports swtitching on drag and drop)
        DragBar *tabbar;
        QStackedWidget *viewStack, *tabStack;

        // window and tab menu
        QMenu *openTabMenu;
        QSignalMapper *tabMapper;

        // upload and sync menu
        QMenu *uploadMenu, *syncMenu, *measuresMenu;

        // backup
        QMenu *backupAthleteMenu;
        QSignalMapper *backupMapper;

        // delete
        QMenu *deleteAthleteMenu;
        QSignalMapper *deleteMapper;

        // chart menus
        QMenu *chartMenu;
        QMenu *subChartMenu;

        // Toolbar state checkables in View menu / context
        QAction *styleAction;
        QAction *showhideViewbar;
        QAction *showhideLowbar;
        QAction *showhideToolbar;
        QAction *showhideTabbar;

        QAction *shareAction;
        QAction *checkAction;

        // Miscellany
        std::unique_ptr<QSignalMapper> toolMapper;
#ifdef GC_HAS_CLOUD_DB
        CloudDBVersionClient *versionClient;
        CloudDBTelemetryClient *telemetryClient;
#endif

        bool blockTabbarUpdates;

};

#endif // _GC_MainWindow_h
