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
