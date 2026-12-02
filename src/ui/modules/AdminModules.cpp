#include "ModuleFactory.h"
#include "ModuleUtil.h"

#include "core/AppConfig.h"
#include "database/Database.h"
#include "services/AdminService.h"
#include "services/Guard.h"
#include "ui/Theme.h"
#include "ui/components/Toast.h"

#include <QHBoxLayout>
#include <QDate>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace pp {

using namespace mod;

namespace {

// ------------------------------- Audit log --------------------------------------------------
QWidget* auditPage(const QString& category) {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari pengguna, aksi, atau keterangan…");
    c.columns = {{"created_at", "Waktu", Col::DateTimeUtc}, {"username", "Pengguna"}, {"role_code", "Role"}, {"action_type", "Aksi"},
                 {"entity_name", "Entitas"}, {"entity_id", "ID"}, {"description", "Keterangan", Col::Text, 0, true}, {"ip_address", "IP"}};
    c.filters = {filter({{QStringLiteral("7 hari terakhir"), QStringLiteral("7d")}, {QStringLiteral("Hari ini"), QStringLiteral("1d")},
                         {QStringLiteral("30 hari terakhir"), QStringLiteral("30d")}, {QStringLiteral("1 tahun terakhir"), QStringLiteral("365d")}})};
    c.pageSize = 15;
    c.load = [category](const QString& s, const QVariantList& f, Result* r) { return AdminService::auditLogs(s, category, f.value(0).toString(), r); };
    c.emptyTitle = QStringLiteral("Belum ada catatan");
    c.emptyText = QStringLiteral("Tidak ada aktivitas pada rentang waktu ini.");
    return new DataPage(c);
}

// ------------------------------- Pengaturan -------------------------------------------------
QWidget* settingsPage(const QStringList& groups) {
    DataPageConfig c;
    c.columns = {{"setting_key", "Pengaturan"}, {"setting_value", "Nilai", Col::Text, 0, true}, {"description", "Keterangan"}, {"updated_at", "Diubah", Col::DateTimeUtc}};
    c.load = [groups](const QString&, const QVariantList&, Result* r) {
        QList<QVariantMap> all;
        for (const QString& g : groups) { all += AdminService::settings(g, r); if (!r->ok) return QList<QVariantMap>(); }
        return all;
    };
    c.actions = {{"Ubah", "ghost", {}, [](const QVariantMap& r, DataPage* p) {
        FormField f = field("value", r.value("setting_key").toString(), FormField::Text, false, 1000);
        f.hint = r.value("description").toString();
        const QString key = r.value("setting_key").toString();
        runForm(p, QStringLiteral("Ubah Pengaturan"), {f}, {{"value", r.value("setting_value")}}, [key](const QVariantMap& v) { return AdminService::updateSetting(key, v.value("value").toString()); });
    }}};
    return new DataPage(c);
}

QWidget* databasePage() {
    auto* w = new QWidget;
    auto* root = new QVBoxLayout(w);
    root->setContentsMargins(24, 20, 24, 20);
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    card->setMaximumWidth(760);
    auto* l = new QVBoxLayout(card);
    l->setContentsMargins(28, 24, 28, 24);
    l->setSpacing(12);
    auto* h = new QLabel(QStringLiteral("Pengaturan Database"));
    h->setObjectName(QStringLiteral("H1"));
    l->addWidget(h);

    AppConfig cfg; QString err;
    const bool cfgOk = AppConfig::load(&cfg, &err);
    const Sql::Rows info = Sql::select(QStringLiteral("SELECT @@SERVERNAME AS srv, DB_NAME() AS db, CAST(SERVERPROPERTY('ProductVersion') AS NVARCHAR(50)) AS ver"));
    auto* form = new QFormLayout;
    form->setHorizontalSpacing(24);
    auto row = [&](const QString& k, const QString& v) {
        auto* kl = new QLabel(k); kl->setObjectName(QStringLiteral("Muted"));
        auto* vl = new QLabel(v); vl->setTextInteractionFlags(Qt::TextSelectableByMouse); vl->setWordWrap(true);
        form->addRow(kl, vl);
    };
    if (!info.rows.isEmpty()) {
        row(QStringLiteral("Server"), info.rows.first().value("srv").toString());
        row(QStringLiteral("Database"), info.rows.first().value("db").toString());
        row(QStringLiteral("Versi SQL Server"), info.rows.first().value("ver").toString());
    }
    if (cfgOk) {
        row(QStringLiteral("Driver ODBC"), cfg.db.driver);
        row(QStringLiteral("Autentikasi"), cfg.db.trustedConnection ? QStringLiteral("Windows Authentication") : QStringLiteral("SQL Authentication (password dari variabel lingkungan %1)").arg(cfg.db.passwordEnvVar));
        row(QStringLiteral("Enkripsi"), cfg.db.encrypt ? QStringLiteral("Aktif") : QStringLiteral("Nonaktif"));
    }
    l->addLayout(form);

    auto* test = new QPushButton(QStringLiteral("Uji Koneksi"));
    test->setCursor(Qt::PointingHandCursor);
    QObject::connect(test, &QPushButton::clicked, w, [w] {
        QString e;
        const bool ok = Database::ensureOpen(&e) && !Sql::select(QStringLiteral("SELECT 1 AS ok")).rows.isEmpty();
        Toast::notify(w, ok ? Toast::Success : Toast::Error, ok ? QStringLiteral("Koneksi berhasil") : QStringLiteral("Koneksi gagal"), ok ? QString() : e);
    });
    l->addWidget(test, 0, Qt::AlignLeft);

    auto* sep = new QFrame; sep->setObjectName(QStringLiteral("Divider")); l->addWidget(sep);
    auto* bh = new QLabel(QStringLiteral("Backup Database")); bh->setObjectName(QStringLiteral("H2")); l->addWidget(bh);
    auto* bn = new QLabel(QStringLiteral("Backup dijalankan oleh SQL Server, jadi folder tujuan harus ada di komputer server dan dapat ditulis oleh akun layanan SQL Server. Untuk restore gunakan skrip database/maintenance/002_Backup_Restore.sql (tidak dijalankan dari aplikasi karena menimpa data)."));
    bn->setObjectName(QStringLiteral("Muted")); bn->setWordWrap(true); l->addWidget(bn);
    auto* path = new QLineEdit(AdminService::defaultBackupPath());
    l->addWidget(path);
    auto* backup = new QPushButton(QStringLiteral("Backup Sekarang"));
    backup->setProperty("variant", QStringLiteral("primary"));
    backup->setCursor(Qt::PointingHandCursor);
    QObject::connect(backup, &QPushButton::clicked, w, [w, path] {
        const Result r = AdminService::backupDatabase(path->text().trimmed());
        Toast::notify(w, r.ok ? Toast::Success : Toast::Error, r.ok ? QStringLiteral("Backup berhasil") : QStringLiteral("Backup gagal"), r.message);
    });
    l->addWidget(backup, 0, Qt::AlignLeft);
    auto* cardRow = new QHBoxLayout;       // kartu melebar sampai batas maksimumnya, sisanya ruang kosong
    cardRow->addWidget(card, 100);
    cardRow->addStretch(1);
    root->addLayout(cardRow);
    root->addStretch();
    return w;
}

// ------------------------------- Pengumuman (broadcast) -------------------------------------
QWidget* announcementPage() {
    auto* w = new QWidget;
    auto* root = new QVBoxLayout(w);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* compose = new QFrame;
    compose->setObjectName(QStringLiteral("Card"));
    auto* cl = new QVBoxLayout(compose);
    cl->setContentsMargins(20, 16, 20, 16);
    cl->setSpacing(8);
    auto* h = new QLabel(QStringLiteral("Kirim Pengumuman ke Semua Pengguna"));
    h->setObjectName(QStringLiteral("H2"));
    auto* title = new QLineEdit; title->setPlaceholderText(QStringLiteral("Judul pengumuman")); title->setMaxLength(150);
    auto* msg = new QPlainTextEdit; msg->setPlaceholderText(QStringLiteral("Isi pesan…")); msg->setFixedHeight(80);
    auto* note = new QLabel(QStringLiteral("Pengumuman disimpan di database. Pengguna yang sedang online melihatnya sebagai notifikasi 10 detik (dicek berkala, tertunda hingga ±10 detik, bukan push instan); pengguna offline melihatnya saat login berikutnya."));
    note->setObjectName(QStringLiteral("Caption")); note->setWordWrap(true);
    auto* send = new QPushButton(QStringLiteral("Kirim Pengumuman"));
    send->setProperty("variant", QStringLiteral("primary")); send->setCursor(Qt::PointingHandCursor);
    cl->addWidget(h); cl->addWidget(title); cl->addWidget(msg); cl->addWidget(note); cl->addWidget(send, 0, Qt::AlignRight);
    auto* wrap = new QVBoxLayout;
    wrap->setContentsMargins(24, 20, 24, 0);
    wrap->addWidget(compose);
    root->addLayout(wrap);

    DataPageConfig c;
    c.columns = {{"sent_at", "Dikirim", Col::DateTimeUtc}, {"title", "Judul"}, {"message", "Pesan", Col::Text, 0, true}, {"sender", "Pengirim"},
                 {"recipients", "Penerima", Col::Number}, {"delivered", "Sudah Tampil", Col::Number}};
    c.load = [](const QString&, const QVariantList&, Result* r) { return AdminService::announcements(r); };
    c.emptyTitle = QStringLiteral("Belum ada pengumuman");
    c.emptyText = QStringLiteral("Riwayat pengumuman yang pernah dikirim akan tampil di sini.");
    c.pageSize = 6;
    c.actions = {{"Hapus", "danger", {}, [](const QVariantMap& r, DataPage* p) {
        if (ConfirmDialog::ask(p, QStringLiteral("Hapus pengumuman"), QStringLiteral("Hapus pengumuman “%1” dari daftar? Catatannya tetap tersimpan di database.").arg(r.value("title").toString()), QStringLiteral("Hapus"), true))
            done(p, AdminService::deleteAnnouncement(r.value("announcement_id").toLongLong()));
    }}};
    auto* history = new DataPage(c);
    root->addWidget(history, 1);

    QObject::connect(send, &QPushButton::clicked, w, [w, title, msg, history] {
        const Result r = AdminService::sendAnnouncement(title->text(), msg->toPlainText());
        Toast::notify(w, r.ok ? Toast::Success : Toast::Error, r.ok ? QStringLiteral("Pengumuman terkirim") : QStringLiteral("Gagal mengirim"), r.message);
        if (r.ok) { title->clear(); msg->clear(); history->reload(); }
    });
    return w;
}

// ------------------------------- Customer service -------------------------------------------
QWidget* csPage(const QString& fixedCategory, const QString& addLabel) {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari subjek atau isi pesan…");
    c.columns = {{"created_at", "Waktu", Col::DateTimeUtc}, {"full_name", "Pengirim"}, {"category", "Kategori", Col::Badge}, {"subject", "Subjek", Col::Text, 0, true}, {"status", "Status", Col::Badge}};
    if (fixedCategory.isEmpty())
        c.filters = {filter({{QStringLiteral("Semua kategori"), QString()}, {QStringLiteral("Pesan"), QStringLiteral("PESAN")},
                             {QStringLiteral("Laporan Masalah"), QStringLiteral("LAPORAN_MASALAH")}, {QStringLiteral("Saran"), QStringLiteral("SARAN")}})};
    c.load = [fixedCategory](const QString& s, const QVariantList& f, Result* r) { return AdminService::messages(s, fixedCategory.isEmpty() ? f.value(0).toString() : fixedCategory, r); };
    c.emptyTitle = QStringLiteral("Belum ada pesan");
    c.emptyText = QStringLiteral("Pesan, laporan masalah, dan saran Anda akan tampil di sini.");
    if (!fixedCategory.isEmpty()) {
        c.addText = addLabel;
        c.onAdd = [fixedCategory, addLabel](DataPage* p) {
            QList<FormField> f{field("subject", "Subjek", FormField::Text, true, 150), field("body", "Isi", FormField::Multiline, true, 2000)};
            runForm(p, addLabel, f, {}, [fixedCategory](const QVariantMap& v) { return AdminService::sendMessage(fixedCategory, v.value("subject").toString(), v.value("body").toString()); });
        };
    }
    c.actions = {
        {"Lihat", "ghost", {}, [](const QVariantMap& r, DataPage* p) {
             QMessageBox::information(p, r.value("subject").toString(),
                 QStringLiteral("<b>Dari:</b> %1<br><br>%2<br><br><b>Balasan Admin:</b><br>%3").arg(r.value("full_name").toString().toHtmlEscaped(),
                     r.value("body").toString().toHtmlEscaped().replace('\n', "<br>"),
                     r.value("admin_reply").toString().isEmpty() ? QStringLiteral("<i>Belum ada balasan.</i>") : r.value("admin_reply").toString().toHtmlEscaped().replace('\n', "<br>")));
         }},
        {"Balas", "success", [](const QVariantMap& r) { return Guard::has(QStringLiteral("cs.manage")) && r.value("status").toString() != QLatin1String("SELESAI"); },
         [](const QVariantMap& r, DataPage* p) {
             FormField f = field("reply", "Balasan", FormField::Multiline, true, 2000);
             runForm(p, QStringLiteral("Balas Pesan"), {f}, {}, [id = r.value("message_id").toLongLong()](const QVariantMap& v) { return AdminService::replyMessage(id, v.value("reply").toString()); });
         }},
        {"Selesai", "ghost", [](const QVariantMap& r) { return Guard::has(QStringLiteral("cs.manage")) && r.value("status").toString() != QLatin1String("SELESAI"); },
         [](const QVariantMap& r, DataPage* p) { done(p, AdminService::closeMessage(r.value("message_id").toLongLong())); }}};
    return new DataPage(c);
}

} // namespace

QWidget* createAdminModule(const QString& route) {
    if (route == QLatin1String("audit/login")) return auditPage(QStringLiteral("login"));
    if (route == QLatin1String("audit/aktivitas")) return auditPage(QStringLiteral("aktivitas"));
    if (route == QLatin1String("audit/perubahan")) return auditPage(QStringLiteral("perubahan"));
    if (route == QLatin1String("audit/admin")) return auditPage(QStringLiteral("admin"));
    if (route == QLatin1String("pengaturan/profil")) return settingsPage({"PROFIL"});
    if (route == QLatin1String("pengaturan/aplikasi")) return settingsPage({"APLIKASI", "PAYROLL", "NOTIFIKASI"});
    if (route == QLatin1String("pengaturan/keamanan")) return settingsPage({"KEAMANAN"});
    if (route == QLatin1String("pengaturan/database")) return databasePage();
    if (route == QLatin1String("pengaturan/notifikasi")) return announcementPage();
    if (route == QLatin1String("cs/pesan")) return csPage(QStringLiteral("PESAN"), QStringLiteral("Kirim Pesan"));
    if (route == QLatin1String("cs/laporan")) return csPage(QStringLiteral("LAPORAN_MASALAH"), QStringLiteral("Kirim Laporan Masalah"));
    if (route == QLatin1String("cs/saran")) return csPage(QStringLiteral("SARAN"), QStringLiteral("Kirim Saran"));
    if (route == QLatin1String("cs/riwayat")) return csPage(QString(), QString());
    return nullptr;
}

} // namespace pp
