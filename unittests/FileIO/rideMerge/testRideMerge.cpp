#include "FileIO/RideMergeAlign.h"

#include <QTest>


// integer values 0..199 from a fixed linear congruential generator, so
// that no shift of the series fits by accident
static QVector<double>
noise(int n, quint32 seed = 1)
{
    QVector<double> values;
    quint32 x = seed;
    for (int i = 0; i < n; i++) {
        x = x * 1103515245u + 12345u;
        values << double((x >> 16) % 200);
    }
    return values;
}


class TestRideMerge: public QObject
{
    Q_OBJECT

private slots:
    void findsPositiveShift() {
        QVector<double> base = noise(90);
        int offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(base, base.mid(7, 60), offset), 1.0);
        QCOMPARE(offset, 7);
    }

    void findsNegativeShift() {
        QVector<double> base = noise(90);
        QVector<double> fit = noise(5, 7) + base.mid(0, 60);
        int offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(base, fit, offset), 1.0);
        QCOMPARE(offset, -5);
    }

    void searchRangeIsOneThirdOfBase() {
        // a base of 90 samples is shifted from -30 to 29
        QVector<double> base = noise(90);
        int offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(base, base.mid(29, 60), offset), 1.0);
        QCOMPARE(offset, 29);

        QVERIFY(RideMergeAlign::fitSeries(base, base.mid(30, 60), offset) < 1.0);
        QVERIFY(offset != 30);

        QCOMPARE(RideMergeAlign::fitSeries(base, noise(30, 7) + base, offset), 1.0);
        QCOMPARE(offset, -30);
    }

    void firstSampleOfBaseIsIgnored() {
        QVector<double> fit = noise(60);
        QVector<double> base = noise(90);
        base[0] = 1e6;
        int offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(base, fit, offset), 1.0);
        QCOMPARE(offset, 0);
    }

    void equalFitsKeepLowestShift() {
        // a period of 10 fits at -26, -16, -6, 4, 14 and 24
        QVector<double> base;
        for (int i = 0; i < 90; i++) base << double(i % 10);
        int offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(base, base.mid(4, 40), offset), 1.0);
        QCOMPARE(offset, -26);
    }

    void noPositiveFitGivesZero() {
        int offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(noise(90), QVector<double>(60, 1e6), offset), 0.0);
        QCOMPARE(offset, 0);

        offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(QVector<double>(), QVector<double>(), offset), 0.0);
        QCOMPARE(offset, 0);

        offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(noise(2), noise(2), offset), 0.0);
        QCOMPARE(offset, 0);
    }

    void constantSeriesFitsAtLargestShift_characterization() {
        // Characterization of a flaw: the mean leaves out the samples before
        // the second one of base but counts them, so a constant series fits
        // perfectly at the first shift that is searched. Change this case
        // together with a fix.
        int offset = 99;
        QCOMPARE(RideMergeAlign::fitSeries(QVector<double>(100, 30.0), QVector<double>(80, 30.0), offset), 1.0);
        QCOMPARE(offset, -33);
    }

    void sharedFirstOfEqualSeriesWins() {
        QVector<double> base1 = noise(90), base2 = noise(90, 3);
        QList<QVector<double> > base, fit;
        base << base1 << base2;
        fit << base1.mid(7, 60) << noise(5, 7) + base2.mid(0, 60);
        int offset = 99;
        QCOMPARE(RideMergeAlign::fitShared(base, fit, offset), 1.0);
        QCOMPARE(offset, 7);
    }

    void sharedHigherSeriesWins() {
        QVector<double> base1 = noise(90), base2 = noise(90, 3);
        QVector<double> fit1 = base1.mid(7, 60);
        for (int i = 0; i < fit1.size(); i += 4) fit1[i] += 20;
        QList<QVector<double> > base, fit;
        base << base1 << base2;
        fit << fit1 << noise(5, 7) + base2.mid(0, 60);

        int offset = 99;
        double first = RideMergeAlign::fitSeries(base1, fit1, offset);
        QVERIFY(first > 0.0 && first < 1.0);
        QCOMPARE(offset, 7);

        QCOMPARE(RideMergeAlign::fitShared(base, fit, offset), 1.0);
        QCOMPARE(offset, -5);
    }

    void sharedOffsets_data() {
        QTest::addColumn<double>("bestFit");
        QTest::addColumn<int>("offsetFit");
        QTest::addColumn<bool>("ride2IsBase");
        QTest::addColumn<int>("offset1");
        QTest::addColumn<int>("offset2");

        QTest::newRow("fit at minimum") << 0.75 << 12 << false << 0 << 0;
        QTest::newRow("fit above minimum") << 0.7500001 << 12 << false << 0 << 12;
        QTest::newRow("ride1 base, negative") << 0.9 << -12 << false << 12 << 0;
        QTest::newRow("ride2 base, positive") << 0.9 << 12 << true << 12 << 0;
        QTest::newRow("ride2 base, negative") << 0.9 << -12 << true << 0 << 12;
    }

    void sharedOffsets() {
        QFETCH(double, bestFit);
        QFETCH(int, offsetFit);
        QFETCH(bool, ride2IsBase);
        QFETCH(int, offset1);
        QFETCH(int, offset2);

        int o1 = 99, o2 = 99;
        RideMergeAlign::sharedOffsets(bestFit, offsetFit, ride2IsBase, o1, o2);
        QCOMPARE(o1, offset1);
        QCOMPARE(o2, offset2);
    }

    void clockOffsets_data() {
        QTest::addColumn<double>("diffMSecs");
        QTest::addColumn<double>("recIntSecs");
        QTest::addColumn<int>("count1");
        QTest::addColumn<int>("offset1");
        QTest::addColumn<int>("offset2");

        QTest::newRow("ride1 later") << 60000.0 << 1.0 << 1000 << 60 << 0;
        QTest::newRow("ride2 later, part sample") << -90500.0 << 1.0 << 1000 << 0 << 90;
        QTest::newRow("half second interval") << -60000.0 << 0.5 << 1000 << 0 << 120;
        QTest::newRow("longer than ride1") << 60000.0 << 1.0 << 59 << 0 << 0;
        QTest::newRow("as long as ride1") << 60000.0 << 1.0 << 60 << 60 << 0;
    }

    void clockOffsets() {
        QFETCH(double, diffMSecs);
        QFETCH(double, recIntSecs);
        QFETCH(int, count1);
        QFETCH(int, offset1);
        QFETCH(int, offset2);

        int o1 = 99, o2 = 99;
        RideMergeAlign::clockOffsets(diffMSecs, recIntSecs, count1, 1000, o1, o2);
        QCOMPARE(o1, offset1);
        QCOMPARE(o2, offset2);
    }

    void endOffsets() {
        int o1 = 99, o2 = 99;
        RideMergeAlign::endOffsets(100, 80, o1, o2);
        QCOMPARE(o1, 0);
        QCOMPARE(o2, 20);

        RideMergeAlign::endOffsets(80, 100, o1, o2);
        QCOMPARE(o1, 20);
        QCOMPARE(o2, 0);

        RideMergeAlign::endOffsets(80, 80, o1, o2);
        QCOMPARE(o1, 0);
        QCOMPARE(o2, 0);
    }

    void sourceIndexWithGap_data() {
        QTest::addColumn<double>("at");
        QTest::addColumn<int>("index");

        // samples at 10, 11, 12, 20 and 21 seconds, recorded every second
        QTest::newRow("first") << 0.0 << 0;
        QTest::newRow("before gap") << 2.0 << 2;
        QTest::newRow("in gap") << 5.0 << -1;
        QTest::newRow("after gap") << 10.0 << 3;
        QTest::newRow("last") << 11.0 << 4;
        QTest::newRow("after last") << 12.0 << -1;
        QTest::newRow("before first") << -1.0 << -1;
        QTest::newRow("half interval") << 0.5 << 0;
        QTest::newRow("over half interval") << 0.51 << 1;
    }

    void sourceIndexWithGap() {
        QFETCH(double, at);
        QFETCH(int, index);

        QVector<double> secs;
        secs << 10 << 11 << 12 << 20 << 21;
        QCOMPARE(RideMergeAlign::sourceIndex(secs, 1.0, at), index);
    }

    void sourceIndexEmpty() {
        QCOMPARE(RideMergeAlign::sourceIndex(QVector<double>(), 1.0, 0.0), -1);
    }
};


QTEST_MAIN(TestRideMerge)
#include "testRideMerge.moc"
