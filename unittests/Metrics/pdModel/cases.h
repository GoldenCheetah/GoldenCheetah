// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_pdmodel_cases_h
#define GC_pdmodel_cases_h

// The bests that the models are fitted to, and each fit. The values expected were worked out by the models as they were
// when they still drew themselves with qwt

#include "PDModel.h"
#include <memory>

struct Case { int model, fit; const char *data; };

// what someone with this CP, W' and k could hold for each second, with some of it a little short. It never goes up
inline QVector<double> bests(int seconds, double cp, double w, double k)
{
    unsigned seed = 1;
    QVector<double> all;
    double last = 1e9;
    for (int t=1; t<=seconds; t++) {
        seed = seed*1103515245u + 12345u;
        const double shortOf = 1 - 0.03 * (((seed >> 16) & 0x7fff) / 32767.0), tired = t > 1800 ? 1 - 0.05*std::log(t/1800.0) : 1;
        last = std::min(last, (cp + w/(t+k)) * shortOf * tired);
        all << last;
    }
    return all;
}

inline std::unique_ptr<PDModel> fitted(const Case &c)
{
    std::unique_ptr<PDModel> m;
    switch (c.model) {
    case 0: m.reset(new CP2Model(NULL)); break;
    case 1: m.reset(new CP3Model(NULL)); break;
    case 2: m.reset(new ExtendedModel(NULL)); break;
    case 3: m.reset(new MultiModel(NULL)); break;
    default: m.reset(new WSModel(NULL)); break;
    }
    m->setFit(PDModel::fittype(c.fit));
    m->setMinutes(true);
    const QString data = c.data;
    if (data == "tests") m->setPtData({ 420, 350, 310, 285, 270 }, { 2, 4, 8, 15, 40 });
    else if (data == "speed") m->setData(bests(7200, 14, 200, 15));
    else if (data == "short") m->setData(bests(900, 300, 15000, 20));
    else if (data == "nothing") m->setData(QVector<double>());
    else {
        // as the chart does it, and then with other intervals, which carries on from the first fit
        m->setIntervals(20, 90, 120, 300, 600, 3000, 4000, 30000);
        QVector<float> floats;
        for (double v : bests(14400, 270, 18000, 25)) floats << float(v);
        m->setData(floats);
        if (data == "again") m->setIntervals(20, 90, 180, 240, 600, 1200, 4000, 30000);
    }
    return m;
}

inline QList<double> values(PDModel &m)
{
    QList<double> all { m.CP(), m.WPrime(), m.PMax(), m.y(1/60.0), m.y(1), m.y(60) };
    for (const QPointF &p : m.cherries()) all << p.x() << p.y();
    return all;
}

inline const QList<Case> &cases()
{
    static const QList<Case> all = [] {
        QList<Case> c;
        for (int model=0; model<5; model++)
            for (const char *data : { "long", "again", "speed", "short", "nothing" }) c << Case { model, PDModel::Envelope, data };
        for (int model=0; model<2; model++)
            for (int fit : { int(PDModel::LeastSquares), int(PDModel::LinearRegression) })
                for (const char *data : { "long", "speed", "short", "tests" }) c << Case { model, fit, data };
        return c;
    }();
    return all;
}
#endif
