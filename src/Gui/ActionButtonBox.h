/*
 * SPDX-FileCopyrightText: 2024 Joachim Kohlhammer (joachim.kohlhammer@gmx.de)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef ACTIONBUTTONBOX_H
#define ACTIONBUTTONBOX_H

#include <QPushButton>
#ifndef Q_OS_MACOS
#include <QToolButton>
#endif
#include <QHBoxLayout>
#include <QAbstractItemView>


class ActionButtonBox : public QWidget {
    Q_OBJECT

    public:
        enum StandardButtonGroup {
            NoGroup = 0x0,
            UpDownGroup = 0x1,
            AddDeleteGroup = 0x2,
            EditGroup = 0x4
        };
        Q_DECLARE_FLAGS(StandardButtonGroups, StandardButtonGroup)

        enum StandardButton {
            Up = 0,
            Down = 1,
            Add = 2,
            Delete = 3,
            Edit = 4
        };

        enum ActionPosition {
            Left = 0,
            Right = 1
        };

        ActionButtonBox(StandardButtonGroups standardButtonGroups, QWidget *parent = nullptr);

        QAbstractButton *which(StandardButton which) const;

        void setButtonHidden(StandardButton standardButton, bool hidden);
        void setButtonEnabled(StandardButton standardButton, bool enabled);

        QPushButton *addButton(const QString &text, ActionPosition pos = ActionPosition::Left);
        void addWidget(QWidget *widget);
        void addStretch(ActionPosition pos = ActionPosition::Left);

        void defaultConnect(QAbstractItemView *view);
        void defaultConnect(StandardButtonGroup group, QAbstractItemView *view);

        void setMinViewItems(int minItems);
        void setMaxViewItems(int maxItems);

    signals:
        void upRequested();
        void downRequested();
        void addRequested();
        void deleteRequested();
        void editRequested();

    private:
        QHBoxLayout *layout;
#ifdef Q_OS_MACOS
        QPushButton *up = nullptr;
        QPushButton *down = nullptr;
#else
        QToolButton *up = nullptr;
        QToolButton *down = nullptr;
#endif
        QPushButton *add = nullptr;
        QPushButton *del = nullptr;
        QPushButton *edit = nullptr;

        int minViewItems = 0;
        int maxViewItems = std::numeric_limits<int>::max();

        int leftOffset = 0;
        int rightOffset = 0;

        void updateButtonState(StandardButtonGroup group, QAbstractItemView *view);
};

Q_DECLARE_OPERATORS_FOR_FLAGS(ActionButtonBox::StandardButtonGroups)

#endif
