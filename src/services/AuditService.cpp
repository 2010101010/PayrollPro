#include "AuditService.h"

#include "database/Database.h"
#include "security/SessionContext.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace pp {

void AuditService::log(const QString& action, const QString& entity, const QString& entityId,
                       const QString& description, int userId, const QString& username, const QString& ip) {
    const SessionContext& s = SessionContext::instance();
    const int uid = userId >= 0 ? userId : (s.isAuthenticated() ? s.userId() : 0);
    const QString uname = !username.isEmpty() ? username : s.username();

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "INSERT INTO dbo.AuditLogs (user_id, username, action_type, entity_name, entity_id, description, ip_address) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)"));
    q.addBindValue(uid > 0 ? QVariant(uid) : QVariant(QMetaType(QMetaType::Int)));
    q.addBindValue(uname.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(uname));
    q.addBindValue(action);
    q.addBindValue(entity.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(entity));
    q.addBindValue(entityId.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(entityId));
    q.addBindValue(description.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(description.left(300)));
    q.addBindValue(ip.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(ip));
    if (!q.exec()) qWarning() << "Gagal menulis audit log:" << q.lastError().text();
}

} // namespace pp
