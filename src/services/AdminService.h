#pragma once
#include "services/HrService.h"

namespace pp {

struct Broadcast { qint64 id = 0; QString title, message; int seconds = 10; };

// Audit log, pengaturan, customer service, pengumuman.
class AdminService {
public:
    static QList<QVariantMap> auditLogs(const QString& search, const QString& category, const QString& range, Result* st);

    static QList<QVariantMap> settings(const QString& group, Result* st);
    static Result updateSetting(const QString& key, const QString& value);

    static Result sendMessage(const QString& category, const QString& subject, const QString& body);
    static QList<QVariantMap> messages(const QString& search, const QString& category, Result* st);
    static Result replyMessage(qint64 id, const QString& reply);
    static Result closeMessage(qint64 id);

    static Result sendAnnouncement(const QString& title, const QString& message);
    static QList<QVariantMap> announcements(Result* st);
    static Result deleteAnnouncement(qint64 id);
    // Pengumuman yang belum ditampilkan kepada pengguna ini (juga untuk pengguna yang baru login setelah offline).
    static QList<Broadcast> pendingBroadcasts();
    static void markDelivered(qint64 id);

    static QString defaultBackupPath();   // folder backup bawaan instance SQL Server + nama berkas bertanggal
    static Result backupDatabase(const QString& path);
};

} // namespace pp
