/*
 * Copyright (c) 2010 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_DataFilterEdit_h
#define _GC_DataFilterEdit_h 1

#include "FormulaParameters.h"

#include <QCompleter>
#include <QTextEdit>

class Context;

class DataFilterEdit : public QTextEdit
{
    Q_OBJECT

public:
    DataFilterEdit(QWidget *parent, Context *context);
    ~DataFilterEdit();

    void setCompleter(QCompleter *c);
    QCompleter *completer() const;

    // parameters declared elsewhere, that it may use
    void setShared(const FormulaParameters &x) { shared = x; checkErrors(); }

protected:
    void keyPressEvent(QKeyEvent *e);
    void focusInEvent(QFocusEvent *e);

Q_SIGNALS:
    void syntaxErrors(QStringList&);

public slots:
    void setText(const QString&);
    void insertCompletion(const QString &completion);
    void checkErrors();
    bool event(QEvent *);

private:
    QString textUnderCursor() const;

private:
    QCompleter *c;
    Context *context;
    FormulaParameters shared;
};

#endif
