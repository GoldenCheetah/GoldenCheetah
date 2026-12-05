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

#ifndef GC_MeasuresCsvImport_h
#define GC_MeasuresCsvImport_h

#include "Context.h"
#include "Measures.h"
#include "MeasuresImporter.h"

#include <QFileDialog>

class MeasuresCsvImport : public MeasuresImporter {

    Q_OBJECT

    public:

        MeasuresCsvImport(Context *context, QWidget *parent);
        ~MeasuresCsvImport();

        bool supportsGroup(const QString &group) const override;
        std::optional<Function> importFunction(const QString &group) override;

        // get the data
        bool getMeasures(MeasuresGroup *measuresGroup, QString &error, QDateTime from, QDateTime to, QList<Measure> &data);

    private:
        Context *context;
        QWidget *parent;
};

class CsvString : public QString
{
    public:
    CsvString(QString other) : QString(other) {}

    // we just reimplement split, to process "," and ";" in a string
    QStringList split() {

    enum State {Normal, Quote} state = Normal;
    QStringList returning;
    QString value;

    for (int i = 0; i < size(); i++) {
        QChar current = at(i);

        if (state == Normal) { // Normal state

            if (current == ',' || current == ';') {
                // Save field
                returning.append(value);
                value.clear();

            } else if (current == '"') state = Quote;
            else value += current;


        } else if (state == Quote) { // In-quote state

            // Another double-quote
            if (current == '"') {

                if (i+1 < size()) {

                    QChar next = at(i+1);

                    // A double double-quote?
                    if (next == '"') {
                        value += '"';
                        i++;
                    }
                    else state = Normal;
                }
            }

            // Other character
            else value += current;
        }
    }
    if (!isEmpty()) returning.append(value);

    return returning;
}
};

#endif
