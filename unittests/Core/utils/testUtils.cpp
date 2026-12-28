#include "Core/Utils.h"

#include <QTest>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>


class TestUtils: public QObject
{
    Q_OBJECT

private:
    static bool touch(const QString &path) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly);
    }

private slots:
    void quoteEscapeTest() {
        QCOMPARE(Utils::quoteEscape("abc"), QString("abc"));
        QCOMPARE(Utils::quoteEscape("a\bc"), QString("a\bc"));
        QCOMPARE(Utils::quoteEscape("a\\bc"), QString("a\\bc"));
        QCOMPARE(Utils::quoteEscape("a\"bc"), QString("a\\\"bc"));
        QCOMPARE(Utils::quoteEscape("a\\\"bc"), QString("a\\\"bc"));
        QCOMPARE(Utils::quoteEscape("a\\\\\"bc"), QString("a\\\\\\\"bc"));
    }

    void activityBackupNameForJson() {
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00.json"), QString("2026_12_24_10_00_00.json.bak"));
    }

    void activityBackupNameOtherExtensions() {
        // cloud services list activities with their own suffix, compressed ones with two
        const QString expected("2026_12_24_10_00_00.json.bak");
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00.fit"), expected);
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00.tcx"), expected);
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00.json.zip"), expected);
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00.fit.gz"), expected);
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00.pwx.gz"), expected);
    }

    void activityBackupNameRejectsOtherNames() {
        QCOMPARE(Utils::activityBackupName(""), QString());
        QCOMPARE(Utils::activityBackupName("ride.fit"), QString());
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00"), QString());
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00."), QString());
        QCOMPARE(Utils::activityBackupName("x2026_12_24_10_00_00.fit"), QString());
        QCOMPARE(Utils::activityBackupName("2026_12_24_10_00_00_1.fit"), QString());
        QCOMPARE(Utils::activityBackupName("2026-12-24-10-00-00.fit"), QString());
        QCOMPARE(Utils::activityBackupName("26_12_24_10_00_00.fit"), QString());
    }

    void activityInBackupFindsBackup() {
        QTemporaryDir bak;
        QVERIFY(bak.isValid());
        QVERIFY(touch(bak.filePath("2026_12_24_10_00_00.json.bak")));
        QVERIFY(Utils::activityInBackup(bak.path(), "2026_12_24_10_00_00.json"));
        QVERIFY(Utils::activityInBackup(bak.path(), "2026_12_24_10_00_00.fit"));
        QVERIFY(Utils::activityInBackup(bak.path(), "2026_12_24_10_00_00.json.zip"));
        QVERIFY(Utils::activityInBackup(bak.path(), "2026_12_24_10_00_00.fit.gz"));
    }

    void activityInBackupOtherActivity() {
        QTemporaryDir bak;
        QVERIFY(bak.isValid());
        QVERIFY(touch(bak.filePath("2026_12_24_10_00_00.json.bak")));
        QVERIFY(!Utils::activityInBackup(bak.path(), "2026_12_24_10_00_01.fit"));
    }

    void activityInBackupIgnoresActivityFile() {
        // only a deleted activity (.json.bak) counts, not an activity file in the same folder
        QTemporaryDir bak;
        QVERIFY(bak.isValid());
        QVERIFY(touch(bak.filePath("2026_12_24_10_00_00.json")));
        QVERIFY(!Utils::activityInBackup(bak.path(), "2026_12_24_10_00_00.fit"));
    }

    void activityInBackupMissingFolder() {
        // canonicalPath() of a missing folder is empty: never probe "/<name>"
        QVERIFY(!Utils::activityInBackup("", "2026_12_24_10_00_00.fit"));
        QTemporaryDir parent;
        QVERIFY(parent.isValid());
        QVERIFY(!Utils::activityInBackup(parent.filePath("missing"), "2026_12_24_10_00_00.fit"));
    }

    void activityInBackupNonActivityName() {
        QTemporaryDir bak;
        QVERIFY(bak.isValid());
        QVERIFY(touch(bak.filePath("ride.json.bak")));
        QVERIFY(!Utils::activityInBackup(bak.path(), "ride.fit"));
        QVERIFY(!Utils::activityInBackup(bak.path(), ""));
    }
};


QTEST_MAIN(TestUtils)
#include "testUtils.moc"
