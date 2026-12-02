#include "Sql.h"

#include "database/Database.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTextStream>

namespace pp::Sql {

namespace {
// Catat error SQL lengkap ke logs/payrollpro.log (di samping .exe) untuk diagnosis.
void logSqlError(const QString& sql, const QSqlError& e) {
    const QString dirPath = QCoreApplication::applicationDirPath() + QStringLiteral("/logs");
    QDir().mkpath(dirPath);
    QFile f(dirPath + QStringLiteral("/payrollpro.log"));
    if (!f.open(QIODevice::Append | QIODevice::Text)) return;
    QTextStream ts(&f);
    ts << QDateTime::currentDateTime().toString(Qt::ISODate) << " | kode=" << e.nativeErrorCode()
       << " | " << e.text().simplified() << " | SQL: " << sql.simplified().left(300) << "\n";
}

QString friendly(const QSqlError& e) {
    const QString code = e.nativeErrorCode();
    if (code.size() == 5 && code.startsWith(QLatin1String("5000"))) {   // THROW 50001..50004 dari stored procedure kita
        QString t = e.databaseText();
        const int i = t.lastIndexOf(QLatin1Char(']'));
        if (i >= 0) t = t.mid(i + 1);
        return t.trimmed();
    }
    // SQL Server dapat mengirim beberapa pesan sekaligus (mis. 2627 lalu 3621); kode yang terbaca bisa yang terakhir.
    // Karena itu duplikat dan pelanggaran relasi juga dikenali dari teks pesan.
    const QString txt = e.text();
    if (code == QLatin1String("2627") || code == QLatin1String("2601")
        || txt.contains(QLatin1String("duplicate key"), Qt::CaseInsensitive)
        || txt.contains(QLatin1String("UNIQUE KEY constraint"), Qt::CaseInsensitive))
        return QStringLiteral("Data duplikat: nilai yang sama sudah ada.");
    if (code == QLatin1String("547")
        || txt.contains(QLatin1String("FOREIGN KEY constraint"), Qt::CaseInsensitive)
        || txt.contains(QLatin1String("REFERENCE constraint"), Qt::CaseInsensitive))
        return QStringLiteral("Data masih dipakai oleh data lain atau referensi tidak valid.");
    return QStringLiteral("Terjadi kesalahan pada database (kode %1). Silakan coba lagi atau hubungi administrator.")
        .arg(code.isEmpty() ? QStringLiteral("?") : code);
}
} // namespace

Rows select(const QString& sql, const QVariantList& params) {
    Rows r;
    QSqlQuery q(Database::db());
    if (!q.prepare(sql)) { r.ok = false; r.message = friendly(q.lastError()); qWarning() << q.lastError().text(); logSqlError(sql, q.lastError()); return r; }
    for (const QVariant& p : params) q.addBindValue(p);
    if (!q.exec()) { r.ok = false; r.message = friendly(q.lastError()); qWarning() << "SQL gagal:" << q.lastError().text(); logSqlError(sql, q.lastError()); return r; }
    const QSqlRecord rec = q.record();
    while (q.next()) {
        QVariantMap m;
        for (int i = 0; i < rec.count(); ++i) m.insert(rec.fieldName(i), q.value(i));
        r.rows.append(m);
    }
    return r;
}

bool exec(const QString& sql, const QVariantList& params, QString* message, int* affected) {
    QSqlQuery q(Database::db());
    if (!q.prepare(sql)) { if (message) *message = friendly(q.lastError()); qWarning() << q.lastError().text(); logSqlError(sql, q.lastError()); return false; }
    for (const QVariant& p : params) q.addBindValue(p);
    if (!q.exec()) { if (message) *message = friendly(q.lastError()); qWarning() << "SQL gagal:" << q.lastError().text(); logSqlError(sql, q.lastError()); return false; }
    if (affected) *affected = q.numRowsAffected();
    return true;
}

QString text(const QString& s) { return s.isNull() ? QStringLiteral("") : s; }
QVariant null() { return QVariant(QMetaType(QMetaType::QString)); }
QVariant orNull(const QString& s) { return s.trimmed().isEmpty() ? null() : QVariant(s.trimmed()); }
bool begin() { return Database::db().transaction(); }
bool commit() { return Database::db().commit(); }
void rollback() { Database::db().rollback(); }

} // namespace pp::Sql
