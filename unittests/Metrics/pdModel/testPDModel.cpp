// SPDX-License-Identifier: GPL-2.0-or-later
#include <cmath>
#include <QTest>

#include "cases.h"

// for each of cases(), its summary, then CP, W', PMax, what can be held for 1 second, 1 minute and 1 hour, and the points it used
static const struct { const char *summary; QList<double> values; } expected[] = {
    { "RMSE 308 CV 86.8% [envelope] 1200 points", { 264.256457852, 16277.4825966, 0, 8402.99754394, 531.100434618, 268.776725166, 282, 321.978027344, 698, 287.5753479 } }, // cp2 0, long
    { "RMSE 304 CV 85.8% [envelope] 1200 points", { 264.541810422, 16076.5249805, 0, 8302.80409104, 528.09140004, 269.006271677, 215, 339.316345215, 698, 287.5753479 } }, // cp2 0, again
    { "RMSE 8 CV 51.3% [envelope] 1200 points", { 13.4124146785, 402.372440354, 0, 214.598629609, 20.0086841868, 13.5241537621, 1165, 13.7577987474 } }, // cp2 0, speed
    { "RMSE 289 CV 74.0% [envelope] 900 points", { 292.91375009, 13699.2263756, 0, 7142.52675927, 517.491231465, 296.718034004, 174, 371.644936156, 732, 311.630482132 } }, // cp2 0, short
    { "", { 0, 0, 0, 0, 0, 0 } }, // cp2 0, nothing
    { "RMSE 19 CV 5.9% [envelope] 1200 points", { 272.530733889, 11322.7817264, 931.728759766, 895.462460897, 419.243358118, 275.66101559, 174, 355.251525879, 604, 290.789733887 } }, // cp3 0, long
    { "RMSE 19 CV 6.1% [envelope] 1200 points", { 272.860967845, 11112.7591621, 931.728759766, 894.85137737, 417.433268051, 275.933450427, 188, 348.607635498, 604, 290.789733887 } }, // cp3 0, again
    { "RMSE 0 CV 2.8% [envelope] 1200 points", { 13.4214170272, 402.642510816, 25.6288803477, 25.2696609249, 17.7516836464, 13.5322467439, 1165, 13.7577987474 } }, // cp3 0, speed
    { "RMSE 19 CV 5.6% [envelope] 900 points", { 298.609171768, 9705.11866467, 976.642264806, 932.365834259, 429.205913141, 301.294361722, 174, 371.644936156, 732, 311.630482132 } }, // cp3 0, short
    { "", { 0, 0, 0, 0, 0, 0 } }, // cp3 0, nothing
    { "RMSE 4 CV 1.7% [envelope] 14400 points", { 260.205074665, 21535.9879046, 860.185373162, 860.185373162, 496.029237961, 263.413430741, 1, 931.728759766, 85, 428.213775635, 134, 376.251342773, 1714, 272.665100098, 14320, 235.942260742 } }, // ext 0, long
    { "RMSE 5 CV 1.8% [envelope] 14400 points", { 259.918968587, 20249.1153464, 859.028226647, 859.028226647, 500.325884972, 262.813020169, 1, 931.728759766, 85, 428.213775635, 188, 348.607635498, 1071, 278.823272705, 14320, 235.942260742 } }, // ext 0, again
    { "RMSE 0 CV 1.2% [envelope] 7200 points", { 13.478013125, 406.460507528, 23.8882991891, 23.8882991891, 16.9707147745, 13.3965502475, 85, 15.7101530758, 124, 15.0272140783, 1792, 13.6953323869, 7080, 12.6896584146 } }, // ext 0, speed
    { "", { 0, 0, 0, 0, 0, 0 } }, // ext 0, short
    { "", { 0, 0, 0, 0, 0, 0 } }, // ext 0, nothing
    { "RMSE nan CV nan% [envelope] 14400 points", { 245.43019691, 11322.7817264, 931.728759766, 894.780080131, 452.272016218, 245.43019691, 174, 355.251525879, 604, 290.789733887 } }, // Velo 0, long
    { "RMSE 17 CV 7.6% [envelope] 14400 points", { 245.973036301, 12220.3457277, 931.728759766, 956.070153395, 467.256953308, 245.973036301, 188, 348.607635498, 604, 290.789733887 } }, // Velo 0, again
    { "RMSE 1 CV inf% [envelope] 7200 points", { 11.9419808426, 399.240172178, 25.6288803477, 25.255464635, 18.8297163646, 11.9419808426, 2403, 13.4720049403 } }, // Velo 0, speed
    { "", { NAN, 0, 0, NAN, NAN, NAN } }, // Velo 0, short
    { "", { 0, 0, 0, NAN, NAN, NAN } }, // Velo 0, nothing
    { "RMSE 12 CV 4.3% [envelope] 14400 points", { 272.530733889, 11322.7817264, 912.90694812, 894.798248039, 452.825411631, 275.675077606, 174, 355.251525879, 604, 290.789733887 } }, // WS 0, long
    { "RMSE 12 CV 4.3% [envelope] 14400 points", { 272.860967845, 11112.7591621, 912.577208988, 894.164280023, 450.141792676, 275.946988162, 188, 348.607635498, 604, 290.789733887 } }, // WS 0, again
    { "RMSE 0 CV 2.9% [envelope] 7200 points", { 13.3080057393, 399.240172178, 25.440704986, 25.256351796, 18.8567393328, 13.4188749901, 2403, 13.4720049403 } }, // WS 0, speed
    { "", { 0, 0, NAN, NAN, NAN, NAN } }, // WS 0, short
    { "", { 0, 0, NAN, NAN, NAN, NAN } }, // WS 0, nothing
    { "RMSE 1 CV 0.4% [LM] 1081 points", { 264.853616466, 15265.0425784, 0, 7897.37470663, 515.100215898, 269.09272854 } }, // cp2 1, long
    { "RMSE 0 CV 0.2% [LM] 1081 points", { 13.6029917584, 185.99262426, 0, 106.599301464, 16.6520511699, 13.654642029 } }, // cp2 1, speed
    { "RMSE 1 CV 0.3% [LM] 781 points", { 293.682923424, 13027.452275, 0, 6807.40889109, 507.247714636, 297.300655242 } }, // cp2 1, short
    { "RMSE 4 CV 1.0% [LM] 4 points", { 269.264913064, 18346.6416261, 0, 9442.58548688, 570.029529628, 274.359787162 } }, // cp2 1, tests
    { "RMSE 2 CV 0.6% R<sup>2</sup>=0.995 [LR] 1080 points", { 263.341420454, 16099.1456089, 0, 8312.91401499, 527.261840047, 267.812163473 } }, // cp2 2, long
    { "RMSE 0 CV 0.2% R<sup>2</sup>=0.993 [LR] 1080 points", { 13.5843680018, 196.255896485, 0, 111.712313686, 16.8016777775, 13.6388683896 } }, // cp2 2, speed
    { "RMSE 1 CV 0.4% R<sup>2</sup>=0.996 [LR] 780 points", { 292.451740831, 13573.8147468, 0, 7079.35893724, 514.973293867, 296.221197856 } }, // cp2 2, short
    { "RMSE 2 CV 0.8% R<sup>2</sup>=0.991 [LR] 3 points", { 260.806451613, 22264.516129, 0, 11393.0642258, 625.79851899, 266.989321962 } }, // cp2 2, tests
    { "RMSE 3 CV 0.8% [LM] 1200 points", { 262.020049261, 17900.1964061, 949.505765787, 924.078354717, 470.07189684, 266.956622018 } }, // cp3 1, long
    { "RMSE 0 CV 0.4% [LM] 1200 points", { 13.5849771761, 203.797879723, 26.1706819086, 25.4386486918, 16.2597425418, 13.6413342042 } }, // cp3 1, speed
    { "RMSE 3 CV 0.9% [LM] 900 points", { 291.284992789, 14932.4608613, 1001.39026622, 969.154537114, 475.571480958, 295.408810315 } }, // cp3 1, short
    { "RMSE 1 CV 0.4% [LM] 4 points", { 258.196569551, 26125.2553828, 870.880637276, 856.841343535, 512.727808805, 265.368634488 } }, // cp3 1, tests
    { "RMSE 2 CV 0.6% R<sup>2</sup>=0.995 [LR] 1080 points", { 263.341420454, 16099.1456089, 16362.4870294, 8312.91401499, 527.261840047, 267.812163473 } }, // cp3 2, long
    { "RMSE 0 CV 0.2% R<sup>2</sup>=0.993 [LR] 1080 points", { 13.5843680018, 196.255896485, 209.840264487, 111.712313686, 16.8016777775, 13.6388683896 } }, // cp3 2, speed
    { "RMSE 1 CV 0.4% R<sup>2</sup>=0.996 [LR] 780 points", { 292.451740831, 13573.8147468, 13866.2664876, 7079.35893724, 514.973293867, 296.221197856 } }, // cp3 2, short
    { "RMSE 2 CV 0.8% R<sup>2</sup>=0.991 [LR] 3 points", { 260.806451613, 22264.516129, 22525.3225806, 11393.0642258, 625.79851899, 266.989321962 } }, // cp3 2, tests
};

class TestPDModel: public QObject
{
    Q_OBJECT

private slots:

    void fits()
    {
        QCOMPARE(cases().count(), int(std::size(expected)));
        for (int i=0; i<cases().count(); i++) {
            const Case &c = cases()[i];
            const std::unique_ptr<PDModel> m = fitted(c);
            const QString what = QString("%1, fit %2, %3").arg(m->code()).arg(c.fit).arg(c.data);
            QVERIFY2(m->fitsummary == expected[i].summary, qPrintable(what + ": " + m->fitsummary));
            const QList<double> got = values(*m), &want = expected[i].values;
            QVERIFY2(got.count() == want.count(), qPrintable(what));
            for (int k=0; k<got.count(); k++) {
                const bool same = std::isfinite(want[k]) ? std::abs(got[k] - want[k]) <= 1e-6 * std::max(1.0, std::abs(want[k])) : !std::isfinite(got[k]);
                QVERIFY2(same, qPrintable(QString("%1: value %2 is %3 and not %4").arg(what).arg(k).arg(got[k], 0, 'g', 12).arg(want[k], 0, 'g', 12)));
            }
        }
    }

    // what is saved of a fit gives the same curve in another model, as estimate() does it
    void parameters()
    {
        for (int model=0; model<5; model++) {
            const auto from = fitted({ model, PDModel::Envelope, "long" }), to = fitted({ model, PDModel::Envelope, "nothing" });
            QList<double> saved;
            from->saveParameters(saved);
            to->loadParameters(saved);
            for (double t : { 1/60.0, 1.0, 5.0, 60.0 }) QCOMPARE(to->y(t), from->y(t));
        }
    }

    // one point for each second of 5 hours
    void points()
    {
        const auto m = fitted({ 0, PDModel::Envelope, "long" });
        QCOMPARE(m->size(), 18000);
        QCOMPARE(m->x(0), 1/60.0);
        QCOMPARE(m->x(17999), 300.0);
        m->setMinutes(false);
        QCOMPARE(m->x(0), 1.0);
        QCOMPARE(m->x(17999), 18000.0);
        QVERIFY(std::abs(m->y(299) - (m->CP() + m->WPrime()/300)) < 1e-9); // time starts from 1 second
    }
};

QTEST_MAIN(TestPDModel)
#include "testPDModel.moc"
