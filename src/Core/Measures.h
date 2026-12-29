/*
 * SPDX-FileCopyrightText: 2017 Ale Martinez (amtriathlon@gmail.com)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef _Gc_Measures_h
#define _Gc_Measures_h

#include "GoldenCheetah.h"

#include <QDate>
#include <QReadWriteLock>
#include <QDir>
#include <QString>
#include <QStringList>

#define MAX_MEASURES 16
class Measure {
    Q_DECLARE_TR_FUNCTIONS(Measure)
public:

    enum measuresource { Manual, Withings, CSV, Tredict, Garmin };
    typedef enum measuresource MeasureSource;

    enum bodymeasuretype { WeightKg = 0, FatKg = 1, MuscleKg = 2, BonesKg = 3, LeanKg = 4, FatPercent = 5 };

    Measure() : when(QDateTime()), comment(""),
                source(Manual), originalSource("") {
        for (int i = 0; i<MAX_MEASURES; i++) values[i] = 0.0;
    }
    Measure(const Measure &other) {
        *this = other;
    }
    Measure& operator=(const Measure &other) {
        this->when = other.when;
        this->comment = other.comment;
        this->source = other.source;
        this->originalSource = other.originalSource;
        for (int i = 0; i<MAX_MEASURES; i++) this->values[i] = other.values[i];
        return *this;
    }
    ~Measure() {}

    QDateTime when;              // when was this reading taken
    QString comment;             // user commentary regarding this measurement

    MeasureSource source;
    QString originalSource;      // if delivered from the cloud service

    double values[MAX_MEASURES]; // field values for standard measures

    // used by std::sort
    bool operator< (Measure right) const { return (when < right.when); }

    // calculate a CRC for the Measure data - used to see if
    // data is changed in Configuration pages
    quint16 getFingerprint() const;

    // getdescription text for source
    QString getSourceDescription() const;
};

class MeasuresField {

public:
    MeasuresField() : symbol(""), name(""), metricUnits(""), imperialUnits(""), unitsFactor(1.0), headers(QStringList()) {}

    QString symbol, name, metricUnits, imperialUnits;
    double unitsFactor;
    QStringList headers;
};

class MeasuresGroup {

public:
    // Default constructor intended to access metadata,
    // directory and withData must be provided to access data.
    MeasuresGroup(QString symbol, QString name, QStringList symbols, QStringList names, QStringList metricUnits, QStringList imperialUnits, QList<double> unitsFactors, QList<QStringList> headers,  QDir dir=QDir(), bool withData=false);
    MeasuresGroup(QDir dir=QDir(), bool withData=false) : dir(dir), withData(withData) {}
    ~MeasuresGroup() {}
    void write();
    QList<Measure>& measures() { return measures_; }
    void setMeasures(QList<Measure>&x);
    void getMeasure(QDate date, Measure&) const;
    QList<QDate> getReadingDates(QDate from, QDate to) const; // the days that have one, as getMeasure() carries a weight forward

    // Common access to Measures
    QString getSymbol() const { return symbol; }
    QString getName() const { return name; }
    MeasuresField getField(int field);
    QStringList getFieldSymbols() const { return symbols; }
    QStringList getFieldNames() const { return names; }
    QStringList getFieldMetricUnits() const { return metricUnits; }
    QStringList getFieldImperialUnits() const { return imperialUnits; }
    QStringList getFieldHeaders(int field) const { return headers.value(field); }
    QList<double> getFieldUnitsFactors() const { return unitsFactors; }

    QString getFieldUnits(int field, bool useMetricUnits=true) const { return useMetricUnits ? metricUnits.value(field) : imperialUnits.value(field); }
    double getFieldValue(QDate date, int field=0, bool useMetricUnits=true) const;
    QDate getStartDate() const;
    QDate getEndDate() const;

    // Setters for config
    void setSymbol(QString s) { symbol = s; }
    void setName(QString n) { name = n; }
    void addField(MeasuresField &fieldSettings);
    void setField(int field, MeasuresField &fieldSettings);
    void removeField(int field);

    QDate getLastFullSync() const;
    void setLastFullSync(const QDate &when);

protected:
    const QDir dir;
    const bool withData;

private:
    QString symbol, name;
    QStringList symbols, names, metricUnits, imperialUnits;
    QList<double> unitsFactors;
    QList<QStringList> headers;
    QList<Measure> measures_;
    QDate lastFullSync;
    mutable QReadWriteLock lock; // of measures_, which metrics read in threads of their own

    const Measure *lastBy(QDate date) const; // while it is locked
    bool serialize(QString, QList<Measure> &);
    bool unserialize(QFile &, QList<Measure> &);
};

class Measures {
    Q_DECLARE_TR_FUNCTIONS(Measures)
public:
    // Default constructor intended to access metadata,
    // directory and withData must be provided to access data.
    Measures(QDir dir=QDir(), bool withData=false);
    ~Measures();
    void saveConfig();

    QDir getDir() const;
    bool getWithData() const;

    QStringList getGroupSymbols() const;
    QStringList getGroupNames() const;
    QList<MeasuresGroup*> getGroups() { return groups; };
    MeasuresGroup* getGroup(const QString &symbol);
    MeasuresGroup const * getGroup(const QString &symbol) const;
    MeasuresGroup* getGroup(int group);
    void removeGroup(int group);
    bool addGroup(MeasuresGroup* measuresGroup);
    void moveGroup(int from, int to);

    const static QString BodySymbol;
    const static QString HrvSymbol;
    const static QStringList SystemSymbols;
    static bool isSystemSymbol(const QString &symbol);

    // Convenience methods to simplify client code
    QStringList getFieldSymbols(const QString &symbol) const;
    QStringList getFieldSymbols(int group) const;
    QStringList getFieldNames(const QString &symbol) const;
    QStringList getFieldNames(int group) const;
    QDate getStartDate(int group) const;
    QDate getEndDate(int group) const;
    QString getFieldUnits(int group, int field, bool useMetricUnits=true) const;
    double getFieldValue(int group, QDate date, int field, bool useMetricUnits=true) const;

private:
    QDir dir;
    bool withData;
    QList<MeasuresGroup*> groups;
};

#endif
