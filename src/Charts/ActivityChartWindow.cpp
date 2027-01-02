// SPDX-License-Identifier: GPL-2.0-or-later

#include "ActivityChartWindow.h"
#include "ActionButtonBox.h"
#include "ChartGroup.h"
#include "ChartHost.h"
#include "ChartView.h"
#include "Context.h"
#include "HelpWhatsThis.h"
#include "IntervalItem.h"
#include "RangeSlider.h"
#include "ReferenceLineDialog.h"
#include "RideItem.h"
#include "UserData.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <algorithm>

using namespace ChartEngine;

// A setting for more than one series needs a name, and so does one that has always had another
static QString
labelOf(const ActivitySeries &entry)
{
    const QHash<QString, QString> names = {
        { "showBalance", ActivityChartWindow::tr("Balance") },
        { "showTE", ActivityChartWindow::tr("Torque Effectiveness") }, { "showPS", ActivityChartWindow::tr("Smoothness") },
        { "showPCO", ActivityChartWindow::tr("Pedal Center Offset") }, { "showDC", ActivityChartWindow::tr("Power Phase") },
        { "showPPP", ActivityChartWindow::tr("Peak Power Phase") }
    };
    return names.value(entry.setting, entry.title());
}

// with none of its values, nor the activity they are of
static std::unique_ptr<UserData>
copied(const UserData &from)
{
    return std::make_unique<UserData>(from.name, from.units, from.formula, from.zstring, from.color);
}

// one that isn't saved has a state too, until the window is closed
static QString settingOf(const ActivitySeries &entry) { return entry.setting.isEmpty() ? entry.id : entry.setting; }

ActivityChartWindow::ActivityChartWindow(Context *context) : GcChartWindow(context), context(context)
{
    HelpWhatsThis *help = new HelpWhatsThis(this);
    setWhatsThis(help->getWhatsThisText(HelpWhatsThis::ChartRides_Performance));

    // as a new one is
    states = { { "stackWidth", 20 }, { "showGrid", 2 }, { "showFull", 2 }, { "showIntervalMarkers", 2 }, { "smoothing", 1 } };
    for (const ActivitySeries &entry : ActivitySeries::table()) {
        // the first choice of these two is 0, which is to show power with its zones, and no slopes
        if (entry.setting == "showPower" || entry.setting == "showAltSlope") states.insert(entry.setting, 0);
        else states.insert(settingOf(entry), entry.shown ? 2 : 0);
    }

    chart = new ChartWidget(this);
    full = new ChartWidget(this);
    full->setFixedHeight(100 * dpiYFactor);
    full->setStill(); // the slider is what picks a part of it

    slider = new RangeSlider(this);
    QPushButton *left = new QPushButton("<", this), *right = new QPushButton(">", this);
    for (QPushButton *button : { left, right }) {
        button->setAutoRepeat(true);
        button->setFixedSize(16 * dpiXFactor, 16 * dpiYFactor);
    }

    below = new QWidget(this);
    QGridLayout *grid = new QGridLayout(below);
    grid->setSpacing(0);
    grid->setContentsMargins(0,0,0,0);
    grid->addWidget(full, 0, 1);
    grid->addWidget(left, 1, 0);
    grid->addWidget(slider, 1, 1);
    grid->addWidget(right, 1, 2);

    QVBoxLayout *layout = new QVBoxLayout;
    layout->setSpacing(0);
    layout->setContentsMargins(0,0,0,0);
    layout->addWidget(chart, 1);
    layout->addWidget(below);
    setChartLayout(layout);
    setControls(controls());

    // what is most often changed is over the chart too
    QHBoxLayout *over = new QHBoxLayout;
    QSlider *smooth = new QSlider(Qt::Horizontal);
    smooth->setRange(1, 100);
    keep("smoothing", smooth);
    connect(smooth, &QSlider::valueChanged, this, &ActivityChartWindow::setSmoothing);
    over->addStretch();
    over->addWidget(new QLabel(tr("Smooth")));
    over->addWidget(smooth);
    over->addWidget(check("stacked", tr("Stacked")));
    over->addWidget(check("byseries", tr("by series")));
    over->addWidget(check("showFull", tr("Fullplot")));
    over->addStretch();
    setRevealLayout(over);

    connect(slider, &RangeSlider::spanChanged, this, &ActivityChartWindow::showPart);
    connect(left, &QPushButton::clicked, this, [this]() { slider->slide(-1); });
    connect(right, &QPushButton::clicked, this, [this]() { slider->slide(1); });

    host()->watch(ChartHost::Ride | ChartHost::Samples | ChartHost::Intervals | ChartHost::CompareIntervals | ChartHost::Theme | ChartHost::Units | ChartHost::Settings);
    connect(host(), &ChartHost::changed, this, &ActivityChartWindow::refresh);
    connect(host(), &ChartHost::configChanged, this, [this]() { setProperty("color", GColor(CRIDEPLOTBACKGROUND)); });
    connect(host(), &ChartHost::linkChanged, this, &ActivityChartWindow::relink);
    connect(context, &Context::intervalZoom, this, &ActivityChartWindow::zoomTo);
    connect(context, &Context::zoomOut, this, &ActivityChartWindow::zoomOut);

    ChartGroup *group = &chart->view()->charts();
    connect(group, &ChartGroup::linked, this, [this](const ChartScene::Linked &what) {
        if (isCompare()) return;
        host()->link(this, what);
        pointAt(what.stretch ? std::nullopt : what.moment); // what is selected is what the others show
    });
    connect(group, &ChartGroup::acted, this, [this, group](const QString &action) {
        if (!isCompare() && host()->act(this, action)) group->deselect();
    });
    connect(group, &ChartGroup::placed, this, &ActivityChartWindow::askLine);
    setProperty("color", GColor(CRIDEPLOTBACKGROUND));
}

ActivityChartWindow::~ActivityChartWindow()
{
    disconnect(host(), nullptr, this, nullptr);
    host()->link(this, ChartScene::Linked()); // others don't show what this had selected
}

bool
ActivityChartWindow::isCompare() const
{
    return host()->comparing(false);
}

// ---- what is set ---------------------------------------------------------------

void
ActivityChartWindow::setState(const QString &name, int value)
{
    if (name == "smoothing") value = qBound(1, value, 600);
    if (name == "stackWidth") { // it may have been saved when there were others
        const QList<int> &all = ChartWidget::rowWidths();
        const auto next = std::lower_bound(all.begin(), all.end(), value);
        value = next == all.end() ? all.last() : *next;
    }
    if (states.value(name) == value) return;
    states.insert(name, value);
    for (QWidget *widget : widgets.values(name)) {
        const QSignalBlocker quiet(widget);
        if (QCheckBox *box = qobject_cast<QCheckBox*>(widget)) box->setChecked(value);
        else if (QComboBox *combo = qobject_cast<QComboBox*>(widget)) combo->setCurrentIndex(combo->findData(value));
        else if (QSlider *slide = qobject_cast<QSlider*>(widget)) slide->setValue(value);
        else if (QSpinBox *spin = qobject_cast<QSpinBox*>(widget)) spin->setValue(value);
    }
    later();
}

// a layout sets them all, one after the other
void
ActivityChartWindow::later()
{
    if (waiting) return;
    waiting = true;
    QTimer::singleShot(0, this, [this]() { waiting = false; redraw(); });
}

void
ActivityChartWindow::keep(const QString &name, QWidget *widget)
{
    widgets.insert(name, widget);
}

QCheckBox *
ActivityChartWindow::check(const QString &name, const QString &label)
{
    QCheckBox *box = new QCheckBox(label);
    box->setChecked(state(name));
    keep(name, box);
    connect(box, &QCheckBox::toggled, this, [this, name](bool on) { setState(name, on ? 2 : 0); });
    return box;
}

QComboBox *
ActivityChartWindow::choice(const QString &name, const QStringList &labels)
{
    QComboBox *combo = new QComboBox;
    for (const QString &label : labels) combo->addItem(label, combo->count());
    choose(name, combo);
    return combo;
}

// by the data of each, which is what is saved
void
ActivityChartWindow::choose(const QString &name, QComboBox *combo)
{
    combo->setCurrentIndex(combo->findData(state(name)));
    keep(name, combo);
    connect(combo, &QComboBox::currentIndexChanged, this, [this, name, combo](int index) { setState(name, combo->itemData(index).toInt()); });
}

QWidget *
ActivityChartWindow::controls()
{
    QWidget *all = new QWidget;
    HelpWhatsThis *help = new HelpWhatsThis(all);
    all->setWhatsThis(help->getWhatsThisText(HelpWhatsThis::ChartRides_Performance));
    QVBoxLayout *layout = new QVBoxLayout(all);
    QTabWidget *tabs = new QTabWidget;
    layout->addWidget(tabs);

    QWidget *basic = new QWidget;
    basic->setWhatsThis(help->getWhatsThisText(HelpWhatsThis::ChartRides_Performance_Config_Basic));
    QFormLayout *form = new QFormLayout(basic);
    form->addRow(tr("Shading"), choice("showPower", { tr("Power + shade"), tr("Power - shade"), tr("No Power") }));
    form->addRow(tr("X Axis"), choice("byDistance", { tr("Time"), tr("Distance"), tr("Time of day") }));
    QSpinBox *smooth = new QSpinBox;
    smooth->setRange(1, 600);
    smooth->setValue(smoothing());
    keep("smoothing", smooth);
    connect(smooth, &QSpinBox::valueChanged, this, &ActivityChartWindow::setSmoothing);
    form->addRow(tr("Smooth"), smooth);
    form->addRow(tr("View"), check("stacked", tr("Stack")));
    form->addRow("", check("byseries", tr("By Series")));
    QComboBox *widths = new QComboBox;
    ChartWidget::addRowWidths(widths);
    choose("stackWidth", widths);
    form->addRow(tr("Stack width"), widths);
    form->addRow("", check("showFull", tr("Full plot")));
    form->addRow("", check("showIntervalMarkers", tr("Show Interval Markers")));
    form->addRow("", check("paintBrush", tr("Fill Curves")));
    form->addRow("", check("showGrid", tr("Grid")));
    tabs->addTab(basic, tr("Basic"));

    // one for each setting there is in the table, in two columns
    QWidget *series = new QWidget;
    series->setWhatsThis(help->getWhatsThisText(HelpWhatsThis::ChartRides_Performance_Config_Series));
    QGridLayout *columns = new QGridLayout(series);
    QList<QWidget*> boxes;
    QSet<QString> had = { "showPower" };
    for (const ActivitySeries &entry : ActivitySeries::table()) {
        const QString name = settingOf(entry);
        if (had.contains(name)) continue;
        had << name;
        if (name == "showAltSlope") { // its choices don't say what they are of
            QWidget *both = new QWidget;
            QHBoxLayout *beside = new QHBoxLayout(both);
            beside->setContentsMargins(0,0,0,0);
            beside->addWidget(new QLabel(labelOf(entry)));
            beside->addWidget(choice(name, { tr("No Alt/Slope"), tr("0.1km|mi -  1min"), tr("0.5km|mi -  5min"), tr("1.0km|mi - 10min") }), 1);
            boxes << both;
        } else boxes << check(name, labelOf(entry));
    }
    const int down = (boxes.count() + 1) / 2;
    for (int i = 0; i < boxes.count(); i++) columns->addWidget(boxes[i], i % down, i / down);
    columns->setRowStretch(down, 1);
    tabs->addTab(series, tr("Curves"));
    tabs->addTab(userControls(), tr("User Data"));
    return all;
}

// ---- what the user has made ----------------------------------------------------

QWidget *
ActivityChartWindow::userControls()
{
    QWidget *all = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(all);
    userTable = new QTableWidget;
    userTable->setColumnCount(2);
    userTable->horizontalHeader()->setStretchLastSection(true);
    userTable->verticalHeader()->hide();
    userTable->setShowGrid(false);
    userTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    userTable->setSelectionMode(QAbstractItemView::SingleSelection);
    userTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(userTable);

    ActionButtonBox *buttons = new ActionButtonBox(ActionButtonBox::UpDownGroup | ActionButtonBox::EditGroup | ActionButtonBox::AddDeleteGroup);
    buttons->defaultConnect(userTable);
    layout->addWidget(buttons);
    connect(userTable, &QTableWidget::cellDoubleClicked, this, [this](int row) { editUserData(row); });
    connect(buttons, &ActionButtonBox::upRequested, this, [this]() { swapUserData(-1); });
    connect(buttons, &ActionButtonBox::downRequested, this, [this]() { swapUserData(1); });
    connect(buttons, &ActionButtonBox::editRequested, this, [this]() { editUserData(selectedUserData()); });
    connect(buttons, &ActionButtonBox::addRequested, this, [this]() { editUserData(int(userData.size())); });
    connect(buttons, &ActionButtonBox::deleteRequested, this, [this]() {
        const int index = selectedUserData();
        if (index < 0) return;
        userData.erase(userData.begin() + index);
        listUserData();
        remade();
    });
    listUserData();
    return all;
}

// its values are kept by where it is in the list
void
ActivityChartWindow::remade()
{
    selected = Kept();
    compared.clear();
    later();
}

int
ActivityChartWindow::selectedUserData() const
{
    const int row = userTable->currentRow();
    return row < int(userData.size()) ? row : -1;
}

void
ActivityChartWindow::listUserData(int select)
{
    userTable->clear();
    userTable->setHorizontalHeaderLabels({ tr("Name"), tr("Formula") });
    userTable->setRowCount(int(userData.size()));
    for (int i = 0; i < int(userData.size()); i++) {
        userTable->setItem(i, 0, new QTableWidgetItem(userData[i]->name));
        userTable->setItem(i, 1, new QTableWidgetItem(userData[i]->formula));
    }
    if (select >= 0) userTable->selectRow(select);
}

// or a new one, when it is one past the last
void
ActivityChartWindow::editUserData(int index)
{
    if (index < 0 || index > int(userData.size())) return;
    const bool add = index == int(userData.size());
    std::unique_ptr<UserData> edit = add ? std::make_unique<UserData>() : copied(*userData[index]);
    EditUserDataDialog dialog(context, edit.get());
    if (!dialog.exec()) return;
    if (add) userData.push_back(std::move(edit));
    else userData[index] = std::move(edit);
    listUserData(index);
    remade();
}

void
ActivityChartWindow::swapUserData(int by)
{
    const int index = selectedUserData(), to = index + by;
    if (index < 0 || to < 0 || to >= int(userData.size())) return;
    std::swap(userData[index], userData[to]);
    listUserData(to);
    remade();
}

QString
ActivityChartWindow::getUserData() const
{
    QString all;
    for (const auto &one : userData) all += one->settings();
    return all;
}

void
ActivityChartWindow::setUserData(QString settings)
{
    static const QRegularExpression each("<userdata .*?</userdata>", QRegularExpression::DotMatchesEverythingOption);
    userData.clear();
    for (auto i = each.globalMatch(settings); i.hasNext(); ) userData.push_back(std::make_unique<UserData>(i.next().captured()));
    listUserData();
    remade();
}

// ---- what is shown -------------------------------------------------------------

ActivityChart::Options
ActivityChartWindow::options() const
{
    ActivityChart::Options o;
    for (const ActivitySeries &entry : ActivitySeries::table()) {
        const int value = state(settingOf(entry));
        if (entry.setting == "showPower" ? value < 2 : value > 0) o.shown << entry.id;
    }
    for (size_t i = 0; i < userData.size(); i++) o.shown << ActivityChart::entryId(int(i));
    o.along = static_cast<ActivityChart::Along>(qBound(0, isByDistance(), 2));
    o.smoothing = smoothing();
    o.layout = isStacked() && isBySeries() ? ActivityChart::Lanes : ActivityChart::Together;
    o.apart = o.layout == ActivityChart::Together;
    o.rows = isStacked() && !isBySeries() ? stackWidth() : 0;
    o.slopes = static_cast<ActivityChart::Slopes>(qBound(0, isShowAltSlope(), 3));
    o.metric = GlobalContext::context()->useMetricUnits;
    o.filled = isPaintBrush();
    o.grid = isShowGrid();
    o.zones = isShowPower() == 0;
    o.intervals = isShowIntervalMarkers();
    o.lines = !isCompare();
    o.theme = GCColor::chartTheme(GColor(CRIDEPLOTBACKGROUND), 1);
    return o;
}

QList<ActivityChart::Subject>
ActivityChartWindow::subjects()
{
    QList<ActivityChart::Subject> all;
    const SubjectSet set = host()->subjects(false);
    const bool metric = GlobalContext::context()->useMetricUnits;
    for (const ChartSubject &from : set.subjects) {
        if (!from.ride || !from.ride->ride()) continue;
        ActivityChart::Subject s;
        s.ride = from.ride;
        if (set.comparing) {
            s.id = from.id;
            s.name = from.name;
            s.color = from.color;
        }
        Kept &its = set.comparing ? compared[from.id] : selected;
        if (!its.data || its.data->activity() != from.ride->ride()) {
            its = { std::make_shared<ActivityData>(from.ride->ride(), metric), {} };
            for (size_t i = 0; i < userData.size(); i++) {
                const std::unique_ptr<UserData> own = copied(*userData[i]);
                own->setRideItem(from.ride); // which has them already, unless the formula is new
                if (!own->isEmpty()) its.own << ActivityChart::entry(own.get(), int(i));
            }
        }
        s.data = its.data;
        s.own = its.own;
        all << s;
    }
    return all;
}

void
ActivityChartWindow::refresh(int what)
{
    if (what & (ChartHost::Ride | ChartHost::Samples | ChartHost::Units | ChartHost::Settings)) selected = Kept();
    if (what & (ChartHost::CompareIntervals | ChartHost::Units | ChartHost::Settings)) compared.clear();
    redraw();
}

void
ActivityChartWindow::redraw()
{
    if (!amVisible()) { stale = true; return; }
    stale = false;

    const QList<ActivityChart::Subject> all = subjects();
    ActivityChart::Options o = options();
    plots = ActivityChart::describe(ActivitySeries::table(), all, o);
    setIsBlank(plots.specs.isEmpty());
    if (plots.specs.isEmpty()) { forget(); return; }
    chart->view()->charts().setActions(ChartHost::actions(!isCompare()));

    // all of it in one plot, unless rows show that already
    const bool whole = plots.rows == 1;
    below->setVisible(whole);
    full->setVisible(whole && isShowFull());
    if (whole) {
        const double end = plots.specs[0].axes[0].to.value_or(0);
        const int length = qCeil(o.along == ActivityChart::Distance ? end * 1000 : end);
        // as it was zoomed, when only how it is drawn has changed
        const QString now = isCompare() ? QString("compare") : all[0].ride->fileName;
        slider->setLength(length, now == about && length == slider->maximum());
        about = now;
        if (isShowFull()) {
            o.layout = ActivityChart::Together;
            o.apart = o.filled = o.grid = o.zones = o.intervals = o.lines = false;
            ActivityChart::Plots every = ActivityChart::describe(ActivitySeries::table(), all, o);
            for (ChartSpec &spec : every.specs) {
                spec.legend = ChartSpec::Nowhere;
                for (AxisSpec &axis : spec.axes) axis.shown = false;
            }
            full->setSpecs(every.specs, false);
        }
    }
    showPart();
}

void
ActivityChartWindow::forget()
{
    host()->link(this, ChartScene::Linked());
    pointAt(std::nullopt);
}

void
ActivityChartWindow::showPart()
{
    forget();
    const bool part = plots.rows == 1 && !slider->isAll();
    const double unit = isByDistance() == ActivityChart::Distance ? 1000 : 1;
    QList<ChartSpec> specs = part ? ActivityChart::part(plots.specs, slider->lowerValue() / unit, slider->upperValue() / unit) : plots.specs;
    if (line) for (ChartSpec &spec : specs) for (const AxisSpec &axis : spec.axes) {
        if (ActivityChart::lineOf(axis.id) != ActivityChart::lineOf(line->axis)) continue;
        MarkerSpec own = *line;
        own.axis = axis.id;
        own.id = "line that is dragged";
        spec.markers << own;
    }
    chart->setSpecs(specs, false, plots.rows, plots.lanes);
    relink();
}

void
ActivityChartWindow::askLine(const QString &axis, double at, bool change)
{
    const RideFile::SeriesType type = ActivityChart::lineOf(axis);
    RideItem *ride = rideItem();
    if (!ride || !ride->ride() || isCompare() || type == RideFile::none) return;

    // it stays where it was let go of for as long as they are asked
    if (!change) {
        if (type == RideFile::secs) line = ActivityChart::exhaustion(at);
        else for (const ActivitySeries &entry : ActivitySeries::table()) if (!line && entry.type == type) line = ActivityChart::reference(entry, at);
        showPart();
    }
    ReferenceLineDialog *dialog = new ReferenceLineDialog(this, context, type, change);
    connect(dialog, &ReferenceLineDialog::changed, this, &ActivityChartWindow::redraw);
    dialog->setWindowModality(Qt::ApplicationModal); // so that no other activity is selected
    dialog->setValue(type == RideFile::secs ? ActivityChart::exhausted(ride->ride(), at, options()) : at);
    dialog->move(QCursor::pos() - QPoint(40,40));
    dialog->exec();
    line.reset();
    showPart();
}

void
ActivityChartWindow::zoomTo(IntervalItem *interval)
{
    if (isCompare() || !interval || plots.rows > 1) return;
    const bool distance = isByDistance() == ActivityChart::Distance;
    const double unit = distance ? 1000 * RideFile::converted(1, RideFile::km, GlobalContext::context()->useMetricUnits) : 1;
    slider->setSpan(qFloor((distance ? interval->startKM : interval->start) * unit), qCeil((distance ? interval->stopKM : interval->stop) * unit));
}

void
ActivityChartWindow::zoomOut()
{
    slider->setAll();
}

// Others show what is pointed at here. Not when some are selected, as they are what the others show then
void
ActivityChartWindow::pointAt(std::optional<double> moment)
{
    RideItem *ride = rideItem();
    IntervalItem *shortest = nullptr;
    if (moment && ride && ride->ride() && ride->intervalsSelected().isEmpty()) {
        const QVector<RideFilePoint*> &points = ride->ride()->dataPoints();
        double least = points.isEmpty() ? 0 : points.last()->secs - points.first()->secs; // one of all of it says nothing
        for (IntervalItem *one : ride->intervals()) {
            if (one->type == RideFileInterval::ALL || one->type == RideFileInterval::PEAKPOWER) continue; // those are everywhere
            if (one->start >= *moment || one->stop <= *moment || one->stop - one->start >= least) continue;
            least = one->stop - one->start;
            shortest = one;
        }
    }
    if (shortest == pointed) return;
    // another may have pointed at one since
    const bool ours = pointed && host()->pointedAt() == pointed;
    pointed = shortest;
    if (shortest || ours) context->notifyIntervalHover(shortest);
}

// one that was set while it was hidden
void
ActivityChartWindow::showEvent(QShowEvent *event)
{
    GcChartWindow::showEvent(event);
    if (stale) later();
}

void
ActivityChartWindow::relink()
{
    if (!amVisible()) return; // it is told again when it is shown
    chart->view()->charts().setLinked(isCompare() ? ChartScene::Linked() : host()->linked(this, !pointed || host()->pointedAt() != pointed)); // the mouse is on that one already
}
