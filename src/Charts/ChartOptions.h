// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef _GC_ChartOptions_h
#define _GC_ChartOptions_h 1

#include "FormulaParameters.h"

#include <QLabel>
#include <QWidget>

class GenericSeriesInfo;
class QFormLayout;
class QLineEdit;
class QPushButton;
class QTreeWidget;

// A metric or a data series, chosen from a list that can be searched. The list is behind a button, unless
// choosing it is what the page is for. See 4.5 of doc/agents/CHARTING.md
class DataPicker : public QWidget
{
    Q_OBJECT

    public:
        DataPicker(const FormulaParameter &p, const QString &value, bool open, QWidget *parent = NULL);

        QString value() const { return value_; }
        void choose(const QString &value);

    signals:
        void chosen(QString value);

    private:
        QString value_;
        QPushButton *button;
        QWidget *drawer;
        QLineEdit *search;
        QTreeWidget *list;

        void show(bool open);
        void filter(const QString &words);
};

// A control for everything that a program declares. The values are kept by who has the program
class ChartOptions : public QWidget
{
    Q_OBJECT

    public:
        ChartOptions(QWidget *parent = NULL);

        // the first metric or series is open to be chosen from, if asked
        void setDeclared(const QList<FormulaParameter> &declared, QHash<QString, QVariant> *values, bool open = false);
        bool isEmpty() const { return declared.isEmpty(); }

    signals:
        void changed();

    private:
        QList<FormulaParameter> declared;
        QHash<QString, QVariant> *values = NULL;
        QWidget *controls = NULL;

        // those that can't always be set, and what says why
        struct Dependent { FormulaParameter parameter; QWidget *control, *label; QLabel *why; };
        QList<Dependent> dependents;

        QWidget *control(const FormulaParameter &p, bool open);
        QString reason(const FormulaParameter &p) const;
        void turnOff();
};

// What the names of a curve say of its parameters: "$metric" is what is called, and "$metric.unit" its units
struct ChartNames
{
    static QString resolve(const QString &text, const FormulaParameters &own, const FormulaParameters &shared);

    // what a series is of, if a parameter of its own says: the first metric or data series
    static const FormulaParameter *subject(const FormulaParameters &own);
    static QString title(FormulaParameter::Kind kind, const QString &value);
    static QString unit(FormulaParameter::Kind kind, const QString &value);
    static bool isTime(FormulaParameter::Kind kind, const QString &value);
    static bool isMinutes(FormulaParameter::Kind kind, const QString &value); // or a pace
    static bool isMinutes(const QString &units);
    static bool isUnit(const QString &units, const char *what); // in English or as it is translated, also where LTM did
    static bool isUnits(const QString &name); // those of any metric or data series, in English or as they are translated
    static bool isDistance(const QString &axis); // from what it is called
    static bool isPercent(const QString &axis); // from what it is called

    // how it is drawn unless the user says, in a colour that no other has
    static int draw(FormulaParameter::Kind kind, const QString &value);
    static QString color(FormulaParameter::Kind kind, const QString &value, const QStringList &taken);
    static const QStringList &palette();    // for those that have no color of their own anywhere. The only colors that are ours, until M13
};

#endif
