/*
 * SPDX-FileCopyrightText: 2026 Joachim Kohlhammer (joachim.kohlhammer@gmx.de)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "CloudMeasures.h"

#include <QHash>
#include <QObject>

#include "Units.h"


const QString CloudMeasures::SleepSymbol = QStringLiteral("Sleep");
const QString CloudMeasures::EnergySymbol = QStringLiteral("Energy");
const QString CloudMeasures::StressSymbol = QStringLiteral("Stress");
const QString CloudMeasures::MovementSymbol = QStringLiteral("Movement");

const QStringList CloudMeasures::CloudSymbols = {
    CloudMeasures::SleepSymbol,
    CloudMeasures::EnergySymbol,
    CloudMeasures::StressSymbol,
    CloudMeasures::MovementSymbol
};

bool
CloudMeasures::isCloudSymbol
(const QString &symbol)
{
    return CloudSymbols.contains(symbol);
}


namespace {

// Keep the original label alongside its field symbol so that a saved default
// can be distinguished from an athlete's own label, even after reordering.
struct DefaultField {
    const char *symbol;
    const char *label;
};

const QHash<QString, QList<DefaultField>> defaultFields = {
    { CloudMeasures::SleepSymbol, {
        { "SLEEP_TIME", QT_TRANSLATE_NOOP("QObject", "Sleep time") },
        { "NAP_TIME", QT_TRANSLATE_NOOP("QObject", "Nap time") },
        { "UNMEASURABLE_SLEEP", QT_TRANSLATE_NOOP("QObject", "Unmeasurable sleep") },
        { "DEEP_SLEEP", QT_TRANSLATE_NOOP("QObject", "Deep sleep") },
        { "LIGHT_SLEEP", QT_TRANSLATE_NOOP("QObject", "Light sleep") },
        { "REM_SLEEP", QT_TRANSLATE_NOOP("QObject", "REM sleep") },
        { "AWAKE_SLEEP", QT_TRANSLATE_NOOP("QObject", "Awake sleep") },
        { "AVG_RESPIRATION", QT_TRANSLATE_NOOP("QObject", "Average respiration") },
        { "LOWEST_RESPIRATION", QT_TRANSLATE_NOOP("QObject", "Lowest respiration") },
        { "HIGHEST_RESPIRATION", QT_TRANSLATE_NOOP("QObject", "Highest respiration") },
        { "AWAKE_COUNT", QT_TRANSLATE_NOOP("QObject", "Awake count") },
        { "AVG_SLEEP_STRESS", QT_TRANSLATE_NOOP("QObject", "Average sleep stress") },
        { "AVG_HR", QT_TRANSLATE_NOOP("QObject", "Average HR") },
        { "RATING", QT_TRANSLATE_NOOP("QObject", "Rating") }
    } },
    { CloudMeasures::EnergySymbol, {
        { "HR_MIN", QT_TRANSLATE_NOOP("QObject", "Minimum HR") },
        { "HR_MAX", QT_TRANSLATE_NOOP("QObject", "Maximum HR") },
        { "HR_REST", QT_TRANSLATE_NOOP("QObject", "Resting HR") },
        { "CAL_REST", QT_TRANSLATE_NOOP("QObject", "Resting calories") },
        { "CAL_ACTIVE", QT_TRANSLATE_NOOP("QObject", "Active calories") },
        { "CAL_TOTAL", QT_TRANSLATE_NOOP("QObject", "Total calories") },
        { "ENERGY_MIN", QT_TRANSLATE_NOOP("QObject", "Minimum energy") },
        { "ENERGY_MAX", QT_TRANSLATE_NOOP("QObject", "Maximum energy") },
        { "ENERGY_RECHARGED", QT_TRANSLATE_NOOP("QObject", "Energy recharged") },
        { "ENERGY_DRAINED", QT_TRANSLATE_NOOP("QObject", "Energy drained") },
        { "ENERGY_EOD", QT_TRANSLATE_NOOP("QObject", "Energy at day end") },
        { "INT_MOD", QT_TRANSLATE_NOOP("QObject", "Moderate intensity") },
        { "INT_VIG", QT_TRANSLATE_NOOP("QObject", "Vigorous intensity") }
    } },
    { CloudMeasures::StressSymbol, {
        { "AVG_LEVEL", QT_TRANSLATE_NOOP("QObject", "Average level") },
        { "MAX_LEVEL", QT_TRANSLATE_NOOP("QObject", "Maximum level") },
        { "TOTAL_MIN", QT_TRANSLATE_NOOP("QObject", "Total") },
        { "REST_MIN", QT_TRANSLATE_NOOP("QObject", "Rest") },
        { "ACTIVE_MIN", QT_TRANSLATE_NOOP("QObject", "Active") },
        { "LOW_MIN", QT_TRANSLATE_NOOP("QObject", "Low") },
        { "MEDIUM_MIN", QT_TRANSLATE_NOOP("QObject", "Medium") },
        { "HIGH_MIN", QT_TRANSLATE_NOOP("QObject", "High") }
    } },
    { CloudMeasures::MovementSymbol, {
        { "STEPS", QT_TRANSLATE_NOOP("QObject", "Steps") },
        { "STEPS_GOAL", QT_TRANSLATE_NOOP("QObject", "Steps (Goal)") },
        { "STEPS_KM", QT_TRANSLATE_NOOP("QObject", "Steps distance") },
        { "FLOORS_ASC", QT_TRANSLATE_NOOP("QObject", "Floors ascended") },
        { "FLOORS_ASC_M", QT_TRANSLATE_NOOP("QObject", "Ascent distance") },
        { "FLOORS_DESC", QT_TRANSLATE_NOOP("QObject", "Floors descended") },
        { "FLOORS_DESC_M", QT_TRANSLATE_NOOP("QObject", "Descent distance") }
    } },
    // Match the defaults in Resources/ini/measures.ini.
    { QT_TRANSLATE_NOOP("QObject", "Nutrition"), {
        { "Energy", QT_TRANSLATE_NOOP("QObject", "Calories") },
        //: Carbohydrates in the nutrition table
        { "CHO", QT_TRANSLATE_NOOP("QObject", "CHO") },
        //: Protein in the nutrition table
        { "PRO", QT_TRANSLATE_NOOP("QObject", "PRO") },
        //: Fat in the nutrition table
        { "FAT", QT_TRANSLATE_NOOP("QObject", "FAT") }
    } }
};

QStringList fieldSymbols(const QString &group)
{
    QStringList symbols;
    for (const auto &field : defaultFields.value(group))
        symbols.append(QLatin1String(field.symbol));
    return symbols;
}

QStringList fieldNames(const QString &group)
{
    QStringList names;
    for (const auto &field : defaultFields.value(group))
        names.append(QObject::tr(field.label));
    return names;
}

} // namespace


QString
CloudMeasures::displayName(const QString &symbol, const MeasuresGroup *group)
{
    const QString name = group ? group->getName() : symbol;
    if (name != symbol || !defaultFields.contains(symbol))
        return name;

    // The wizard also lists cloud groups before they have been created.
    return QObject::tr(symbol.toUtf8().constData());
}


QStringList
CloudMeasures::displayFieldNames(const MeasuresGroup &group)
{
    QStringList names = group.getFieldNames();
    const auto fields = defaultFields.value(group.getSymbol());
    if (fields.isEmpty())
        return names;

    const QStringList symbols = group.getFieldSymbols();
    for (const auto &field : fields) {
        const auto i = symbols.indexOf(QLatin1String(field.symbol));
        if (i >= 0 && i < names.size() && names.at(i) == QLatin1String(field.label))
            names[i] = QObject::tr(field.label);
    }
    return names;
}


bool
CloudMeasures::createSleepGroup
(Measures *measures)
{
    MeasuresGroup *group = new MeasuresGroup(
        SleepSymbol,
        QObject::tr("Sleep"),
        fieldSymbols(SleepSymbol),
        fieldNames(SleepSymbol),
        { QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("1/min"), QObject::tr("1/min"), QObject::tr("1/min"), "", "", QObject::tr("1/min"), "" },
        { QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("1/min"), QObject::tr("1/min"), QObject::tr("1/min"), "", "", QObject::tr("1/min"), "" },
        { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 },
        { { "SLEEP_TIME" },
          { "NAP_TIME" },
          { "UNMEASURABLE_SLEEP" },
          { "DEEP_SLEEP" },
          { "LIGHT_SLEEP" },
          { "REM_SLEEP" },
          { "AWAKE_SLEEP" },
          { "AVG_RESPIRATION" },
          { "LOWEST_RESPIRATION" },
          { "HIGHEST_RESPIRATION" },
          { "AWAKE_COUNT" },
          { "AVG_SLEEP_STRESS" },
          { "AVG_HR" },
          { "RATING" } },
        measures->getDir(),
        measures->getWithData());
    if (! measures->addGroup(group)) {
        delete group;
        return false;
    }
    return true;
}


bool
CloudMeasures::createEnergyGroup
(Measures *measures)
{
    MeasuresGroup *group = new MeasuresGroup(
        EnergySymbol,
        QObject::tr("Energy"),
        fieldSymbols(EnergySymbol),
        fieldNames(EnergySymbol),
        { QObject::tr("1/min"), QObject::tr("1/min"), QObject::tr("1/min"), QObject::tr("kcal"), QObject::tr("kcal"), QObject::tr("kcal"), "", "", "", "", "", QObject::tr("min"), QObject::tr("min") },
        { QObject::tr("1/min"), QObject::tr("1/min"), QObject::tr("1/min"), QObject::tr("kcal"), QObject::tr("kcal"), QObject::tr("kcal"), "", "", "", "", "", QObject::tr("min"), QObject::tr("min") },
        { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 },
        { { "HR_MIN" },
          { "HR_MAX" },
          { "HR_REST" },
          { "CAL_REST" },
          { "CAL_ACTIVE" },
          { "CAL_TOTAL" },
          { "ENERGY_MIN" },
          { "ENERGY_MAX" },
          { "ENERGY_RECHARGED" },
          { "ENERGY_DRAINED" },
          { "ENERGY_EOD" },
          { "INT_MOD" },
          { "INT_VIG" } },
        measures->getDir(),
        measures->getWithData());
    if (! measures->addGroup(group)) {
        delete group;
        return false;
    }
    return true;
}


bool
CloudMeasures::createStressGroup
(Measures *measures)
{
    MeasuresGroup *group = new MeasuresGroup(
        StressSymbol,
        QObject::tr("Stress"),
        fieldSymbols(StressSymbol),
        fieldNames(StressSymbol),
        { "", "", QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min") },
        { "", "", QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min"), QObject::tr("min") },
        { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 },
        { { "AVG_LEVEL" },
          { "MAX_LEVEL" },
          { "TOTAL_MIN" },
          { "REST_MIN" },
          { "ACTIVE_MIN" },
          { "LOW_MIN" },
          { "MEDIUM_MIN" },
          { "HIGH_MIN" } },
        measures->getDir(),
        measures->getWithData());
    if (! measures->addGroup(group)) {
        delete group;
        return false;
    }
    return true;
}


bool
CloudMeasures::createMovementGroup
(Measures *measures)
{
    MeasuresGroup *group = new MeasuresGroup(
        MovementSymbol,
        QObject::tr("Movement"),
        fieldSymbols(MovementSymbol),
        fieldNames(MovementSymbol),
        { "", "", QObject::tr("km"), "", QObject::tr("m"), "", QObject::tr("m") },
        { "", "", QObject::tr("mi"), "", QObject::tr("ft"), "", QObject::tr("ft") },
        { 1.0, 1.0, MILES_PER_KM, 1.0, FEET_PER_METER, 1.0, FEET_PER_METER },
        { { "STEPS" },
          { "STEPS_GOAL" },
          { "STEPS_KM" },
          { "FLOORS_ASC" },
          { "FLOORS_ASC_M" },
          { "FLOORS_DESC" },
          { "FLOORS_DESC_M" } },
        measures->getDir(),
        measures->getWithData());
    if (! measures->addGroup(group)) {
        delete group;
        return false;
    }
    return true;
}
