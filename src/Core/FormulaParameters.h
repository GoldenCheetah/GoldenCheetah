// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef _GC_FormulaParameters_h
#define _GC_FormulaParameters_h 1

#include "Trend.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

class Leaf;
class DataFilterRuntime;

// Something in a program that a user may change without editing it, see 4.5 of doc/agents/CHARTING.md
//
//      parameters {
//          $metric <- metric("Metric", BikeStress);
//          $series <- series("Data", POWER);
//          $best   <- series("Data", POWER, bests);
//          $group  <- period("Group by", week);
//          $bin    <- number("Bin width", 5, 1, 100);
//          $zeroes <- tick("Include zeroes", 0);
//          $show   <- choice("Show", 0, "Time", "Percent");
//          $by     <- field("By", "Workout Code");
//          $rule   <- pick("Each period", average, average, "Average", sum, "Sum");
//          needs($zeroes, $show, 0);
//      }
//
// The second offers only series that meanmax() has bests of.
// A metric, series or period is a name, and can be used wherever the name itself can. $series = POWER asks which it is,
// as it does of one to pick. A field of the details
// of an activity is text, as "Workout Code" is. The others are numbers: a tick is 1 or 0, and a choice counts from 0.
// One to pick is given what it is to begin with, and then each it can be with a label. All are names, or all are text, or numbers.
// One that needs another to have one of some values can't be set when it has not. That is only for the controls: the
// program has to do without it itself.
struct FormulaParameter {

    enum Kind { Metric, Series, Period, Number, Tick, Choice, Field, Pick };

    QString name;                           // with the $
    Kind kind = Number;
    QString label;
    QVariant value;                         // to begin with
    double least = 0, most = 0;             // of a number
    QStringList choices;
    QVariantList picks;                     // what each of the choices is, when it is one to pick,
    bool named = false;                     // and that they are names
    bool bests = false;                     // of a series: it has to have bests
    QString needs;                          // the name of another,
    QVariantList when;                      // and what it has to be

    bool isName() const { return kind == Metric || kind == Series || kind == Period; }

    // what the user calls one of the choices, or of those to pick
    QString choice(const QVariant &value) const { return choices.value(kind == Pick ? picks.indexOf(value) : value.toInt()); }

    // what is to be used when this was saved, which may be nothing, or no longer allowed
    QVariant allowed(const QVariant &saved) const;

    static QStringList periods();           // the names there are, in order
    static QString periodName(const QString &id);       // one for the user
    static Periods::Kind period(const QString &id);
};

struct FormulaParameters {

    QList<FormulaParameter> declared;
    QHash<QString, QVariant> values;        // that differ from those declared, by name

    const FormulaParameter *find(const QString &name) const;
    const FormulaParameter *grouping() const; // what the curves are grouped by, the first if there are more, or NULL

    // whether what one needs is so. One that is off itself is not in the way of any other
    bool isOn(const FormulaParameter &p) const;

    // what a program declares, whether or not the rest of it makes sense
    static QList<FormulaParameter> in(const QString &program, QStringList *errors = NULL);

    // Take the declarations out of a program that has just been parsed, and put values in place of the names.
    // Its own come first, then those shared with it.
    static void resolve(Leaf *root, DataFilterRuntime *rt, const FormulaParameters &shared,
                        const QHash<QString, QVariant> &values, QStringList &errors);

    private:
        static QList<FormulaParameter> take(Leaf *root, QStringList &errors);
};

#endif
