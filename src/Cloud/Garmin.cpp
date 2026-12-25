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

#include "Garmin.h"
#include "CloudMeasures.h"
#include "Athlete.h"
#include "Secrets.h"
#include "Settings.h"
#include "GarminPersonalAPI.h"
#include "GarminMeasuresDownload.h"
#include <QByteArray>
#include <QDesktopServices>
#include <QMessageBox>

Q_DECLARE_LOGGING_CATEGORY(gcGarmin)
Q_LOGGING_CATEGORY(gcGarmin, "gc.garmin")

#ifdef Q_CC_MSVC
#define printd(fmt, ...) qCDebug(gcGarmin, fmt, __VA_ARGS__);
#else
#define printd(fmt, args...) qCDebug(gcGarmin, fmt, ##args);
#endif

Garmin::Garmin(Context *context) : CloudService(context), context(context), root_(nullptr)
{
    downloadCompression = zip;
    filetype = uploadType::FIT;
    useMetric = true; // distance and duration metadata

    // config
    settings.insert(Key, GC_GARMIN_API_KEY);
    settings.insert(Local1, GC_GARMIN_REFRESH_TOKEN);
    settings.insert(Local2, GC_GARMIN_LAST_REFRESH);
    settings.insert(Metadata1, QString("%1::%2").arg(GC_GARMIN_ACTIVITY_NAME, tr("Activity Name")));
}

Garmin::~Garmin() = default;


QString
Garmin::customAuthActionLabel
() const
{
    return tr("Create a Garmin Personal API Key");
}


bool
Garmin::doCustomAuthAction
(QWidget *parent, QStringList &errors)
{
    Q_UNUSED(errors)

    QUrl url(GarminPersonalAPI::garminCreateUrl);
    if (! QDesktopServices::openUrl(url)) {
        QMessageBox::information(parent,
                                 tr("Failed to open Browser"),
                                 tr("Visit %1, create a Personal API Key and copy it to the field above").arg(url.toString()));
    }
    return true;
}

bool
Garmin::open(QStringList &errors)
{
    printd("Garmin::open\n");

    // do we have a key
    QString key = getSetting(GC_GARMIN_API_KEY, "").toString();
    if (key == "") {
        errors << tr("You must set a Garmin Personal API key first");
        errors << tr("See https://developer.garmin.com/gc-developer-program/personal/personal-api");
        return false;
    }
    printd("Garmin API key %s\n", key.toStdString().c_str());

    printd("Get access token for this session.\n");
    garminPersonalAPI = std::make_unique<GarminPersonalAPI>(key);

    // update our settings
    //if (access_token != "") setSetting(GC_GARMIN_TOKEN, access_token);
    //if (refresh_token != "") setSetting(GC_GARMIN_REFRESH_TOKEN, refresh_token);
    setSetting(GC_GARMIN_LAST_REFRESH, QDateTime::currentDateTime());

    // get the factory to save our settings permanently
    CloudServiceFactory::instance().saveSettings(this, context);
    return true;
}

bool
Garmin::close()
{
    printd("Garmin::close\n");
    // nothing to do for now
    return true;
}

QList<CloudServiceEntry*>
Garmin::readdir(QString path, QStringList &errors, QDateTime from, QDateTime to)
{
    printd("Garmin::readdir(%s)\n", path.toStdString().c_str());

    QList<CloudServiceEntry*> returning;

    if (!garminPersonalAPI) {
        errors << tr("Garmin service not initialized");
        return returning;
    }

    const int page = 0;

    GarminPersonalAPI::ActivityListing listing = garminPersonalAPI->activityListService(from.date(), to.date(), page);

    printd("Failure   : %i", static_cast<int>(listing.failure));
    printd("Transport : %i (%i)",listing.transportError, listing.httpCode);
    printd("Error Text: %s", listing.errorText.toStdString().c_str());
    printd("Entries : (%i)\n", listing.activities.count());

    if (listing.hasError()) {
        errors << listing.errorText;
        return returning;
    }

    for (const GarminPersonalAPI::ActivityListingEntry &entry : listing.activities) {
        CloudServiceEntry *add = newCloudServiceEntry();
        add->id = entry.activityId;
        add->name = entry.startTime.toLocalTime().toString("yyyy_MM_dd_HH_mm_ss")+".fit";
        add->label = entry.name;
        add->distance = entry.distance;
        add->duration = entry.duration;

        returning << add;
        metadataByFilename.insert(add->name+".zip", {.label = entry.name,
                                                       .description = entry.description});
    }

    // all good ?
    printd("returning count(%lld), errors(%s)\n", returning.count(), errors.join(",").toStdString().c_str());
    return returning;
}

// read a file at location (relative to home) into passed array
bool
Garmin::readFile(QByteArray *data, QString remotename, QString remoteid)
{
    printd("Garmin::readFile(%s, %s)\n", remotename.toStdString().c_str(), remoteid.toStdString().c_str());

    if (!garminPersonalAPI || !data) {
        return false;
    }

    GarminPersonalAPI::ActivityDownload download = garminPersonalAPI->downloadService(remoteid);
    qDebug() << "=== DOWNLOAD" << download.activityId;
    qDebug() << "Failure   :" << static_cast<int>(download.failure);
    qDebug() << "Transport :" << download.transportError << "(" << download.httpCode << ")";
    qDebug() << "Error Text:" << download.errorText;
    qDebug() << "data      :" << download.data.size();

    if (download.hasError()) {
        qWarning() << "Garmin download failed:"
                   << download.errorText;
        return false;
    }

    *data = download.data;

    notifyReadComplete(
        data,
        remotename+".zip",
        tr("Completed."));

    return true;
}

RideFile*
Garmin::uncompressRide(QByteArray *data, QString name, QStringList &errors)
{
    RideFile* ride = CloudService::uncompressRide(data, name, errors);

    if (!ride)
        return nullptr;

    auto metadata = metadataByFilename.value(name);

    // activity name save to configured meta field
    QString meta = getSetting(GC_GARMIN_ACTIVITY_NAME, QVariant("")).toString();
    if (meta != "") ride->setTag(meta, metadata.label);

    // description saved to Notes, if Notes is not already used for name
    if (!metadata.description.isNull()) {
        QString meta = getSetting(GC_GARMIN_ACTIVITY_NAME, QVariant("")).toString();
        if (meta != "Notes") ride->setTag("Notes", metadata.description);
    }


    return ride;
}


void
Garmin::doCustomAddServiceAction
()
{
    if (context == nullptr || context->athlete == nullptr) {
        return;
    }
    ::Measures *measures = context->athlete->measures;
    bool added = false;
    added |= CloudMeasures::createSleepGroup(measures);
    added |= CloudMeasures::createEnergyGroup(measures);
    added |= CloudMeasures::createStressGroup(measures);
    added |= CloudMeasures::createMovementGroup(measures);
    if (added) {
        measures->saveConfig();
    }
}


QStringList
Garmin::measuresGroups
() const
{
    return { "Body", "Hrv", "Sleep", "Stress", "Energy", "Movement" };
}


bool
Garmin::canDownloadMeasures
(const Context *context) const
{
    if (context == nullptr) {
        context = this->context;
    }
    if (context == nullptr) {
        return false;
    }
    return ! appsettings->cvalue(context->athlete->cyclist, GC_GARMIN_API_KEY, "").toString().isEmpty();
}


std::unique_ptr<MeasuresImporter>
Garmin::createMeasuresImporter
(Context *context) const
{
    return std::make_unique<GarminMeasuresDownload>(context);
}


static bool addGarmin() {
    CloudServiceFactory::instance().addService(new Garmin(nullptr));
    return true;
}

static bool add = addGarmin();
