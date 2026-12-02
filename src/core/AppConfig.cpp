#include "AppConfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>

namespace pp {

namespace {
// Nilai ODBC dibungkus {} dan karakter '}' digandakan agar aman terhadap ; { } di dalam nilai.
QString odbcEscape(const QString& v) {
    QString s = v;
    s.replace(QLatin1Char('}'), QStringLiteral("}}"));
    return QLatin1Char('{') + s + QLatin1Char('}');
}
} // namespace

QString DatabaseConfig::password() const {
    return qEnvironmentVariable(passwordEnvVar.toUtf8().constData());
}

QString ApiConfig::key() const {
    return qEnvironmentVariable(keyEnvVar.toUtf8().constData());
}

QString DatabaseConfig::connectionString() const {
    QString srv = server;
    if (port > 0) srv += QStringLiteral(",%1").arg(port);

    QString cs = QStringLiteral("DRIVER={%1};SERVER=%2;DATABASE=%3;")
                     .arg(driver, srv, database);
    if (trustedConnection) {
        cs += QStringLiteral("Trusted_Connection=yes;");
    } else {
        cs += QStringLiteral("UID=%1;PWD=%2;").arg(odbcEscape(user), odbcEscape(password()));
    }
    cs += QStringLiteral("Encrypt=%1;TrustServerCertificate=%2;")
              .arg(encrypt ? QStringLiteral("yes") : QStringLiteral("no"),
                   trustServerCertificate ? QStringLiteral("yes") : QStringLiteral("no"));
    return cs;
}

QString AppConfig::resolveConfigPath() {
    const QString fromEnv = qEnvironmentVariable("PAYROLLPRO_CONFIG");
    if (!fromEnv.isEmpty()) return fromEnv;
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("config/payrollpro.ini"));
}

bool AppConfig::load(AppConfig* out, QString* error) {
    const QString path = resolveConfigPath();
    if (!QFileInfo::exists(path)) {
        // Percobaan pertama: buat payrollpro.ini otomatis dari payrollpro.ini.example
        // (bila ada di folder yang sama) agar pengguna tidak perlu menyalin manual.
        const QString example = path + QStringLiteral(".example");
        if (QFileInfo::exists(example)) {
            QDir().mkpath(QFileInfo(path).absolutePath());
            QFile::copy(example, path);
        }
    }
    if (!QFileInfo::exists(path)) {
        if (error) *error = QStringLiteral(
            "File konfigurasi tidak ditemukan:\n%1\n\nSalin config/payrollpro.ini.example menjadi payrollpro.ini "
            "lalu sesuaikan isinya.").arg(QDir::toNativeSeparators(path));
        return false;
    }
    QSettings s(path, QSettings::IniFormat);
    s.beginGroup(QStringLiteral("database"));
    DatabaseConfig& d = out->db;
    d.driver   = s.value(QStringLiteral("driver"), d.driver).toString().trimmed();
    d.server   = s.value(QStringLiteral("server"), d.server).toString().trimmed();
    d.port     = s.value(QStringLiteral("port"), 0).toInt();
    d.database = s.value(QStringLiteral("name"), d.database).toString().trimmed();
    d.trustedConnection = s.value(QStringLiteral("trusted_connection"), true).toBool();
    d.user     = s.value(QStringLiteral("user")).toString();
    d.passwordEnvVar = s.value(QStringLiteral("password_env"), d.passwordEnvVar).toString().trimmed();
    d.encrypt  = s.value(QStringLiteral("encrypt"), true).toBool();
    d.trustServerCertificate = s.value(QStringLiteral("trust_server_certificate"), false).toBool();
    s.endGroup();

    s.beginGroup(QStringLiteral("api"));
    ApiConfig& a = out->api;
    a.enabled = s.value(QStringLiteral("enabled"), false).toBool();
    a.baseUrl = s.value(QStringLiteral("base_url")).toString().trimmed();
    while (a.baseUrl.endsWith(QLatin1Char('/'))) a.baseUrl.chop(1);
    a.keyEnvVar = s.value(QStringLiteral("key_env"), a.keyEnvVar).toString().trimmed();
    a.ignoreSslErrors = s.value(QStringLiteral("ignore_ssl_errors"), false).toBool();
    a.timeoutMs = qBound(1000, s.value(QStringLiteral("timeout_ms"), 8000).toInt(), 60000);
    s.endGroup();
    if (a.enabled && (a.baseUrl.isEmpty() || a.key().isEmpty())) {
        if (error) *error = QStringLiteral("Bagian [api] aktif tetapi base_url kosong atau variabel lingkungan %1 belum diatur.")
                                .arg(a.keyEnvVar);
        return false;
    }

    if (d.server.isEmpty() || d.database.isEmpty() || d.driver.isEmpty()) {
        if (error) *error = QStringLiteral("Konfigurasi database belum lengkap (driver, server, name).");
        return false;
    }
    if (!d.trustedConnection && d.password().isEmpty()) {
        if (error) *error = QStringLiteral("Password database tidak ditemukan. Atur variabel lingkungan %1.")
                                .arg(d.passwordEnvVar);
        return false;
    }
    return true;
}

} // namespace pp
