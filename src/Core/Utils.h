/*
 * Copyright (c) Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_Utils_h
#define _GC_Utils_h

// Common shared utility functions
#include <QVector>
#include <QDate>
#include <math.h>
#include <functional>

class QWidget;

#ifdef WIN32
#define PATHSEP ";"
#else
#define PATHSEP ":"
#endif
class QString;
class QColor;

#define GC_SMOOTH_FORWARD 0
#define GC_SMOOTH_BACKWARD 1
#define GC_SMOOTH_CENTERED 2

namespace Utils
{
    QString xmlprotect(const QString &string);
    QString unprotect(const QString &buffer);
    QString quoteEscape(const QString &string); // escape quotes (" -> \", \" -> \", \\" -> \\\", ...)
    QString unescape(const QString &string); // simple string unescaping, used in datafilters
    QString jsonprotect(const QString &buffer);
    QString jsonunprotect(const QString &buffer);
    QString jsonprotect2(const QString &buffer); // internal use- encodes / and " as :sl: :qu:
    QString jsonescape(const QString &json);
    QString jsontext(const QString &string); // in quotes, as JSON has it
    QString jsonunprotect2(const QString &buffer); // internal use- encodes / and " as :sl: :qu:
    QString csvprotect(const QString &buffer, QChar sep);

    // rows of values as CSV, the first with their names, and to save that where the user says
    QString csv(const QList<QStringList> &rows);
    void saveCSV(QWidget *parent, const QString &title, const QString &basename, const QList<QStringList> &rows);
    QStringList searchPath(QString path, QString binary, bool isexec=true);
    QString removeDP(QString);
    QVector<int> rank(QVector<double>&, bool ascending=false);
    QVector<int> argsort(QVector<double>&, bool ascending=false);
    QVector<int> argsort(QVector<QString>&v, bool ascending=false);
    QVector<int> arguniq(QVector<double> &v);
    QVector<int> arguniq(QVector<QString> &v);
    QVector<double> smooth_sma(QVector<double>&, int pos, int window, int sample=1);
    QVector<double> sample(QVector<double>&, int sample); // plain sampling nth sample
    QVector<double> smooth_ewma(QVector<double>&, double alpha);

    // heatmaps
    double heat(double min, double max, double value); // return value normalised between 0-1 for min/max
    QColor heatcolor(double value);                    // return color hear for value between 0 and 1

    // a name that is not taken, as "Lap (2)". The first number and how it looks can be another
    QString nameApart(const QString &name, const std::function<bool(const QString &)> &taken, const QString &like = "%1 (%2)", int first = 2);

    // media
    bool isImage(QString);

    // delete a file, but only when it is directly in the temporary folder and its name matches the wildcard
    bool removeTempFile(const QString &path, const QString &wildcard);

    // used std::sort, std::lower_bound et al
    struct comparedouble { bool operator()(const double p1, const double p2) { return p1 < p2; } };
    struct compareqstring { bool operator()(const QString p1, const QString p2) { return p1 < p2; } };

    bool doubledescend(const double &s1, const double &s2);
    bool doubleascend(const double &s1, const double &s2);

    bool qstringdescend(const QString &s1, const QString &s2);
    bool qstringascend(const QString &s1, const QString &s2);

    double myisinf(double x);
    double myisnan(double x);
};

#endif
