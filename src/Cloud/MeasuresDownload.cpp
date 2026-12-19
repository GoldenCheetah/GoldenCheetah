/*
 * Copyright (c) 2017 Joern Rischmueller (joern.rm@gmail.com)
 * Copyright (c) 2017 Ale Martinez (amtriathlon@gmail.com)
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

#include "MeasuresDownload.h"
#include "Measures.h"
#include "Athlete.h"
#include "RideCache.h"
#include "HelpWhatsThis.h"
#include "CloudService.h"

#include <QList>
#include <QMutableListIterator>
#include <QScopeGuard>
#include <QGroupBox>
#include <QMessageBox>


MeasuresDownload::MeasuresDownload(Context *context, MeasuresGroup *measuresGroup) : context(context), measuresGroup(measuresGroup) {

    if (measuresGroup == nullptr) return; // avoid crashes, it should not happen

    setWindowTitle(tr("%1 Measures download").arg(measuresGroup->getName()));

    HelpWhatsThis *help = new HelpWhatsThis(this);
    this->setWhatsThis(help->getWhatsThisText(HelpWhatsThis::MenuBar_Tools_Download_Measures));

    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QGroupBox *groupBox1 = new QGroupBox(tr("Choose the download or import source"));
    QVBoxLayout *vbox1 = new QVBoxLayout();
    groupBox1->setLayout(vbox1);
    serviceGroup = new QButtonGroup(this);
    QString lastSelection = appsettings->cvalue(context->athlete->cyclist, GC_BM_LAST_TYPE, "").toString();
    bool selectedService = false;
    QList<CloudService*> services = CloudServiceFactory::instance().services();
    std::sort(services.begin(), services.end(), [](CloudService const *a, CloudService const *b) {
        return a->uiName() < b->uiName();
    });
    for (CloudService * service : services) {
        if (! (service->type() & CloudService::Measures)) {
            continue;
        }
        QRadioButton *serviceButton = new QRadioButton(service->uiName());
        serviceButton->setProperty("serviceId", service->id());
        bool enabled =    service->measuresGroups().contains(measuresGroup->getSymbol())
                       && service->canDownloadMeasures(this->context);
        serviceButton->setEnabled(enabled);
        if (enabled && service->id() == lastSelection) {
            serviceButton->setChecked(true);
            selectedService = true;
        }
        vbox1->addWidget(serviceButton);
        serviceGroup->addButton(serviceButton);
        connect(serviceButton, &QRadioButton::toggled, this, [this, serviceId = service->id()](bool checked) {
            if (checked) {
                appsettings->setCValue(this->context->athlete->cyclist, GC_BM_LAST_TYPE, serviceId);
            }
        });
    }

    // CSV Import is not coming from a CloudService, add manually
    QRadioButton *serviceButton = new QRadioButton(tr("Import CSV file"));
    serviceButton->setEnabled(true);
    serviceButton->setChecked(! selectedService);
    vbox1->addWidget(serviceButton);
    serviceGroup->addButton(serviceButton);
    connect(serviceButton, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) {
            appsettings->setCValue(this->context->athlete->cyclist, GC_BM_LAST_TYPE, "");
        }
    });

    mainLayout->addWidget(groupBox1);

    QGroupBox *groupBox2 = new QGroupBox(tr("Choose date range for download"));
    dateRangeAll = new QRadioButton(tr("From date of first recorded activity to today"));
    dateRangeLastMeasure = new QRadioButton(tr("From date of last downloaded measurement to today"));
    dateRangeManual = new QRadioButton(tr("Enter manually:"));
    dateRangeAll->setChecked(true);
    QVBoxLayout *vbox2 = new QVBoxLayout;
    vbox2->addWidget(dateRangeAll);
    vbox2->addWidget(dateRangeLastMeasure);
    vbox2->addWidget(dateRangeManual);
    vbox2->addStretch();
    QLabel *fromLabel = new QLabel("From");
    QLabel *toLabel = new QLabel("To");
    manualFromDate = new QDateEdit(this);
    manualFromDate->setDate(QDate::currentDate().addMonths(-1));
    manualToDate = new QDateEdit(this);
    manualToDate->setDate(QDate::currentDate());
    manualFromDate->setCalendarPopup(true);
    manualToDate->setCalendarPopup(true);
    manualFromDate->setEnabled(false);
    manualToDate->setEnabled(false);
    QHBoxLayout *dateRangeLayout = new QHBoxLayout;
    dateRangeLayout->addStretch();
    dateRangeLayout->addWidget(fromLabel);
    dateRangeLayout->addWidget(manualFromDate);
    dateRangeLayout->addWidget(toLabel);
    dateRangeLayout->addWidget(manualToDate);
    vbox2->addLayout(dateRangeLayout);
    groupBox2->setLayout(vbox2);
    mainLayout->addWidget(groupBox2);

    discardExistingMeasures = new QCheckBox(tr("Discard all existing measures"), this);
    discardExistingMeasures->setChecked(false);
    mainLayout->addWidget(discardExistingMeasures);

    progressBar = new QProgressBar(this);
    progressBar->setMinimum(0);
    progressBar->setMaximum(1);
    progressBar->setValue(0);
    QHBoxLayout *progressLayout = new QHBoxLayout;
    progressLayout->addWidget(progressBar);
    mainLayout->addLayout(progressLayout);

    downloadButton = new QPushButton(tr("Download"));
    closeButton = new QPushButton(tr("Close"));
    QHBoxLayout *buttonLayout = new QHBoxLayout;
    buttonLayout->addWidget(downloadButton);
    buttonLayout->addStretch();
    buttonLayout->addWidget(closeButton);
    mainLayout->addLayout(buttonLayout);

    connect(downloadButton, SIGNAL(clicked()), this, SLOT(download()));
    connect(closeButton, SIGNAL(clicked()), this, SLOT(close()));
    connect(dateRangeAll, SIGNAL(toggled(bool)), this, SLOT(dateRangeAllSettingChanged(bool)));
    connect(dateRangeLastMeasure, SIGNAL(toggled(bool)), this, SLOT(dateRangeLastSettingChanged(bool)));
    connect(dateRangeManual, SIGNAL(toggled(bool)), this, SLOT(dateRangeManualSettingChanged(bool)));

    // set the default from "last"
    int last_timeframe = appsettings->cvalue(context->athlete->cyclist, GC_BM_LAST_TIMEFRAME, ALL).toInt();
    switch (last_timeframe) {
    case ALL:
        dateRangeAll->setChecked(true);
        break;
    case LAST:
        dateRangeLastMeasure->setChecked(true);
        break;
    case MANUAL:
        dateRangeManual->setChecked(true);
        manualFromDate->setEnabled(true);
        manualToDate->setEnabled(true);
        break;
    default:
        dateRangeAll->setChecked(true);
    }
}

MeasuresDownload::~MeasuresDownload() {
}


void
MeasuresDownload::download() {
    auto reenable = qScopeGuard([this]{
        downloadButton->setEnabled(true);
        closeButton->setEnabled(true);
    });

   // de-activate the buttons
   downloadButton->setEnabled(false);
   closeButton->setEnabled(false);

   progressBar->setMaximum(1);
   progressBar->setValue(0);

   // do the job
   if (!measuresGroup) return; // it shouldn't happen, but just in case...
   QList<Measure> current = measuresGroup->measures();
   QList<Measure> measures;
   QDateTime fromDate;
   QDateTime toDate;
   QDateTime firstRideDate;
   QString err = "";
   bool downloadOk = false;

   // get the date of first ride as potential "from" value
   QList<QDateTime> rideDates = context->athlete->rideCache->getAllDates();
   if (rideDates.count() > 0) {
       firstRideDate = rideDates.at(0);
   }  else {
       firstRideDate = QDateTime::fromMSecsSinceEpoch(0);
   };

    QString serviceId = serviceGroup->checkedButton()->property("serviceId").toString();

    // determine the date range
    if (dateRangeAll->isChecked()) {
        fromDate = firstRideDate;
        toDate = QDateTime::currentDateTime();
    } else if (dateRangeLastMeasure->isChecked()) {
        if (serviceId.isEmpty()) {   // CSV
            fromDate = current.isEmpty() ? firstRideDate : current.last().when.addSecs(1);
        } else {
            fromDate = QDateTime(measuresGroup->getLastFullSync().addDays(1), QTime(0, 0), QTimeZone::UTC);
            if (! fromDate.isValid()) {
                fromDate = QDateTime(QDate::currentDate().addYears(-1), QTime(0, 0), QTimeZone::UTC);
            }
        }
        toDate = QDateTime::currentDateTime();
    } else if (dateRangeManual->isChecked()) {
        if (manualFromDate->dateTime() > manualToDate->dateTime()) {
            QMessageBox::warning(this, tr("%1 Measures").arg(measuresGroup->getName()), tr("Invalid date range - please check your input"));
            return;
        }
        fromDate.setDate(manualFromDate->date());
        fromDate.setTime(QTime(0,0));
        toDate.setDate(manualToDate->date());
    } else {
        return;
    }
    // to Time is always "end of the day"
    toDate.setTime(QTime(23,59));

    // do the download
    CloudServiceFactory &factory = CloudServiceFactory::instance();
    std::unique_ptr<MeasuresImporter> importer;
    if (! serviceId.isEmpty()) {
        const CloudService *s = factory.service(serviceId);
        if (   s == nullptr
            || ! (s->type() & CloudService::Measures)
            || ! s->canDownloadMeasures(context)) {
            return;
        }
        importer = s->createMeasuresImporter(context);
    } else {
        importer = std::make_unique<MeasuresCsvImport>(context, this);
    }
    if (importer == nullptr) {
        return;
    }
    std::optional<MeasuresImporter::Function> measuresImport = importer->importFunction(measuresGroup->getSymbol());
    if (measuresImport == std::nullopt) {
        return;
    }
    connect(importer.get(), &MeasuresImporter::importStarted, this, &MeasuresDownload::downloadProgressStart);
    connect(importer.get(), &MeasuresImporter::importProgress, this, &MeasuresDownload::downloadProgress);
    connect(importer.get(), &MeasuresImporter::importEnded, this, &MeasuresDownload::downloadProgressEnd);
    downloadOk = (*measuresImport)(err, fromDate, toDate, measures);

   if (downloadOk) {

       // selection from various source may not be 100% accurate w.r.t. the from/to date filtering
       // so remove all measures which do not fit the selection from/to interval
       QMutableListIterator<Measure> i(measures);
       Measure c;
       while (i.hasNext()) {
           c = i.next();
           if (c.when < fromDate || c.when >= toDate) {
               i.remove();
           }
       }
        if (discardExistingMeasures->isChecked()) {
            measuresGroup->setLastFullSync(QDate());
        }
        const bool coversUpToNow =    dateRangeAll->isChecked()
                                   || (   dateRangeLastMeasure->isChecked()
                                       && ! discardExistingMeasures->isChecked());
        if (! serviceId.isEmpty() && coversUpToNow) {
            const QDate yesterday = QDate::currentDate().addDays(-1);
            if (! measuresGroup->getLastFullSync().isValid() || yesterday > measuresGroup->getLastFullSync()) {
                measuresGroup->setLastFullSync(yesterday);
            }
        }
        updateMeasures(context, measuresGroup, measures, discardExistingMeasures->isChecked());

#ifdef Q_MAC_OS
       // since progressBar on MacOS does not show the % values
       QMessageBox msgBox;
       msgBox.setText(tr("Download completed."));
       msgBox.exec();
#endif

   } else if (! err.isEmpty()) {
       // handle error document in err String
       QMessageBox::warning(this, tr("%1 Measures").arg(measuresGroup->getName()), tr("Downloading of measures failed with error: %1").arg(err));
   } else {
       QMessageBox::warning(this, tr("%1 Measures").arg(measuresGroup->getName()), tr("Downloading of measures failed with unknown error"));
   }
}

void
MeasuresDownload::close() {

    accept();

}

void
MeasuresDownload::dateRangeAllSettingChanged(bool checked) {

    if (checked) {
        manualFromDate->setEnabled(false);
        manualToDate->setEnabled(false);
        appsettings->setCValue(context->athlete->cyclist, GC_BM_LAST_TIMEFRAME, ALL);
    }
}


void
MeasuresDownload::dateRangeLastSettingChanged(bool checked) {

    if (checked) {
        manualFromDate->setEnabled(false);
        manualToDate->setEnabled(false);
        appsettings->setCValue(context->athlete->cyclist, GC_BM_LAST_TIMEFRAME, LAST);
    }
}

void
MeasuresDownload::dateRangeManualSettingChanged(bool checked) {

    if (checked) {
        manualFromDate->setEnabled(true);
        manualToDate->setEnabled(true);
        appsettings->setCValue(context->athlete->cyclist, GC_BM_LAST_TIMEFRAME, MANUAL);
    }
}

void
MeasuresDownload::downloadProgressStart(int total) {
    progressBar->setMaximum(total);
}
void
MeasuresDownload::downloadProgress(int current) {
    progressBar->setValue(current);
}

void
MeasuresDownload::downloadProgressEnd(int final) {
    progressBar->setValue(final);
}

void
MeasuresDownload::updateMeasures(Context *context,
                                 MeasuresGroup *measuresGroup,
                                 QList<Measure>&measures,
                                 bool discardExisting) {

   QList<Measure> current = measuresGroup->measures();

   // we discard only if we have new data loaded - otherwise keep what is there
   if (discardExisting) {
       // now the new measures do not contain any "ts" of the current data any more
       current.clear();
   };

   // if exists, merge current data with new data - new data has preferences
   // no merging of data which has the same time stamp - new wins
   if (current.count() > 0) {
       // remove entry from current list if a new entry with same timestamp exists
       QMutableListIterator<Measure> i(current);
       Measure c;
       while (i.hasNext()) {
           c = i.next();
           foreach(Measure m, measures) {
               if (m.when == c.when) {
                   i.remove();
               }
           }
       }
       // combine the result (without duplicates)
       measures.append(current);
   }

   // update measures in cache and on file store
   context->athlete->rideCache->cancel();

   // store in athlete
   measuresGroup->setMeasures(measures);

   // now save data away if we actually got something !
   // doing it here means we don't overwrite previous responses
   // when we fail to get any data (e.g. errors / network problems)
   measuresGroup->write();

   // do a refresh, it will check if needed
   context->athlete->rideCache->refresh();
}

void MeasuresDownload::autoDownload(Context *context) {
    CloudServiceFactory &factory = CloudServiceFactory::instance();

    // iterate over names, as they are sorted alphabetically
    for (const QString &name : factory.serviceNames()) {

        // get the service
        const CloudService *s = factory.service(name);
        if (s == nullptr) {
            continue;
        }

        // only ones with the capability we need.
        if (!(s->type() & CloudService::Measures)) continue;
        // only ones with Sync on Startup enabled
        if (appsettings->cvalue(context->athlete->cyclist, s->syncOnStartupSettingName(), "false").toString() != "true") continue;

        if (! s->canDownloadMeasures(context)) {
            continue;
        }

        std::unique_ptr<MeasuresImporter> importer = s->createMeasuresImporter(context);
        if (importer == nullptr) {
            continue;
        }
        // iterate over measures groups
        context->notifyAutoImportMeasuresStarted(name);
        for (MeasuresGroup *measuresGroup : context->athlete->measures->getGroups()) {
            QString group = measuresGroup->getSymbol();

            std::optional<MeasuresImporter::Function> measuresImport = importer->importFunction(group);
            if (measuresImport == std::nullopt) {
                continue;
            }

            QList<Measure> measures;
            QDateTime fromDate;
            QDateTime toDate;
            QString err = "";
            bool downloadOk = false;

            // determine the date range
            fromDate = QDateTime(measuresGroup->getLastFullSync().addDays(1), QTime(0, 0), QTimeZone::UTC);
            if (! fromDate.isValid()) {
                fromDate = QDateTime(QDate::currentDate().addYears(-1), QTime(0, 0), QTimeZone::UTC);
            }
            toDate = QDateTime::currentDateTime();
            toDate.setTime(QTime(23, 59));

            downloadOk = (*measuresImport)(err, fromDate, toDate, measures);
            if (downloadOk) {
                QMutableListIterator<Measure> i(measures);
                while (i.hasNext()) {
                    const Measure &c = i.next();
                    if (c.when < fromDate || c.when >= toDate) {
                        i.remove();
                    }
                }
                measuresGroup->setLastFullSync(toDate.date().addDays(-1));
                updateMeasures(context, measuresGroup, measures, false);
            } else if (!err.isEmpty()){
                // handle error document in err String
                qDebug() << tr("%1 Measures").arg(measuresGroup->getName()) << tr("Downloading of measures failed with error: %1").arg(err);
            }
        }
        context->notifyAutoImportMeasuresCompleted(name);
    }
}
