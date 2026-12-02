#pragma once
#include <QString>

namespace pp {

struct DatabaseConfig {
    QString driver = QStringLiteral("ODBC Driver 18 for SQL Server");
    QString server = QStringLiteral("localhost");
    int port = 0;
    QString database = QStringLiteral("PayrollPro");
    bool trustedConnection = true;
    QString user;
    QString passwordEnvVar = QStringLiteral("PAYROLLPRO_DB_PASSWORD");
    bool encrypt = true;
    bool trustServerCertificate = false;

    QString password() const;          // dibaca dari variabel lingkungan, tidak pernah dari file
    QString connectionString() const;  // string ODBC (jangan dicatat ke log)
};

// Koneksi ke PayrollPro.Api (ASP.NET Core). enabled=false -> desktop mencatat absensi QR langsung ke SQL Server.
struct ApiConfig {
    bool enabled = false;
    QString baseUrl;                                              // mis. https://192.168.1.10:5443
    QString keyEnvVar = QStringLiteral("PAYROLLPRO_SCANNER_KEY"); // kunci scanner dibaca dari variabel lingkungan
    bool ignoreSslErrors = false;                                 // HANYA untuk dev (sertifikat self-signed)
    int timeoutMs = 8000;

    QString key() const;
};

class AppConfig {
public:
    // Urutan pencarian: env PAYROLLPRO_CONFIG, lalu <folder exe>/config/payrollpro.ini
    static QString resolveConfigPath();
    static bool load(AppConfig* out, QString* error);

    DatabaseConfig db;
    ApiConfig api;
};

} // namespace pp
