#include "AdminService.h"

#include "services/Guard.h"

#include <QDateTime>
#include <QRegularExpression>

namespace pp {

using namespace Guard;

QList<QVariantMap> AdminService::auditLogs(const QString& search, const QString& category, const QString& range, Result* st) {
    *st = need(QStringLiteral("auditlog.view"));
    if (!st->ok) return {};
    QString where = QStringLiteral("1 = 1");   // predikat dipilih dari daftar tetap di bawah, bukan dari input
    if (category == QLatin1String("login")) where = QStringLiteral("a.action_type IN ('LOGIN','LOGIN_GAGAL','LOGIN_DITOLAK','LOGOUT')");
    else if (category == QLatin1String("perubahan")) where = QStringLiteral("a.action_type NOT IN ('LOGIN','LOGIN_GAGAL','LOGIN_DITOLAK','LOGOUT','AKSES_DITOLAK')");
    else if (category == QLatin1String("admin")) where = QStringLiteral("r.role_code = 'ADMIN'");
    const QDate from = range == QLatin1String("30d") ? QDate::currentDate().addDays(-30)
                     : range == QLatin1String("7d") ? QDate::currentDate().addDays(-7)
                     : range == QLatin1String("1d") ? QDate::currentDate() : QDate::currentDate().addDays(-365);
    const QDateTime fromUtc = QDateTime(from, QTime(0, 0)).toUTC();
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT TOP 1000 a.audit_id, a.created_at, ISNULL(a.username, N'-') AS username, ISNULL(r.role_code, N'') AS role_code, a.action_type, "
        "       ISNULL(a.entity_name, N'') AS entity_name, ISNULL(a.entity_id, N'') AS entity_id, ISNULL(a.description, N'') AS description, ISNULL(a.ip_address, N'') AS ip_address "
        "FROM dbo.AuditLogs a LEFT JOIN dbo.Users u ON u.user_id = a.user_id LEFT JOIN dbo.Roles r ON r.role_id = u.role_id "
        "WHERE %1 AND a.created_at >= ? AND (? = N'' OR a.username LIKE ? OR a.action_type LIKE ? OR a.description LIKE ?) ORDER BY a.created_at DESC, a.audit_id DESC").arg(where),
        {fromUtc, search.trimmed(), lk, lk, lk});
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

QList<QVariantMap> AdminService::settings(const QString& group, Result* st) {
    *st = need(QStringLiteral("settings.manage"));
    if (!st->ok) return {};
    const Sql::Rows r = Sql::select(QStringLiteral("SELECT setting_key, ISNULL(setting_value, N'') AS setting_value, ISNULL(description, N'') AS description, updated_at FROM dbo.CompanySettings WHERE setting_group = ? ORDER BY setting_id"), {group});
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

Result AdminService::updateSetting(const QString& key, const QString& valueIn) {
    if (Result g = need(QStringLiteral("settings.manage")); !g.ok) return g;
    const QString value = valueIn.trimmed();
    static const QStringList numeric = {"LATE_TOLERANCE_MINUTES", "WORKING_DAYS_PER_MONTH", "OVERTIME_HOURLY_DIVISOR", "OVERTIME_MULTIPLIER",
        "BPJS_KESEHATAN_EMPLOYEE_PCT", "BPJS_JHT_EMPLOYEE_PCT", "BPJS_JP_EMPLOYEE_PCT", "BPJS_KESEHATAN_WAGE_CAP", "BPJS_JP_WAGE_CAP",
        "BPJS_KESEHATAN_EMPLOYER_PCT", "BPJS_JHT_EMPLOYER_PCT", "BPJS_JP_EMPLOYER_PCT", "BPJS_JKK_EMPLOYER_PCT", "BPJS_JKM_EMPLOYER_PCT",
        "PPH21_BIAYA_JABATAN_MAX", "PPH21_NO_NPWP_SURCHARGE_PCT",
        "ANNOUNCEMENT_DISPLAY_SECONDS", "MAX_FAILED_LOGINS", "LOCKOUT_MINUTES", "SESSION_TIMEOUT_MINUTES"};
    static const QStringList flags = {"BPJS_ENABLED", "PPH21_ENABLED", "PPH21_INCLUDE_JKK_JKM", "PPH21_INCLUDE_KES_EMPLOYER"};
    if (flags.contains(key) && value != QLatin1String("0") && value != QLatin1String("1"))
        return invalid(QStringLiteral("Nilai harus 0 (tidak) atau 1 (ya)."));
    if (key == QLatin1String("WORK_DAYS_PER_WEEK") && value != QLatin1String("5") && value != QLatin1String("6"))
        return invalid(QStringLiteral("Hari kerja per minggu harus 5 atau 6."));
    if (numeric.contains(key)) {
        bool ok = false;
        const double d = value.toDouble(&ok);
        if (!ok || d <= 0) {
            if (!(ok && d == 0 && (key.startsWith(QLatin1String("BPJS")) || key.startsWith(QLatin1String("PPH21"))))) return invalid(QStringLiteral("Nilai harus berupa angka lebih dari 0."));
        }
    }
    if ((key == QLatin1String("WORK_START_TIME") || key == QLatin1String("WORK_END_TIME")) && !QTime::fromString(value, QStringLiteral("HH:mm")).isValid())
        return invalid(QStringLiteral("Format jam harus HH:mm, contoh 08:00."));
    const QString old = setting(key);
    QString msg; int n = 0;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.CompanySettings SET setting_value = ?, updated_by = ? WHERE setting_key = ?"),
                   {value, SessionContext::instance().userId(), key}, &msg, &n)) return dbFail(msg);
    if (n != 1) return Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Pengaturan tidak ditemukan."));
    AuditService::log(QStringLiteral("UPDATE"), QStringLiteral("CompanySettings"), key, QStringLiteral("%1: '%2' -> '%3'").arg(key, old, value).left(290));
    return Result::success(QStringLiteral("Pengaturan disimpan."));
}

// ---- Customer service
Result AdminService::sendMessage(const QString& category, const QString& subject, const QString& body) {
    if (Result g = need(QStringLiteral("cs.send")); !g.ok) return g;
    if (!QStringList{"PESAN", "LAPORAN_MASALAH", "SARAN"}.contains(category)) return invalid(QStringLiteral("Kategori tidak valid."));
    if (subject.trimmed().size() < 3) return invalid(QStringLiteral("Subjek minimal 3 karakter."));
    if (body.trimmed().size() < 10) return invalid(QStringLiteral("Isi pesan minimal 10 karakter."));
    QString msg;
    if (!Sql::exec(QStringLiteral("INSERT INTO dbo.CustomerServiceMessages (user_id, category, subject, body) VALUES (?,?,?,?)"),
                   {SessionContext::instance().userId(), category, subject.trimmed().left(150), body.trimmed().left(2000)}, &msg)) return dbFail(msg);
    notifyAdmins(QStringLiteral("CS_BARU"), QStringLiteral("Pesan Staff Service baru"), subject.trimmed().left(120), QStringLiteral("CS"), 0);
    return Result::success(QStringLiteral("Pesan terkirim. Admin akan menindaklanjuti."));
}

QList<QVariantMap> AdminService::messages(const QString& search, const QString& category, Result* st) {
    *st = Result::success();
    if (!has(QStringLiteral("cs.send")) && !has(QStringLiteral("cs.manage"))) { *st = need(QStringLiteral("cs.send")); return {}; }
    const int uid = has(QStringLiteral("cs.manage")) ? 0 : SessionContext::instance().userId();
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT m.message_id, u.full_name, m.category, m.subject, m.body, m.status, ISNULL(m.admin_reply, N'') AS admin_reply, m.created_at "
        "FROM dbo.CustomerServiceMessages m JOIN dbo.Users u ON u.user_id = m.user_id "
        "WHERE (? = 0 OR m.user_id = ?) AND (? = '' OR m.category = ?) AND (? = N'' OR m.subject LIKE ? OR m.body LIKE ?) ORDER BY m.created_at DESC"),
        {uid, uid, Sql::text(category), Sql::text(category), search.trimmed(), lk, lk});
    if (!r.ok) *st = dbFail(r.message);
    return r.rows;
}

Result AdminService::replyMessage(qint64 id, const QString& reply) {
    if (Result g = need(QStringLiteral("cs.manage")); !g.ok) return g;
    if (reply.trimmed().size() < 2) return invalid(QStringLiteral("Balasan tidak boleh kosong."));
    QString msg; int n = 0;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.CustomerServiceMessages SET admin_reply=?, status='DIBALAS', replied_by=?, replied_at=SYSUTCDATETIME() WHERE message_id=?"),
                   {reply.trimmed().left(2000), SessionContext::instance().userId(), id}, &msg, &n)) return dbFail(msg);
    if (n != 1) return Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Pesan tidak ditemukan."));
    Sql::exec(QStringLiteral("INSERT INTO dbo.Notifications (user_id, notif_type, title, message, reference_type, reference_id) "
                             "SELECT user_id, 'CS_BALASAN', N'Balasan Staff Service', LEFT(subject, 120), 'CS', message_id FROM dbo.CustomerServiceMessages WHERE message_id = ?"), {id});
    AuditService::log(QStringLiteral("UPDATE"), QStringLiteral("CustomerServiceMessages"), QString::number(id), QStringLiteral("Membalas pesan"));
    return Result::success(QStringLiteral("Balasan terkirim."));
}

Result AdminService::closeMessage(qint64 id) {
    if (Result g = need(QStringLiteral("cs.manage")); !g.ok) return g;
    QString msg;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.CustomerServiceMessages SET status='SELESAI' WHERE message_id=?"), {id}, &msg)) return dbFail(msg);
    return Result::success(QStringLiteral("Pesan ditandai selesai."));
}

// ---- Pengumuman
Result AdminService::sendAnnouncement(const QString& title, const QString& message) {
    if (Result g = need(QStringLiteral("announcement.send")); !g.ok) return g;
    if (title.trimmed().size() < 3) return invalid(QStringLiteral("Judul minimal 3 karakter."));
    if (message.trimmed().size() < 5) return invalid(QStringLiteral("Isi pengumuman minimal 5 karakter."));
    const int secs = setting(QStringLiteral("ANNOUNCEMENT_DISPLAY_SECONDS"), QStringLiteral("10")).toInt();
    QString msg;
    if (!Sql::exec(QStringLiteral("EXEC dbo.usp_SendAnnouncement ?, ?, ?, ?"),
                   {title.trimmed().left(150), message.trimmed().left(2000), SessionContext::instance().userId(), secs > 0 ? secs : 10}, &msg)) return dbFail(msg);
    return Result::success(QStringLiteral("Pengumuman tersimpan dan akan tampil pada pengguna yang sedang online dalam beberapa detik, serta pada pengguna offline saat login."));
}

QList<QVariantMap> AdminService::announcements(Result* st) {
    *st = need(QStringLiteral("announcement.send"));
    if (!st->ok) return {};
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT a.announcement_id, a.title, a.message, a.sent_at, u.full_name AS sender, "
        "  (SELECT COUNT(*) FROM dbo.AnnouncementRecipients x WHERE x.announcement_id = a.announcement_id) AS recipients, "
        "  (SELECT COUNT(*) FROM dbo.AnnouncementRecipients x WHERE x.announcement_id = a.announcement_id AND x.delivered_at IS NOT NULL) AS delivered "
        "FROM dbo.Announcements a JOIN dbo.Users u ON u.user_id = a.created_by WHERE a.is_deleted = 0 ORDER BY a.sent_at DESC"));
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

Result AdminService::deleteAnnouncement(qint64 id) {
    if (Result g = need(QStringLiteral("announcement.send")); !g.ok) return g;
    QString msg; int n = 0;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.Announcements SET is_deleted = 1, deleted_by = ?, deleted_at = SYSUTCDATETIME() WHERE announcement_id = ? AND is_deleted = 0"),
                   {SessionContext::instance().userId(), id, }, &msg, &n)) return dbFail(msg);
    if (n != 1) return Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Pengumuman tidak ditemukan."));
    AuditService::log(QStringLiteral("DELETE"), QStringLiteral("Announcements"), QString::number(id), QStringLiteral("Pengumuman dihapus (soft delete, riwayat tetap ada di database)"));
    return Result::success(QStringLiteral("Pengumuman dihapus dari daftar."));
}

QList<Broadcast> AdminService::pendingBroadcasts() {
    QList<Broadcast> out;
    if (!SessionContext::instance().isAuthenticated()) return out;
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT TOP 5 a.announcement_id, a.title, a.message, a.display_seconds FROM dbo.AnnouncementRecipients rc "
        "JOIN dbo.Announcements a ON a.announcement_id = rc.announcement_id "
        "WHERE rc.user_id = ? AND rc.delivered_at IS NULL AND a.is_deleted = 0 ORDER BY a.sent_at"), {SessionContext::instance().userId()});
    for (const QVariantMap& m : r.rows) {
        Broadcast b;
        b.id = m.value("announcement_id").toLongLong(); b.title = m.value("title").toString();
        b.message = m.value("message").toString(); b.seconds = m.value("display_seconds").toInt();
        out.append(b);
    }
    return out;
}

void AdminService::markDelivered(qint64 id) {
    Sql::exec(QStringLiteral("UPDATE dbo.AnnouncementRecipients SET delivered_at = SYSUTCDATETIME() WHERE announcement_id = ? AND user_id = ? AND delivered_at IS NULL"),
              {id, SessionContext::instance().userId()});
}

// ---- Backup (jalankan di sisi SQL Server: path harus dapat ditulis oleh akun layanan SQL Server)
QString AdminService::defaultBackupPath() {
    const Sql::Rows r = Sql::select(QStringLiteral("SELECT CAST(SERVERPROPERTY('InstanceDefaultBackupPath') AS NVARCHAR(260)) AS p"));
    QString dir = r.rows.isEmpty() ? QString() : r.rows.first().value(QStringLiteral("p")).toString();
    if (dir.isEmpty()) dir = QStringLiteral("C:\\Backup\\");
    if (!dir.endsWith(QLatin1Char('\\'))) dir += QLatin1Char('\\');
    return dir + QStringLiteral("PayrollPro_%1.bak").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
}

Result AdminService::backupDatabase(const QString& path) {
    if (Result g = need(QStringLiteral("settings.manage")); !g.ok) return g;
    static const QRegularExpression ok(QStringLiteral("^[A-Za-z]:\\\\[A-Za-z0-9 _.\\-\\\\]{1,200}\\.bak$"));
    if (!ok.match(path).hasMatch()) return invalid(QStringLiteral("Path harus berbentuk C:\\folder\\nama.bak (huruf, angka, spasi, titik, strip, garis bawah)."));
    // BACKUP tidak menerima parameter untuk nama berkas; path sudah divalidasi ketat di atas dan tanda kutip tidak mungkin ada.
    // Tanpa COMPRESSION: opsi itu tidak didukung SQL Server Express.
    QString msg;
    if (!Sql::exec(QStringLiteral("BACKUP DATABASE PayrollPro TO DISK = N'%1' WITH CHECKSUM, INIT").arg(path), {}, &msg)) return dbFail(msg);
    // Verifikasi berkas yang baru dibuat; backup yang tidak bisa dibaca kembali tidak berguna.
    if (!Sql::exec(QStringLiteral("RESTORE VERIFYONLY FROM DISK = N'%1' WITH CHECKSUM").arg(path), {}, &msg)) {
        AuditService::log(QStringLiteral("BACKUP_GAGAL_VERIFIKASI"), QStringLiteral("Database"), QString(), path.left(250));
        return Result::fail(QStringLiteral("VERIFY_FAILED"), QStringLiteral("Backup dibuat tetapi verifikasi gagal. Jangan andalkan berkas ini: %1").arg(path));
    }
    AuditService::log(QStringLiteral("BACKUP"), QStringLiteral("Database"), QString(), path.left(250));
    return Result::success(QStringLiteral("Backup selesai dan terverifikasi: %1 (di komputer SQL Server).").arg(path));
}

} // namespace pp
