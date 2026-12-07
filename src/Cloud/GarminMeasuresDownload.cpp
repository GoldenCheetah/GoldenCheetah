/*
 * Copyright (c) 2026 Damien.Grauser (damien.grauser@pev-geneve.ch)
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

#include "GarminMeasuresDownload.h"
#include "GarminPersonalAPI.h"
#include "CloudMeasures.h"
#include "Athlete.h"
#include "Settings.h"
#include "Secrets.h"

#include <QTimeZone>

Q_DECLARE_LOGGING_CATEGORY(gcGarmin)

#ifdef Q_CC_MSVC
#define printd(fmt, ...) qCDebug(gcGarmin, fmt, __VA_ARGS__);
#else
#define printd(fmt, args...) qCDebug(gcGarmin, fmt, ##args);
#endif

GarminMeasuresDownload::GarminMeasuresDownload(Context *context) : context(context)
{

}

GarminMeasuresDownload::~GarminMeasuresDownload() = default;


bool
GarminMeasuresDownload::supportsGroup
(const QString &group) const
{
    return    group == "Body"
           || group == "Hrv"
           || group == "Sleep"
           || group == "Stress"
           || group == "Energy"
           || group == "Movement";
}


std::optional<MeasuresImporter::Function>
GarminMeasuresDownload::importFunction
(const QString &group)
{
    if (group == "Body") {
        return std::optional<Function>([this](QString& error, QDateTime from, QDateTime to, QList<Measure>& measures) {
            return getBodyMeasures(error, from, to, measures);
        });
    } else if (group == "Hrv") {
        return std::optional<Function>([this](QString& error, QDateTime from, QDateTime to, QList<Measure>& measures) {
            return getHrvMeasures(error, from, to, measures);
        });
    } else if (group == "Sleep") {
        return std::optional<Function>([this](QString& error, QDateTime from, QDateTime to, QList<Measure>& measures) {
            return getSleepMeasures(error, from, to, measures);
        });
    } else if (group == "Stress") {
        return std::optional<Function>([this](QString& error, QDateTime from, QDateTime to, QList<Measure>& measures) {
            return getStressMeasures(error, from, to, measures);
        });
    } else if (group == "Energy") {
        return std::optional<Function>([this](QString& error, QDateTime from, QDateTime to, QList<Measure>& measures) {
            return getEnergyMeasures(error, from, to, measures);
        });
    } else if (group == "Movement") {
        return std::optional<Function>([this](QString& error, QDateTime from, QDateTime to, QList<Measure>& measures) {
            return getMovementMeasures(error, from, to, measures);
        });
    }
    return std::nullopt;
}


bool GarminMeasuresDownload::initializeApi(QString &error)
{
    if (garminPersonalAPI) {
        return true;
    }

    const QString key =
        appsettings->cvalue(context->athlete->cyclist, GC_GARMIN_API_KEY, "")
            .toString();

    if (key.isEmpty()) {
        error = tr("You must set a Garmin Personal API key first");
        return false;
    }

    garminPersonalAPI =
        std::make_unique<GarminPersonalAPI>(key);
    garminPersonalAPI->setCacheAllowed(true);

    return true;
}


bool
GarminMeasuresDownload::getBodyMeasures(QString &error, QDateTime from, QDateTime to,
                                        QList<Measure> &data)
{
    printd("GarminMeasuresDownload::getBodyMeasures\n");

    emit importStarted(100);

    if (!initializeApi(error)) {
        emit importEnded(100);
        return false;
    }

    GarminPersonalAPI::AthleteMetricsListing listing = garminPersonalAPI->athleteMetrics(from.date(), to.date(), GarminPersonalAPI::Metric::Weight);

    if (listing.hasError()) {
        error = listing.errorText;
        emit importEnded(100);
        return false;
    }

    emit importProgress(50);

    for (auto [day, metrics] : listing.metrics.asKeyValueRange()) {
        GarminPersonalAPI::WeightEntry &weight = metrics.weight;
        if (weight.weight <= 0.0) {
            continue;
        }

        Measure m;

        m.when = weight.startTimeLocal.isValid()
               ? weight.startTimeLocal
               : (  weight.startTime.isValid()
                  ? weight.startTime
                  : QDateTime(day, QTime(12, 0), QTimeZone::UTC));
        m.source = Measure::Garmin;
        m.originalSource = "Garmin";

        const double weightKg = weight.weight;

        m.values[Measure::WeightKg] = weightKg;
        printd("weight : %f", weightKg);

        if (weight.bodyFat > 0.0) {
            m.values[Measure::FatPercent] = weight.bodyFat;
            m.values[Measure::FatKg] =
                weightKg * weight.bodyFat / 100.0;

            m.values[Measure::LeanKg] =
                weightKg * (100.0 - weight.bodyFat) / 100.0;
        }

        if (weight.muscleMass > 0.0)
            m.values[Measure::MuscleKg] = weight.muscleMass;

        if (weight.boneMass > 0.0)
            m.values[Measure::BonesKg] = weight.boneMass;


        data.append(m);
    }

    emit importEnded(100);
    return true;
}


bool
GarminMeasuresDownload::getSleepMeasures
(QString &error, QDateTime from, QDateTime to, QList<Measure> &data)
{
    printd("GarminMeasuresDownload::getSleepMeasures\n");

    emit importStarted(100);

    if (!initializeApi(error)) {
        emit importEnded(100);
        return false;
    }

    GarminPersonalAPI::SleepListing listing = garminPersonalAPI->sleepService(from.date(), to.date());

    if (listing.hasError()) {
        error = listing.errorText;
        emit importEnded(100);
        return false;
    }

    emit importProgress(50);

    for (auto [day, sleep] : listing.sleepEntries.asKeyValueRange()) {
        Measure m;
        m.when = QDateTime(day, QTime(0, 0), QTimeZone::UTC);
        m.values[CloudMeasures::SleepTime] = std::max(0, sleep.sleepTime / 60);
        m.values[CloudMeasures::NapTime] = std::max(0, sleep.napTime / 60);
        m.values[CloudMeasures::UnmeasurableSleep] = std::max(0, sleep.unmeasurableSleep / 60);
        m.values[CloudMeasures::DeepSleep] = std::max(0, sleep.deepSleep / 60);
        m.values[CloudMeasures::LightSleep] = std::max(0, sleep.lightSleep / 60);
        m.values[CloudMeasures::RemSleep] = std::max(0, sleep.remSleep / 60);
        m.values[CloudMeasures::AwakeSleep] = std::max(0, sleep.awakeSleep / 60);
        m.values[CloudMeasures::AvgRespiration] = std::max(0.0, sleep.avgRespiration);
        m.values[CloudMeasures::LowestRespiration] = std::max(0.0, sleep.lowestRespiration);
        m.values[CloudMeasures::HighestRespiration] = std::max(0.0, sleep.highestRespiration);
        m.values[CloudMeasures::AwakeCount] = std::max(0, sleep.awakeCount);
        m.values[CloudMeasures::AvgSleepStress] = std::max(0.0, sleep.avgSleepStress);
        m.values[CloudMeasures::AvgHr] = std::max(0.0, sleep.avgHR);
        m.values[CloudMeasures::Rating] = std::max(0, sleep.rating);
        m.source = Measure::Garmin;
        m.originalSource = "Garmin";
        data.append(m);
    }

    emit importEnded(100);
    return true;
}


bool
GarminMeasuresDownload::getStressMeasures
(QString &error, QDateTime from, QDateTime to, QList<Measure> &data)
{
    printd("GarminMeasuresDownload::getStressMeasures\n");

    emit importStarted(100);

    if (!initializeApi(error)) {
        emit importEnded(100);
        return false;
    }

    GarminPersonalAPI::UserSummaryListing listing = garminPersonalAPI->userSummaryService(from.date(), to.date());

    if (listing.hasError()) {
        error = listing.errorText;
        emit importEnded(100);
        return false;
    }

    emit importProgress(50);

    for (auto [day, summary] : listing.userSummaryEntries.asKeyValueRange()) {
        Measure m;
        m.when = QDateTime(day, QTime(0, 0), QTimeZone::UTC);
        m.values[CloudMeasures::AvgLevel] = std::max(0, summary.strAvgLevel);
        m.values[CloudMeasures::MaxLevel] = std::max(0, summary.strMaxLevel);
        m.values[CloudMeasures::TotalDuration] = std::max(0, summary.strTotalDuration / 60);
        m.values[CloudMeasures::RestDuration] = std::max(0, summary.strRestDuration / 60);
        m.values[CloudMeasures::ActivityDuration] = std::max(0, summary.strActivityDuration / 60);
        m.values[CloudMeasures::LowDuration] = std::max(0, summary.strLowStressDuration / 60);
        m.values[CloudMeasures::MediumDuration] = std::max(0, summary.strMediumStressDuration / 60);
        m.values[CloudMeasures::HighDuration] = std::max(0, summary.strHighStressDuration / 60);
        m.source = Measure::Garmin;
        m.originalSource = "Garmin";
        data.append(m);
    }

    emit importEnded(100);
    return true;
}


bool
GarminMeasuresDownload::getMovementMeasures
(QString &error, QDateTime from, QDateTime to, QList<Measure> &data)
{
    printd("GarminMeasuresDownload::getMovementMeasures\n");

    emit importStarted(100);

    if (!initializeApi(error)) {
        emit importEnded(100);
        return false;
    }

    GarminPersonalAPI::UserSummaryListing listing = garminPersonalAPI->userSummaryService(from.date(), to.date());

    if (listing.hasError()) {
        error = listing.errorText;
        emit importEnded(100);
        return false;
    }

    emit importProgress(50);

    for (auto [day, summary] : listing.userSummaryEntries.asKeyValueRange()) {
        Measure m;
        m.when = QDateTime(day, QTime(0, 0), QTimeZone::UTC);
        m.values[CloudMeasures::Steps] = std::max(0, summary.movSteps);
        m.values[CloudMeasures::StepsGoal] = std::max(0, summary.movStepsGoal);
        m.values[CloudMeasures::StepsDist] = std::max(0.0, summary.movStepsDist / 1000.0);
        m.values[CloudMeasures::FloorsAsc] = std::max(0, summary.movFloorsAsc);
        m.values[CloudMeasures::FloorsAscDist] = std::max(0.0, summary.movFloorsAscDist);
        m.values[CloudMeasures::FloorsDesc] = std::max(0, summary.movFloorsDesc);
        m.values[CloudMeasures::FloorsDescDist] = std::max(0.0, summary.movFloorsDescDist);
        m.source = Measure::Garmin;
        m.originalSource = "Garmin";
        data.append(m);
    }

    emit importEnded(100);
    return true;
}


bool
GarminMeasuresDownload::getEnergyMeasures
(QString &error, QDateTime from, QDateTime to, QList<Measure> &data)
{
    printd("GarminMeasuresDownload::getEnergyMeasures\n");

    emit importStarted(100);

    if (!initializeApi(error)) {
        emit importEnded(100);
        return false;
    }

    GarminPersonalAPI::UserSummaryListing listing = garminPersonalAPI->userSummaryService(from.date(), to.date());

    if (listing.hasError()) {
        error = listing.errorText;
        emit importEnded(100);
        return false;
    }

    emit importProgress(50);

    for (auto [day, summary] : listing.userSummaryEntries.asKeyValueRange()) {
        Measure m;
        m.when = QDateTime(day, QTime(0, 0), QTimeZone::UTC);
        m.values[CloudMeasures::HrMin] = std::max(0, summary.hrMinValue);
        m.values[CloudMeasures::HrMax] = std::max(0, summary.hrMaxValue);
        m.values[CloudMeasures::HrRest] = std::max(0, summary.hrRestingValue);
        m.values[CloudMeasures::CalRest] = std::max(0, summary.calBurnedResting);
        m.values[CloudMeasures::CalActive] = std::max(0, summary.calBurnedActive);
        m.values[CloudMeasures::CalTotal] = std::max(0, summary.calBurnedTotal);
        m.values[CloudMeasures::EnergyMin] = std::max(0, summary.bbMinValue);
        m.values[CloudMeasures::EnergyMax] = std::max(0, summary.bbMaxValue);
        m.values[CloudMeasures::EnergyRecharged] = std::max(0, summary.bbChargedValue);
        m.values[CloudMeasures::EnergyDrained] = std::max(0, summary.bbDrainedValue);
        m.values[CloudMeasures::EnergyEoD] = std::max(0, summary.bbEndOfDayValue);
        m.values[CloudMeasures::IntMod] = std::max(0, summary.intModerate / 60);
        m.values[CloudMeasures::IntVig] = std::max(0, summary.intVigorous / 60);
        m.source = Measure::Garmin;
        m.originalSource = "Garmin";
        data.append(m);
    }

    emit importEnded(100);
    return true;
}


bool
GarminMeasuresDownload::getHrvMeasures(QString &error, QDateTime from, QDateTime to,
                                       QList<Measure> &data)
{
    printd("GarminMeasuresDownload::getHrvMeasures\n");

    emit importStarted(100);

    if (!initializeApi(error)) {
        emit importEnded(100);
        return false;
    }

    GarminPersonalAPI::AthleteMetricsListing listing =
        garminPersonalAPI->athleteMetrics(
            from.date(),
            to.date(),
            GarminPersonalAPI::Metric::Hrv | GarminPersonalAPI::Metric::UserSummary);

    if (listing.hasError()) {
        error = listing.errorText;
        emit importEnded(100);
        return false;
    }

    emit importProgress(50);

    // HRV object has YYYYMMDD keys with [RMSSD, Baseline] tuples
    for (auto [day, metrics] : listing.metrics.asKeyValueRange()) {

        Measure m;

        m.when = QDateTime(day, QTime(0, 0), QTimeZone::UTC);

        m.source = Measure::Garmin;
        m.originalSource = "Garmin";

        printd("hrv (lastNight) : %i", metrics.hrv.lastNightAvg);
        printd("hr resting value : %i", metrics.userSummary.hrRestingValue);


        // RMSSD (ms)
        m.values[0] = metrics.hrv.lastNightAvg;
        m.values[1] = metrics.userSummary.hrRestingValue;

        data.append(m);
    }

    emit importEnded(100);

    return true;
}
