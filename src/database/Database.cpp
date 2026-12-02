#include "Database.h"

#include <QSqlError>
#include <QSqlQuery>

namespace {
// Ubah pesan teknis ODBC menjadi petunjuk yang mudah dipahami (Bahasa Indonesia).
QString friendlyDbError(const QString& raw) {
    const QString r = raw.toLower();
    QString hint;
    if (r.contains(QLatin1String("data source name not found")) || r.contains(QLatin1String("im002")))
        hint = QStringLiteral("Driver ODBC belum terpasang atau nama driver di config/payrollpro.ini salah. "
                              "Pasang 'ODBC Driver 18 for SQL Server' (64-bit) atau ganti baris driver= ke versi 17.");
    else if (r.contains(QLatin1String("cannot open database")) || r.contains(QLatin1String("4060")))
        hint = QStringLiteral("Database PayrollPro belum ada di server ini, atau akun Windows ini belum diberi akses ke database tersebut. Jalankan 001_PayrollPro_Full.sql di SSMS pada instance yang sama, lalu beri akses akun (lihat README).");
    else if (r.contains(QLatin1String("login failed")) || r.contains(QLatin1String("18456")))
        hint = QStringLiteral("Akun Windows yang menjalankan aplikasi belum punya akses ke database PayrollPro. "
                              "Buat LOGIN dan USER untuk akun tersebut di SSMS (lihat README).");
    else if (r.contains(QLatin1String("server does not exist")) || r.contains(QLatin1String("named pipes"))
             || r.contains(QLatin1String("could not open a connection")) || r.contains(QLatin1String("08001")))
        hint = QStringLiteral("SQL Server tidak ditemukan. Pastikan layanan 'SQL Server (SQLEXPRESS)' berjalan (services.msc) "
                              "dan nama server di config sudah benar, mis. localhost\\\\SQLEXPRESS.");
    else if (r.contains(QLatin1String("certificate")) || r.contains(QLatin1String("ssl")))
        hint = QStringLiteral("Sertifikat TLS ditolak. Untuk server lokal set trust_server_certificate=true di config.");
    return hint;
}
} // namespace

namespace pp {

namespace {
const QString kConnName = QStringLiteral("payrollpro_main");
DatabaseConfig g_cfg;
bool g_hasCfg = false;
} // namespace

bool Database::open(const DatabaseConfig& cfg, QString* error) {
    close();
    g_cfg = cfg;
    g_hasCfg = true;

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QODBC"), kConnName);
    if (!db.isValid()) {
        if (error) *error = QStringLiteral("Driver Qt SQL 'QODBC' tidak tersedia. Pastikan komponen Qt Sql ODBC terpasang.");
        return false;
    }
    db.setDatabaseName(cfg.connectionString());
    if (db.open()) return true;
    const QString firstError = db.lastError().text();

    // Cadangan: SQL Server Express biasanya berupa named instance "SQLEXPRESS".
    // Bila server hanya "localhost"/"(local)"/"." dan gagal, coba "<server>\\SQLEXPRESS".
    const QString srv = cfg.server.trimmed().toLower();
    const bool isPlainLocal = (srv == QLatin1String("localhost") || srv == QLatin1String("(local)")
                               || srv == QLatin1String(".")) && cfg.port <= 0;
    QString altError;
    if (isPlainLocal) {
        DatabaseConfig alt = cfg;
        alt.server = cfg.server.trimmed() + QStringLiteral("\\SQLEXPRESS");
        db.close();
        db.setDatabaseName(alt.connectionString());
        if (db.open()) {
            g_cfg = alt;   // ingat server yang berhasil untuk koneksi ulang berikutnya
            return true;
        }
        altError = db.lastError().text();
    }
    if (error) {
        const QString hint = friendlyDbError(firstError);
        *error = QStringLiteral("Tidak dapat terhubung ke SQL Server.\n\n%1%2\n\nDetail teknis:\n%3")
                     .arg(hint, hint.isEmpty() ? QString() : QStringLiteral("\n"),
                          altError.isEmpty() ? firstError
                                             : firstError + QStringLiteral("\n\n(Percobaan ke ") + cfg.server.trimmed()
                                                   + QStringLiteral("\\SQLEXPRESS)\n") + altError);
    }
    return false;
}

bool Database::ensureOpen(QString* error) {
    QSqlDatabase d = QSqlDatabase::database(kConnName, false);
    if (d.isValid() && d.isOpen()) {
        QSqlQuery ping(d);
        if (ping.exec(QStringLiteral("SELECT 1"))) return true;   // koneksi masih hidup
        d.close();
    }
    if (!g_hasCfg) {
        if (error) *error = QStringLiteral("Koneksi database belum dikonfigurasi.");
        return false;
    }
    return open(g_cfg, error);
}

QSqlDatabase Database::db() {
    return QSqlDatabase::database(kConnName, false);
}

void Database::close() {
    if (QSqlDatabase::contains(kConnName)) {
        {
            QSqlDatabase d = QSqlDatabase::database(kConnName, false);
            if (d.isOpen()) d.close();
        }
        QSqlDatabase::removeDatabase(kConnName);
    }
}

} // namespace pp
