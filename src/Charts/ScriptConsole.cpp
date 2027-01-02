// SPDX-License-Identifier: GPL-2.0-or-later
#include "ScriptConsole.h"
#include "AbstractView.h"
#include "ChartScript.h"
#include "Colors.h"
#include "Context.h"
#include "ScriptQueue.h"

#include <QKeyEvent>
#include <QScrollBar>

ScriptConsole::ScriptConsole(Context *context, QWidget *parent, const QString &title, const QString &prompt, const QString &id)
    : QTextEdit(parent), context(context), ready(prompt), id(id)
{
    setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding));
    setFrameStyle(QFrame::NoFrame);
    setAcceptRichText(false);
    document()->setMaximumBlockCount(512); // lets not get carried away!
    putData(GColor(CPLOTMARKER), title);
    putData(GCColor::invertColor(GColor(CPLOTBACKGROUND)), "\n" + ready);

    connect(context, SIGNAL(configChanged(qint32)), this, SLOT(configChanged(qint32)));
    configChanged(0);
}

void
ScriptConsole::configChanged(qint32)
{
    QFont courier("Courier", QFont().pointSize());
    setFont(courier);
    QPalette p = palette();
    p.setColor(QPalette::Base, GColor(CPLOTBACKGROUND));
    p.setColor(QPalette::Text, GCColor::invertColor(GColor(CPLOTBACKGROUND)));
    setPalette(p);
    setStyleSheet(AbstractView::ourStyleSheet());
}

void
ScriptConsole::putData(const QColor &color, const QString &text)
{
    setTextColor(color);
    insertPlainText(text);

    QScrollBar *bar = verticalScrollBar();
    bar->setValue(bar->maximum());
}

// ">>" is for a line that goes on
void
ScriptConsole::prompt()
{
    putData(GCColor::invertColor(GColor(CPLOTBACKGROUND)), continues() ? QString(">>") : ready);
}

void
ScriptConsole::toEnd()
{
    QTextCursor move = textCursor();
    move.movePosition(QTextCursor::End);
    setTextCursor(move);
}

void
ScriptConsole::setCurrentLine(const QString &line)
{
    QTextCursor select = textCursor();
    select.select(QTextCursor::LineUnderCursor);
    select.removeSelectedText();
    prompt();
    insertPlainText(line);
}

void
ScriptConsole::stop()
{
    if (!ScriptQueue::charts().isWaiting(this)) {
        ScriptQueue::charts().stop(context);
        return;
    }
    ScriptQueue::charts().remove(this);
    waiting = false;
    prompt();
}

void
ScriptConsole::keyPressEvent(QKeyEvent *e)
{
    // ESC and ^C stop what it waits for, and nothing else is typed until then
    const bool cancel = e->key() == Qt::Key_Escape || (e->key() == Qt::Key_C && (e->modifiers() & Qt::ControlModifier));
    if (waiting) {
        if (cancel) stop();
        return;
    }
    if (cancel) {
        stop();

        // clear program and go to next line
        forget();
        toEnd();
        insertPlainText("\n");
        prompt();
        hpos = history.count();
        return;
    }

    switch (e->key()) {
    case Qt::Key_Up:
        if (hpos) setCurrentLine(history[--hpos]);
        return;

    case Qt::Key_Down:
        if (hpos < history.count()-1) setCurrentLine(history[++hpos]);
        return;

    // you can only delete or move left from past first character
    case Qt::Key_Left:
    case Qt::Key_Backspace:
        if (textCursor().positionInBlock() > ready.length()) QTextEdit::keyPressEvent(e);
        break;

    case Qt::Key_Home:
        {
            QTextCursor home = textCursor();
            home.setPosition(home.block().position() + qMin(int(ready.length()), home.block().length() - 1));
            setTextCursor(home);
        }
        break;

    case Qt::Key_Enter:
    case Qt::Key_Return:
        {
            toEnd();
            const QString line = textCursor().block().text().trimmed().mid(ready.length());
            insertPlainText("\n");
            if (line.isEmpty()) {
                prompt();
                break;
            }
            history << line;

            waiting = true;
            ChartScript::type(this, context, [this, line]() {
                QPointer<ScriptConsole> self(this);
                evaluate(QString(line).replace("$$", id));
                if (!self) return;
                waiting = false;
                prompt();
            }, stopping());
        }
        break;

    default:
        QTextEdit::keyPressEvent(e);
    }

    // if we edit or anything reset the history position
    hpos = history.count();
}
