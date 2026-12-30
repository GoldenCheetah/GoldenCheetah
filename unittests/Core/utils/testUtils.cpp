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

    void csvTest() {
        QCOMPARE(Utils::csvprotect("abc", ','), QString("abc"));
        QCOMPARE(Utils::csvprotect("a,b", ','), QString("\"a,b\""));
        QCOMPARE(Utils::csvprotect("a,b", ';'), QString("a,b"));
        QCOMPARE(Utils::csvprotect("say \"hi\"", ','), QString("\"say \"\"hi\"\"\""));
        QCOMPARE(Utils::csvprotect("two\nlines", ','), QString("\"two\nlines\""));
        QCOMPARE(Utils::csv({ { "Date", "Distance, km" }, { "2026-12-28", "" } }), QString("Date,\"Distance, km\"\n2026-12-28,\n"));
    }

    void nameApartTest() {
        QStringList names { "Lap", "Lap (2)", "100%1" };
        const auto taken = [&](const QString &name) { return names.contains(name); };
        QCOMPARE(Utils::nameApart("Climb", taken), QString("Climb"));
        QCOMPARE(Utils::nameApart("Lap", taken), QString("Lap (3)"));
        QCOMPARE(Utils::nameApart("Lap", taken, "%1_%2", 1), QString("Lap_1"));
        QCOMPARE(Utils::nameApart("100%1", taken), QString("100%1 (2)"));
    }
};


QTEST_MAIN(TestUtils)
#include "testUtils.moc"
