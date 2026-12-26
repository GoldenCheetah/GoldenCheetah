#include <PythonEmbed.h>
#include "Context.h"
#include "RideItem.h"
#include "IntervalItem.h"
#include "Athlete.h"
#include "GcUpgrade.h"
#include "PythonChart.h"
#include "Colors.h"
#include "RideCache.h"
#include "DataFilter.h"
#include "PMCData.h"
#include "Season.h"
#include "Seasons.h"
#include "WPrime.h"
#include "Zones.h"
#include "HrZones.h"
#include "PaceZones.h"
#include "DataProcessor.h"
#include "RideMerge.h"
#include "RideMergeAlign.h"
#include "Perspective.h"
#include "SpecialFields.h"

#include "Bindings.h"

#include <QWebEngineView>
#include <QUrl>

#undef slots
#include <datetime.h> // for Python datetime macros
#define slots Q_SLOTS

long Bindings::threadid() const
{
    // Get current thread ID via Python thread functions
    PyObject* thread = PyImport_ImportModule("_thread");
    PyObject* get_ident = PyObject_GetAttrString(thread, "get_ident");
    PyObject* ident = PyObject_CallObject(get_ident, 0);
    Py_DECREF(get_ident);
    long t = PyLong_AsLong(ident);
    Py_DECREF(ident);
    return t;
}

long Bindings::build() const
{
    return VERSION_LATEST;
}

QString Bindings::version() const
{
    return VERSION_STRING;
}

bool
Bindings::webpage(QString url) const
{
    if (!python->chart) return false; // Do nothing when no chart is avaliable

#ifdef Q_OS_WIN
    url = url.replace("://C:", ":///C:"); // plotly fails to use enough slashes
    url = url.replace("\\", "/");
#endif

    QUrl p(url);
    python->chart->emitUrl(p);
    return true;
}

bool 
Bindings::configChart(QString title, int type, bool animate, int pos, bool stack, int orientation) const
{
    if (!python->chart) return false; // Do nothing when no chart is avaliable
    python->chart->emitChart(title, type, animate, pos, stack, orientation);
    return true;
}

bool 
Bindings::setCurve(QString name, PyObject *xseries, PyObject *yseries, QStringList fseries, QString xname, QString yname,
                      QStringList labels,  QStringList colors,
                      int line, int symbol, int size, QString color, int opacity, bool opengl, bool legend, bool datalabels, bool fill) const
{
    if (!python->chart) return false; // Do nothing when no chart is avaliable

    QVector<double>xs, ys;

    // xseries type conversion
    if (!PyList_Check(xseries)) {
         PyErr_Format(PyExc_TypeError, "The argument 'xseries' must be of list or subtype of list");
         return false;
    } else {
        // convert to QVector TODO convert in SIP
        for (Py_ssize_t i=0; i <PyList_Size(xseries); i++) {
            PyObject *it = PyList_GET_ITEM(xseries,i);
            if (it==NULL) break;
            xs << PyFloat_AsDouble(it);
        }
    }

    // yseries type conversion
    if (!PyList_Check(yseries)) {
         PyErr_Format(PyExc_TypeError, "The argument 'yseries' must be of list or subtype of list");
         return false;
    } else {
        // convert to QVector TODO convert in SIP
        for (Py_ssize_t i=0; i <PyList_Size(yseries); i++) {
            PyObject *it = PyList_GET_ITEM(yseries,i);
            if (it==NULL) break;
            ys << PyFloat_AsDouble(it);
        }
    }

    // now just add via the chart
    python->chart->emitCurve(name, xs, ys, fseries, xname, yname, labels, colors, line, symbol, size, color, opacity, opengl, legend, datalabels, fill);
    return true;
}

bool
Bindings::configAxis(QString name, bool visible, int align, double min, double max,
                      int type, QString labelcolor, QString color, bool log, QStringList categories)
{
    if (!python->chart) return false; // Do nothing when no chart is avaliable
    python->chart->emitAxis(name, visible, align, min, max, type, labelcolor, color, log, categories);
    return false;
}

bool
Bindings::addAnnotation(QString, QString s1, QString s2, double)
{
    if (!python->chart) return false; // Do nothing when no chart is avaliable

    // we will reuse later but for now just assume its a label
    // will likely need to refactor all of this and create an
    // annotation class to throw around, but lets wait till we
    // get there !
    QStringList labels;
    labels << s2;
    python->chart->emitAnnotation(s1, labels);

    return true;
}

void
Bindings::result(double value)
{
    python->result = value;
}

// get athlete data
PyObject* Bindings::athlete() const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    PyObject* dict = PyDict_New();
    if (dict == NULL) return dict;

    // NAME
    PyDict_SetItemString_Steal(dict, "name", PyUnicode_FromString(context->athlete->cyclist.toUtf8().constData()));

    // HOME
    PyDict_SetItemString_Steal(dict, "home", PyUnicode_FromString(context->athlete->home->root().absolutePath().toUtf8().constData()));

    // DOB
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;// import datetime if necessary
    QDate d = appsettings->cvalue(context->athlete->cyclist, GC_DOB).toDate();
    PyDict_SetItemString_Steal(dict, "dob", PyDate_FromDate(d.year(), d.month(), d.day()));

    // WEIGHT
    PyDict_SetItemString_Steal(dict, "weight", PyFloat_FromDouble(appsettings->cvalue(context->athlete->cyclist, GC_WEIGHT).toDouble()));

    // HEIGHT
    PyDict_SetItemString_Steal(dict, "height", PyFloat_FromDouble(appsettings->cvalue(context->athlete->cyclist, GC_HEIGHT).toDouble()));

    // GENDER
    int isfemale = appsettings->cvalue(context->athlete->cyclist, GC_SEX).toInt();
    PyDict_SetItemString_Steal(dict, "gender", PyUnicode_FromString(isfemale ? "female" : "male"));

    return dict;
}

// one entry per sport per date for hr/power/pace
class gcZoneConfig {
    public:
    gcZoneConfig(QString sport) : sport(sport), date(QDate(01,01,01)), cp(0), wprime(0), pmax(0), aetp(0), ftp(0),lthr(0),aethr(0),rhr(0),hrmax(0),cv(0),aetv(0) {}
    bool operator<(gcZoneConfig rhs) const { return date < rhs.date; }
    QString sport;
    QDate date;
    QList<int> zoneslow;
    QList<int> hrzoneslow;
    QList<double> pacezoneslow;
    int cp, wprime, pmax,aetp,ftp,lthr,aethr,rhr,hrmax;
    double cv,aetv;
};

// Return a dataframe with:
// date, sport, cp, w', pmax, aetp, ftp, lthr, aethr, rhr, hrmax, cv, aetv, zoneslow, hrzoneslow, pacezoneslow zonescolor
PyObject*
Bindings::athleteZones(PyObject* date, QString sport) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // import datetime if necessary
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;

    // COLLECT ALL THE CONFIG TOGETHER
    QList<gcZoneConfig> config;

    // for a specific date?
    if (date != NULL && PyDate_Check(date)) {

        // convert PyDate to QDate
        QDate forDate(QDate(PyDateTime_GET_YEAR(date), PyDateTime_GET_MONTH(date), PyDateTime_GET_DAY(date)));

        // Look for the range in Power, HR and Pace zones for each sport
        foreach (QString sp, GlobalContext::context()->rideMetadata->sports()) {

            // Power Zones
            if (context->athlete->zones(sp)) {

                // run through the power zones
                int range=context->athlete->zones(sp)->whichRange(forDate);
                if (range >= 0) {

                    gcZoneConfig c(sp);

                    c.date = forDate;
                    c.cp = context->athlete->zones(sp)->getCP(range);
                    c.wprime = context->athlete->zones(sp)->getWprime(range);
                    c.pmax = context->athlete->zones(sp)->getPmax(range);
                    c.aetp = context->athlete->zones(sp)->getAeT(range);
                    c.ftp = context->athlete->zones(sp)->getFTP(range);
                    c.zoneslow = context->athlete->zones(sp)->getZoneLows(range);

                    config << c;
                }
            }

            // HR Zones
            if (context->athlete->hrZones(sp)) {

                int range=context->athlete->hrZones(sp)->whichRange(forDate);
                if (range >= 0) {

                    gcZoneConfig c(sp);

                    c.date = forDate;
                    c.lthr = context->athlete->hrZones(sp)->getLT(range);
                    c.aethr = context->athlete->hrZones(sp)->getAeT(range);
                    c.rhr = context->athlete->hrZones(sp)->getRestHr(range);
                    c.hrmax = context->athlete->hrZones(sp)->getMaxHr(range);
                    c.hrzoneslow = context->athlete->hrZones(sp)->getZoneLows(range);

                    config << c;
                }
            }

            // Pace Zones
            if ((sp == "Run" || sp == "Swim") && context->athlete->paceZones(sp=="Swim")) {

                int range=context->athlete->paceZones(sp=="Swim")->whichRange(forDate);
                if (range >= 0) {

                    gcZoneConfig c(sp);

                    c.date =  forDate;
                    c.cv =  context->athlete->paceZones(sp=="Swim")->getCV(range);
                    c.aetv =  context->athlete->paceZones(sp=="Swim")->getAeT(range);
                    c.pacezoneslow = context->athlete->paceZones(sp=="Swim")->getZoneLows(range);

                    config << c;
                }
            }
        }
    } else {

        // Look for the ranges in Power, HR and Pace zones for each sport
        foreach (QString sp, GlobalContext::context()->rideMetadata->sports()) {

            // Power Zones
            if (context->athlete->zones(sp)) {

                for (int range=0; range < context->athlete->zones(sp)->getRangeSize(); range++) {

                    // run through the bike zones
                    gcZoneConfig c(sp);

                    c.date =  context->athlete->zones(sp)->getStartDate(range);
                    c.cp = context->athlete->zones(sp)->getCP(range);
                    c.wprime = context->athlete->zones(sp)->getWprime(range);
                    c.pmax = context->athlete->zones(sp)->getPmax(range);
                    c.aetp = context->athlete->zones(sp)->getAeT(range);
                    c.ftp = context->athlete->zones(sp)->getFTP(range);
                    c.zoneslow = context->athlete->zones(sp)->getZoneLows(range);

                    config << c;
                }
            }

            // HR Zones
            if (context->athlete->hrZones(sp)) {

                for (int range=0; range < context->athlete->hrZones(sp)->getRangeSize(); range++) {

                    gcZoneConfig c(sp);

                    c.date =  context->athlete->hrZones(sp)->getStartDate(range);
                    c.lthr =  context->athlete->hrZones(sp)->getLT(range);
                    c.aethr =  context->athlete->hrZones(sp)->getAeT(range);
                    c.rhr =  context->athlete->hrZones(sp)->getRestHr(range);
                    c.hrmax =  context->athlete->hrZones(sp)->getMaxHr(range);
                    c.hrzoneslow = context->athlete->hrZones(sp)->getZoneLows(range);

                    config << c;
                }
            }

            // Pace Zones
            if ((sp == "Run" || sp == "Swim") && context->athlete->paceZones(sp=="Swim")) {

                for (int range=0; range < context->athlete->paceZones(sp=="Swim")->getRangeSize(); range++) {

                    gcZoneConfig c(sp);

                    c.date =  context->athlete->paceZones(sp=="Swim")->getStartDate(range);
                    c.cv =  context->athlete->paceZones(sp=="Swim")->getCV(range);
                    c.aetv =  context->athlete->paceZones(sp=="Swim")->getAeT(range);
                    c.pacezoneslow = context->athlete->paceZones(sp=="Swim")->getZoneLows(range);

                    config << c;
                }
            }
        }
    }

    // no config ?
    if (config.count() == 0) return NULL;

    // COMPRESS CONFIG TOGETHER BY SPORT
    QList<gcZoneConfig> compressed;
    std::sort(config.begin(),config.end());

    foreach (QString sp, GlobalContext::context()->rideMetadata->sports()) {

        // will have date zero
        gcZoneConfig last(sp);

        foreach(gcZoneConfig x, config) {

            if (x.sport == sp && (sport=="" || QString::compare(sport, sp, Qt::CaseInsensitive)==0)) {

                // new date so save what we have collected
                if (x.date > last.date) {

                    if (last.date > QDate(01,01,01))  compressed << last;
                    last.date = x.date;
                }

                // merge new values
                if (x.date == last.date) {
                    // merge with prior
                    if (x.cp) last.cp = x.cp;
                    if (x.wprime) last.wprime = x.wprime;
                    if (x.pmax) last.pmax = x.pmax;
                    if (x.aetp) last.aetp = x.aetp;
                    if (x.ftp) last.ftp = x.ftp;
                    if (x.lthr) last.lthr = x.lthr;
                    if (x.aethr) last.aethr = x.aethr;
                    if (x.rhr) last.rhr = x.rhr;
                    if (x.hrmax) last.hrmax = x.hrmax;
                    if (x.cv) last.cv = x.cv;
                    if (x.aetv) last.cv = x.aetv;
                    if (x.zoneslow.length()) last.zoneslow = x.zoneslow;
                    if (x.hrzoneslow.length()) last.hrzoneslow = x.hrzoneslow;
                    if (x.pacezoneslow.length()) last.pacezoneslow = x.pacezoneslow;
                }
            }
        }

        if (last.date > QDate(01,01,01)) compressed << last;
    }

    // now use the new compressed ones
    config = compressed;
    std::sort(config.begin(),config.end());
    int size = config.count();

    // CREATE A DICT OF CONFIG
    PyObject* dict = PyDict_New();
    if (dict == NULL) return dict;

    // 15 lists
    PyObject* dates = PyList_New(size);
    PyObject* sports = PyList_New(size);
    PyObject* cp = PyList_New(size);
    PyObject* wprime = PyList_New(size);
    PyObject* pmax = PyList_New(size);
    PyObject* aetp = PyList_New(size);
    PyObject* ftp = PyList_New(size);
    PyObject* lthr = PyList_New(size);
    PyObject* aethr = PyList_New(size);
    PyObject* rhr = PyList_New(size);
    PyObject* hrmax = PyList_New(size);
    PyObject* cv = PyList_New(size);
    PyObject* aetv = PyList_New(size);
    PyObject* zoneslow = PyList_New(size);
    PyObject* hrzoneslow = PyList_New(size);
    PyObject* pacezoneslow = PyList_New(size);
    PyObject* zonescolor = PyList_New(size);

    int index=0;
    foreach(gcZoneConfig x, config) {

        // update the lists
        PyList_SET_ITEM(dates, index, PyDate_FromDate(x.date.year(), x.date.month(), x.date.day()));
        PyList_SET_ITEM(sports, index, PyUnicode_FromString(x.sport.toUtf8().constData()));
        PyList_SET_ITEM(cp, index, PyFloat_FromDouble(x.cp));
        PyList_SET_ITEM(wprime, index, PyFloat_FromDouble(x.wprime));
        PyList_SET_ITEM(pmax, index, PyFloat_FromDouble(x.pmax));
        PyList_SET_ITEM(aetp, index, PyFloat_FromDouble(x.aetp));
        PyList_SET_ITEM(ftp, index, PyFloat_FromDouble(x.ftp));
        PyList_SET_ITEM(lthr, index, PyFloat_FromDouble(x.lthr));
        PyList_SET_ITEM(aethr, index, PyFloat_FromDouble(x.aethr));
        PyList_SET_ITEM(rhr, index, PyFloat_FromDouble(x.rhr));
        PyList_SET_ITEM(hrmax, index, PyFloat_FromDouble(x.hrmax));
        PyList_SET_ITEM(cv, index, PyFloat_FromDouble(x.cv));
        PyList_SET_ITEM(aetv, index, PyFloat_FromDouble(x.aetv));

        PyObject* lows = PyList_New(x.zoneslow.length());
        PyObject* hrlows = PyList_New(x.hrzoneslow.length());
        PyObject* pacelows = PyList_New(x.pacezoneslow.length());
        PyObject* colors = PyList_New(x.zoneslow.length());
        int indexlow=0;
        foreach(int low, x.zoneslow) {
            PyList_SET_ITEM(lows, indexlow, PyFloat_FromDouble(low));
            PyList_SET_ITEM(colors, indexlow, PyUnicode_FromString(zoneColor(indexlow, x.zoneslow.length()).name().toUtf8().constData()));
            indexlow++;
        }
        indexlow=0;
        foreach(int low, x.hrzoneslow) {
            PyList_SET_ITEM(hrlows, indexlow, PyFloat_FromDouble(low));
            indexlow++;
        }
        indexlow=0;
        foreach(double low, x.pacezoneslow) {
            PyList_SET_ITEM(pacelows, indexlow, PyFloat_FromDouble(low));
            indexlow++;
        }
        PyList_SET_ITEM(zoneslow, index, lows);
        PyList_SET_ITEM(hrzoneslow, index, hrlows);
        PyList_SET_ITEM(pacezoneslow, index, pacelows);
        PyList_SET_ITEM(zonescolor, index, colors);

        index++;
    }

    // add to dict
    PyDict_SetItemString_Steal(dict, "date", dates);
    PyDict_SetItemString_Steal(dict, "sport", sports);
    PyDict_SetItemString_Steal(dict, "cp", cp);
    PyDict_SetItemString_Steal(dict, "wprime", wprime);
    PyDict_SetItemString_Steal(dict, "pmax", pmax);
    PyDict_SetItemString_Steal(dict, "aetp", aetp);
    PyDict_SetItemString_Steal(dict, "ftp", ftp);
    PyDict_SetItemString_Steal(dict, "lthr", lthr);
    PyDict_SetItemString_Steal(dict, "aethr", aethr);
    PyDict_SetItemString_Steal(dict, "rhr", rhr);
    PyDict_SetItemString_Steal(dict, "hrmax", hrmax);
    PyDict_SetItemString_Steal(dict, "cv", cv);
    PyDict_SetItemString_Steal(dict, "aetv", aetv);
    PyDict_SetItemString_Steal(dict, "zoneslow", zoneslow);
    PyDict_SetItemString_Steal(dict, "hrzoneslow", hrzoneslow);
    PyDict_SetItemString_Steal(dict, "pacezoneslow", pacezoneslow);
    PyDict_SetItemString_Steal(dict, "zonescolor", zonescolor);

    return dict;
}

// get a list of activities (Date&Time)
PyObject*
Bindings::activities(QString filter) const
{
    Context *context = python->contexts.value(threadid()).context;

    if (context && context->athlete && context->athlete->rideCache) {

        // import datetime if necessary
        if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;

        // filters
        // apply any global filters
        Specification specification;
        FilterSet fs;
        fs.addFilter(context->isfiltered, context->filters);
        fs.addFilter(context->ishomefiltered, context->homeFilters);
        if (python->perspective) fs.addFilter(python->perspective->isFiltered(), python->perspective->filterlist(DateRange(QDate(1,1,1970),QDate(31,12,3000))));

        // did call contain any filters?
        if (filter != "") {

            DataFilter dataFilter(python->chart, context);
            QStringList files;
            dataFilter.parseFilter(context, filter, &files);
            fs.addFilter(true, files);
        }
        specification.setFilterSet(fs);

        // how many pass?
        int count = 0;
        foreach(RideItem *item, context->athlete->rideCache->rides()) {

            // apply filters
            if (!specification.pass(item)) continue;
            count++;
        }

        // allocate space for a list of dates
        PyObject* dates = PyList_New(count);

        // fill with values for date and class
        int idx = 0;
        foreach(RideItem *item, context->athlete->rideCache->rides()) {

            // apply filters
            if (!specification.pass(item)) continue;

            // add datetime to the list
            QDate d = item->dateTime.date();
            QTime t = item->dateTime.time();
            PyList_SET_ITEM(dates, idx++, PyDateTime_FromDateAndTime(d.year(), d.month(), d.day(), t.hour(), t.minute(), t.second(), t.msec()*10));
        }

        return dates;
    }

    return NULL;
}

RideItem*
Bindings::fromDateTime(PyObject* activity) const
{
    Context *context = python->contexts.value(threadid()).context;

    // import datetime if necessary
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;

    if (context !=NULL && activity != NULL && PyDate_Check(activity)) {

        // convert PyDateTime to QDateTime
        QDateTime dateTime(QDate(PyDateTime_GET_YEAR(activity), PyDateTime_GET_MONTH(activity), PyDateTime_GET_DAY(activity)),
                           QTime(PyDateTime_DATE_GET_HOUR(activity), PyDateTime_DATE_GET_MINUTE(activity), PyDateTime_DATE_GET_SECOND(activity), PyDateTime_DATE_GET_MICROSECOND(activity)/10));

        // search the RideCache
        foreach(RideItem*item, context->athlete->rideCache->rides())
            if (item->dateTime.toUTC() == dateTime.toUTC())
                return const_cast<RideItem*>(item);
    }

    return NULL;
}

RideFile *
Bindings::selectRideFile(PyObject *activity, int compareindex) const
{
    Context *context = python->contexts.value(threadid()).context;
    RideFile *f;
    RideItem* item = fromDateTime(activity);
    if (item && item->ride()) return item->ride();

    // return compare item when requested
    if (compareindex >= 0 && context && context->isCompareIntervals) {
        int idx = 0;
        foreach(CompareInterval p, context->compareIntervals)
            if (p.isChecked() && compareindex == idx++) return p.rideItem->ride();
        return nullptr;
    }

    f = python->contexts.value(threadid()).rideFile;
    if (f) return f;

    item = python->contexts.value(threadid()).item;
    if (item && item->ride()) return item->ride();

    if (context) {
        item = const_cast<RideItem*>(context->currentRideItem());
        if (item && item->ride()) return item->ride();
    }

    return nullptr;
}

// get the data series for the currently selected ride
PythonDataSeries*
Bindings::series(int type, PyObject* activity, int compareindex) const
{
    RideFile *f = selectRideFile(activity, compareindex);
    if (f == nullptr) return nullptr;

    // count the included points, create data series output and copy data
    int pCount = 0;
    RideFileIterator it(f, python->contexts.value(threadid()).spec);
    while (it.hasNext()) { it.next(); pCount++; }
    RideFile::SeriesType seriesType = static_cast<RideFile::SeriesType>(type);
    bool readOnly = python->contexts.value(threadid()).readOnly;
    QList<RideFile *> *editedRideFiles = python->contexts.value(threadid()).editedRideFiles;
    if (!readOnly && editedRideFiles && !editedRideFiles->contains(f)) {
        f->command->startLUW(QString("Python_%1").arg(threadid()));
        editedRideFiles->append(f);
    }

    PythonDataSeries* ds = new PythonDataSeries(seriesName(type), pCount, readOnly, seriesType, f);
    it.toFront();
    for(int i=0; i<pCount && it.hasNext(); i++) {
        struct RideFilePoint *point = it.next();
        ds->data[i] = point->value(seriesType);
    }

    return ds;
}

// get the wbal series for the currently selected ride
PythonDataSeries*
Bindings::activityWbal(PyObject* activity, int compareindex) const
{
    RideFile *f = selectRideFile(activity, compareindex);
    if (f == nullptr) return nullptr;

    f->recalculateDerivedSeries();
    WPrime *w = f->wprimeData();
    if (w == NULL) return NULL;

    // count the included points, create data series output and copy data
    int pCount = 0;
    int idxStart = 0;
    int secsStart = python->contexts.value(threadid()).spec.secsStart();
    int secsEnd = python->contexts.value(threadid()).spec.secsEnd();
    for(int i=0; i<w->xdata(false).count(); i++) {
        if (w->xdata(false)[i] < secsStart) continue;
        if (secsEnd >= 0 && w->xdata(false)[i] > secsEnd) break;
        if (pCount == 0) idxStart = i;
        pCount++;
    }
    PythonDataSeries* ds = new PythonDataSeries("WBal", pCount);
    for(int i=0; i<pCount; i++) ds->data[i] = w->ydata()[i+idxStart];

    return ds;
}

// get the xdata series for the currently selected ride
PythonDataSeries*
Bindings::xdata(QString name, QString series, QString join, PyObject* activity, int compareindex) const
{
    // XDATA join method
    RideFile::XDataJoin xjoin;
    QStringList xdataValidSymbols;
    xdataValidSymbols << "sparse" << "repeat" << "interpolate" << "resample";
    int xx = xdataValidSymbols.indexOf(join, Qt::CaseInsensitive);
    switch(xx) {
        case 0: xjoin = RideFile::SPARSE; break;
        default:
        case 1: xjoin = RideFile::REPEAT; break;
        case 2: xjoin = RideFile::INTERPOLATE; break;
        case 3: xjoin = RideFile::RESAMPLE; break;
    }

    RideFile *f = selectRideFile(activity, compareindex);
    if (f == nullptr) return nullptr;

    if (!f->xdata().contains(name)) return NULL; // No such XData series
    XDataSeries *xds = f->xdata()[name];

    if (!xds->valuename.contains(series)) return NULL; // No such XData name

    // count the included points, create data series output and copy data
    int pCount = 0;
    RideFileIterator it(f, python->contexts.value(threadid()).spec);
    while (it.hasNext()) { it.next(); pCount++; }
    PythonDataSeries* ds = new PythonDataSeries(QString("%1_%2").arg(name).arg(series), pCount);
    it.toFront();
    int idx = 0;
    for(int i=0; i<pCount && it.hasNext(); i++) {
        struct RideFilePoint *point = it.next();
        double val = f->xdataValue(point, idx, name, series, xjoin);
        ds->data[i] = (static_cast<int>(val) == RideFile::NA) ? sqrt(-1) : val; // NA => NaN
    }

    return ds;
}

// get the xdata series for the currently selected ride, without interpolation
PythonXDataSeries *Bindings::xdataSeries(QString name, QString series, PyObject* activity, int compareindex) const
{
    RideFile *f = selectRideFile(activity, compareindex);
    if (f == nullptr) return nullptr;

    if (!f->xdata().contains(name)) return NULL; // No such XData series
    XDataSeries *xds = f->xdata()[name];

    int valueIdx = -1;
    if (xds->valuename.contains(series))
        valueIdx = xds->valuename.indexOf(series);
    else if (series != "secs" && series != "km")
        return NULL; // No such XData name

    bool readOnly = python->contexts.value(threadid()).readOnly;
    QList<RideFile *> *editedRideFiles = python->contexts.value(threadid()).editedRideFiles;
    if (!readOnly && editedRideFiles && !editedRideFiles->contains(f)) {
        f->command->startLUW(QString("Python_%1").arg(threadid()));
        editedRideFiles->append(f);
    }

    // count the included points, create data series output and copy data
    Specification spec(python->contexts.value(threadid()).spec);
    IntervalItem* it = spec.interval();
    int pCount = 0;
    foreach(XDataPoint* p, xds->datapoints) {
        if (it && p->secs < it->start) continue;
        if (it && p->secs > it->stop) break;
        pCount++;
    }

    PythonXDataSeries* ds = new PythonXDataSeries(name, series, valueIdx >= 0 ? xds->unitname[valueIdx] : "",
                                                  pCount, readOnly, f);

    int idx = 0;
    foreach(XDataPoint* p, xds->datapoints) {
        if (it && p->secs < it->start) continue;
        if (it && p->secs > it->stop) break;
        double val = sqrt(-1); // NA => NaN
        if (valueIdx >= 0) val = p->number[valueIdx];
        else if (series == "secs") val = p->secs;
        else if (series == "km") val = p->km;
        ds->set(idx++, val);
    }

    return ds;
}

PyObject*
Bindings::xdataNames(QString name, PyObject* activity, int compareindex) const
{
    RideFile *f = selectRideFile(activity, compareindex);
    if (f == nullptr) return nullptr;

    QStringList namelist;
    if (name.isEmpty())
        namelist = f->xdata().keys();
    else if (f->xdata().contains(name))
        namelist = f->xdata()[name]->valuename;
    else
        return NULL; // No such XData series

    PyObject* list = PyList_New(namelist.size());
    for (int i = 0; i < namelist.size(); i++)
        PyList_SET_ITEM(list, i, PyUnicode_FromString(namelist.at(i).toUtf8().constData()));

    return list;
}

int
Bindings::seriesLast() const
{
    return static_cast<int>(RideFile::none);
}

QString
Bindings::seriesName(int type) const
{
    return RideFile::seriesName(static_cast<RideFile::SeriesType>(type), true);
}

bool
Bindings::seriesPresent(int type, PyObject* activity, int compareindex) const
{
    RideFile *f = selectRideFile(activity, compareindex);
    if (f == nullptr) return false;

    return f->isDataPresent(static_cast<RideFile::SeriesType>(type));
}

PythonDataSeries::PythonDataSeries(QString name, Py_ssize_t count, bool readOnly, RideFile::SeriesType seriesType, RideFile *rideFile)
    : name(name), count(count), data(NULL), readOnly(readOnly), seriesType(seriesType), rideFile(rideFile)
{
    if (count > 0) data = new double[count];
}

PythonDataSeries::PythonDataSeries(QString name, Py_ssize_t count) : name(name), count(count), data(NULL),
    readOnly(true), seriesType(RideFile::none), rideFile(NULL)
{
    if (count > 0) data = new double[count];
}

// default constructor and copy constructor
PythonDataSeries::PythonDataSeries() : name(QString()), count(0), data(NULL),
    readOnly(true), seriesType(RideFile::none), rideFile(NULL) {}
PythonDataSeries::PythonDataSeries(PythonDataSeries *clone)
{
    if (clone) *this = *clone;
    else {
        name = QString();
        count = 0;
        data = NULL;
    }
}

PythonDataSeries::~PythonDataSeries()
{
    if (data) delete[] data;
    data=NULL;
    rideFile = NULL;
}

PythonXDataSeries::PythonXDataSeries(QString xdata, QString series, QString unit, int count, bool readOnly, RideFile *rideFile)
    : xdata(xdata), series(series), colIdx(-1), unit(unit), readOnly(readOnly), rideFile(rideFile), shape(1), data(count)
{
    shape[0] = count >= 0 ? count : 0;
}

PythonXDataSeries::PythonXDataSeries(PythonXDataSeries *clone)
{
    if (clone) *this = *clone;
    else {
        colIdx = -1;
        readOnly = true;
        rideFile = nullptr;
        shape = QVector<Py_ssize_t>(1);
    }
}

PythonXDataSeries::PythonXDataSeries()
    : colIdx(-1), readOnly(true), rideFile(nullptr), shape(1)
{
}

bool PythonXDataSeries::set(int i, double value)
{
    if (!readOnly && rideFile) {
        if (!setColIdx()){
            return false;
        }

        rideFile->command->setXDataPointValue(xdata, i, colIdx, value);
    }

    data[i] = value;
    return true;
}

bool PythonXDataSeries::add(double value)
{
    if (rideFile) {
        if (!setColIdx()){
            return false;
        }

        QVector<XDataPoint *> xDataPoints(1);
        xDataPoints[0] = new XDataPoint;
        int i = rideFile->xdata(xdata)->datapoints.count();

        rideFile->command->appendXDataPoints(xdata, xDataPoints);
        rideFile->command->setXDataPointValue(xdata, i, colIdx, value);
    }

    data.append(value);
    shape[0] = data.count();
    return true;
}

bool PythonXDataSeries::remove(int i)
{
    if (rideFile) {
        if (!setColIdx()){
            return false;
        }

        rideFile->command->deleteXDataPoints(xdata, i, 1);
    }

    data.removeAt(i);
    shape[0] = data.count();
    return true;
}

bool PythonXDataSeries::setColIdx()
{
    if (colIdx > -1) {
        return true;
    }

    if (colIdx == -1) {
        XDataSeries *xds = rideFile->xdata(xdata);
        if (xds->valuename.contains(series))
            colIdx = xds->valuename.indexOf(series) + 2;
        else if (series == "secs") colIdx = 0;
        else if (series == "km") colIdx = 1;
        else colIdx = -2;
    }

    if (colIdx == -2) {
        return false; // No such XData series
    }

    return true;
}

PyObject*
Bindings::activityMetrics(bool compare) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // want a list of compares
    if (compare) {

        // only return compares if its actually active
        if (context->isCompareIntervals) {

            // how many to return?
            int count = 0;
            foreach(CompareInterval p, context->compareIntervals) if (p.isChecked()) count++;
            PyObject* list = PyList_New(count);

            // create a dict for each and add to list as tuple (metrics, color)
            long idx = 0;
            foreach(CompareInterval p, context->compareIntervals) {
                if (p.isChecked()) {

                    // create a tuple (metrics, color)
                    PyObject* am = activityMetrics(p.rideItem);
                    PyObject* tuple = Py_BuildValue("(Os)", am, p.color.name().toUtf8().constData());
                    Py_DECREF(am);
                    PyList_SET_ITEM(list, idx++, tuple);
                }
            }

            return list;
        } else { // compare isn't active...

            // otherwise return the current metrics in a compare list
            if (context->currentRideItem()==NULL) return NULL;
            RideItem *item = const_cast<RideItem*>(context->currentRideItem());
            PyObject* list = PyList_New(1);

            PyObject* am = activityMetrics(item);
            PyObject* tuple = Py_BuildValue("(Os)", am, "#FF00FF");
            Py_DECREF(am);
            PyList_SET_ITEM(list, 0, tuple);

            return list;
        }
    } else {

        // not compare, so just return a dict
        RideItem *item = python->contexts.value(threadid()).item;

        // the activity being imported is not in the RideCache yet
        RideFile *f = python->contexts.value(threadid()).rideFile;
        if (item == NULL && f) return activityMetrics(f);

        if (item == NULL) item = const_cast<RideItem*>(context->currentRideItem());

        return activityMetrics(item);
    }
}

PyObject*
Bindings::activityMetrics(RideFile* f) const
{
    ScriptContext scriptContext = python->contexts.value(threadid());
    Context *context = scriptContext.context;
    if (context == NULL || f == NULL) return NULL;

    // a temporary RideItem, set up as RideItem::refresh() does,
    // the RideFile stays with the caller
    RideItem item(f, context, RideItem::Temporary);
    item.dateTime = f->startTime();
    item.metadata() = f->tags();
    item.sport = f->sport();
    item.isBike = f->isBike();
    item.isRun = f->isRun();
    item.isSwim = f->isSwim();
    item.isXtrain = f->isXtrain();
    item.isAero = f->isAero();
    item.color = GlobalContext::context()->colorEngine->colorFor(f->getTag(GlobalContext::context()->rideMetadata->getColorField(), ""));
    item.present = f->getTag("Data", "");
    item.samples = f->dataPoints().count() > 0;
    if (context->athlete->zones(item.sport)) item.zoneRange = context->athlete->zones(item.sport)->whichRange(item.dateTime.date());
    if (context->athlete->hrZones(item.sport)) item.hrZoneRange = context->athlete->hrZones(item.sport)->whichRange(item.dateTime.date());
    if (context->athlete->paceZones(item.isSwim)) item.paceZoneRange = context->athlete->paceZones(item.isSwim)->whichRange(item.dateTime.date());
    item.getWeight();

    const RideMetricFactory &factory = RideMetricFactory::instance();
    QHash<QString,RideMetricPtr> computed = RideMetric::computeMetrics(&item, Specification(), factory.allMetrics());
    item.metrics().fill(0, factory.metricCount());
    QHashIterator<QString, RideMetricPtr> i(computed);
    while (i.hasNext()) {
        i.next();
        double value = i.value()->value();
        if (!std::isinf(value) && !std::isnan(value)) item.metrics()[i.value()->index()] = value;
    }

    // user metrics in Python run on this thread too and replace our context
    python->contexts.insert(threadid(), scriptContext);

    return activityMetrics(&item);
}

PyObject*
Bindings::activityMetrics(RideItem* item) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    PyObject* dict = PyDict_New();
    if (dict == NULL) return dict;

    if (item == NULL) return NULL;

    const RideMetricFactory &factory = RideMetricFactory::instance();

    //
    // Date and Time
    //
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;// import datetime if necessary
    QDate d = item->dateTime.date();
    PyDict_SetItemString_Steal(dict, "date", PyDate_FromDate(d.year(), d.month(), d.day()));
    QTime t = item->dateTime.time();
    PyDict_SetItemString_Steal(dict, "time", PyTime_FromTime(t.hour(), t.minute(), t.second(), t.msec()*10));

    //
    // METRICS
    //
    for(int i=0; i<factory.metricCount();i++) {

        QString symbol = factory.metricName(i);
        const RideMetric *metric = factory.rideMetric(symbol);
        QString name = SpecialFields::getInstance().internalName(factory.rideMetric(symbol)->name());
        name = name.replace(" ","_");
        name = name.replace("'","_");

        bool useMetricUnits = GlobalContext::context()->useMetricUnits;
        double value = item->metrics()[i] * (useMetricUnits ? 1.0f : metric->conversion()) + (useMetricUnits ? 0.0f : metric->conversionSum());

        // Override if we have precomputed values in ScriptContext (UserMetric)
        if (python->contexts.value(threadid()).metrics && python->contexts.value(threadid()).metrics->contains(symbol)) {
            const RideMetric *metric = python->contexts.value(threadid()).metrics->value(symbol);
            value = metric->value(useMetricUnits);
        }

        // add to the dict
        PyDict_SetItemString_Steal(dict, name.toUtf8().constData(), PyFloat_FromDouble(value));
    }

    //
    // META
    //
    foreach(FieldDefinition field, GlobalContext::context()->rideMetadata->getFields()) {

        // don't add incomplete meta definitions or metric override fields
        if (field.name == "" || field.tab == "" ||
            SpecialFields::getInstance().isMetric(field.name)) continue;

        // add to the dict
        PyDict_SetItemString_Steal(dict, field.name.replace(" ","_").toUtf8().constData(), PyUnicode_FromString(item->getText(field.name, "").toUtf8().constData()));
    }

    //
    // add Color
    //
    QString color;

    // apply item color, remembering that 1,1,1 means use default (reverse in this case)
    if (item->color == QColor(1,1,1,1)) {

        // use the inverted color, not plot marker as that hideous
        QColor col =GCColor::invertColor(GColor(CPLOTBACKGROUND));

        // white is jarring on a dark background!
        if (col==QColor(Qt::white)) col=QColor(127,127,127);

        color = col.name();
    } else
        color = item->color.name();

    // add to the dict
    PyDict_SetItemString_Steal(dict, "color", PyUnicode_FromString(color.toUtf8().constData()));

    return dict;
}

PyObject*
Bindings::seasonMetrics(bool all, QString filter, bool compare) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // want a list of compares
    if (compare) {

        // only return compares if its actually active
        if (context->isCompareDateRanges) {

            // Take ONE consistent snapshot of the checked compare date
            // ranges. The list is built from this snapshot only, so its
            // size can never change underneath us even if the user toggles
            // a checkbox in the Compare pane while this (background) call
            // is still running -- previously this counted checked items
            // once, then independently re-walked context->compareDateRanges
            // and re-evaluated isChecked() again to fill the list, which
            // could desync the count from the actual number of items
            // visited and cause PyList_SET_ITEM to write out of bounds.
            QList<CompareDateRange> checked;
            foreach(CompareDateRange p, context->compareDateRanges) if (p.isChecked()) checked << p;

            // cool we can return a list of intervals to compare
            PyObject* list = PyList_New(checked.count());

            // create a dict for each and add to list
            for (int idx = 0; idx < checked.count(); idx++) {
                const CompareDateRange &p = checked[idx];

                // create a tuple (metrics, color)
                PyObject* sm = seasonMetrics(all, DateRange(p.start, p.end), filter);
                PyObject* tuple = Py_BuildValue("(Os)", sm, p.color.name().toUtf8().constData());
                Py_DECREF(sm);
                // add to back and move on
                PyList_SET_ITEM(list, idx, tuple);
            }

            return list;

        } else { // compare isn't active...

            // otherwise return the current metrics in a compare list
            PyObject* list = PyList_New(1);

            // create a tuple (metrics, color)
            DateRange range = context->currentDateRange();
            PyObject* sm = seasonMetrics(all, range, filter);
            PyObject* tuple = Py_BuildValue("(Os)", sm, "#FF00FF");
            Py_DECREF(sm);
            // add to back and move on
            PyList_SET_ITEM(list, 0, tuple);

            return list;
        }

    } else {

        // just a dict of metrics
        DateRange range = context->currentDateRange();
        return seasonMetrics(all, range, filter);
    }
}

PyObject*
Bindings::seasonMetrics(bool all, DateRange range, QString filter) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL || context->athlete == NULL || context->athlete->rideCache == NULL) return NULL;

    // how many rides to return if we're limiting to the
    // currently selected date range ?

    // apply any global filters
    Specification specification;
    FilterSet fs;
    fs.addFilter(context->isfiltered, context->filters);
    fs.addFilter(context->ishomefiltered, context->homeFilters);
    if (python->perspective) fs.addFilter(python->perspective->isFiltered(), python->perspective->filterlist(DateRange(QDate(1,1,1970),QDate(31,12,3000))));

    // did call contain a filter?
    if (filter != "") {

        DataFilter dataFilter(python->chart, context);
        QStringList files;
        dataFilter.parseFilter(context, filter, &files);
        fs.addFilter(true, files);
    }

    specification.setFilterSet(fs);

    // Take ONE consistent snapshot of the rides that match the filter/date-range
    // criteria. Every list below is built from this snapshot only, so its size
    // can never change underneath us even if rideCache is mutated by the GUI
    // thread while this (background) call is still running. Previously this
    // function counted matching rides once, then independently re-walked the
    // live rideCache once for date/time/color and again once PER METRIC and
    // PER META FIELD -- any concurrent mutation between those walks could
    // desync the count from the actual number of items visited, causing
    // PyList_SET_ITEM to write out of bounds and abort() the process.
    QVector<RideItem*> snapshot;
    foreach(RideItem *ride, context->athlete->rideCache->rides()) {
        if (!specification.pass(ride)) continue;
        if (all || range.pass(ride->dateTime.date())) snapshot.append(ride);
    }
    const int rides = snapshot.count();

    PyObject* dict = PyDict_New();
    if (dict == NULL) return dict;

    //
    // Date, Time and Color
    //
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;// import datetime if necessary

    PyObject* datelist = PyList_New(rides);
    PyObject* timelist = PyList_New(rides);
    PyObject* colorlist = PyList_New(rides);

    for (int idx = 0; idx < rides; idx++) {
        RideItem *ride = snapshot[idx];

        QDate d = ride->dateTime.date();
        PyList_SET_ITEM(datelist, idx, PyDate_FromDate(d.year(), d.month(), d.day()));

        QTime t = ride->dateTime.time();
        PyList_SET_ITEM(timelist, idx, PyTime_FromTime(t.hour(), t.minute(), t.second(), t.msec()*10));

        // apply item color, remembering that 1,1,1 means use default (reverse in this case)
        QString color;

        if (ride->color == QColor(1,1,1,1)) {

            // use the inverted color, not plot marker as that hideous
            QColor col =GCColor::invertColor(GColor(CPLOTBACKGROUND));

            // white is jarring on a dark background!
            if (col==QColor(Qt::white)) col=QColor(127,127,127);

            color = col.name();
        } else
            color = ride->color.name();

        PyList_SET_ITEM(colorlist, idx, PyUnicode_FromString(color.toUtf8().constData()));
    }

    PyDict_SetItemString_Steal(dict, "date", datelist);
    PyDict_SetItemString_Steal(dict, "time", timelist);
    PyDict_SetItemString_Steal(dict, "color", colorlist);

    //
    // METRICS
    //
    const RideMetricFactory &factory = RideMetricFactory::instance();
    bool useMetricUnits = GlobalContext::context()->useMetricUnits;
    for(int i=0; i<factory.metricCount();i++) {

        QString symbol = factory.metricName(i);
        const RideMetric *metric = factory.rideMetric(symbol);
        QString name = SpecialFields::getInstance().internalName(factory.rideMetric(symbol)->name());
        name = name.replace(" ","_");
        name = name.replace("'","_");

        // set a list of metric values
        PyObject* metriclist = PyList_New(rides);

        for (int idx = 0; idx < rides; idx++) {
            RideItem *item = snapshot[idx];
            PyList_SET_ITEM(metriclist, idx, PyFloat_FromDouble(item->metrics()[i] * (useMetricUnits ? 1.0f : metric->conversion()) + (useMetricUnits ? 0.0f : metric->conversionSum())));
        }

        // add to the dict
        PyDict_SetItemString_Steal(dict, name.toUtf8().constData(), metriclist);
    }

    //
    // META
    //
    foreach(FieldDefinition field, GlobalContext::context()->rideMetadata->getFields()) {

        // don't add incomplete meta definitions or metric override fields
        if (field.name == "" || field.tab == "" ||
            SpecialFields::getInstance().isMetric(field.name)) continue;

        // Create a string list
        PyObject* metalist = PyList_New(rides);

        for (int idx = 0; idx < rides; idx++) {
            RideItem *item = snapshot[idx];
            PyList_SET_ITEM(metalist, idx, PyUnicode_FromString(item->getText(field.name, "").toUtf8().constData()));
        }

        // add to the dict
        PyDict_SetItemString_Steal(dict, field.name.replace(" ","_").toUtf8().constData(), metalist);
    }

    return dict;
}

PyObject*
Bindings::seasonIntervals(QString type, bool all, bool compare) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // want a list of compares
    if (compare) {

        // only return compares if its actually active
        if (context->isCompareDateRanges) {

            // Take ONE consistent snapshot of the checked compare date
            // ranges. The list is built from this snapshot only, so its
            // size can never change underneath us even if the user toggles
            // a checkbox in the Compare pane while this (background) call
            // is still running -- previously this counted checked items
            // once, then independently re-walked context->compareDateRanges
            // and re-evaluated isChecked() again to fill the list, which
            // could desync the count from the actual number of items
            // visited and cause PyList_SET_ITEM to write out of bounds.
            QList<CompareDateRange> checked;
            foreach(CompareDateRange p, context->compareDateRanges) if (p.isChecked()) checked << p;

            // cool we can return a list of intervals to compare
            PyObject* list = PyList_New(checked.count());

            // create a dict for each and add to list
            for (int idx = 0; idx < checked.count(); idx++) {
                const CompareDateRange &p = checked[idx];

                // create a tuple (metrics, color)
                PyObject* si = seasonIntervals(all, DateRange(p.start, p.end), type);
                PyObject* tuple = Py_BuildValue("(Os)", si, p.color.name().toUtf8().constData());
                Py_DECREF(si);
                // add to back and move on
                PyList_SET_ITEM(list, idx, tuple);
            }

            return list;

        } else { // compare isn't active...

            // otherwise return the current metrics in a compare list
            PyObject* list = PyList_New(1);

            // create a tuple (metrics, color)
            DateRange range = context->currentDateRange();
            PyObject* si = seasonIntervals(all, range, type);
            PyObject* tuple = Py_BuildValue("(Os)", si, "#FF00FF");
            Py_DECREF(si);
            // add to back and move on
            PyList_SET_ITEM(list, 0, tuple);

            return list;
        }

    } else {

        // just a dict of metrics
        DateRange range = context->currentDateRange();
        return seasonIntervals(all, range, type);
    }
}

PyObject*
Bindings::seasonIntervals(bool all, DateRange range, QString type) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL || context->athlete == NULL || context->athlete->rideCache == NULL) return NULL;

    const RideMetricFactory &factory = RideMetricFactory::instance();

    // apply any global filters
    Specification specification;
    FilterSet fs;
    fs.addFilter(context->isfiltered, context->filters);
    fs.addFilter(context->ishomefiltered, context->homeFilters);
    if (python->perspective) fs.addFilter(python->perspective->isFiltered(), python->perspective->filterlist(DateRange(QDate(1,1,1970),QDate(31,12,3000))));
    specification.setFilterSet(fs);

    // Take ONE consistent snapshot of matching (ride, interval) pairs.
    // Every list below is built from this snapshot only, so its size
    // can never drift even if the GUI thread mutates rideCache/intervals
    // while this background call is still running.
    struct Pair { RideItem *ride; IntervalItem *interval; };
    QVector<Pair> snapshot;
    foreach(RideItem *ride, context->athlete->rideCache->rides()) {
        if (!specification.pass(ride)) continue;
        if (!all && !range.pass(ride->dateTime.date())) continue;
        foreach(IntervalItem *item, ride->intervals()) {
            if (type.isEmpty() || type == RideFileInterval::typeDescription(item->type))
                snapshot.append({ride, item});
        }
    }
    const int intervals = snapshot.count();

    PyObject* dict = PyDict_New();
    if (dict == NULL) return dict;

    //
    // Date, Time, Name Type and Color
    //
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;// import datetime if necessary

    PyObject* datelist = PyList_New(intervals);
    PyObject* timelist = PyList_New(intervals);
    PyObject* namelist = PyList_New(intervals);
    PyObject* typelist = PyList_New(intervals);
    PyObject* colorlist = PyList_New(intervals);

    for (int idx = 0; idx < intervals; idx++) {
        RideItem *ride = snapshot[idx].ride;
        IntervalItem *item = snapshot[idx].interval;

        QDate d = ride->dateTime.date();
        PyList_SET_ITEM(datelist, idx, PyDate_FromDate(d.year(), d.month(), d.day()));

        QTime t = ride->dateTime.time().addSecs(item->start);
        PyList_SET_ITEM(timelist, idx, PyTime_FromTime(t.hour(), t.minute(), t.second(), t.msec()*10));

        PyList_SET_ITEM(namelist, idx, PyUnicode_FromString(item->name.toUtf8().constData()));
        PyList_SET_ITEM(typelist, idx, PyUnicode_FromString(RideFileInterval::typeDescription(item->type).toUtf8().constData()));

        QString color;
        if (item->color == QColor(1,1,1,1)) {
            QColor col = GCColor::invertColor(GColor(CPLOTBACKGROUND));
            if (col == QColor(Qt::white)) col = QColor(127,127,127);
            color = col.name();
        } else color = item->color.name();
        PyList_SET_ITEM(colorlist, idx, PyUnicode_FromString(color.toUtf8().constData()));
    }

    PyDict_SetItemString_Steal(dict, "date", datelist);
    PyDict_SetItemString_Steal(dict, "time", timelist);
    PyDict_SetItemString_Steal(dict, "name", namelist);
    PyDict_SetItemString_Steal(dict, "type", typelist);
    PyDict_SetItemString_Steal(dict, "color", colorlist);

    //
    // METRICS
    //
    bool useMetricUnits = GlobalContext::context()->useMetricUnits;
    for (int i = 0; i < factory.metricCount(); i++) {
        PyObject* metriclist = PyList_New(intervals);

        QString symbol = factory.metricName(i);
        const RideMetric *metric = factory.rideMetric(symbol);
        QString name = SpecialFields::getInstance().internalName(metric->name());
        name = name.replace(" ", "_").replace("'", "_");

        for (int idx = 0; idx < intervals; idx++) {
            IntervalItem *interval = snapshot[idx].interval;
            PyList_SET_ITEM(metriclist, idx,
                PyFloat_FromDouble(interval->metrics()[i] *
                    (useMetricUnits ? 1.0f : metric->conversion()) +
                    (useMetricUnits ? 0.0f : metric->conversionSum())));
        }

        PyDict_SetItemString_Steal(dict, name.toUtf8().constData(), metriclist);
    }

    return dict;
}

QString
Bindings::intervalType(int type) const
{
    return RideFileInterval::typeDescription(static_cast<RideFileInterval::IntervalType>(type));
}

PyObject*
Bindings::activityIntervals(QString type, PyObject* activity) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    RideItem* ride = fromDateTime(activity);
    if (ride == NULL) ride = python->contexts.value(threadid()).item;
    if (ride == NULL) ride = const_cast<RideItem*>(context->currentRideItem());
    if (ride == NULL) return NULL;

    const RideMetricFactory &factory = RideMetricFactory::instance();

    // Take ONE consistent snapshot of the intervals on this ride that match
    // "type". Every list below is built from this snapshot only, so its size
    // can never change underneath us even if the interval list on this ride
    // is mutated (added/removed/recalculated) while this (background) call
    // is still running. Previously this function counted matching intervals
    // once, then independently re-walked the live ride->intervals() list
    // once for start/stop/name/type/color/selected and again once PER
    // METRIC -- any concurrent mutation between those walks could desync
    // the count from the actual number of items visited, causing
    // PyList_SET_ITEM to write out of bounds and abort() the process.
    QVector<IntervalItem*> snapshot;
    foreach(IntervalItem *item, ride->intervals())
        if (type.isEmpty() || type == RideFileInterval::typeDescription(item->type))
            snapshot.append(item);
    const int intervals = snapshot.count();

    PyObject* dict = PyDict_New();
    if (dict == NULL) return dict;

    //
    // Start, Stop, Name Type and Color
    //
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;// import datetime if necessary

    PyObject* startlist = PyList_New(intervals);
    PyObject* stoplist = PyList_New(intervals);
    PyObject* namelist = PyList_New(intervals);
    PyObject* typelist = PyList_New(intervals);
    PyObject* colorlist = PyList_New(intervals);
    PyObject* selectedlist = PyList_New(intervals);

    for (int idx = 0; idx < intervals; idx++) {
        IntervalItem *item = snapshot[idx];

        // START
        PyList_SET_ITEM(startlist, idx, PyFloat_FromDouble(item->start));

        // STOP
        PyList_SET_ITEM(stoplist, idx, PyFloat_FromDouble(item->stop));

        // NAME
        PyList_SET_ITEM(namelist, idx, PyUnicode_FromString(item->name.toUtf8().constData()));

        // TYPE
        PyList_SET_ITEM(typelist, idx, PyUnicode_FromString(RideFileInterval::typeDescription(item->type).toUtf8().constData()));

        // apply item color, remembering that 1,1,1 means use default (reverse in this case)
        QString color;
        if (item->color == QColor(1,1,1,1)) {
            // use the inverted color, not plot marker as that hideous
            QColor col =GCColor::invertColor(GColor(CPLOTBACKGROUND));
            // white is jarring on a dark background!
            if (col==QColor(Qt::white)) col=QColor(127,127,127);
            color = col.name();
        } else
            color = item->color.name();
        PyList_SET_ITEM(colorlist, idx, PyUnicode_FromString(color.toUtf8().constData()));

        // SELECTED
        PyList_SET_ITEM(selectedlist, idx, PyBool_FromLong(item->selected));
    }

    PyDict_SetItemString_Steal(dict, "start", startlist);
    PyDict_SetItemString_Steal(dict, "stop", stoplist);
    PyDict_SetItemString_Steal(dict, "name", namelist);
    PyDict_SetItemString_Steal(dict, "type", typelist);
    PyDict_SetItemString_Steal(dict, "color", colorlist);
    PyDict_SetItemString_Steal(dict, "selected", selectedlist);

    //
    // METRICS
    //
    bool useMetricUnits = GlobalContext::context()->useMetricUnits;
    for(int i=0; i<factory.metricCount();i++) {

        // set a list of metric values
        PyObject* metriclist = PyList_New(intervals);

        QString symbol = factory.metricName(i);
        const RideMetric *metric = factory.rideMetric(symbol);
        QString name = SpecialFields::getInstance().internalName(factory.rideMetric(symbol)->name());
        name = name.replace(" ","_");
        name = name.replace("'","_");

        for (int idx = 0; idx < intervals; idx++) {
            IntervalItem *item = snapshot[idx];
            PyList_SET_ITEM(metriclist, idx, PyFloat_FromDouble(item->metrics()[i] * (useMetricUnits ? 1.0f : metric->conversion()) + (useMetricUnits ? 0.0f : metric->conversionSum())));
        }

        // add to the dict
        PyDict_SetItemString_Steal(dict, name.toUtf8().constData(), metriclist);
    }

    return dict;
}

bool
Bindings::createXDataSeries(QString name, QString series, QString seriesUnit, PyObject *activity) const
{
    bool readOnly = python->contexts.value(threadid()).readOnly;
    if (readOnly) return false;

    if (series == "secs" || series == "km")
        return false; // invalid series name

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    XDataSeries *xds = nullptr;
    if (f->xdata().contains(name)) {
        xds = f->xdata()[name];
        if (xds->valuename.contains(series))
            return false; // XData series exists already
    }

    QList<RideFile *> *editedRideFiles = python->contexts.value(threadid()).editedRideFiles;
    if (editedRideFiles && !editedRideFiles->contains(f)) {
        f->command->startLUW(QString("Python_%1").arg(threadid()));
        editedRideFiles->append(f);
    }

    // create xdata if not exists
    if (xds == nullptr) {
        xds = new XDataSeries();
        xds->name = name;
        xds->valuename << series;
        xds->unitname << seriesUnit;
        f->command->addXData(xds);
    } else {
        // add series for existing xdata
        f->command->addXDataSeries(name, series, seriesUnit);
    }

    return true;
}

bool
Bindings::deleteXDataSeries(QString name, QString series, PyObject *activity) const
{
    bool readOnly = python->contexts.value(threadid()).readOnly;
    if (readOnly) return false;

    if (series == "secs" || series == "km")
        return false; // invalid series name

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    if (!f->xdata().contains(name))
        return false; // XData not present

    XDataSeries *xds = f->xdata()[name];
    if (!xds->valuename.contains(series))
        return false; // XData series not present

    QList<RideFile *> *editedRideFiles = python->contexts.value(threadid()).editedRideFiles;
    if (editedRideFiles && !editedRideFiles->contains(f)) {
        f->command->startLUW(QString("Python_%1").arg(threadid()));
        editedRideFiles->append(f);
    }

    // remove series for existing xdata
    f->command->removeXDataSeries(name, series);

    return true;
}

bool
Bindings::deleteXData(QString name, PyObject *activity) const
{
    bool readOnly = python->contexts.value(threadid()).readOnly;
    if (readOnly) return false;

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    if (!f->xdata().contains(name))
        return false; // XData not present

    QList<RideFile *> *editedRideFiles = python->contexts.value(threadid()).editedRideFiles;
    if (editedRideFiles && !editedRideFiles->contains(f)) {
        f->command->startLUW(QString("Python_%1").arg(threadid()));
        editedRideFiles->append(f);
    }

    // remove series for existing xdata
    f->command->removeXData(name);

    return true;
}

bool
Bindings::deleteActivitySample(int index, PyObject *activity) const
{
    bool readOnly = python->contexts.value(threadid()).readOnly;
    if (readOnly) return false;

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    // count the samples
    int pCount = 0;
    RideFileIterator it(f, python->contexts.value(threadid()).spec);
    while (it.hasNext()) { it.next(); pCount++; }

    if (index < 0) index += pCount;
    if (index < 0 || index >= pCount) return false;

    QList<RideFile *> *editedRideFiles = python->contexts.value(threadid()).editedRideFiles;
    if (!readOnly && editedRideFiles && !editedRideFiles->contains(f)) {
        f->command->startLUW(QString("Python_%1").arg(threadid()));
        editedRideFiles->append(f);
    }

    f->command->deletePoints(index, 1);
    return true;
}

bool
Bindings::deleteSeries(int type, PyObject *activity) const
{
    bool readOnly = python->contexts.value(threadid()).readOnly;
    if (readOnly) return false;

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    QList<RideFile *> *editedRideFiles = python->contexts.value(threadid()).editedRideFiles;
    if (!readOnly && editedRideFiles && !editedRideFiles->contains(f)) {
        f->command->startLUW(QString("Python_%1").arg(threadid()));
        editedRideFiles->append(f);
    }

    RideFile::SeriesType seriesType = static_cast<RideFile::SeriesType>(type);
    f->command->setDataPresent(seriesType, false);
    return true;
}

bool
Bindings::postProcess(QString processor, PyObject *activity) const
{
    bool readOnly = python->contexts.value(threadid()).readOnly;
    if (readOnly) return false;

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    DataProcessor* dp = DataProcessorFactory::instance().getProcessor(processor);
    if (!dp) return false;
    return dp->postProcess(f, nullptr, "PYTHON");
}

bool
Bindings::saveActivity(PyObject *activity) const
{
    ScriptContext scriptContext = python->contexts.value(threadid());
    if (scriptContext.readOnly || scriptContext.requests == nullptr) return false;

    // the activity being processed is saved by the operation that runs the script
    RideItem *item = fromDateTime(activity);
    if (item == nullptr || item == scriptContext.item) return false;

    // saved on the GUI thread once the script has finished
    if (!scriptContext.requests->save.contains(item)) scriptContext.requests->save.append(item);
    return true;
}

bool
Bindings::deleteActivity(PyObject *activity) const
{
    ScriptContext scriptContext = python->contexts.value(threadid());
    if (scriptContext.readOnly || scriptContext.requests == nullptr) return false;

    // an activity in the RideCache, deleted on the GUI thread once the script has finished
    RideItem *item = fromDateTime(activity);
    if (item) {
        if (item == scriptContext.item) return false; // being processed
        if (!scriptContext.requests->remove.contains(item)) scriptContext.requests->remove.append(item);
        return true;
    }

    // the activity being imported is not in the RideCache yet, the import rejects it
    RideFile *f = scriptContext.rideFile;
    if (f == nullptr || scriptContext.item != nullptr) return false;
    if (activity != NULL && activity != Py_None) {
        if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;
        if (!PyDateTime_Check(activity)) return false;
        QDateTime dateTime(QDate(PyDateTime_GET_YEAR(activity), PyDateTime_GET_MONTH(activity), PyDateTime_GET_DAY(activity)),
                           QTime(PyDateTime_DATE_GET_HOUR(activity), PyDateTime_DATE_GET_MINUTE(activity), PyDateTime_DATE_GET_SECOND(activity)));
        if (dateTime.toUTC() != f->startTime().toUTC()) return false;
    }
    scriptContext.requests->rejected = true;
    return true;
}

// series GoldenCheetah derives from others, not copied by default
static bool
derivedSeries(RideFile::SeriesType type)
{
    switch (type) {
    case RideFile::cadd: case RideFile::hrd: case RideFile::kphd: case RideFile::nmd: case RideFile::wattsd:
    case RideFile::interval: case RideFile::IsoPower: case RideFile::xPower: case RideFile::vam:
    case RideFile::wattsKg: case RideFile::aPower: case RideFile::wprime: case RideFile::aTISS:
    case RideFile::anTISS: case RideFile::gear: case RideFile::o2hb: case RideFile::hhb: case RideFile::wbal:
    case RideFile::tcore: case RideFile::clength: case RideFile::aPowerKg: case RideFile::index:
        return true;
    default:
        return false;
    }
}

PyObject*
Bindings::combineActivities(PyObject *source, PyObject *series, QString strategy, PyObject *offset, PyObject *activity) const
{
    // False when nothing can be combined, None is the activity being processed
    ScriptContext scriptContext = python->contexts.value(threadid());
    RideItem *targetItem = fromDateTime(activity);
    RideItem *sourceItem = fromDateTime(source);
    RideFile *target = (activity == NULL || activity == Py_None) ? selectRideFile(NULL) : (targetItem ? targetItem->ride() : nullptr);
    RideFile *from = (source == NULL || source == Py_None) ? selectRideFile(NULL) : (sourceItem ? sourceItem->ride() : nullptr);
    if (scriptContext.readOnly || target == nullptr || from == nullptr || target == from) {
        Py_INCREF(Py_False);
        return Py_False;
    }

    // the strategies of the Combine Activities wizard that align in time
    QStringList strategies;
    strategies << "clock" << "shared" << "start" << "end";
    int strategyIndex = strategies.indexOf(strategy.toLower());
    if (strategyIndex < 0 || (offset != NULL && offset != Py_None && !PyNumber_Check(offset))) {
        Py_INCREF(Py_False);
        return Py_False;
    }

    // working copies at the recording interval of the target, as the wizard uses them
    double recIntSecs = target->recIntSecs();
    RideFile *ride1 = RideMerge::workingCopy(target, recIntSecs);
    RideFile *ride2 = RideMerge::workingCopy(from, recIntSecs);
    if (ride1 == nullptr || ride2 == nullptr) {
        delete ride1;
        delete ride2;
        Py_INCREF(Py_False);
        return Py_False;
    }

    // the series to copy, default as the wizard ticks them (the source has them, the target not)
    // without the derived ones, an empty list only aligns
    QList<RideFile::SeriesType> copy;
    bool valid = true;
    bool alignOnly = series != NULL && PyList_Check(series) && PyList_Size(series) == 0;
    if (series != NULL && series != Py_None) {
        if (!PyList_Check(series)) valid = false;
        for (Py_ssize_t i = 0; valid && i < PyList_Size(series); i++) {
            long type = PyLong_AsLong(PyList_GetItem(series, i));
            if (PyErr_Occurred() || type <= RideFile::secs || type >= RideFile::none) {
                PyErr_Clear();
                valid = false;
            } else if (!copy.contains(static_cast<RideFile::SeriesType>(type))) {
                copy << static_cast<RideFile::SeriesType>(type);
            }
        }
    } else {
        for (int i = RideFile::secs + 1; i < static_cast<int>(RideFile::none); i++) {
            RideFile::SeriesType type = static_cast<RideFile::SeriesType>(i);
            if (!derivedSeries(type) && ride2->isDataPresent(type) && !ride1->isDataPresent(type)) copy << type;
        }
    }

    // the offset in samples, a given one as the wizard's adjust slider sets it
    int offset1 = 0, offset2 = 0;
    PyObject *r2 = Py_None;
    if (valid && offset != NULL && offset != Py_None) {
        int samples = qRound(PyFloat_AsDouble(offset) / recIntSecs);
        if (samples < 0) offset1 = -samples;
        else offset2 = samples;
    } else if (valid) {
        double fit = RideMerge::analyse(static_cast<RideMerge::Strategy>(strategyIndex), ride1, ride2, recIntSecs, offset1, offset2);
        if (strategyIndex == RideMerge::Shared) {
            // no shared series fits well enough, nothing is written
            if (fit <= RideMergeAlign::MINIMUM_R2_FIT) {
                delete ride1;
                delete ride2;
                Py_RETURN_NONE;
            }
            r2 = PyFloat_FromDouble(fit);
        }
    }
    delete ride1;
    if (!valid) {
        delete ride2;
        Py_INCREF(Py_False);
        return Py_False;
    }
    if (r2 == Py_None) Py_INCREF(Py_None);

    // the source second of a target second, read from the source itself when the
    // recording intervals match, else from its working copy
    double offsetSecs = (offset2 - offset1) * recIntSecs;
    RideFile *values = from->recIntSecs() == recIntSecs ? from : ride2;

    QList<RideFile *> *editedRideFiles = scriptContext.editedRideFiles;
    if (!alignOnly && editedRideFiles && !editedRideFiles->contains(target)) {
        target->command->startLUW(QString("Python_%1").arg(threadid()));
        editedRideFiles->append(target);
    }

    // fill the target samples, all else of the target stays as it is
    PyObject *names = PyList_New(0);
    double first = target->dataPoints().isEmpty() ? 0 : target->dataPoints().first()->secs;
    QVector<double> sourceSecs;
    foreach (RideFilePoint *p, values->dataPoints()) sourceSecs << p->secs;
    foreach (RideFile::SeriesType type, copy) {
        for (int i = 0; i < target->dataPoints().count(); i++) {
            int index = RideMergeAlign::sourceIndex(sourceSecs, values->recIntSecs(), target->dataPoints()[i]->secs - first - offsetSecs);
            if (index >= 0) target->command->setPointValue(i, type, values->dataPoints()[index]->value(type));
        }
        if (!target->isDataPresent(type)) target->command->setDataPresent(type, true);
        PyObject *name = PyUnicode_FromString(RideFile::seriesName(type, true).toUtf8().constData());
        PyList_Append(names, name);
        Py_DECREF(name);
    }

    // and the XData the target does not have, inside the target
    PyObject *xnames = PyList_New(0);
    double last = target->dataPoints().isEmpty() ? 0 : target->dataPoints().last()->secs;
    double sourceFirst = from->dataPoints().isEmpty() ? 0 : from->dataPoints().first()->secs;
    foreach (XDataSeries *xdata, from->xdata()) {
        if (alignOnly || target->xdata().contains(xdata->name)) continue;

        XDataSeries *xd = new XDataSeries(*xdata);
        foreach (XDataPoint *point, xd->datapoints)
            point->secs = qBound(first, first + point->secs - sourceFirst + offsetSecs, last);
        target->command->addXData(xd);

        PyObject *name = PyUnicode_FromString(xdata->name.toUtf8().constData());
        PyList_Append(xnames, name);
        Py_DECREF(name);
    }
    delete ride2;

    PyObject *result = PyDict_New();
    PyDict_SetItemString_Steal(result, "offset", PyFloat_FromDouble(offsetSecs));
    PyDict_SetItemString_Steal(result, "r2", r2);
    PyDict_SetItemString_Steal(result, "series", names);
    PyDict_SetItemString_Steal(result, "xdata", xnames);
    return result;
}

bool
Bindings::setTag(QString name, QString value, PyObject *activity) const
{
    bool readOnly = python->contexts.value(threadid()).readOnly;
    if (readOnly) return false;

    Context *context = python->contexts.value(threadid()).context;
    if (context == nullptr) return false;

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    name = name.replace("_"," ");
    if (SpecialFields::getInstance().isMetric(name)) {

        QString symbol = SpecialFields::getInstance().metricSymbol(name);
        // lets set the override
        QMap<QString,QString> override;
        override  = f->metricOverrides.value(symbol);

        // clear and reset override value for this metric
        override.insert("value", QString("%1").arg(value.toDouble()));

        // update overrides for this metric in the main QMap
        f->metricOverrides.insert(symbol, override);

    } else {

        f->setTag(name, value);
    }

    // Notify changes if activity is already in rideCache
    RideItem* m = fromDateTime(activity);
    if (m == nullptr) m = python->contexts.value(threadid()).item;
    if (m == nullptr) m = context->rideItem();
    if (m && m->dateTime == f->startTime()) {
        // rideFile is now dirty!
        m->setDirty(true);
        // get refresh done, coz overrides state has changed
        m->notifyRideMetadataChanged();
    }

    return true;
}

bool
Bindings::delTag(QString name, PyObject *activity) const
{
    bool readOnly = python->contexts.value(threadid()).readOnly;
    if (readOnly) return false;

    Context *context = python->contexts.value(threadid()).context;
    if (context == nullptr) return false;

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    RideItem* m = fromDateTime(activity);
    if (m == nullptr) m = python->contexts.value(threadid()).item;
    if (m == nullptr) m = context->rideItem();

    name = name.replace("_"," ");
    if (SpecialFields::getInstance().isMetric(name)) {

        if (f->metricOverrides.remove(SpecialFields::getInstance().metricSymbol(name))) {

            // Notify changes if activity is already in rideCache
            if (m && m->dateTime == f->startTime()) {
                // rideFile is now dirty!
                m->setDirty(true);
                // get refresh done, coz overrides state has changed
                m->notifyRideMetadataChanged();
	    }
            return true;
        }
        return false;

    } else {

        if (f->removeTag(name)) {

            // Notify changes if activity is already in rideCache
            if (m && m->dateTime == f->startTime()) {
                // rideFile is now dirty!
                m->setDirty(true);
                // get refresh done, coz overrides state has changed
                m->notifyRideMetadataChanged();
	    }
            return true;
        }
        return false;
    }
}

bool
Bindings::hasTag(QString name, PyObject *activity) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == nullptr) return false;

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return false;

    name = name.replace("_"," ");
    if (SpecialFields::getInstance().isMetric(name)) {
        return f->metricOverrides.contains(SpecialFields::getInstance().metricSymbol(name));
    } else {
        return f->tags().contains(name);
    }
}

QString
Bindings::getTag(QString name, PyObject *activity) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == nullptr) return QString();

    RideFile *f = selectRideFile(activity);
    if (f == nullptr) return QString();

    name = name.replace("_"," ");
    if (SpecialFields::getInstance().isMetric(name)) {
        return f->metricOverrides[SpecialFields::getInstance().metricSymbol(name)]["value"];
    } else {
        return f->getTag(name, "");
    }
}

PythonDataSeries*
Bindings::metrics(QString metric, bool all, QString filter) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL || context->athlete == NULL || context->athlete->rideCache == NULL) return NULL;

    // how many rides to return if we're limiting to the
    // currently selected date range ?
    DateRange range = context->currentDateRange();

    // apply any global filters
    Specification specification;
    FilterSet fs;
    fs.addFilter(context->isfiltered, context->filters);
    fs.addFilter(context->ishomefiltered, context->homeFilters);
    if (python->perspective) fs.addFilter(python->perspective->isFiltered(), python->perspective->filterlist(DateRange(QDate(1,1,1970),QDate(31,12,3000))));

    // did call contain a filter?
    if (filter != "") {

        DataFilter dataFilter(python->chart, context);
        QStringList files;
        dataFilter.parseFilter(context, filter, &files);
        fs.addFilter(true, files);
    }

    specification.setFilterSet(fs);

    // we need to count rides that are in range...
    int rides = 0;
    foreach(RideItem *ride, context->athlete->rideCache->rides()) {
        if (!specification.pass(ride)) continue;
        if (all || range.pass(ride->dateTime.date())) rides++;
    }

    const RideMetricFactory &factory = RideMetricFactory::instance();
    bool useMetricUnits = GlobalContext::context()->useMetricUnits;
    for(int i=0; i<factory.metricCount();i++) {

        QString symbol = factory.metricName(i);
        const RideMetric *m = factory.rideMetric(symbol);
        QString name = SpecialFields::getInstance().internalName(factory.rideMetric(symbol)->name());
        name = name.replace(" ","_");
        name = name.replace("'","_");

        if (name == metric) {

            // found, set an array of metric values
            PythonDataSeries* pds = new PythonDataSeries(name, rides);

            int idx = 0;
            foreach(RideItem *item, context->athlete->rideCache->rides()) {
                if (!specification.pass(item)) continue;
                if (all || range.pass(item->dateTime.date())) {
                    pds->data[idx++] = item->metrics()[i] * (useMetricUnits ? 1.0f : m->conversion()) + (useMetricUnits ? 0.0f : m->conversionSum());
                }
            }

            // Done, return the series
            return pds;
        }
    }

    // Not found, nothing to return
    return NULL;
}

PyObject*
Bindings::activityMeanmax(bool compare) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // want a list of compares
    if (compare) {

        // only return compares if its actually active
        if (context->isCompareIntervals) {

            // Take ONE consistent snapshot of the checked compare intervals.
            // The list is built from this snapshot only, so its size can
            // never change underneath us even if the user toggles a
            // checkbox in the Compare pane while this (background) call is
            // still running -- previously this counted checked items once,
            // then independently re-walked context->compareIntervals and
            // re-evaluated isChecked() again to fill the list, which could
            // desync the count from the actual number of items visited and
            // cause PyList_SET_ITEM to write out of bounds.
            QList<CompareInterval> checked;
            foreach(CompareInterval p, context->compareIntervals) if (p.isChecked()) checked << p;
            PyObject* list = PyList_New(checked.count());

            // create a dict for each and add to list as tuple (meanmax, color)
            for (int idx = 0; idx < checked.count(); idx++) {
                const CompareInterval &p = checked[idx];

                // create a tuple (meanmax, color)
                PyObject* am = activityMeanmax(p.rideItem);
                PyObject* tuple = Py_BuildValue("(Os)", am, p.color.name().toUtf8().constData());
                Py_DECREF(am);
                PyList_SET_ITEM(list, idx, tuple);
            }

            return list;
        } else { // compare isn't active...

            // otherwise return the current meanmax in a compare list
            if (context->currentRideItem()==NULL) return NULL;
            PyObject* list = PyList_New(1);

            PyObject* am = activityMeanmax(context->currentRideItem());
            PyObject* tuple = Py_BuildValue("(Os)", am, "#FF00FF");
            Py_DECREF(am);
            PyList_SET_ITEM(list, 0, tuple);

            return list;
        }
    } else {

        // not compare, so just return a dict
        RideItem *item = python->contexts.value(threadid()).item;
        if (item == NULL) item = const_cast<RideItem*>(context->currentRideItem());
        return activityMeanmax(item);
    }
}

PyObject*
Bindings::seasonMeanmax(bool all, QString filter, bool compare) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // want a list of compares
    if (compare && context) {

        // only return compares if its actually active
        if (context->isCompareDateRanges) {

            // Take ONE consistent snapshot of the checked compare date
            // ranges. The list is built from this snapshot only, so its
            // size can never change underneath us even if the user toggles
            // a checkbox in the Compare pane while this (background) call
            // is still running -- previously this counted checked items
            // once, then independently re-walked context->compareDateRanges
            // and re-evaluated isChecked() again to fill the list, which
            // could desync the count from the actual number of items
            // visited and cause PyList_SET_ITEM to write out of bounds.
            QList<CompareDateRange> checked;
            foreach(CompareDateRange p, context->compareDateRanges) if (p.isChecked()) checked << p;

            // cool we can return a list of meanaxes to compare
            PyObject* list = PyList_New(checked.count());

            // create a dict for each and add to list
            for (int idx = 0; idx < checked.count(); idx++) {
                const CompareDateRange &p = checked[idx];

                // create a tuple (meanmax, color)
                PyObject* sm = seasonMeanmax(all, DateRange(p.start, p.end), filter);
                PyObject* tuple = Py_BuildValue("(Os)", sm, p.color.name().toUtf8().constData());
                Py_DECREF(sm);
                // add to back and move on
                PyList_SET_ITEM(list, idx, tuple);
            }

            return list;

        } else { // compare isn't active...

            // otherwise return the current season meanmax in a compare list
            PyObject* list = PyList_New(1);

            // create a tuple (meanmax, color)
            DateRange range = context->currentDateRange();
            PyObject* sm = seasonMeanmax(all, range, filter);
            PyObject* tuple = Py_BuildValue("(Os)", sm, "#FF00FF");
            Py_DECREF(sm);
            // add to back and move on
            PyList_SET_ITEM(list, 0, tuple);

            return list;
        }

    } else {

        // just a datafram of meanmax
        DateRange range = context->currentDateRange();

        return seasonMeanmax(all, range, filter);
    }
}

PyObject*
Bindings::seasonMeanmax(bool all, DateRange range, QString filter) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // construct the date range and then get a ridefilecache
    if (all) range = DateRange(QDate(1900,01,01), QDate(2100,01,01));

    // did call contain any filters?
    QStringList filelist;
    bool filt=false;

    if (python->perspective) {
        filelist = python->perspective->filterlist(DateRange(QDate(1,1,1970),QDate(31,12,3000)));
        filt = python->perspective->isFiltered();
    }

    // if not empty write a filter
    if (filter != "") {

        DataFilter dataFilter(python->chart, context);
        dataFilter.parseFilter(context, filter, &filelist);
        filt=true;
    }

    // RideFileCache for a date range with our filters (if any)
    RideFileCache cache(context, range.from, range.to, filt, filelist, true, NULL);

    return rideFileCacheMeanmax(&cache);
}

PyObject*
Bindings::activityMeanmax(const RideItem* item) const
{
    return rideFileCacheMeanmax(const_cast<RideItem*>(item)->fileCache());
}

PyObject*
Bindings::rideFileCacheMeanmax(RideFileCache* cache) const
{
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;// import datetime if necessary

    if (cache == NULL) return NULL;

    // we return a dict
    PyObject* ans = PyDict_New();

    //
    // Now we need to add lists to the ans dict...
    //
    foreach(RideFile::SeriesType series, cache->meanMaxList()) {

        QVector <double> values = cache->meanMaxArray(series);

        // don't add empty ones but we always add power
        if (series != RideFile::watts && values.count()==0) continue;


        // set a list
        PyObject* list = PyList_New(values.count());

        // will have different sizes e.g. when a daterange
        // since longest ride with e.g. power may be different
        // to longest ride with heartrate
        for(int j=0; j<values.count(); j++) PyList_SET_ITEM(list, j, PyFloat_FromDouble(values[j]));

        // add to the dict
        PyDict_SetItemString_Steal(ans, RideFile::seriesName(series, true).toUtf8().constData(), list);

        // if is power add the dates
        if(series == RideFile::watts) {

            // dates
            QVector<QDate> dates = cache->meanMaxDates(series);
            PyObject* datelist = PyList_New(dates.count());
            // will have different sizes e.g. when a daterange
            // since longest ride with e.g. power may be different
            // to longest ride with heartrate
            for(int j=0; j<dates.count(); j++) {

                // make sure its a valid date
                if (j==0) dates[j] = QDate::currentDate();
                PyList_SET_ITEM(datelist, j, PyDate_FromDate(dates[j].year(), dates[j].month(), dates[j].day()));
            }

            // add to the dict
            PyDict_SetItemString_Steal(ans, "power_date", datelist);
        }
    }

    // return a valid result
    return ans;
}

PyObject*
Bindings::seasonPmc(bool all, QString metric, QString type) const
{
    Context *context = python->contexts.value(threadid()).context;

    // return a dict with PMC data for all or the current season
    // XXX uses the default half-life
    if (context) {

        // import datetime if necessary
        if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;

        // get the currently selected date range
        DateRange range(context->currentDateRange());

        // convert the name to a symbol, if not found just leave as it is
        const RideMetricFactory &factory = RideMetricFactory::instance();
        for (int i=0; i<factory.metricCount(); i++) {
            QString symbol = factory.metricName(i);
            QString name = SpecialFields::getInstance().internalName(factory.rideMetric(symbol)->name());
            name.replace(" ","_");

            if (name == metric) {
                metric = symbol;
                break;
            }
        }

        // create the data
        PMCData pmcData(context, Specification(), metric);

        // how many entries ?
        unsigned int size = all ? pmcData.days() : range.from.daysTo(range.to) + 1;
        // returning a dict with
        // date, stress, lts, sts, sb, rr
        PyObject* ans = PyDict_New();

        // DATE - 1 a day from start
        PyObject* datelist = PyList_New(size);
        QDate start = all ? pmcData.start() : range.from;
        for(unsigned int k=0; k<size; k++) {
            QDate d = start.addDays(k);
            PyList_SET_ITEM(datelist, k, PyDate_FromDate(d.year(), d.month(), d.day()));
        }

        // add to the dict
        PyDict_SetItemString_Steal(ans, "date", datelist);

        // PMC DATA

        PyObject* stress = PyList_New(size);
        PyObject* lts = PyList_New(size);
        PyObject* sts = PyList_New(size);
        PyObject* sb = PyList_New(size);
        PyObject* rr = PyList_New(size);

        if (all) {

            // just copy
            for(unsigned int k=0; k<size; k++) {

                if (type == "Planned") {
                    PyList_SET_ITEM(stress, k, PyFloat_FromDouble(pmcData.plannedStress()[k]));
                    PyList_SET_ITEM(lts, k, PyFloat_FromDouble(pmcData.plannedLts()[k]));
                    PyList_SET_ITEM(sts, k, PyFloat_FromDouble(pmcData.plannedSts()[k]));
                    PyList_SET_ITEM(sb, k, PyFloat_FromDouble(pmcData.plannedSb()[k]));
                    PyList_SET_ITEM(rr, k, PyFloat_FromDouble(pmcData.plannedRr()[k]));
                } else if (type == "Expected") {
                    PyList_SET_ITEM(stress, k, PyFloat_FromDouble(pmcData.expectedStress()[k]));
                    PyList_SET_ITEM(lts, k, PyFloat_FromDouble(pmcData.expectedLts()[k]));
                    PyList_SET_ITEM(sts, k, PyFloat_FromDouble(pmcData.expectedSts()[k]));
                    PyList_SET_ITEM(sb, k, PyFloat_FromDouble(pmcData.expectedSb()[k]));
                    PyList_SET_ITEM(rr, k, PyFloat_FromDouble(pmcData.expectedRr()[k]));
                } else {
                    PyList_SET_ITEM(stress, k, PyFloat_FromDouble(pmcData.stress()[k]));
                    PyList_SET_ITEM(lts, k, PyFloat_FromDouble(pmcData.lts()[k]));
                    PyList_SET_ITEM(sts, k, PyFloat_FromDouble(pmcData.sts()[k]));
                    PyList_SET_ITEM(sb, k, PyFloat_FromDouble(pmcData.sb()[k]));
                    PyList_SET_ITEM(rr, k, PyFloat_FromDouble(pmcData.rr()[k]));
                }
            }

        } else {

            unsigned int index=0;
            for(int k=0; k < pmcData.days(); k++) {

                // day today
                if (start.addDays(k) >= range.from && start.addDays(k) <= range.to) {

                    if (type == "Planned") {
                        PyList_SET_ITEM(stress, index, PyFloat_FromDouble(pmcData.plannedStress()[k]));
                        PyList_SET_ITEM(lts, index, PyFloat_FromDouble(pmcData.plannedLts()[k]));
                        PyList_SET_ITEM(sts, index, PyFloat_FromDouble(pmcData.plannedSts()[k]));
                        PyList_SET_ITEM(sb, index, PyFloat_FromDouble(pmcData.plannedSb()[k]));
                        PyList_SET_ITEM(rr, index, PyFloat_FromDouble(pmcData.plannedRr()[k]));
                    } else if (type == "Expected") {
                        PyList_SET_ITEM(stress, index, PyFloat_FromDouble(pmcData.expectedStress()[k]));
                        PyList_SET_ITEM(lts, index, PyFloat_FromDouble(pmcData.expectedLts()[k]));
                        PyList_SET_ITEM(sts, index, PyFloat_FromDouble(pmcData.expectedSts()[k]));
                        PyList_SET_ITEM(sb, index, PyFloat_FromDouble(pmcData.expectedSb()[k]));
                        PyList_SET_ITEM(rr, index, PyFloat_FromDouble(pmcData.expectedRr()[k]));
                    } else {
                        PyList_SET_ITEM(stress, index, PyFloat_FromDouble(pmcData.stress()[k]));
                        PyList_SET_ITEM(lts, index, PyFloat_FromDouble(pmcData.lts()[k]));
                        PyList_SET_ITEM(sts, index, PyFloat_FromDouble(pmcData.sts()[k]));
                        PyList_SET_ITEM(sb, index, PyFloat_FromDouble(pmcData.sb()[k]));
                        PyList_SET_ITEM(rr, index, PyFloat_FromDouble(pmcData.rr()[k]));
                    }
                    index++;
                }
            }
        }

        // add to the dict
        PyDict_SetItemString_Steal(ans, "stress", stress);
        PyDict_SetItemString_Steal(ans, "lts", lts);
        PyDict_SetItemString_Steal(ans, "sts", sts);
        PyDict_SetItemString_Steal(ans, "sb", sb);
        PyDict_SetItemString_Steal(ans, "rr", rr);

        // return it
        return ans;
    }

    // nothing to return
    return NULL;
}

PyObject*
Bindings::seasonMeasures(bool all, QString group) const
{
    Context *context = python->contexts.value(threadid()).context;

    // return a dict with Measures data for all or the current season
    if (context && context->athlete && context->athlete->measures) {

        // import datetime if necessary
        if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;

        // get the currently selected date range
        DateRange range(context->currentDateRange());

        // convert the group symbol to an index, default to Body=0
        int groupIdx = context->athlete->measures->getGroupSymbols().indexOf(group);
        if (groupIdx < 0) groupIdx = 0;

        // Update range for all
        if (all) {
            range.from = context->athlete->measures->getStartDate(groupIdx);
            range.to = context->athlete->measures->getEndDate(groupIdx);
        }

        // how many entries ?
        unsigned int size = range.from.daysTo(range.to) + 1;

        // returning a dict with
        // date, field1, field2, ...
        PyObject* ans = PyDict_New();

        // DATE - 1 a day from start
        PyObject* datelist = PyList_New(size);
        QDate start = range.from;
        for(unsigned int k=0; k<size; k++) {
            QDate d = start.addDays(k);
            PyList_SET_ITEM(datelist, k, PyDate_FromDate(d.year(), d.month(), d.day()));
        }

        // add to the dict
        PyDict_SetItemString_Steal(ans, "date", datelist);

        // MEASURES DATA
        QStringList fieldSymbols = context->athlete->measures->getFieldSymbols(groupIdx);
        QVector<PyObject*> fields(fieldSymbols.count());
        for (int i=0; i<fieldSymbols.count(); i++)
            fields[i] = PyList_New(size);

        unsigned int index = 0;
        for(unsigned int k=0; k < size; k++) {

            // day today
            if (start.addDays(k) >= range.from && start.addDays(k) <= range.to) {

                for (int fieldIdx=0; fieldIdx<fields.count(); fieldIdx++)
                    PyList_SET_ITEM(fields[fieldIdx], index, PyFloat_FromDouble(context->athlete->measures->getFieldValue(groupIdx, start.addDays(k), fieldIdx)));

                index++;
            }
        }

        // add to the dict
        for (int fieldIdx=0; fieldIdx<fields.count(); fieldIdx++)
            PyDict_SetItemString_Steal(ans, fieldSymbols[fieldIdx].toUtf8().constData(), fields[fieldIdx]);

        // return it
        return ans;
    }

    // nothing to return
    return NULL;
}

PyObject*
Bindings::season(bool all, bool compare) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // import datetime if necessary
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;

    // dict for season: color, name, start, end
    // XXX TODO type needs adding, but we need to unpick the
    //          phase/season object model first, will do later
    PyObject* ans = PyDict_New();

    // worklist of date ranges to return
    // XXX TODO use a Season worklist one the phase/season
    //          object model is fixed
    QList<DateRange> worklist;

    if (compare) {
        // return a list, even if just one
        if (context->isCompareDateRanges) {
            foreach(CompareDateRange p, context->compareDateRanges)
                worklist << DateRange(p.start, p.end, p.name, p.color);
        } else {
            // if compare not active just return current selection
            worklist << context->currentDateRange();
        }

    } else if (all) {
        // list all seasons
        foreach(Season season, context->athlete->seasons->seasons) {
            worklist << DateRange(season.getStart(), season.getEnd(), season.getName(), QColor(127,127,127));
        }

    } else {

        // just the currently selected season please
        worklist << context->currentDateRange();
    }

    PyObject* start = PyList_New(worklist.count());
    PyObject* end = PyList_New(worklist.count());
    PyObject* name = PyList_New(worklist.count());
    PyObject* color = PyList_New(worklist.count());

    int index=0;

    foreach(DateRange p, worklist){

        PyList_SET_ITEM(start, index, PyDate_FromDate(p.from.year(), p.from.month(), p.from.day()));
        PyList_SET_ITEM(end, index, PyDate_FromDate(p.to.year(), p.to.month(), p.to.day()));
        PyList_SET_ITEM(name, index, PyUnicode_FromString(p.name.toUtf8().constData()));
        PyList_SET_ITEM(color, index, PyUnicode_FromString(p.color.name().toUtf8().constData()));
        index++;
    }

    // list into a data.frame
    PyDict_SetItemString_Steal(ans, "start", start);
    PyDict_SetItemString_Steal(ans, "end", end);
    PyDict_SetItemString_Steal(ans, "name", name);
    PyDict_SetItemString_Steal(ans, "color", color);

    // return it
    return ans;
}

PyObject*
Bindings::seasonPeaks(QString series, int duration, bool all, QString filter, bool compare) const
{
    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // lets get a Map of names to series
    QMap<QString, RideFile::SeriesType> snames;
    foreach(RideFile::SeriesType s, RideFileCache::meanMaxList()) {
        snames.insert(RideFile::seriesName(s, true), s);
    }

    // extract as QStrings
    QList<RideFile::SeriesType> seriesList;
    RideFile::SeriesType stype;
    if ((stype=snames.value(series, RideFile::none)) == RideFile::none)
        return NULL;
    else
        seriesList << stype;

    // extract as integers
    QList<int>durations;
    if (duration <= 0)
        return NULL;
    else
        durations << duration;

    // want a list of compares not a dataframe
    if (compare) {

        // only return compares if its actually active
        if (context->isCompareDateRanges) {

            // Take ONE consistent snapshot of the checked compare date
            // ranges. The list is built from this snapshot only, so its
            // size can never change underneath us even if the user toggles
            // a checkbox in the Compare pane while this (background) call
            // is still running -- previously this counted checked items
            // once, then independently re-walked context->compareDateRanges
            // and re-evaluated isChecked() again to fill the list, which
            // could desync the count from the actual number of items
            // visited and cause PyList_SET_ITEM to write out of bounds.
            QList<CompareDateRange> checked;
            foreach(CompareDateRange p, context->compareDateRanges) if (p.isChecked()) checked << p;

            // cool we can return a list of intervals to compare
            PyObject* list = PyList_New(checked.count());

            // create a dict for each and add to list
            for (int idx = 0; idx < checked.count(); idx++) {
                const CompareDateRange &p = checked[idx];

                // create a tuple (peaks, color)
                PyObject* sp = seasonPeaks(all, DateRange(p.start, p.end), filter, seriesList, durations);
                PyObject* tuple = Py_BuildValue("(Os)", sp, p.color.name().toUtf8().constData());
                Py_DECREF(sp);
                // add to back and move on
                PyList_SET_ITEM(list, idx, tuple);
            }

            return list;

        } else { // compare isn't active...

            // otherwise return the current season meanmax in a compare list
            PyObject* list = PyList_New(1);

            // create a tuple (peaks, color)
            DateRange range = context->currentDateRange();
            PyObject* sp = seasonPeaks(all, range, filter, seriesList, durations);
            PyObject* tuple = Py_BuildValue("(Os)", sp, "#FF00FF");
            Py_DECREF(sp);
            // add to back and move on
            PyList_SET_ITEM(list, 0, tuple);

            return list;
        }

    } else if (context->athlete && context->athlete->rideCache) {

        // just a dict of peaks
        DateRange range = context->currentDateRange();

        return seasonPeaks(all, range, filter, seriesList, durations);

    }

    // fail
    return NULL;
}

PyObject*
Bindings::seasonPeaks(bool all, DateRange range, QString filter, QList<RideFile::SeriesType> series, QList<int> durations) const
{
    if (PyDateTimeAPI == NULL) PyDateTime_IMPORT;// import datetime if necessary

    Context *context = python->contexts.value(threadid()).context;
    if (context == NULL) return NULL;

    // we return a dict
    PyObject* ans = PyDict_New();
    if (ans == NULL) return NULL;

    // how many rides ?
    Specification specification;
    FilterSet fs;
    fs.addFilter(context->isfiltered, context->filters);
    fs.addFilter(context->ishomefiltered, context->homeFilters);
    if (python->perspective) fs.addFilter(python->perspective->isFiltered(), python->perspective->filterlist(DateRange(QDate(1,1,1970),QDate(31,12,3000))));
    specification.setFilterSet(fs);

    // did call contain any filters?
    if (filter != "") {

        DataFilter dataFilter(python->chart, context);
        QStringList files;
        dataFilter.parseFilter(context, filter, &files);
        fs.addFilter(true, files);
    }
    specification.setFilterSet(fs);

    if (context->athlete == NULL || context->athlete->rideCache == NULL) return ans;

    // Take ONE consistent snapshot of the rides that match the filter/date-range
    // criteria. Every list below is built from this snapshot only, so its size
    // can never change underneath us even if rideCache is mutated by the GUI
    // thread while this (background) call is still running. Previously this
    // function counted matching rides once, then independently re-walked the
    // live rideCache once for the datetime list and again once PER SERIES x
    // DURATION combination -- any concurrent mutation between those walks
    // could desync the count from the actual number of items visited,
    // causing PyList_SET_ITEM to write out of bounds and abort() the process.
    QVector<RideItem*> snapshot;
    foreach(RideItem *item, context->athlete->rideCache->rides()) {

        // apply filters
        if (!specification.pass(item)) continue;

        // do we want this one ?
        if (all || range.pass(item->dateTime.date())) snapshot.append(item);
    }
    const int size = snapshot.count();

    // dates first
    PyObject* datetimelist = PyList_New(size);

    for (int i = 0; i < size; i++) {
        RideItem *item = snapshot[i];
        QDate d = item->dateTime.date();
        QTime t = item->dateTime.time();
        PyList_SET_ITEM(datetimelist, i, PyDateTime_FromDateAndTime(d.year(), d.month(), d.day(), t.hour(), t.minute(), t.second(), t.msec()*10));
    }

    // add to the dict
    PyDict_SetItemString_Steal(ans, "datetime", datetimelist);

    foreach(RideFile::SeriesType pseries, series) {

        foreach(int pduration, durations) {

            // set a list
            PyObject* list = PyList_New(size);

            // give it a name
            QString name = QString("peak_%1_%2").arg(RideFile::seriesName(pseries, true)).arg(pduration);

            // fill with values
            // get the value for the series and duration requested, although this is called
            for (int index = 0; index < size; index++) {
                RideItem *item = snapshot[index];

                // for each series/duration independently its pretty quick since it lseeks to
                // the actual value, so /should't/ be too expensive.........
                PyList_SET_ITEM(list, index, PyFloat_FromDouble(RideFileCache::best(item->context, item->fileName, pseries, pduration)));
            }

            // add to the dict
            PyDict_SetItemString_Steal(ans, name.toUtf8().constData(), list);
        }
    }

    return ans;
}


int
Bindings::PyDict_SetItemString_Steal
(PyObject *p, const char *key, PyObject *val) const
{
    int ret = PyDict_SetItemString(p, key, val);
    Py_DECREF(val);
    return ret;
}
