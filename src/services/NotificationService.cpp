#include "NotificationService.h"

#include "database/Database.h"
#include "security/SessionContext.h"
#include "utils/Format.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>

namespace pp {

int NotificationService::unreadCount() {
    const SessionContext& s = SessionContext::instance();
    if (!s.isAuthenticated()) return 0;
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM dbo.Notifications WHERE user_id = ? AND is_read = 0"));
    q.addBindValue(s.userId());
    return (q.exec() && q.next()) ? q.value(0).toInt() : 0;
}

QList<NotificationItem> NotificationService::recent(int limit) {
    QList<NotificationItem> out;
    const SessionContext& s = SessionContext::instance();
    if (!s.isAuthenticated()) return out;
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "SELECT TOP (?) notification_id, notif_type, title, ISNULL(message, N''), is_read, created_at "
        "FROM dbo.Notifications WHERE user_id = ? ORDER BY created_at DESC, notification_id DESC"));
    q.addBindValue(limit);
    q.addBindValue(s.userId());
    if (!q.exec()) { qWarning() << "Gagal memuat notifikasi:" << q.lastError().text(); return out; }
    while (q.next()) {
        NotificationItem n;
        n.id = q.value(0).toLongLong(); n.type = q.value(1).toString(); n.title = q.value(2).toString();
        n.message = q.value(3).toString(); n.read = q.value(4).toBool(); n.createdText = Fmt::utcToLocal(q.value(5));
        out.append(n);
    }
    return out;
}

Result NotificationService::markAllRead() {
    const SessionContext& s = SessionContext::instance();
    if (!s.isAuthenticated()) return Result::fail(QStringLiteral("AUTH"), QStringLiteral("Belum login."));
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("UPDATE dbo.Notifications SET is_read = 1, read_at = SYSUTCDATETIME() WHERE user_id = ? AND is_read = 0"));
    q.addBindValue(s.userId());
    if (!q.exec()) return Result::fail(QStringLiteral("DB_ERROR"), QStringLiteral("Gagal memperbarui notifikasi."));
    return Result::success();
}

} // namespace pp
