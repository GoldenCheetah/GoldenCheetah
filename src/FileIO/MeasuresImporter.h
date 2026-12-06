/*
 * SPDX-FileCopyrightText: 2026 Joachim Kohlhammer (joachim.kohlhammer@gmx.de)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QDateTime>
#include <QList>

#include <optional>
#include <functional>

#include "Measures.h"


class MeasuresImporter : public QObject {
    Q_OBJECT

    public:
        using Function = std::function<bool(QString&, QDateTime, QDateTime, QList<Measure>&)>;

        explicit MeasuresImporter(QObject *parent = nullptr) : QObject(parent) {}

        virtual bool supportsGroup(const QString &group) const = 0;
        virtual std::optional<Function> importFunction(const QString &group) = 0;

    signals:
        void importStarted(int total);
        void importProgress(int current);
        void importEnded(int final);
};
