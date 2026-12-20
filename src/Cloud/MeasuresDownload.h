/*
 * SPDX-FileCopyrightText: 2017 Joern Rischmueller (joern.rm@gmail.com)
 * SPDX-FileCopyrightText: 2017 Ale Martinez (amtriathlon@gmail.com)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef _Gc_MeasuresDownload_h
#define _Gc_MeasuresDownload_h

#include "Context.h"
#include "Measures.h"

#include <QDialog>
#include <QCheckBox>
#include <QRadioButton>
#include <QButtonGroup>
#include <QDateEdit>
#include <QLabel>
#include <QProgressBar>


class MeasuresDownload : public QDialog
{
    Q_OBJECT

public:
    MeasuresDownload(Context *context, MeasuresGroup *measuresGroup);
    ~MeasuresDownload();
    static void updateMeasures(Context *context,
                               MeasuresGroup *measuresGroup,
                               QList<Measure>&measures,
                               bool discardExisting=false);
    static void autoDownload(Context *context);

private:

     Context *context;

     MeasuresGroup *measuresGroup;

     QPushButton *downloadButton;
     QPushButton *closeButton;

     QCheckBox *discardExistingMeasures;

     QButtonGroup *serviceGroup;

     //  all, from last measure, manual date interval
     QRadioButton *dateRangeAll;
     QRadioButton *dateRangeLastMeasure;
     QRadioButton *dateRangeManual;

     QDateEdit *manualFromDate;
     QDateEdit *manualToDate;

     // Progress Bar
     QProgressBar *progressBar;

     enum timeframe { ALL = 1,
                      LAST = 2,
                      MANUAL = 3
                    } ;

private slots:
     void download();
     void close();
     void dateRangeAllSettingChanged(bool);
     void dateRangeLastSettingChanged(bool);
     void dateRangeManualSettingChanged(bool);

     void downloadProgressStart(int);
     void downloadProgress(int);
     void downloadProgressEnd(int);

};


#endif
