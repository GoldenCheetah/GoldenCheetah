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

#ifndef GC_GarminMeasuresDownload_h
#define GC_GarminMeasuresDownload_h

#include "GoldenCheetah.h"
#include "Context.h"
#include "MeasuresImporter.h"
#include "Measures.h"

#include <QObject>
#include <memory>

class GarminPersonalAPI;

class GarminMeasuresDownload : public MeasuresImporter
{
    Q_OBJECT
    G_OBJECT

public:
    explicit GarminMeasuresDownload(Context *context);
    ~GarminMeasuresDownload();

    bool supportsGroup(const QString &group) const override;
    std::optional<Function> importFunction(const QString &group) override;

    bool getBodyMeasures(QString &error, QDateTime from, QDateTime to, QList<Measure> &data);
    bool getSleepMeasures(QString &error, QDateTime from, QDateTime to, QList<Measure> &data);
    bool getStressMeasures(QString &error, QDateTime from, QDateTime to, QList<Measure> &data);
    bool getMovementMeasures(QString &error, QDateTime from, QDateTime to, QList<Measure> &data);
    bool getEnergyMeasures(QString &error, QDateTime from, QDateTime to, QList<Measure> &data);
    bool getHrvMeasures(QString &error, QDateTime from, QDateTime to, QList<Measure> &data);

private:
    bool initializeApi(QString &error);

    Context *context = nullptr;

    std::unique_ptr<GarminPersonalAPI> garminPersonalAPI;

};

#endif
