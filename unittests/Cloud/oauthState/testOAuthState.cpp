// SPDX-License-Identifier: GPL-2.0-or-later

#include <QRegularExpression>
#include <QSet>
#include <QTest>
#include <QUrl>

#include "OAuthPKCE.h"

class TestOAuthState : public QObject
{
    Q_OBJECT

private slots:

    void generatedStateIsUrlSafeAndLongEnough()
    {
        const QString state = OAuthPKCE::generateState();

        // 32 random bytes encoded as unpadded base64url
        QCOMPARE(state.length(), 43);
        QVERIFY(QRegularExpression("^[A-Za-z0-9_-]+$").match(state).hasMatch());
    }

    void generatedStatesAreUnique()
    {
        QSet<QString> seen;
        for (int i = 0; i < 1000; i++) {
            seen.insert(OAuthPKCE::generateState());
        }
        QCOMPARE(seen.size(), 1000);
    }

    void verifyStateAcceptsMatchingState()
    {
        const QString state = OAuthPKCE::generateState();
        const QUrl redirect("https://www.goldencheetah.org/?code=abc123&state=" + state);

        QVERIFY(OAuthPKCE::verifyState(redirect, state));
    }

    void verifyStateAcceptsStateBeforeCode()
    {
        const QString state = OAuthPKCE::generateState();
        const QUrl redirect("http://www.goldencheetah.org/?state=" + state + "&code=abc123");

        QVERIFY(OAuthPKCE::verifyState(redirect, state));
    }

    void verifyStateRejectsDifferentState()
    {
        const QString state = OAuthPKCE::generateState();
        const QUrl redirect("https://www.goldencheetah.org/?code=abc123&state=" + OAuthPKCE::generateState());

        QVERIFY(!OAuthPKCE::verifyState(redirect, state));
    }

    void verifyStateRejectsLegacyFixedState()
    {
        const QString state = OAuthPKCE::generateState();
        const QUrl redirect("https://www.goldencheetah.org/?code=abc123&state=xyzzy");

        QVERIFY(!OAuthPKCE::verifyState(redirect, state));
    }

    void verifyStateRejectsMissingState()
    {
        const QString state = OAuthPKCE::generateState();

        QVERIFY(!OAuthPKCE::verifyState(QUrl("https://www.goldencheetah.org/?code=abc123"), state));
        QVERIFY(!OAuthPKCE::verifyState(QUrl("http://www.goldencheetah.org/?state=&code=abc123"), state));
    }

    void verifyStateRejectsWhenNothingWasSent()
    {
        // an empty expected state must never verify, even against an empty returned state
        QVERIFY(!OAuthPKCE::verifyState(QUrl("http://www.goldencheetah.org/?state=&code=abc123"), QString()));
        QVERIFY(!OAuthPKCE::verifyState(QUrl("https://www.goldencheetah.org/?code=abc123"), QString()));
    }
};

QTEST_MAIN(TestOAuthState)
#include "testOAuthState.moc"
