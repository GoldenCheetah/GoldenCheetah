/*
 * SPDX-FileCopyrightText: 2026 Joachim Kohlhammer (joachim.kohlhammer@gmx.de)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "CloudMeasures.h"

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


bool
CloudMeasures::createSleepGroup
(Measures *measures)
{
    MeasuresGroup *group = new MeasuresGroup(
        SleepSymbol,
        QObject::tr("Sleep"),
        { "SLEEP_TIME",
          "NAP_TIME",
          "UNMEASURABLE_SLEEP",
          "DEEP_SLEEP",
          "LIGHT_SLEEP",
          "REM_SLEEP",
          "AWAKE_SLEEP",
          "AVG_RESPIRATION",
          "LOWEST_RESPIRATION",
          "HIGHEST_RESPIRATION",
          "AWAKE_COUNT",
          "AVG_SLEEP_STRESS",
          "AVG_HR",
          "RATING" },
        { QObject::tr("Sleep time"),
          QObject::tr("Nap time"),
          QObject::tr("Unmeasurable sleep"),
          QObject::tr("Deep sleep"),
          QObject::tr("Light sleep"),
          QObject::tr("REM sleep"),
          QObject::tr("Awake sleep"),
          QObject::tr("Average respiration"),
          QObject::tr("Lowest respiration"),
          QObject::tr("Highest respiration"),
          QObject::tr("Awake count"),
          QObject::tr("Average sleep stress"),
          QObject::tr("Average HR"),
          QObject::tr("Rating") },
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
        { "HR_MIN",
          "HR_MAX",
          "HR_REST",
          "CAL_REST",
          "CAL_ACTIVE",
          "CAL_TOTAL",
          "ENERGY_MIN",
          "ENERGY_MAX",
          "ENERGY_RECHARGED",
          "ENERGY_DRAINED",
          "ENERGY_EOD",
          "INT_MOD",
          "INT_VIG" },
        { QObject::tr("Minimum HR"),
          QObject::tr("Maximum HR"),
          QObject::tr("Resting HR"),
          QObject::tr("Resting calories"),
          QObject::tr("Active calories"),
          QObject::tr("Total calories"),
          QObject::tr("Minimum energy"),
          QObject::tr("Maximum energy"),
          QObject::tr("Energy recharged"),
          QObject::tr("Energy drained"),
          QObject::tr("Energy at day end"),
          QObject::tr("Moderate intensity"),
          QObject::tr("Vigorous intensity") },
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
        { "AVG_LEVEL",
          "MAX_LEVEL",
          "TOTAL_MIN",
          "REST_MIN",
          "ACTIVE_MIN",
          "LOW_MIN",
          "MEDIUM_MIN",
          "HIGH_MIN" },
        { QObject::tr("Average level"),
          QObject::tr("Maximum level"),
          QObject::tr("Total"),
          QObject::tr("Rest"),
          QObject::tr("Active"),
          QObject::tr("Low"),
          QObject::tr("Medium"),
          QObject::tr("High") },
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
        { "STEPS",
          "STEPS_GOAL",
          "STEPS_KM",
          "FLOORS_ASC",
          "FLOORS_ASC_M",
          "FLOORS_DESC",
          "FLOORS_DESC_M" },
        { QObject::tr("Steps"),
          QObject::tr("Steps (Goal)"),
          QObject::tr("Steps distance"),
          QObject::tr("Floors ascended"),
          QObject::tr("Ascent distance"),
          QObject::tr("Floors descended"),
          QObject::tr("Descent distance") },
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
