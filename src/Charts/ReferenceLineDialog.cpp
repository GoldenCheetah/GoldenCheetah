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

#include "ReferenceLineDialog.h"
#include "Athlete.h"
#include "Colors.h" // dpiXFactor
#include "Context.h"
#include "RideItem.h"
#include "ActivitySeries.h"
#include "TimeUtils.h" // time_to_string

// those that are only for exhaustion are still translated as the dialog it had
static QString trOf(const char *text) { return QCoreApplication::translate("ExhaustionDialog", text); }

ReferenceLineDialog::ReferenceLineDialog(QWidget *parent, Context *context, RideFile::SeriesType serie, bool allowDelete) :
    QDialog(parent), context(context), serie(serie), allowDelete(allowDelete)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowFlags(windowFlags() | Qt::Tool);
    const bool exhaustion = serie == RideFile::secs;
    setWindowTitle(exhaustion ? trOf("Exhaustion / Failure") : tr("References"));
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *referenceValueLayout = new QHBoxLayout;
    referenceValueLayout->setSpacing(0);
    referenceValueLayout->setContentsMargins(0,0,0,0);
    QLabel *refLabel = new QLabel();
    refLabel->setText(exhaustion ? trOf("Exhausted:") : tr("Reference:"));
    refValue = new QLineEdit();
    refUnit = new QLabel();
    refUnit->setText(exhaustion ? trOf("secs") : RideFile::unitName(serie, nullptr));
    refValue->setFixedWidth(50 *dpiXFactor);
    referenceValueLayout->addWidget(refLabel);
    referenceValueLayout->addWidget(refValue);
    referenceValueLayout->addWidget(refUnit);

    addButton = new QPushButton(tr(" + "));
#ifndef Q_OS_MACOS
    addButton->setFixedSize(20*dpiXFactor,20*dpiYFactor);
    addButton->setStyleSheet("QPushButton { padding: 0px; }");
#endif
    referenceValueLayout->addStretch();
    referenceValueLayout->addWidget(addButton);
    mainLayout->addLayout(referenceValueLayout);
    connect(addButton, SIGNAL(clicked()), this, SLOT(addClicked()));


    // custom table
    refsTable = new QTableWidget(this);
#ifdef Q_OS_MAX
    refsTable->setAttribute(Qt::WA_MacShowFocusRect, 0);
#endif
    refsTable->setColumnCount(exhaustion ? 1 : 2);
    refsTable->horizontalHeader()->setStretchLastSection(true);
    refsTable->setSortingEnabled(false);
    refsTable->verticalHeader()->hide();
    refsTable->setShowGrid(false);
    refsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    refsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    mainLayout->addWidget(refsTable);

    deleteRefButton = new QPushButton(" - ");
#ifndef Q_OS_MACOS
    deleteRefButton->setFixedSize(20*dpiXFactor,20*dpiYFactor);
    deleteRefButton->setStyleSheet("QPushButton { padding: 0px; }");
#endif
    connect(deleteRefButton, SIGNAL(clicked()), this, SLOT(deleteRef()));

    QHBoxLayout *refButtons = new QHBoxLayout;
    refButtons->setSpacing(2 *dpiXFactor);
    refButtons->addStretch();
    refButtons->addWidget(deleteRefButton);
    mainLayout->addLayout(refButtons);

    // hide all the delete widgets if there's nothing to delete!
    if (!allowDelete || listed().isEmpty()) {

        refsTable->hide();
        deleteRefButton->hide();

    } else {

        refreshTable();
    }

}

void
ReferenceLineDialog::deleteRef()
{
    // delete the ref that is highlighted
    QList<QTableWidgetItem*> selections = refsTable->selectedItems();

    if (selections.count()) {

        QTableWidgetItem *which = refsTable->selectedItems().first();
        int index = refsTable->row(which);

        // wipe
        context->rideItem()->ride()->removeReference(listed().at(index));
        context->rideItem()->setDirty(true);

        refreshTable();

        emit changed();
    }
}

void
ReferenceLineDialog::setValue(double value)
{
    refValue->setText(QString("%1").arg((int)value));
}


void
ReferenceLineDialog::addClicked()
{
    RideFilePoint refPoint;
    const double value = refValue->text().toDouble();
    if (!(value > 0)) return; // there is none at 0
    refPoint.setValue(serie, value);
    context->rideItem()->ride()->appendReference(refPoint);
    context->rideItem()->setDirty(true);

    emit changed();
    done(1);
}

// where those that are shown are among all that the activity has, of both kinds
QList<int>
ReferenceLineDialog::listed() const
{
    const QVector<RideFilePoint*> &all = context->rideItem()->ride()->referencePoints();
    QList<int> these;
    for (int i = 0; i < all.count(); i++) if ((all[i]->secs > 0) == (serie == RideFile::secs)) these << i;
    return these;
}

void
ReferenceLineDialog::refreshTable()
{
    const QList<int> these = listed();
    auto put = [this](int row, int column, const QString &text) {
        QTableWidgetItem *t = new QTableWidgetItem(text);
        t->setFlags(t->flags() & (~Qt::ItemIsEditable));
        refsTable->setItem(row, column, t);
    };

    // reset the table
    refsTable->clear();
    refsTable->setHorizontalHeaderLabels(serie == RideFile::secs ? QStringList { trOf("Time") } : QStringList { tr("Series"), tr("Value") });
    refsTable->setRowCount(these.count());

    for (int row = 0; row < these.count(); row++) {
        const RideFilePoint *rp = context->rideItem()->ride()->referencePoints()[these[row]];
        if (serie == RideFile::secs) {
            put(row, 0, time_to_string(rp->secs)); // when they could not go on
            continue;
        }
        // only one of them has a value
        for (const ActivitySeries &entry : ActivitySeries::table()) if (entry.lines != ActivitySeries::NoLines && rp->value(entry.type) > 0) {
            put(row, 0, entry.title());
            put(row, 1, QString("%1").arg(rp->value(entry.type)));
            break;
        }
    }
}
