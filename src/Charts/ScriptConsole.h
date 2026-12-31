// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_ScriptConsole_h
#define _GC_ScriptConsole_h 1

#include <QStringList>
#include <QTextEdit>

#include <functional>

class Context;

// Where lines of Python or R are typed, and what they say is shown. A line waits for its turn in the
// queue that the scripts of charts are in, see ScriptQueue
class ScriptConsole : public QTextEdit
{
    Q_OBJECT

    public:

        // what $$ is in a line, as in the script of the same chart
        ScriptConsole(Context *context, QWidget *parent, const QString &title, const QString &prompt, const QString &id);

        void putData(const QColor &color, const QString &text);

        bool isWaiting() const { return waiting; }

        // drop the line that waits for its turn, or stop the one that runs
        void stop();

    public slots:

        void configChanged(qint32);

    protected:

        // Its turn has come. This may be deleted meanwhile, as R handles events
        virtual void evaluate(const QString &line) = 0;
        virtual std::function<void()> stopping() { return nullptr; }
        virtual bool continues() const { return false; }    // the last line was only a part
        virtual void forget() {}                            // and is not wanted any more

        void keyPressEvent(QKeyEvent *) override;
        void mousePressEvent(QMouseEvent *) override { setFocus(); }
        void mouseDoubleClickEvent(QMouseEvent *) override {}
        void contextMenuEvent(QContextMenuEvent *) override {}

        Context *context;

    private:

        void prompt();
        void toEnd();
        void setCurrentLine(const QString &line);

        const QString ready, id;
        QStringList history;
        int hpos = 0;
        bool waiting = false;
};

#endif
