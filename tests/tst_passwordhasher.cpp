#include "security/PasswordHasher.h"
#include <QtTest>

using pp::PasswordHasher;

class TstPasswordHasher : public QObject {
    Q_OBJECT
private slots:
    void hashThenVerify() {
        const QString h = PasswordHasher::hash(QStringLiteral("Rahasia12345"), 2000);
        QVERIFY(h.startsWith(QStringLiteral("pbkdf2-sha256$2000$")));
        QVERIFY(PasswordHasher::verify(QStringLiteral("Rahasia12345"), h));
        QVERIFY(!PasswordHasher::verify(QStringLiteral("rahasia12345"), h));
    }
    void saltIsRandom() {
        QVERIFY(PasswordHasher::hash(QStringLiteral("Sama12345678"), 2000) !=
                PasswordHasher::hash(QStringLiteral("Sama12345678"), 2000));
    }
    void rejectsMalformed() {
        QVERIFY(!PasswordHasher::verify(QStringLiteral("x"), QStringLiteral("SETUP_REQUIRED")));
        QVERIFY(!PasswordHasher::verify(QStringLiteral("x"), QString()));
        QVERIFY(!PasswordHasher::verify(QStringLiteral("x"), QStringLiteral("pbkdf2-sha256$abc$xx$yy")));
    }
    void rehashDetection() {
        QVERIFY(PasswordHasher::needsRehash(PasswordHasher::hash(QStringLiteral("Abcdefghij1"), 2000)));
    }
    void strengthPolicy() {
        QVERIFY(!PasswordHasher::validateStrength(QStringLiteral("pendek1")).isEmpty());
        QVERIFY(!PasswordHasher::validateStrength(QStringLiteral("hurufsajapanjang")).isEmpty());
        QVERIFY(PasswordHasher::validateStrength(QStringLiteral("Kuat12345xyz")).isEmpty());
    }
};

QTEST_APPLESS_MAIN(TstPasswordHasher)
#include "tst_passwordhasher.moc"
