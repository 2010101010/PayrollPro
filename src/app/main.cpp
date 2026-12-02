// Titik masuk PayrollPro: tema, konfigurasi, koneksi database, pengaturan password admin pertama kali,
// lalu AppController (login -> jendela utama).
#include "app/AppController.h"
#include "core/AppConfig.h"
#include "services/ApiClient.h"
#include "database/Database.h"
#include "database/Sql.h"
#include "services/AuthService.h"
#include "ui/Theme.h"
#include "ui/components/Assets.h"
#include "ui/components/PasswordDialogs.h"

#include <QApplication>
#include <QIcon>
#include <QMessageBox>
#include <QSqlDatabase>
#include <QStringList>

using namespace pp;

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("PayrollPro"));
    QApplication::setApplicationName(QStringLiteral("PayrollPro"));
    QApplication::setApplicationVersion(QStringLiteral("0.6.10"));
    Theme::apply(app);
    const QPixmap appLogo = Assets::image(QStringLiteral("logo.png"));
    if (!appLogo.isNull()) QApplication::setWindowIcon(QIcon(appLogo.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation)));

    // Pemeriksaan awal: plugin QODBC (ikut terpasang bersama Qt MinGW 64-bit).
    if (!QSqlDatabase::drivers().contains(QStringLiteral("QODBC"))) {
        QMessageBox::critical(nullptr, QStringLiteral("PayrollPro - Driver"),
            QStringLiteral("Plugin QODBC tidak ditemukan.\n\n"
                           "Jalankan dari Qt Creator, atau pada versi rilis jalankan windeployqt agar folder "
                           "'sqldrivers' (qsqlodbc.dll) tersalin di samping PayrollPro.exe.\n"
                           "Pastikan Qt 64-bit dan ODBC Driver for SQL Server 64-bit."));
        return 1;
    }

    AppConfig cfg;
    QString err;
    if (!AppConfig::load(&cfg, &err)) {
        QMessageBox::critical(nullptr, QStringLiteral("PayrollPro - Konfigurasi"), err);
        return 1;
    }
    ApiClient::configure(cfg.api);
    if (!Database::open(cfg.db, &err)) {
        QMessageBox::critical(nullptr, QStringLiteral("PayrollPro - Database"), err);
        return 1;
    }
    // v0.6.0 membutuhkan migrasi database 003 (PPh 21, BPJS, lembur bertingkat, THR, status PTKP).
    const Sql::Rows mig = Sql::select(QStringLiteral("SELECT COUNT(*) AS n FROM dbo.SchemaMigrations WHERE version = N'0.6.0'"));
    if (!mig.ok || mig.rows.isEmpty() || mig.rows.first().value(QStringLiteral("n")).toInt() == 0) {
        QMessageBox::critical(nullptr, QStringLiteral("PayrollPro - Database perlu diperbarui"),
            QStringLiteral("Database belum dimigrasi ke versi 0.6.0.\n\nBuka SSMS, pilih database PayrollPro, lalu jalankan:\n"
                           "database/migrations/003_Compliance_v0_6.sql\n\nSetelah itu jalankan aplikasi lagi."));
        return 1;
    }
    if (AuthService::adminSetupRequired() && !PasswordDialogs::runFirstAdminSetup(nullptr)) return 0;

    AppController controller;
    controller.start();
    const int rc = app.exec();
    Database::close();
    return rc;
}
