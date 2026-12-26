// SPDX-License-Identifier: GPL-2.0-or-later

#include "FormulaParameters.h"

#include "DataFilter.h"
#include "DataFilter_yacc.h"

#include <QCoreApplication>
#include <algorithm>
#include <functional>

// the parser, see DataFilter.cpp
extern QStringList DataFiltererrors;
extern Leaf *DataFilterroot;
extern QRecursiveMutex DataFilterlock;
extern int DataFilterparse();
extern void DataFilter_setString(QString);
extern void DataFilter_clearString();

static QString tr(const char *text) { return QCoreApplication::translate("FormulaParameter", text); }

QStringList
FormulaParameter::periods()
{
    return { "day", "week", "month", "year", "all", "timeofday" };
}

QString
FormulaParameter::periodName(int index)
{
    const QStringList names { tr("Day"), tr("Week"), tr("Month"), tr("Year"), tr("All"), tr("Time of day") };
    return names.value(index);
}

QVariant
FormulaParameter::allowed(const QVariant &saved) const
{
    if (!saved.isValid()) return value;

    bool number = false;
    const double x = saved.toDouble(&number);

    switch (kind) {
    case Metric:
    case Series:
    case Field:  return saved.toString().isEmpty() ? value : saved;
    case Period: return periods().contains(saved.toString()) ? saved : value;
    case Tick:   return number ? QVariant(x != 0 ? 1.0 : 0.0) : value;
    case Choice: return number && x >= 0 && x < choices.count() ? QVariant(double(int(x))) : value;
    case Number: return number && x == x ? QVariant(std::clamp(x, least, most)) : value;
    }
    return value;
}

const FormulaParameter *
FormulaParameters::find(const QString &name) const
{
    for (const FormulaParameter &p : declared) if (p.name == name) return &p;
    return NULL;
}

bool
FormulaParameters::isOn(const FormulaParameter &p) const
{
    const FormulaParameter *other = p.needs.isEmpty() ? NULL : find(p.needs);
    return !other || !isOn(*other) || p.when.contains(other->allowed(values.value(other->name)));
}

// A number as it was written. The parser keeps a float, which is not the same: 0.1 is not a tenth
static bool
numberOf(const Leaf *leaf, double &x)
{
    if (leaf->type == Leaf::Integer) x = leaf->lvalue.i;
    else if (leaf->type == Leaf::Float) x = QString::number(leaf->lvalue.f, 'g', 7).toDouble();
    else if (leaf->type == Leaf::UnaryOperation && leaf->op == '-' && numberOf(leaf->lvalue.l, x)) x = -x;
    else return false;
    return true;
}

static bool
declaration(const Leaf *leaf, FormulaParameter &p)
{
    if (leaf->type != Leaf::Operation || leaf->op != ASSIGN) return false;

    const Leaf *name = leaf->lvalue.l, *what = leaf->rvalue.l;
    if (name->type != Leaf::Symbol || name->op != 1) return false;
    p.name = "$" + *name->lvalue.n;

    static const QStringList kinds { "metric", "series", "period", "number", "tick", "choice", "field" };
    if (what->type != Leaf::Function || what->series || !kinds.contains(what->function)) return false;
    p.kind = static_cast<FormulaParameter::Kind>(kinds.indexOf(what->function));

    const QList<Leaf*> &given = what->fparms;
    if (given.count() < 2 || given[0]->type != Leaf::String) return false;
    p.label = *given[0]->lvalue.s;

    if (p.isName()) {
        if (given.count() != 2 || given[1]->type != Leaf::Symbol || given[1]->op) return false;
        p.value = *given[1]->lvalue.n;
        return p.kind != FormulaParameter::Period || FormulaParameter::periods().contains(p.value.toString());
    }

    if (p.kind == FormulaParameter::Field) {
        if (given.count() != 2 || given[1]->type != Leaf::String) return false;
        p.value = *given[1]->lvalue.s;
        return !p.value.toString().isEmpty();
    }

    double x = 0;
    if (!numberOf(given[1], x)) return false;
    p.value = x;

    switch (p.kind) {
    case FormulaParameter::Number:
        return given.count() == 4 && numberOf(given[2], p.least) && numberOf(given[3], p.most) && p.least <= x && x <= p.most;
    case FormulaParameter::Choice:
        for (int i=2; i<given.count(); i++) {
            if (given[i]->type != Leaf::String) return false;
            p.choices << *given[i]->lvalue.s;
        }
        return x == int(x) && x >= 0 && x < p.choices.count();
    default:
        return given.count() == 2 && (x == 0 || x == 1);
    }
}

// what one needs of another that is declared before it, so that they can't need each other
static bool
need(const Leaf *leaf, QList<FormulaParameter> &found)
{
    const QList<Leaf*> &given = leaf->fparms;
    if (given.count() < 3) return false;

    int at[2] = { -1, -1 };
    for (int i=0; i<2; i++) {
        if (given[i]->type != Leaf::Symbol || given[i]->op != 1) return false;
        for (int j=0; j<found.count(); j++) if (found[j].name == "$" + *given[i]->lvalue.n) at[i] = j;
    }
    if (at[1] < 0 || at[0] <= at[1] || !found[at[0]].needs.isEmpty()) return false;

    const FormulaParameter &other = found[at[1]];
    QVariantList when;
    for (int i=2; i<given.count(); i++) {
        double x = 0;
        if (other.isName() && given[i]->type == Leaf::Symbol && !given[i]->op) when << *given[i]->lvalue.n;
        else if (other.kind == FormulaParameter::Field && given[i]->type == Leaf::String) when << *given[i]->lvalue.s;
        else if (!other.isName() && other.kind != FormulaParameter::Field && numberOf(given[i], x)) when << x;
        else return false;
    }
    found[at[0]].needs = other.name;
    found[at[0]].when = when;
    return true;
}

QList<FormulaParameter>
FormulaParameters::take(Leaf *root, QStringList &errors)
{
    QList<FormulaParameter> found;
    if (!root || root->type != Leaf::Compound) return found;

    const auto read = [&](Leaf *block) {
        for (Leaf *leaf : *block->lvalue.b) {
            if (leaf->type == Leaf::Function && leaf->function == "needs") {
                if (need(leaf, found)) continue;
                errors << tr("needs($one, $other, values ...) is for one that is declared after the other");
                leaf->inerror = true;
                continue;
            }
            FormulaParameter p;
            const bool ok = declaration(leaf, p);
            if (!ok) {
                errors << (p.name.isEmpty() ? tr("parameters { } can only have lines like $name <- number(\"Label\", 5, 1, 100)")
                                            : tr("%1 is not declared as it should be").arg(p.name));
                leaf->inerror = true;
            } else if (std::any_of(found.begin(), found.end(), [&](const FormulaParameter &q) { return q.name == p.name; })) {
                errors << tr("%1 is declared twice").arg(p.name);
                leaf->inerror = true;
            } else found << p;
        }
    };

    QList<Leaf*> &statements = *root->lvalue.b;
    for (int i=0; i<statements.count(); ) {
        Leaf *leaf = statements[i];
        if (leaf->type == Leaf::Compound && leaf->function == "parameters") {
            read(leaf);
            statements.removeAt(i);
            leaf->clear(leaf);
            delete leaf;
        } else i++;
    }
    return found;
}

QList<FormulaParameter>
FormulaParameters::in(const QString &program, QStringList *errors)
{
    QStringList problems;
    QList<FormulaParameter> found;
    if (program.trimmed().isEmpty()) return found;

    QMutexLocker locker(&DataFilterlock);
    DataFiltererrors.clear();
    DataFilterroot = NULL;
    DataFilter_setString(program);
    DataFilterparse();
    DataFilter_clearString();

    // what is left of one that does not parse can't be relied on
    if (DataFiltererrors.isEmpty() && DataFilterroot) {
        found = take(DataFilterroot, problems);
        DataFilterroot->clear(DataFilterroot);
        delete DataFilterroot;
    } else problems = DataFiltererrors.isEmpty() ? QStringList(tr("malformed expression.")) : DataFiltererrors;
    DataFilterroot = NULL;
    DataFiltererrors.clear();

    if (errors) *errors = problems;
    return found;
}

// every leaf there is below one
static void
visit(Leaf *leaf, const std::function<void(Leaf*)> &f)
{
    if (!leaf) return;
    f(leaf);

    switch (leaf->type) {
    case Leaf::Logical:
    case Leaf::Operation:
    case Leaf::BinaryOperation:
        visit(leaf->lvalue.l, f);
        if (leaf->type != Leaf::Logical || leaf->op) visit(leaf->rvalue.l, f);
        break;
    case Leaf::UnaryOperation:
        visit(leaf->lvalue.l, f);
        break;
    case Leaf::Function:
        visit(leaf->series, f);
        visit(leaf->lvalue.l, f);
        for (Leaf *p : leaf->fparms) visit(p, f);
        break;
    case Leaf::Select:
    case Leaf::Index:
        visit(leaf->lvalue.l, f);
        for (Leaf *p : leaf->fparms) visit(p, f);
        break;
    case Leaf::Conditional:
        visit(leaf->cond.l, f);
        visit(leaf->lvalue.l, f);
        visit(leaf->rvalue.l, f);
        break;
    case Leaf::Compound:
        for (Leaf *p : *leaf->lvalue.b) visit(p, f);
        break;
    default:
        break;
    }
}

void
FormulaParameters::resolve(Leaf *root, DataFilterRuntime *rt, const FormulaParameters &shared,
                           const QHash<QString, QVariant> &values, QStringList &errors)
{
    FormulaParameters own;
    own.declared = take(root, errors);
    own.values = values;
    if (own.declared.isEmpty() && shared.declared.isEmpty()) return;

    visit(root, [&](Leaf *leaf) {

        // they are set by the user, not the program
        if (leaf->type == Leaf::Operation && leaf->op == ASSIGN) {
            const Leaf *to = leaf->lvalue.l;
            if (to->type == Leaf::Index) to = to->lvalue.l;
            if (to->type == Leaf::Symbol && to->op == 1) {
                const QString name = "$" + *to->lvalue.n;
                if (own.find(name) || shared.find(name)) {
                    errors << tr("%1 is a parameter, and can't be assigned to").arg(name);
                    leaf->inerror = true;
                }
            }
        }

        if (leaf->type != Leaf::Symbol || leaf->op != 1) return;

        const QString name = "$" + *leaf->lvalue.n;
        const FormulaParameters &from = own.find(name) ? own : shared;
        const FormulaParameter *p = from.find(name);
        if (!p) {
            errors << tr("%1 is not declared").arg(name);
            leaf->inerror = true;
            return;
        }

        const QVariant value = p->allowed(from.values.value(name));
        leaf->op = 0;
        if (p->isName()) {
            // as the parser does
            *leaf->lvalue.n = value.toString() == "BikeScore" ? QString("BikeScore&#8482;") : value.toString();
        } else if (p->kind == FormulaParameter::Field) {
            delete leaf->lvalue.n;
            leaf->type = Leaf::String;
            leaf->lvalue.s = new QString(value.toString());
        } else {
            *leaf->lvalue.n = name;
            rt->symbols.insert(name, Result(value.toDouble()));
        }
    });
}
