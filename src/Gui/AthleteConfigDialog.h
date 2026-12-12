/*
 * SPDX-FileCopyrightText: 2020 Mark Liversedge (liversedge@gmail.com)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef ATHLETECONFIGDIALOG_H
#define ATHLETECONFIGDIALOG_H
#include "GoldenCheetah.h"

#include <QDialog>
#include <QSettings>
#include <QMainWindow>
#include <QTabWidget>

#include "AthletePages.h"
#include "Context.h"

enum class AthletePage : int {
    About = 0,
    Accounts,
    Zones,
    Measures,
    Model,
    AutoImport,
    Backup
};

// ATHLETE PAGE
class AthleteConfig : public QWidget
{
    Q_OBJECT

    public:
        AthleteConfig(QDir home, Context *context);

        void setPage(AthletePage page);

        AboutRiderPage *athletePage;
        AboutModelPage *modelPage;
        CredentialsPage *credentialsPage;
        QVector<MeasuresPage*> measuresPages;

    public slots:
        qint32 saveClicked();

    private:
        QDir home;
        Context *context;

        QTabWidget *pagesTabs;

        // about me, power ones and hr zones
        ZonePage *zonePage;
        HrZonePage *hrZonePage;
        PaceZonePage *paceZonePage;
        AutoImportPage *autoImportPage;
        BackupPage *backupPage;
};

class AthleteConfigDialog : public QDialog
{
    Q_OBJECT

    public:

        AthleteConfigDialog(QDir home, Context *context);
        ~AthleteConfigDialog();

        void setPage(AthletePage page);

    public slots:
        void saveClicked(); // collects state
        void closeClicked();

    private:
        QSettings *settings;
        QDir home;
        Context *context;

        // the config pages
        AthleteConfig *athlete;
};
#endif
