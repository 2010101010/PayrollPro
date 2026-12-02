#pragma once
#include "database/Sql.h"
#include "security/SessionContext.h"
#include "services/AuditService.h"
#include "utils/Result.h"
#include <QDate>
#include <QTime>

namespace pp::Guard {

inline bool has(const QString& perm) { return SessionContext::instance().has(perm); }

// Pemeriksaan hak akses di lapisan service (bukan sekadar menyembunyikan menu).
inline Result need(const QString& perm) {
    if (has(perm)) return Result::success();
    AuditService::log(QStringLiteral("AKSES_DITOLAK"), QString(), QString(), QStringLiteral("Tanpa izin: %1").arg(perm));
    return Result::fail(QStringLiteral("FORBIDDEN"), QStringLiteral("Anda tidak memiliki hak akses untuk tindakan ini."));
}

inline Result dbFail(const QString& msg = QString()) {
    return Result::fail(QStringLiteral("DB_ERROR"),
        msg.isEmpty() ? QStringLiteral("Terjadi kesalahan pada database. Silakan coba lagi.") : msg);
}

inline Result invalid(const QString& msg) { return Result::fail(QStringLiteral("VALIDATION"), msg); }

// employee_id yang tertaut ke akun yang sedang login (0 bila akun belum ditautkan ke karyawan).
inline int myEmployeeId() {
    const Sql::Rows r = Sql::select(QStringLiteral("SELECT employee_id FROM dbo.Users WHERE user_id = ?"),
                                    {SessionContext::instance().userId()});
    return r.rows.isEmpty() ? 0 : r.rows.first().value(QStringLiteral("employee_id")).toInt();
}

inline void notifyAdmins(const QString& type, const QString& title, const QString& message,
                         const QString& refType, qint64 refId) {
    Sql::exec(QStringLiteral(
        "INSERT INTO dbo.Notifications (user_id, notif_type, title, message, reference_type, reference_id) "
        "SELECT u.user_id, ?, ?, ?, ?, ? FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id "
        "WHERE r.role_code = 'ADMIN' AND u.account_status = 'APPROVED'"),
        {type, title, message, refType, refId});
}

// Pola LIKE aman: karakter khusus T-SQL di-escape (nilai tetap dikirim sebagai parameter).
inline QString like(const QString& s) {
    QString t = s.trimmed();
    t.replace(QLatin1Char('['), QStringLiteral("[[]")).replace(QLatin1Char('%'), QStringLiteral("[%]"))
     .replace(QLatin1Char('_'), QStringLiteral("[_]"));
    return QLatin1Char('%') + t + QLatin1Char('%');
}

inline QString setting(const QString& key, const QString& def = QString()) {
    const Sql::Rows r = Sql::select(QStringLiteral("SELECT setting_value FROM dbo.CompanySettings WHERE setting_key = ?"), {key});
    return r.rows.isEmpty() ? def : r.rows.first().value(QStringLiteral("setting_value")).toString();
}

} // namespace pp::Guard
