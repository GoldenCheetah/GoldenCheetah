/*
 * SPDX-FileCopyrightText: 2026 Joachim Kohlhammer (joachim.kohlhammer@gmx.de)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include "Measures.h"


namespace CloudMeasures {

    extern const QStringList CloudSymbols;
    bool isCloudSymbol(const QString &symbol);
    QString displayName(const QString &symbol, const MeasuresGroup *group);
    QStringList displayFieldNames(const MeasuresGroup &group);

    extern const QString SleepSymbol;
    enum SleepFields {
        SleepTime = 0,
        NapTime,
        UnmeasurableSleep,
        DeepSleep,
        LightSleep,
        RemSleep,
        AwakeSleep,
        AvgRespiration,
        LowestRespiration,
        HighestRespiration,
        AwakeCount,
        AvgSleepStress,
        AvgHr,
        Rating
    };
    bool createSleepGroup(Measures *measures);

    extern const QString EnergySymbol;
    enum EnergyFields {
        HrMin = 0,
        HrMax,
        HrRest,
        CalRest,
        CalActive,
        CalTotal,
        EnergyMin,
        EnergyMax,
        EnergyRecharged,
        EnergyDrained,
        EnergyEoD,
        IntMod,
        IntVig
    };
    bool createEnergyGroup(Measures *measures);

    extern const QString StressSymbol;
    enum StressFields {
        AvgLevel = 0,
        MaxLevel,
        TotalDuration,
        RestDuration,
        ActivityDuration,
        LowDuration,
        MediumDuration,
        HighDuration,
    };
    bool createStressGroup(Measures *measures);

    extern const QString MovementSymbol;
    enum MovementFields {
        Steps = 0,
        StepsGoal,
        StepsDist,
        FloorsAsc,
        FloorsAscDist,
        FloorsDesc,
        FloorsDescDist,
    };
    bool createMovementGroup(Measures *measures);
}
