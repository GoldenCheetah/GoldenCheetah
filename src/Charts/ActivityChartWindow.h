// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ActivityChartWindow_h
#define GC_ActivityChartWindow_h

#include "ActivityChart.h"
#include "ChartWidget.h"
#include "GoldenCheetah.h"

#include <QHash>
#include <memory>
#include <optional>
#include <vector>

class Context;
class IntervalItem;
class QCheckBox;
class QComboBox;
class QPushButton;
class QSlider;
class QSpinBox;
class QTableWidget;
class RangeSlider;
class UserData;

// The samples of the activity that is selected, or of the intervals that are compared. What it shows is a table, see
// ActivitySeries. The properties are those that layouts have always had, and this is the only place that knows them by name
class ActivityChartWindow : public GcChartWindow
{
    Q_OBJECT
    G_OBJECT

    Q_PROPERTY(bool stacked READ isStacked WRITE setStacked USER true)
    Q_PROPERTY(bool byseries READ isBySeries WRITE setBySeries USER true)
    Q_PROPERTY(int stackWidth READ stackWidth WRITE setStackWidth USER true)
    Q_PROPERTY(int showGrid READ isShowGrid WRITE setShowGrid USER true)
    Q_PROPERTY(int showFull READ isShowFull WRITE setShowFull USER true)
    Q_PROPERTY(int showIntervalMarkers READ isShowIntervalMarkers WRITE setShowIntervalMarkers USER true)
    Q_PROPERTY(int showATISS READ isShowATISS WRITE setShowATISS USER true)
    Q_PROPERTY(int showANTISS READ isShowANTISS WRITE setShowANTISS USER true)
    Q_PROPERTY(int showNP READ isShowNP WRITE setShowNP USER true)
    Q_PROPERTY(int showXP READ isShowXP WRITE setShowXP USER true)
    Q_PROPERTY(int showAP READ isShowAP WRITE setShowAP USER true)
    Q_PROPERTY(int showSpeed READ isShowSpeed WRITE setShowSpeed USER true)
    Q_PROPERTY(int showAccel READ isShowAccel WRITE setShowAccel USER true)
    Q_PROPERTY(int showCad READ isShowCad WRITE setShowCad USER true)
    Q_PROPERTY(int showTorque READ isShowTorque WRITE setShowTorque USER true)
    Q_PROPERTY(int showPower READ isShowPower WRITE setShowPower USER true)
    Q_PROPERTY(int showSlope READ isShowSlope WRITE setShowSlope USER true)
    Q_PROPERTY(int showAltSlope READ isShowAltSlope WRITE setShowAltSlope USER true)
    Q_PROPERTY(int showHr READ isShowHr WRITE setShowHr USER true)
    Q_PROPERTY(int showTcore READ isShowTcore WRITE setShowTcore USER true)
    Q_PROPERTY(int showCadD READ isShowCadD WRITE setShowCadD USER true)
    Q_PROPERTY(int showTorqueD READ isShowTorqueD WRITE setShowTorqueD USER true)
    Q_PROPERTY(int showPowerD READ isShowPowerD WRITE setShowPowerD USER true)
    Q_PROPERTY(int showHrD READ isShowHrD WRITE setShowHrD USER true)
    Q_PROPERTY(int showAlt READ isShowAlt WRITE setShowAlt USER true)
    Q_PROPERTY(int showBalance READ isShowBalance WRITE setShowBalance USER true)
    Q_PROPERTY(int showTE READ isShowTE WRITE setShowTE USER true)
    Q_PROPERTY(int showPS READ isShowPS WRITE setShowPS USER true)
    Q_PROPERTY(int showPCO READ isShowPCO WRITE setShowPCO USER true)
    Q_PROPERTY(int showDC READ isShowDC WRITE setShowDC USER true)
    Q_PROPERTY(int showPPP READ isShowPPP WRITE setShowPPP USER true)
    Q_PROPERTY(int showTemp READ isShowTemp WRITE setShowTemp USER true)
    Q_PROPERTY(int showW READ isShowW WRITE setShowW USER true)
    Q_PROPERTY(int showRV READ isShowRV WRITE setShowRV USER true)
    Q_PROPERTY(int showRCad READ isShowRCad WRITE setShowRCad USER true)
    Q_PROPERTY(int showRGCT READ isShowRGCT WRITE setShowRGCT USER true)
    Q_PROPERTY(int showSmO2 READ isShowSmO2 WRITE setShowSmO2 USER true)
    Q_PROPERTY(int showtHb READ isShowtHb WRITE setShowtHb USER true)
    Q_PROPERTY(int showO2Hb READ isShowO2Hb WRITE setShowO2Hb USER true)
    Q_PROPERTY(int showHHb READ isShowHHb WRITE setShowHHb USER true)
    Q_PROPERTY(int showGear READ isShowGear WRITE setShowGear USER true)
    Q_PROPERTY(int byDistance READ isByDistance WRITE setByDistance USER true)
    Q_PROPERTY(int smoothing READ smoothing WRITE setSmoothing USER true)
    Q_PROPERTY(int paintBrush READ isPaintBrush WRITE setPaintBrush USER true)
    Q_PROPERTY(QString userData READ getUserData WRITE setUserData USER true)

    public:

        ActivityChartWindow(Context *context);
        ~ActivityChartWindow();

        bool isCompare() const override;
        bool hasReveal() override { return true; }

        bool isStacked() const { return state("stacked"); }
        void setStacked(bool x) { setState("stacked", x); }
        bool isBySeries() const { return state("byseries"); }
        void setBySeries(bool x) { setState("byseries", x); }
        int stackWidth() const { return state("stackWidth"); } // minutes in a row
        void setStackWidth(int x) { setState("stackWidth", x); }
        int isByDistance() const { return state("byDistance"); }
        void setByDistance(int x) { setState("byDistance", x); }
        int smoothing() const { return state("smoothing"); }
        void setSmoothing(int x) { setState("smoothing", x); }
        int isPaintBrush() const { return state("paintBrush"); }
        void setPaintBrush(int x) { setState("paintBrush", x); }

        #define SHOWN(name) int isShow##name() const { return state("show" #name); } void setShow##name(int x) { setState("show" #name, x); }
        SHOWN(Grid)
        SHOWN(Full)
        SHOWN(IntervalMarkers)
        SHOWN(ATISS)
        SHOWN(ANTISS)
        SHOWN(NP)
        SHOWN(XP)
        SHOWN(AP)
        SHOWN(Speed)
        SHOWN(Accel)
        SHOWN(Cad)
        SHOWN(Torque)
        SHOWN(Power)
        SHOWN(Slope)
        SHOWN(AltSlope)
        SHOWN(Hr)
        SHOWN(Tcore)
        SHOWN(CadD)
        SHOWN(TorqueD)
        SHOWN(PowerD)
        SHOWN(HrD)
        SHOWN(Alt)
        SHOWN(Balance)
        SHOWN(TE)
        SHOWN(PS)
        SHOWN(PCO)
        SHOWN(DC)
        SHOWN(PPP)
        SHOWN(Temp)
        SHOWN(W)
        SHOWN(RV)
        SHOWN(RCad)
        SHOWN(RGCT)
        SHOWN(SmO2)
        SHOWN(tHb)
        SHOWN(O2Hb)
        SHOWN(HHb)
        SHOWN(Gear)
        #undef SHOWN

        QString getUserData() const;
        void setUserData(QString settings);

    protected:

        void showEvent(QShowEvent *event) override;

    private slots:

        void refresh(int what);
        void redraw();
        void relink();
        void zoomTo(IntervalItem *interval);
        void zoomOut();

    private:

        // everything that is saved but the user's own, by the name of its property
        int state(const QString &name) const { return states.value(name); }
        void setState(const QString &name, int value);

        QWidget *controls();
        QWidget *userControls();
        QCheckBox *check(const QString &name, const QString &label);
        QComboBox *choice(const QString &name, const QStringList &labels);
        void choose(const QString &name, QComboBox *combo);
        void keep(const QString &name, QWidget *widget);
        void listUserData(int select = -1);
        int selectedUserData() const;
        void editUserData(int index);
        void swapUserData(int by);
        void later();
        void remade();                                      // what the user has made is not as it was

        ActivityChart::Options options() const;
        QList<ActivityChart::Subject> subjects();
        void showPart();
        void forget();                                      // what is selected and pointed at, as it is drawn again
        void pointAt(std::optional<double> moment);         // the shortest interval that it is in
        void askLine(const QString &axis, double at, bool change); // for its value, and whether to keep it

        Context *context;
        QHash<QString, int> states;
        QMultiHash<QString, QWidget*> widgets;              // that show each of them, which may be more than one
        std::vector<std::unique_ptr<UserData>> userData;
        QTableWidget *userTable = nullptr;

        ChartWidget *chart, *full;
        QWidget *below;                                     // has the one of all of it, and the slider
        RangeSlider *slider;
        ActivityChart::Plots plots;                         // what is shown, of all of it
        struct Kept { std::shared_ptr<ActivityData> data; QList<ActivitySeries> own; }; // its samples, and what the user has made of them
        Kept selected;                                      // of the activity
        QHash<QString, Kept> compared;                      // or of those that are compared, by their ids
        QString about;                                      // which activity it was last of, or that they were compared
        const IntervalItem *pointed = nullptr;              // by this chart. It may be gone, and is only to compare with
        std::optional<ChartEngine::MarkerSpec> line;        // that was dragged there, until it is kept or not
        bool waiting = false, stale = true;
};

#endif
