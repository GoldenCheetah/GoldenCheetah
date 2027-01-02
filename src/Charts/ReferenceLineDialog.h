/*
 * Copyright (c) 2012 Damien Grauser (Damien.Grauser@pev-geneve.ch)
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

#ifndef _GC_ReferenceLineDialog_h
#define _GC_ReferenceLineDialog_h 1
#include "GoldenCheetah.h"
#include "RideFile.h"

#include <QtGui>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <QHeaderView>

class Context;
class RideFile;

// The lines of an activity that the user refers to, and, for secs, when they were exhausted: to add one, and delete those there are
class ReferenceLineDialog : public QDialog
{
    Q_OBJECT
    G_OBJECT


    public:
        ReferenceLineDialog(QWidget *parent, Context *context, RideFile::SeriesType, bool allowDelete=false);

        void setValue(double value);

    signals:
        void changed(); // one was added or deleted

    private slots:
        void addClicked();
        void deleteRef();

    private:
        Context *context;
        RideFile::SeriesType serie;
        bool allowDelete;

        QLineEdit *refValue;
        QLabel *refUnit;

        QTableWidget *refsTable;
        void refreshTable();
        QList<int> listed() const;

        QPushButton *addButton, *cancelButton;
        QPushButton *deleteRefButton;
};

#endif // _GC_ReferenceLineDialog_h

