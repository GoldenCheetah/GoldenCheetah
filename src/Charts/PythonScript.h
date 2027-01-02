// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_PythonScript_h
#define _GC_PythonScript_h 1

#include "ChartScript.h"

class ScriptContext;

// A chart's script in Python, which runs on a thread of its own
class PythonScript : public ChartScript
{
    Q_OBJECT

    public:

        using ChartScript::ChartScript;

        // what the script is given: where to draw, and which activities it is limited to
        void give(ScriptContext &to, ScriptOutput *output) const;

    protected:

        void execute(const QString &program, Output output, std::function<void()> done) override;
        std::function<void()> stopping(Output output) override;
};

#endif
