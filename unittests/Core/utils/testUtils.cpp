#include "Core/Utils.h"

#include <QTest>
#include <QTemporaryDir>


class TestUtils: public QObject
{
    Q_OBJECT

private slots:
    void quoteEscapeTest() {
        QCOMPARE(Utils::quoteEscape("abc"), QString("abc"));
        QCOMPARE(Utils::quoteEscape("a\bc"), QString("a\bc"));
        QCOMPARE(Utils::quoteEscape("a\\bc"), QString("a\\bc"));
        QCOMPARE(Utils::quoteEscape("a\"bc"), QString("a\\\"bc"));
        QCOMPARE(Utils::quoteEscape("a\\\"bc"), QString("a\\\"bc"));
        QCOMPARE(Utils::quoteEscape("a\\\\\"bc"), QString("a\\\\\\\"bc"));
    }

    void removeTempFileTest() {
        auto make = [](const QString &path) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly);
        };

        // names that nothing else has
        QTemporaryDir folder(QDir::tempPath() + "/GC_testXXXXXX");
        QVERIFY(folder.isValid());
        const QString unique = QFileInfo(folder.path()).fileName();
        const QString page = QDir::tempPath() + "/" + unique + ".html";
        const QString other = QDir::tempPath() + "/user_" + unique + ".html";
        const QString deeper = folder.filePath("GC_page.html");
        QVERIFY(make(page) && make(other) && make(deeper));

        // another name, a folder in the temporary one, nothing, and a folder
        QVERIFY(!Utils::removeTempFile(other, "GC_*.html"));
        QVERIFY(!Utils::removeTempFile(deeper, "GC_*.html"));
        QVERIFY(!Utils::removeTempFile("", "GC_*.html"));
        QVERIFY(!Utils::removeTempFile(folder.path(), "GC_*"));
        QVERIFY(QFile::exists(other) && QFile::exists(deeper) && QFile::exists(folder.path()));

        // by the name of the folder that has links resolved, as Python may give it
        QVERIFY(Utils::removeTempFile(QFileInfo(page).canonicalFilePath(), "GC_*.html"));
        QVERIFY(!QFile::exists(page));
        QVERIFY(!Utils::removeTempFile(page, "GC_*.html")); // gone already

        QVERIFY(make(page));
        QVERIFY(Utils::removeTempFile(page, "GC_*.html"));
        QVERIFY(!QFile::exists(page));

        QVERIFY(QFile::remove(other));
    }

    void groupByDateTest_data() {
        // the numbers of GenericAxisInfo::AxisGroupBy and RideMetric::MetricType,
        // as their headers need the whole application
        const int week=2, month=3, year=4;
        const int total=0, average=1, peak=2, low=3, runningTotal=4, meanSquareRoot=5, stdDev=6;

        QTest::addColumn<int>("groupby");
        QTest::addColumn<int>("aggregateby");
        QTest::addColumn<bool>("fillgaps");
        QTest::addColumn<QStringList>("dates");
        QTest::addColumn<QVector<double>>("values");
        QTest::addColumn<QStringList>("newdates");
        QTest::addColumn<QVector<double>>("newvalues");

        const QStringList dates{"2026-01-05", "2026-01-20", "2026-02-03", "2026-02-28"};
        const QStringList months{"2026-01-01", "2026-02-01"};
        const QVector<double> values{100, 300, 200, 400};

        QTest::newRow("total") << month << total << false << dates << values << months << QVector<double>{400, 600};
        QTest::newRow("average") << month << average << false << dates << values << months << QVector<double>{200, 300};
        QTest::newRow("peak") << month << peak << false << dates << values << months << QVector<double>{300, 400};
        QTest::newRow("low") << month << low << false << dates << values << months << QVector<double>{100, 200};
        QTest::newRow("running total") << month << runningTotal << false << dates << values << months << QVector<double>{400, 1000};
        QTest::newRow("mean square root") << month << meanSquareRoot << false << dates << values << months << QVector<double>{sqrt(50000), sqrt(100000)};
        QTest::newRow("standard deviation") << month << stdDev << false << dates << values << months << QVector<double>{100, 100};

        QTest::newRow("negative values, peak") << month << peak << false << dates << QVector<double>{-100, -300, -200, -400} << months << QVector<double>{-100, -200};
        QTest::newRow("negative values, low") << month << low << false << dates << QVector<double>{-100, -300, -200, -400} << months << QVector<double>{-300, -400};
        QTest::newRow("a zero counts in mean square root") << year << meanSquareRoot << false << dates << QVector<double>{0, 0, 0, 100} << QStringList{"2026-01-01"} << QVector<double>{50};

        QTest::newRow("not in date order") << month << low << false
            << QStringList{"2026-02-28", "2026-01-20", "2026-02-03", "2026-01-05"} << QVector<double>{400, 300, 200, 100}
            << months << QVector<double>{100, 200};

        const QStringList gap{"2025-11-30", "2026-02-01"};
        const QStringList filled{"2025-11-01", "2025-12-01", "2026-01-01", "2026-02-01"};
        QTest::newRow("gap, total") << month << total << true << gap << QVector<double>{5, 7} << filled << QVector<double>{5, 0, 0, 7};
        QTest::newRow("gap, running total") << month << runningTotal << true << gap << QVector<double>{5, 7} << filled << QVector<double>{5, 5, 5, 12};

        // weeks start on a Monday
        QTest::newRow("week") << week << total << false << QStringList{"2026-01-05", "2026-01-11", "2026-01-12"} << QVector<double>{1, 2, 4}
            << QStringList{"2026-01-05", "2026-01-12"} << QVector<double>{3, 4};
        QTest::newRow("nothing") << month << low << true << QStringList() << QVector<double>() << QStringList() << QVector<double>();
    }

    void groupByDateTest() {
        QFETCH(int, groupby);
        QFETCH(int, aggregateby);
        QFETCH(bool, fillgaps);
        QFETCH(QStringList, dates);
        QFETCH(QVector<double>, values);
        QFETCH(QStringList, newdates);
        QFETCH(QVector<double>, newvalues);

        const QDate epoch(1900, 1, 1);
        QVector<double> days;
        for (const QString &date : dates) days << epoch.daysTo(QDate::fromString(date, Qt::ISODate));

        Utils::groupByDate(groupby, aggregateby, days, values, fillgaps);

        QStringList result;
        for (double day : days) result << epoch.addDays(day).toString(Qt::ISODate);
        QCOMPARE(result, newdates);
        QCOMPARE(values.count(), newvalues.count());
        for (int i=0; i<values.count(); i++) QVERIFY2(qAbs(values[i] - newvalues[i]) < 1e-9, qPrintable(QString("%1: %2").arg(newdates[i]).arg(values[i])));
    }

    void csvTest() {
        QCOMPARE(Utils::csvprotect("abc", ','), QString("abc"));
        QCOMPARE(Utils::csvprotect("a,b", ','), QString("\"a,b\""));
        QCOMPARE(Utils::csvprotect("a,b", ';'), QString("a,b"));
        QCOMPARE(Utils::csvprotect("say \"hi\"", ','), QString("\"say \"\"hi\"\"\""));
        QCOMPARE(Utils::csvprotect("two\nlines", ','), QString("\"two\nlines\""));
        QCOMPARE(Utils::csv({ { "Date", "Distance, km" }, { "2026-12-28", "" } }), QString("Date,\"Distance, km\"\n2026-12-28,\n"));
    }
};


QTEST_MAIN(TestUtils)
#include "testUtils.moc"
