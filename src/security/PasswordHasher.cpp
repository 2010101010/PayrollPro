#include "PasswordHasher.h"

#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QStringList>

namespace pp {

namespace {
const QString kScheme = QStringLiteral("pbkdf2-sha256");
constexpr int kSaltLen = 16;
constexpr int kKeyLen = 32;

bool constantTimeEquals(const QByteArray& a, const QByteArray& b) {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
    return diff == 0;
}
} // namespace

QByteArray PasswordHasher::randomBytes(int count) {
    QByteArray out;
    out.reserve(count);
    while (out.size() < count) {
        const quint32 v = QRandomGenerator::system()->generate();
        out.append(reinterpret_cast<const char*>(&v), static_cast<int>(sizeof(v)));
    }
    out.truncate(count);
    return out;
}

QString PasswordHasher::hash(const QString& password, int iterations) {
    const QByteArray salt = randomBytes(kSaltLen);
    const QByteArray dk = QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256, password.toUtf8(), salt, iterations, kKeyLen);
    return QStringLiteral("%1$%2$%3$%4")
        .arg(kScheme)
        .arg(iterations)
        .arg(QString::fromLatin1(salt.toBase64()))
        .arg(QString::fromLatin1(dk.toBase64()));
}

bool PasswordHasher::verify(const QString& password, const QString& stored) {
    const QStringList p = stored.split(QLatin1Char('$'));
    if (p.size() != 4 || p[0] != kScheme) return false;
    bool ok = false;
    const int iterations = p[1].toInt(&ok);
    if (!ok || iterations < 1000 || iterations > 10000000) return false;
    const QByteArray salt = QByteArray::fromBase64(p[2].toLatin1());
    const QByteArray expected = QByteArray::fromBase64(p[3].toLatin1());
    if (salt.isEmpty() || expected.isEmpty()) return false;
    const QByteArray dk = QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256, password.toUtf8(), salt, iterations, expected.size());
    return constantTimeEquals(dk, expected);
}

bool PasswordHasher::needsRehash(const QString& stored) {
    const QStringList p = stored.split(QLatin1Char('$'));
    if (p.size() != 4 || p[0] != kScheme) return true;
    return p[1].toInt() < kDefaultIterations;
}

QString PasswordHasher::validateStrength(const QString& pw) {
    if (pw.size() < 10) return QStringLiteral("Password minimal 10 karakter.");
    if (pw.size() > 128) return QStringLiteral("Password maksimal 128 karakter.");
    bool letter = false, digit = false;
    for (const QChar c : pw) {
        if (c.isLetter()) letter = true;
        else if (c.isDigit()) digit = true;
    }
    if (!letter || !digit) return QStringLiteral("Password harus mengandung huruf dan angka.");
    return QString();
}

} // namespace pp
