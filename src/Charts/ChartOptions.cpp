// SPDX-License-Identifier: GPL-2.0-or-later

#include "ChartOptions.h"
#include "DataFilter.h"

#include "Colors.h"
#include "Context.h"
#include "GenericChart.h"
#include "PaceZones.h"
#include "RideFile.h"
#include "RideFileCache.h"
#include "RideMetadata.h"
#include "RideMetric.h"
#include "SpecialFields.h"
#include "Utils.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <cmath>

//
// What a curve is of
//
const FormulaParameter *
ChartNames::subject(const FormulaParameters &own)
{
    for (const FormulaParameter &p : own.declared) if (p.kind == FormulaParameter::Metric || p.kind == FormulaParameter::Series) return &p;
    return NULL;
}

QString
ChartNames::title(FormulaParameter::Kind kind, const QString &value)
{
    if (kind == FormulaParameter::Series) return RideFile::seriesName(RideFile::seriesForSymbol(value));
    if (kind == FormulaParameter::Field) return SpecialFields::getInstance().displayName(value);
    const RideMetric *metric = DataFilter::metricNamed(value);
    return metric ? Utils::unprotect(metric->name()) : QString(value).replace("_", " ");
}

bool
ChartNames::isTime(FormulaParameter::Kind kind, const QString &value)
{
    if (kind == FormulaParameter::Series) return value == "SECS";
    const RideMetric *metric = DataFilter::metricNamed(value);
    return metric && metric->isTime();
}

bool
ChartNames::isMinutes(FormulaParameter::Kind kind, const QString &value)
{
    const RideMetric *metric = kind == FormulaParameter::Metric ? DataFilter::metricNamed(value) : NULL;
    if (!metric) return false;
    return isMinutes(metric->units(true));
}

bool
ChartNames::isMinutes(const QString &units)
{
    return isUnit(units, "minutes") || PaceZones::isPaceUnit(units);
}

bool
ChartNames::isUnit(const QString &units, const char *what)
{
    if (units == what) return true;
    // the last two are gone, but charts were saved with what they called units. lupdate drops the words of a class that no longer
    // has them, and a release is built after it, so they are named here
    static const char *const kept[] = { QT_TRANSLATE_NOOP("LTMPlot", "minutes"), QT_TRANSLATE_NOOP("LTMPlot", "seconds"), QT_TRANSLATE_NOOP("LTMPlot", "hours"),
                                        QT_TRANSLATE_NOOP("LTMPlot", "watts"), QT_TRANSLATE_NOOP("LTMPlot", "Ramp"), QT_TRANSLATE_NOOP("LTMTool", "Ramp") };
    Q_UNUSED(kept)
    for (const char *where : { "RideMetric", "LTMPlot", "LTMTool" }) if (units == QCoreApplication::translate(where, what)) return true;
    return false;
}

bool
ChartNames::isUnits(const QString &name)
{
    static QSet<QString> known; // until something is set to be otherwise, which may be a metric of the user's
    static const auto watch = QObject::connect(GlobalContext::context(), &GlobalContext::configChanged, GlobalContext::context(), []() { known.clear(); });
    Q_UNUSED(watch)

    // m and M are not the same, and a longer one is however it is written
    if (known.isEmpty()) {
        const auto add = [](const QString &unit) { known << unit; if (unit.size() > 2) known << unit.toLower(); };
        for (int i=0; i<RideFile::none; i++) add(RideFile::unitName(static_cast<RideFile::SeriesType>(i), NULL));
        const RideMetricFactory &factory = RideMetricFactory::instance();
        for (int i=0; i<factory.metricCount(); i++) {
            const RideMetric *metric = factory.rideMetric(factory.metricName(i));
            if (metric) for (bool metres : { true, false }) add(metric->units(metres));
        }
        for (const char *unit : { "%", "bpm", "bpm/s", "beats", "cm", "feet", "ft", "g/dL", "hours", "joules", "kcal", "kg", "kJ", "km", "kph", "lbs", "meters", "metres", "miles", "min/100m", "min/100yd", "min/500m", "min/km",
                                  "min/mile", "minutes", "ml/min/kg", "mm", "mph", "ms", "msec", "N", "rpm", "rpm/s", "seconds", "secs", "spm", "strokes", "strokes/min", "W", "w/kg", "watts", "watts/kg", "watts/s" }) add(unit);
        // some have a name there that says what it is and not what it is in
        QStringList none = { QString(), RideFile::unitName(RideFile::none, NULL), RideFile::unitName(RideFile::interval, NULL), RideFile::unitName(RideFile::lat, NULL), RideFile::unitName(RideFile::lon, NULL) };
        for (const char *word : { "ratio", "R", "Stroke" }) none << word << QCoreApplication::translate("RideMetric", word);
        for (const QString &word : std::as_const(none)) { known.remove(word); known.remove(word.toLower()); }
    }
    return known.contains(name) || (name.size() > 2 && known.contains(name.toLower()));
}

bool
ChartNames::isDistance(const QString &axis)
{
    for (const QString &name : { QString("km"), QString("miles"), QString("distance"), RideFile::unitName(RideFile::km, NULL), RideFile::seriesName(RideFile::km) }) if (!axis.trimmed().compare(name, Qt::CaseInsensitive)) return true;
    return false;
}

bool
ChartNames::isPercent(const QString &axis)
{
    return axis == "%" || axis == QCoreApplication::translate("ChartKind", "Percent");
}

QString
ChartNames::unit(FormulaParameter::Kind kind, const QString &value)
{
    if (kind == FormulaParameter::Field) return title(kind, value);
    if (isTime(kind, value)) return RideMetric::tr("Time");
    QString unit;
    if (kind == FormulaParameter::Series && value == "WBAL") unit = RideFile::unitName(RideFile::wprime, NULL);
    else if (kind == FormulaParameter::Series) unit = RideFile::unitName(RideFile::seriesForSymbol(value), NULL);
    else if (const RideMetric *metric = DataFilter::metricNamed(value)) unit = metric->units(GlobalContext::context()->useMetricUnits);
    return unit.isEmpty() ? title(kind, value) : unit; // those that have none can't share an axis
}

int
ChartNames::draw(FormulaParameter::Kind kind, const QString &value)
{
    const RideMetric *metric = kind == FormulaParameter::Metric ? DataFilter::metricNamed(value) : NULL;
    return metric && metric->type() == RideMetric::Total ? GC_CHART_BAR : GC_CHART_LINE;
}

const QStringList &
ChartNames::palette()
{
    static const QStringList colors { "#4c93f0", "#f2a030", "#5fb8a5", "#b58cf0", "#e0529c", "#74c476", "#8fa8c8", "#c49a6c" };
    return colors;
}

QString
ChartNames::color(FormulaParameter::Kind kind, const QString &value, const QStringList &taken)
{
    // the first is what it has elsewhere, when there is one. They follow the theme
    QStringList list;
    const auto standard = [&](int index) { list << QColor(1, 1, index).name(); };
    if (kind == FormulaParameter::Series) list << RideFile::colorFor(RideFile::seriesForSymbol(value)).name();
    else if (const RideMetric *metric = DataFilter::metricNamed(value)) {
        const QString units = metric->units(true);
        if (isUnit(units, "watts")) standard(CPOWER);
        else if (isUnit(units, "bpm")) standard(CHEARTRATE);
        else if (isUnit(units, "rpm")) standard(CCADENCE);
        else if (isUnit(units, "kph")) standard(CSPEED);
    }
    list << palette();
    for (const QString &c : list) if (!taken.contains(c, Qt::CaseInsensitive)) return c;
    return list.first();
}

QString
ChartNames::resolve(const QString &text, const FormulaParameters &own, const FormulaParameters &shared)
{
    static const QRegularExpression parameter("(\\$[A-Za-z_][A-Za-z0-9_]*)(\\.unit|\\.axis|\\.counted)?");
    QString out;
    int from = 0;
    for (auto i = parameter.globalMatch(text); i.hasNext(); ) {
        const QRegularExpressionMatch m = i.next();
        out += text.mid(from, m.capturedStart() - from);
        from = m.capturedEnd();

        const FormulaParameters &where = own.find(m.captured(1)) ? own : shared;
        const FormulaParameter *p = where.find(m.captured(1));
        if (!p) { out += m.captured(0); continue; }
        const QVariant value = p->allowed(where.values.value(p->name));
        switch (p->kind) {
        case FormulaParameter::Metric:
        case FormulaParameter::Series: {
            const QString name = title(p->kind, value.toString());
            // dist() has W'bal as the percentage of W' that is used
            // and conversion() has a metric of time in minutes
            const bool minutes = m.captured(2) == ".counted" && p->kind == FormulaParameter::Metric && isTime(p->kind, value.toString());
            const QString is = minutes ? QCoreApplication::translate("ChartKind", "minutes")
                             : m.captured(2) == ".counted" && value.toString() == "WBAL" ? QCoreApplication::translate("ChartKind", "% used") : unit(p->kind, value.toString());
            // an axis is called what it is of, with the units if it has any
            out += m.captured(2).isEmpty() ? name : m.captured(2) == ".unit" ? is : name.contains(is, Qt::CaseInsensitive) || (isTime(p->kind, value.toString()) && !minutes) ? name : QString("%1 (%2)").arg(name, is);
            break;
        }
        case FormulaParameter::Field: out += title(p->kind, value.toString()); break;
        case FormulaParameter::Period: out += FormulaParameter::periodName(value.toString()); break;
        case FormulaParameter::Choice: out += p->choice(value); break;
        case FormulaParameter::Pick: {
            // the units are in brackets, if it has any and it is not turned off
            static const QRegularExpression brackets("^(.*\\S)\\s*\\(([^()]*)\\)$");
            const QString label = p->choice(value);
            const QRegularExpressionMatch in = brackets.match(label);
            const QString name = in.hasMatch() ? in.captured(1) : label, unit = where.isOn(*p) ? in.captured(2) : QString();
            out += m.captured(2).isEmpty() ? name : m.captured(2) == ".axis" && unit.isEmpty() ? name : unit;
            break;
        }
        default: out += QString::number(value.toDouble()); break;
        }
    }
    return out + text.mid(from);
}

//
// Choosing a metric or data series
//
DataPicker::DataPicker(const FormulaParameter &p, const QString &value, bool open, QWidget *parent) : QWidget(parent), value_(value)
{
    const FormulaParameter::Kind kind = p.kind;
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    button = new QPushButton(this);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    layout->addWidget(button);

    drawer = new QWidget(this);
    QVBoxLayout *inside = new QVBoxLayout(drawer);
    inside->setContentsMargins(0,0,0,0);
    search = new QLineEdit(drawer);
    search->setPlaceholderText(tr("Search"));
    search->setClearButtonEnabled(true);
    inside->addWidget(search);
    list = new QTreeWidget(drawer);
    list->setColumnCount(2);
    list->setHeaderHidden(true);
    list->setRootIsDecorated(false);
    list->setUniformRowHeights(true);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    list->setFixedHeight(220 *dpiYFactor);
#ifdef Q_OS_MACOS
    list->setAttribute(Qt::WA_MacShowFocusRect, 0);
#endif
    inside->addWidget(list);
    layout->addWidget(drawer);

    const auto add = [&](const QString &what, const QString &about = QString()) {
        QTreeWidgetItem *item = new QTreeWidgetItem(list, QStringList() << ChartNames::title(kind, what) << ChartNames::unit(kind, what));
        if (item->text(1) == item->text(0)) item->setText(1, "");
        item->setData(0, Qt::UserRole, what);
        item->setToolTip(0, about);
        return item;
    };
    bool known = false;
    if (kind == FormulaParameter::Series) {
        foreach (const QString &symbol, RideFile::symbols()) {
            if (symbol == "" || symbol == "INDEX" || (p.bests && !RideFileCache::hasMeanMax(RideFile::seriesForSymbol(symbol)))) continue;
            add(symbol);
            known |= symbol == value;
        }
    } else if (kind == FormulaParameter::Field) {
        // those that take the place of a metric are not
        foreach (const FieldDefinition &field, GlobalContext::context()->rideMetadata->getFields()) {
            if (field.name == "" || SpecialFields::getInstance().isMetric(field.name)) continue;
            add(field.name);
            known |= field.name == value;
        }
    } else {
        // those that are only there for charts that have them already are not offered
        const RideMetricFactory &factory = RideMetricFactory::instance();
        for (int i=0; i<factory.metricCount(); i++) {
            const RideMetric *metric = factory.rideMetric(factory.metricName(i));
            const QString name = DataFilter::nameOf(metric);
            if (factory.metricName(i).startsWith("compatibility_") && name != value) continue;
            add(name, metric->description());
            known |= name == value;
        }
    }
    if (!known && value != "") add(value); // it may be a metric that is not there any more
    list->sortItems(0, Qt::AscendingOrder);
    list->header()->setStretchLastSection(false);
    list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    choose(value);
    button->setVisible(!open);
    show(open);

    connect(button, &QPushButton::clicked, this, [this]() { show(drawer->isHidden()); });
    connect(search, &QLineEdit::textChanged, this, &DataPicker::filter);
    connect(search, &QLineEdit::returnPressed, this, [this]() { // the first that is left
        for (int i=0; i<list->topLevelItemCount(); i++)
            if (!list->topLevelItem(i)->isHidden()) { list->setCurrentItem(list->topLevelItem(i)); break; }
    });
    connect(list, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
        if (!item || item->data(0, Qt::UserRole).toString() == value_) return;
        value_ = item->data(0, Qt::UserRole).toString();
        button->setText(item->text(0));
        emit chosen(value_);
    });
}

void
DataPicker::choose(const QString &value)
{
    for (int i=0; i<list->topLevelItemCount(); i++) {
        QTreeWidgetItem *item = list->topLevelItem(i);
        if (item->data(0, Qt::UserRole).toString() != value) continue;
        list->setCurrentItem(item);
        button->setText(item->text(0));
        list->scrollToItem(item, QAbstractItemView::PositionAtCenter);
        return;
    }
}

void
DataPicker::show(bool open)
{
    drawer->setVisible(open);
    if (!open) return;
    search->setFocus();
    if (list->currentItem()) list->scrollToItem(list->currentItem(), QAbstractItemView::PositionAtCenter);
}

void
DataPicker::filter(const QString &words)
{
    const QStringList all = words.split(" ", Qt::SkipEmptyParts);
    for (int i=0; i<list->topLevelItemCount(); i++) {
        QTreeWidgetItem *item = list->topLevelItem(i);
        bool found = true;
        for (const QString &word : all) found &= item->text(0).contains(word, Qt::CaseInsensitive);
        item->setHidden(!found);
    }
}

//
// The controls
//
ChartOptions::ChartOptions(QWidget *parent) : QWidget(parent)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
}

void
ChartOptions::setDeclared(const QList<FormulaParameter> &list, QHash<QString, QVariant> *kept, bool open)
{
    // it may be one of these that is telling us
    if (controls) {
        controls->hide();
        controls->deleteLater();
    }
    declared = list;
    values = kept;
    dependents.clear();
    controls = new QWidget(this);
    QFormLayout *form = new QFormLayout(controls);
    form->setContentsMargins(0,0,0,0);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    for (const FormulaParameter &p : declared) {
        const bool data = p.kind == FormulaParameter::Metric || p.kind == FormulaParameter::Series || p.kind == FormulaParameter::Field;
        QWidget *one = control(p, open && data);
        QLabel *label = new QLabel(p.kind == FormulaParameter::Tick ? QString() : p.label, controls);
        form->addRow(label, one);
        if (!p.needs.isEmpty()) {
            QLabel *why = new QLabel(controls);
            why->setWordWrap(true);
            why->setEnabled(false); // it is grey as well
            form->addRow(QString(), why);
            dependents << Dependent { p, one, label, why };
        }
        if (data) open = false;
    }
    layout()->addWidget(controls);
    turnOff();
}

// what is in the way, in the words that it has
QString
ChartOptions::reason(const FormulaParameter &p) const
{
    const FormulaParameters now { declared, *values };
    const FormulaParameter *other = now.find(p.needs);
    if (!other) return QString();
    const QVariant is = other->allowed(values->value(other->name));

    switch (other->kind) {
    case FormulaParameter::Tick:   return (is.toDouble() != 0 ? tr("Not with \"%1\"") : tr("Only with \"%1\"")).arg(other->label);
    case FormulaParameter::Pick:
    case FormulaParameter::Choice: return tr("Not for %1").arg(other->choice(is));
    case FormulaParameter::Period: return tr("Not for %1").arg(FormulaParameter::periodName(is.toString()));
    case FormulaParameter::Number: return tr("Not for %1").arg(is.toString());
    default:                       return tr("Not for %1").arg(ChartNames::title(other->kind, is.toString()));
    }
}

// Those that would do nothing. They keep what they are set to
void
ChartOptions::turnOff()
{
    const FormulaParameters now { declared, *values };
    QFormLayout *form = static_cast<QFormLayout*>(controls->layout());
    for (const Dependent &one : dependents) {
        const bool on = now.isOn(one.parameter);
        one.control->setEnabled(on);
        one.label->setEnabled(on);
        one.why->setText(on ? QString() : reason(one.parameter));
        form->setRowVisible(one.why, !on);
    }
}

QWidget *
ChartOptions::control(const FormulaParameter &p, bool open)
{
    const QVariant value = p.allowed(values->value(p.name));

    // one that is as declared is not kept, so that it follows what is declared
    const auto set = [this, p](const QVariant &x) {
        if (x == p.value) {
            values->remove(p.name);
        } else {
            values->insert(p.name, x);
        }
        turnOff();
        emit changed();
    };

    switch (p.kind) {
    case FormulaParameter::Metric:
    case FormulaParameter::Series:
    case FormulaParameter::Field: {
            DataPicker *picker = new DataPicker(p, value.toString(), open, controls);
            connect(picker, &DataPicker::chosen, this, [set](const QString &x) { set(x); });
            return picker;
        }
    case FormulaParameter::Tick: {
            QCheckBox *box = new QCheckBox(p.label, controls);
            box->setChecked(value.toDouble() != 0);
            connect(box, &QCheckBox::toggled, this, [set](bool on) { set(on ? 1.0 : 0.0); });
            return box;
        }
    case FormulaParameter::Number: {
            QDoubleSpinBox *box = new QDoubleSpinBox(controls);
            int decimals = 0;
            for (double x : { p.value.toDouble(), p.least, p.most })
                decimals = qMax(decimals, int(QString::number(x, 'f', 6).remove(QRegularExpression("0+$")).section('.', 1).length()));
            box->setDecimals(decimals);
            box->setSingleStep(pow(10, -decimals));
            box->setRange(p.least, p.most);
            box->setValue(value.toDouble());
            box->setKeyboardTracking(false); // it is drawn again for each
            connect(box, &QDoubleSpinBox::valueChanged, this, [set](double x) { set(x); });
            return box;
        }
    default: break;
    }

    // there are only a few of the rest
    QComboBox *combo = new QComboBox(controls);
    if (p.kind == FormulaParameter::Period) {
        for (const QString &id : FormulaParameter::periods()) combo->addItem(FormulaParameter::periodName(id), id);
    } else {
        for (int i=0; i<p.choices.count(); i++) combo->addItem(p.choices[i], p.kind == FormulaParameter::Pick ? p.picks[i] : QVariant(double(i)));
    }
    combo->setCurrentIndex(qMax(0, combo->findData(value)));
    connect(combo, &QComboBox::currentIndexChanged, this, [set, combo](int i) { set(combo->itemData(i)); });
    return combo;
}
