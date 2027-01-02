// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef _GC_ChartKinds_h
#define _GC_ChartKinds_h 1

#include "GenericChart.h"

#include <QAbstractButton>

// What makes a chart of one kind: its programs and how they are drawn. Its title, dates and so on are not part of it
struct ChartMade
{
    int type = GC_CHART_LINE;
    QString parameters;
    QHash<QString, QVariant> values;
    QList<GenericSeriesInfo> series;
    QList<GenericAxisInfo> axes;        // only those that are not as they would be for the series
    bool intervals = false;             // drawn again when others are selected
};

// The kinds of chart a User Chart can start as. Each is a User Chart in Resources/charts, exported from the program, with a "KIND"
// that says the rest. See "The settings of a chart" in 4.5 of doc/agents/CHARTING.md
struct ChartKind
{
    enum Picture { Bars, Steps, Dots, Fit, Ring, Code, Quadrants, Spread, Shares, Durations };

    QString id;                         // saved with the chart, so never change one
    QString name, about;
    Picture picture = Bars;
    bool rangemode = false;

    static void initialize(); // reads those we ship, once the translator is installed
    static QList<ChartKind> all(bool rangemode);
    static ChartKind find(const QString &id, bool rangemode); // one without an id is a formula of your own
    static ChartKind read(const QString &source);

    ChartMade make() const;

    // The metrics and data series chosen by the user, which are not those it has to begin with
    QStringList chosen(const ChartMade &now) const;

    // Use what of these fits, and say what that is
    QStringList use(ChartMade &made, const QStringList &from) const;

    // has any formula been written, or changed?
    bool written(const ChartMade &now) const;

    // a curve, and what it is of
    static GenericSeriesInfo curve(bool rangemode, const QString &of, const QString &period, const QStringList &taken);
    static QString program(bool rangemode); // to start a formula from

    private:
        int order = 0;
        ChartMade made;

        // Where data that the user chose goes: these parameters, in order, or curves that are grouped by this one, or a choice
        // that is of one of some data series
        QStringList data;
        QString curves, choice;
        QStringList of;
};

// One of them, with its picture
class ChartKindButton : public QAbstractButton
{
    Q_OBJECT

    public:
        ChartKindButton(const ChartKind &kind, QWidget *parent);
        QSize sizeHint() const override;
        const ChartKind kind;

    protected:
        void paintEvent(QPaintEvent *) override;
        void enterEvent(QEnterEvent *) override { update(); }
        void leaveEvent(QEvent *) override { update(); }
};

class ChartKindPicker : public QWidget
{
    Q_OBJECT

    public:
        ChartKindPicker(bool rangemode, QWidget *parent = NULL);
        void setCurrent(const QString &id); // marked as what it is now
        bool hasHeightForWidth() const override { return true; }
        int heightForWidth(int width) const override;
        QSize sizeHint() const override;
        QSize minimumSizeHint() const override { return QSize(buttons[0]->sizeHint().width(), heightForWidth(width())); }

    signals:
        void chosen(QString id);

    protected:
        void resizeEvent(QResizeEvent *) override;

    private:
        QList<ChartKindButton*> buttons;
        int columns(int width) const;
        int high(int width) const; // each of them
};

#endif
