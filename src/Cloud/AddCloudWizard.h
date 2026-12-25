/*
 * SPDX-FileCopyrightText: 2017 Mark Liversedge (liversedge@gmail.com)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef _AddCloudWizard_h
#define _AddCloudWizard_h

#include "GoldenCheetah.h"
#include "Context.h"
#include "CloudService.h"

#include <QWizard>
#include <QFormLayout>
#include <QHeaderView>
#include <QTextEdit>
#include <QProgressBar>
#include <QFileDialog>
#include <QCommandLinkButton>
#include <QScrollArea>
#include <QComboBox>

class QToolButton;
class SettingCombo;

class AddCloudWizard : public QWizard
{
    Q_OBJECT

public:
    AddCloudWizard(Context *context, QString sname="", bool sync=false);
    QSize sizeHint() const override { return QSize(600,650); }

    void reject() override;

    Context *context;
    bool done; // have we finished?

    // what type of services did we say we wanted
    int type;

    // which service have we selected?
    QString service;

    // sync straight away, so first timers can download from BlankState
    bool fsync;

    // this is cloned for our context
    CloudService *cloudService;

public slots:

signals:

private slots:

};

class AddClass : public QWizardPage
{
    Q_OBJECT

    public:
        AddClass(AddCloudWizard *);
        bool validate() const { return false; }
        bool isComplete() const { return false; }
        int nextId() const { return 10; }

    public slots:
        void clicked(int);

    private:
        AddCloudWizard *wizard;
        QSignalMapper *mapper;
};

class AddService : public QWizardPage
{
    Q_OBJECT

    public:
        AddService(AddCloudWizard *);
        void initializePage();
        bool validate() const { return false; }
        bool isComplete() const { return false; }
        int nextId() const;

    public slots:
        void clicked(QString);

    private:
        AddCloudWizard *wizard;
        QSignalMapper *mapper;
        QWidget *buttons;
        QVBoxLayout *buttonlayout;
        QScrollArea *scrollarea;
};

class AddConsent : public QWizardPage
{
    Q_OBJECT

    public:
        AddConsent(AddCloudWizard *);
        void initializePage();
        bool isComplete() const { return consented; }
        //bool isCommitPage() { return true; }
        int nextId() const { return 20; }

    public slots:
        void setConsent();

    private:
        AddCloudWizard *wizard;
        QVBoxLayout *layout;
        QTextEdit *document;
        QPushButton *approve;
        bool consented;

};
class AddAuth : public QWizardPage
{
    Q_OBJECT

    public:
        AddAuth(AddCloudWizard *);

    public slots:
        void initializePage();
        bool validatePage();
        int nextId() const { return wizard->cloudService->type() & CloudService::Calendar ? 90 : (hasAthlete ? 25 : 30); }
        void updateServiceSettings();
        void doAuth();
        void doCustomAction();

    private:
        void hideEvent(QHideEvent *event) override;
        void loadCalendarFields();

        AddCloudWizard *wizard;
        bool hasAthlete;

        // all laid out in a formlayout of rows
        QLabel *comboLabel;
        SettingCombo *combo;
        QLabel *urlLabel;
        QLineEdit *url;
        QLabel *keyLabel;
        QLineEdit *key;
        QToolButton *showKey;
        QLabel *userLabel;
        QLineEdit *user;
        QLabel *passLabel;
        QLineEdit *pass;
        QToolButton *showPass;
        QLabel *authLabel;
        QPushButton *auth;
        QLabel *tokenLabel;
        QLineEdit *token;
        QToolButton *showToken;
        QLabel *messageLabel;
        QLabel *message;

        QLabel *calendarLabel;
        QLineEdit *calendar;
        QPushButton *customAction;
        QString resolvedCalendarUrl;
};

class AddAthlete : public QWizardPage
{
    Q_OBJECT

    public:
        AddAthlete(AddCloudWizard *);
        void initializePage();
        bool validate() const { return false; }
        int nextId() const { return 30; }

    public slots:
        void clicked(int);

    private:
        AddCloudWizard *wizard;
        QSignalMapper *mapper;
        QWidget *buttons;
        QVBoxLayout *buttonlayout;
        QScrollArea *scrollarea;
        QList<CloudServiceAthlete> athletes;
};

class AddSettings : public QWizardPage
{
    Q_OBJECT

    public:
        AddSettings(AddCloudWizard *);
        void initializePage();
        bool validatePage();
        int nextId() const { return 90; }

    public slots:
        void browseFolder();

    private:
        AddCloudWizard *wizard;
        QFormLayout *formLayout;
        QLabel *metaLabel;
        QComboBox *metaCombo;
        QLabel *folderLabel;
        QLineEdit *folder;
        QPushButton *browse;
        QCheckBox *syncStartup, *syncImport;
        QMap<QString, QCheckBox*> measureChecks;
};

class AddFinish : public QWizardPage
{
    Q_OBJECT

    public:
        AddFinish(AddCloudWizard *);
        void initializePage();
        bool validatePage();
        bool isCommitPage() { return true; }

    private:
        AddCloudWizard *wizard;
        QFormLayout *layout;

};

class SettingCombo : public QComboBox
{
    public:

        SettingCombo(QWidget *parent) : QComboBox(parent) {}

        void setup(QString setting)
        {
            // clear all contents
            clear();

            QStringList parts = setting.split("::");
            sname = parts.at(0);
            name = parts.at(1);

            for (int i=2; i<parts.count(); i++) {
                addItem(parts.at(i));
            }
        }

        // set the current index to match term
        void setText(QString string) {
            int i=findText(string);
            if (i>=0) setCurrentIndex(i);
        }

        // return current index text
        QString text() {
            return itemText(currentIndex());
        }

        QString name, sname;
};

#endif // _AddCloudWizard_h
