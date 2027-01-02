/*
 * Copyright (c) 2012 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_DataFilter_h
#define _GC_DataFilter_h

#include <QString>
#include <QObject>
#include <QDebug>
#include <QList>
#include <QMap>
#include <QHash>
#include <QStringList>
#include <QTextDocument>
#include "RideCache.h"
#include "FormulaParameters.h"
#include "RideFile.h" //for SeriesType
#include "Utils.h" //for SeriesType
#include "Specification.h"

#include <gsl/gsl_randist.h>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class Context;
class RideItem;
class RideMetric;
class FieldDefinition;
class DataFilter;
class DataFilterRuntime;

class Result {
    public:

        // construct a result
        Result (double value) : isNumber(true), string_(""), number_(value) {}
        Result (QVector<double>x) : isNumber(true), string_(""), number_(0), vector(x) { foreach(double n, x) number_ += n; }
        Result (QString value) : isNumber(false), string_(value), number_(0.0f) {}
        Result (QStringList &list) : isNumber(false), string_(""), number_(0.0f) { foreach (QString string, list) strings<<string; }
        Result () : isNumber(true), string_(""), number_(0) {}

        // vectorize, turn into vector of size n
        void vectorize(int size);

        // we can't use QString with union
        bool isNumber;           // if true, value is numeric
        bool isVector() const { return vector.count() > 0 || strings.count() > 0; }

        // return as number or string, coerce if needed
        double &number() {
            if (!isNumber) {
                if (!isVector()) number_ = string_.toDouble();
                else asNumeric(); // this will coerce and crucially compute sum
            }
            return number_;
        }

        QString &string() { if (isNumber) string_ = Utils::removeDP("%1").arg(number_);
                            else if (strings.count() == 1) string_ = strings.at(0); // when vector is only 1 entry
                            return string_; }

        // coerce strings to numbers
        QVector<double>&asNumeric() {
            if (!isNumber) {
                if (strings.count() == vector.count()) return vector;
                else {
                    vector.clear();
                    number_=0;
                    for(int i=0; i<strings.count(); i++) {
                        double v = strings.at(i).toDouble();
                        vector << v;
                        number_ += v;
                    }
                }
            }
            return vector;
        }

        // coerce numbers to strings
        QVector<QString> &asString() {
            if (isNumber) {
                if (strings.count() == vector.count()) return strings;
                else {
                    strings.clear();
                    for(int i=0; i<vector.count(); i++)  strings << Utils::removeDP(QString("%1").arg(vector.at(i)));
                }
            }
            return strings;
        }

    private:

        QString string_;
        double number_;
        QVector<double> vector;
        QVector<QString> strings;

};

class DataFilterRuntime;
class Leaf {
    Q_DECLARE_TR_FUNCTIONS(Leaf)

    public:

        Leaf(int loc, int leng) : type(none),lvalue(),rvalue(),cond(),op(0),series(NULL),dynamic(false),loc(loc),leng(leng),inerror(false) { }

        // evaluate against a RideItem using its context
        //
        // Used in the following contexts;
        //
        // LTM chart - using symbols from RideItem *m
        // Ride Plot - using symbols from RideItem *m
        // Search/Filter - using symbols from RideItem *m
        // User Metric - using symbols from QHash<..> (RideItem + Interval) and
        // Spec to delimit samples in R/Python Scripts
        //
        Result eval(DataFilterRuntime *df, Leaf *, const Result &x, long it, RideItem *m, RideFilePoint *p = NULL, const QHash<QString,RideMetric*> *metrics=NULL, const Specification &spec=Specification(), const  DateRange &d=DateRange());

        // tree traversal etc
        void print(int level, DataFilterRuntime*);  // print leaf and all children
        void color(Leaf *, QTextDocument *);  // update the document to match
        bool isDynamic(Leaf *);
        void validateFilter(Context *context, DataFilterRuntime *, Leaf*); // validate
        bool isNumber(DataFilterRuntime *df, Leaf *leaf);
        void findSymbols(QStringList &symbols); // when working with formulas
        void visit(const std::function<void(Leaf*)> &); // this one, and every one there is below it
        bool choosesPlanned(); // does it ask whether an activity is planned
        bool wants(const char *what) const; // of a meanmax(), when that is its second parameter
        bool wantsEfforts() const { return wants("efforts"); }
        bool wantsDates() const { return wants("dates"); }
        bool wantsInterval() const; // of a meanmax()
        bool wantsFitted() const; // of a pdmodel()
        bool choosesIntervals(); // does it ask for the selected ones
        void clear(Leaf*);
        Leaf *copy() const; // and all that is in it, for whoever needs it for longer than its program is there
        QString toString(); // return as string
        QString signature() { return toString(); }

        enum { none, Float, Integer, String, Symbol, 
               Logical, Operation, BinaryOperation, UnaryOperation,
               Function, Conditional, Index, Select,
               Compound, Script } type;

        union value {
            value() { l = NULL; };
            float f;
            int i;
            QString *s;
            QString *n;
            Leaf *l;
            QList<Leaf *> *b;
        } lvalue, rvalue, cond;

        int op;
        QString function;    // function
        QList<Leaf*> fparms; // passed parameters

        Leaf *series; // is a symbol
        bool dynamic;
        RideFile::SeriesType seriesType; // for ridefilecache
        int loc, leng;
        bool inerror;
        RideFile::XDataJoin xjoin; // how to join xdata with main
};

class UserChart;
class RideFileCache;
class PMCData;
class GenericAnnotationInfo;
class DataFilterRuntime {

    // allocated for each thread to avoid race
    // conditions when computing user metrics
    // in a QConcurrent::map operation

public:

    // stack count (to stop recursion 'hanging'
    int stack = 0;

    // needs to be reapplied as the ride selection changes
    bool isdynamic = false;

    // the user chart if were used for that
    // enables use of cache() command
    UserChart *chart = nullptr;

    // The activities it may use, instead of those that pass the search box and sidebar now.
    // Set when it is run for something other than what is selected, see 9.4 of doc/agents/CHARTING.md
    std::optional<FilterSet> only;
    FilterSet activityFilter(const Context *context) const;

    // Which activities a function about many of them is of: those that pass that too, in these dates. Those that are planned
    // only if a filter says which are. All such functions use it
    Specification activities(const Context *context, const Specification &spec, const DateRange &range) const;
    FilterSet chosen; // by activities(), while what is in it is worked out

    // The time in each zone of the activities in a range, as each thing that zones() is asked for needs it.
    // Only for as long as a program runs
    struct ZoneTimes { QString prefix; FilterSet filters; DateRange range; QVector<double> seconds; };
    QList<ZoneTimes> zoneTimes;
    QHash<QString, FilterSet> sports; // the activities of each, for activities(sport, ...)

    // What each zone is called with its limits, by the first of those that are compared, or they would have a place each.
    // When the limits are not the same for all, whoever compares them has to use the names alone
    struct ZoneLabels { QStringList labels, names; bool differ = false; };
    QHash<QString, ZoneLabels> *zoneLabels = nullptr;
    bool comparing = false; // for comparing()
    IntervalItem *pointed = nullptr; // the only one that intervals() has, as if it was selected, which need not be one that the activity has

    // Whatever runs a program does this first, or it has what was kept the last time. Not for the indexes
    // below, which are where the last sample was found when it is run for one after another
    void begin() { stack = 0; zoneTimes.clear(); sports.clear(); }

    // Lookup tables
    QMap<QString,QString> lookupMap;
    QMap<QString,bool> lookupType; // true if a number, false if a string

    // map to adata series
    QStringList dataSeriesSymbols;

    // user defined symbols
    QHash<QString, Result> symbols;

    // The parameters that an expression uses and what they are, for one that is kept when its program is gone,
    // and what to keep it by. It can't use anything else that belongs to the program, which is what outside() finds
    QMap<QString, double> parametersOf(Leaf *expr) const;
    QString signature(Leaf *expr) const;
    QString outside(Leaf *expr) const;

    // user defined functions
    QHash<QString, Leaf*> functions;

    QHash<Leaf*, int> indexes;

    // The power duration models, by their place in PDModel::kinds(). One is made when it is first asked for, and is not
    // for a copy of this, as that is for another thread and what is loaded into a model would be there too
    PDModel *model(int which);
    struct Models {
        std::vector<std::shared_ptr<PDModel>> made;
        Models() {}
        Models(const Models &) {}
        Models &operator=(const Models &) { return *this; }
    } models;

#ifdef GC_WANT_PYTHON
    // embedded python runtime
    double runPythonScript(Context *context, QString script, RideItem *m, const QHash<QString,RideMetric*> *metrics, Specification spec);
#endif

    DataFilter *owner = nullptr;
};

class DataFilter : public QObject
{
    Q_OBJECT

    public:
        DataFilter(QObject *parent, Context *context);
        DataFilter(QObject *parent, Context *context, QString formula, const FormulaParameters &shared = FormulaParameters(),
                   const QHash<QString, QVariant> &values = QHash<QString, QVariant>());
        ~DataFilter();

        // runtime passed by datafilter
        DataFilterRuntime rt;
        QObject *parent() { return parent_; }

        // compile time errors
        QStringList &errorList() { return errors; }

        // get a signature for a datafilter
        static QString fingerprint(QString &query);

        Context *context;
        QStringList &files() { return filenames; }
        QString signature() { return sig; }
        Leaf *root() { return treeRoot; }
        bool choosesPlanned() const { return treeRoot && treeRoot->choosesPlanned(); }
        bool choosesIntervals() const { return treeRoot && treeRoot->choosesIntervals(); }

        // for random number generation
        const gsl_rng_type *T;
        gsl_rng *r;

        // RideItem always available and supplies th context
        Result evaluate(RideItem *rideItem, RideFilePoint *p);
        Result run(RideItem *rideItem, RideFilePoint *p); // the same, but what was kept for the one before counts
        QStringList matches(); // all the activities that it is true of
        Result evaluate(DateRange dr, QString filter="");
        Result evaluate(Specification spec, DateRange dr);

        // A program always needs an activity, even when run for a range of dates: the one that is selected,
        // or the last in the range if none is, or the last there is. NULL when the athlete has none.
        static RideItem *activityFor(const Context *context, DateRange dr);
        static FilterSet filtersOf(const Context *context); // what is filtered now, by the search box and the sidebar

        // What a metric is called in formulas, the metric of such a name or NULL, and what the parser makes of it, as one has a trademark
        static QString nameOf(const RideMetric *metric);
        static const RideMetric *metricNamed(const QString &name);
        static QString parsedName(const QString &name);

        // what bests() can be of, by name. That is any data series, and two that there are no samples of
        static QList<QPair<QString, QString>> models(Context *context); // code and name of those for power that estimates are of
        static RideFile::SeriesType bestSeries(const QString &name);
        static QString bestName(RideFile::SeriesType series);
        static void formulaNames(QMap<QString,QString> &names, QMap<QString,bool> &numeric);
        QStringList getErrors() { return errors; };
        void colorSyntax(QTextDocument *content, int pos, bool dark = false);

        static QStringList completerList(Context *, bool); // return list of names for auto-completers
        static QStringList builtins(Context *); // return list of functions supported

        int refcount; // used by user metrics

    public slots:
        QStringList parseFilter(Context *context, QString query, QStringList *list=0);
        QStringList check(QString query, const FormulaParameters &shared = FormulaParameters());
        void clearFilter();
        void configChanged(qint32);
        void dynamicParse();

        //void setData(); // set the file list from the current filter

    signals:
        void parseGood();
        void parseBad(QStringList erorrs);
        void results(QStringList);

        void annotate(GenericAnnotationInfo&);

    private:
        void setSignature(QString &query);

        Leaf *treeRoot;
        QStringList errors;

        QStringList filenames;
        QStringList *list;
        QString sig;

        QObject *parent_;
};

// general purpose model fitting to x/y data
class DFModel : public PDModel
{
    Q_OBJECT

    public:
        DFModel(RideItem *item, Leaf *formula, DataFilterRuntime *df);

        // we override locally because we are more general
        // purpose and also, always use lmfit
        // we don't fit in to the usual PDModel framework
        // so just do our own thing mostly.
        bool fitData(QVector<double>&x, QVector<double>&y);

        // synthetic data for a curve
        virtual double y(double t) const;

        //  number of parameters (not including t)
        int nparms() { return parameters.count(); }

        // passed value t and candidate parameters
        // must unpack into df symbols and calulate a result
        // used during the fitting process
        double f(double t, const double *parms);

        // managing the formula and parameters
        RideItem *item;
        Leaf *formula;          // the actual formula
        DataFilterRuntime *df;  // runtime with symbols and values
        QStringList parameters; // parameter names and position

        // basically everything else below here is
        // ignored for the most part
        bool setParms(double *) {  return true;}

        // model methods for CP chart are irrelevant
        // but we need to set them anyway
        bool hasWPrime() { return false; }  // can estimate W'
        bool hasCP()     { return false; }  // can CP
        bool hasFTP()    { return false; }  // can estimate FTP
        bool hasPMax()   { return false; }  // can estimate p-Max

        QString name()   { return "Datafilter General Purpose Model"; }
        QString code()   { return "DF Model"; }        // short name used in metric names e.g. 2P model

        void saveParameters(QList<double>&) {}
        void loadParameters(QList<double>&) {}

    public slots:

        // we are only used in data filter expressions
        void onDataChanged() {}
        void onIntervalsChanged() {}
};
extern int DataFilterdebug;

// some constants we provide to help accessed via const(name)
#define MATHCONST_E 		    2.718281828459045235360287471352662498L /* e */
#define MATHCONST_LOG2E 	    1.442695040888963407359924681001892137L /* log_2 e */
#define MATHCONST_LOG10E 	    0.434294481903251827651128918916605082L /* log_10 e */
#define MATHCONST_LN2 		    0.693147180559945309417232121458176568L /* log_e 2 */
#define MATHCONST_LN10 	    2.302585092994045684017991454684364208L /* log_e 10 */
#define MATHCONST_PI 		    3.141592653589793238462643383279502884L /* pi */
#define MATHCONST_PI_2 	    1.570796326794896619231321691639751442L /* pi/2 */
#define MATHCONST_PI_4 	    0.785398163397448309615660845819875721L /* pi/4 */
#define MATHCONST_1_PI 	    0.318309886183790671537767526745028724L /* 1/pi */
#define MATHCONST_2_PI 	    0.636619772367581343075535053490057448L /* 2/pi */
#define MATHCONST_2_SQRTPI 	1.128379167095512573896158903121545172L /* 2/sqrt(pi) */
#define MATHCONST_SQRT2 	    1.414213562373095048801688724209698079L /* sqrt(2) */
#define MATHCONST_SQRT1_2 	    0.707106781186547524400844362104849039L /* 1/sqrt(2) */

#endif
