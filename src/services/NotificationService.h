#pragma once
#include "utils/Result.h"
#include <QList>
#include <QString>

namespace pp {

struct NotificationItem {
    qint64 id = 0;
    QString type, title, message, createdText;
    bool read = false;
};

// Notifikasi pribadi (mis. registrasi baru bagi Admin). Pengumuman global memakai tabel Announcements.
class NotificationService {
public:
    static int unreadCount();
    static QList<NotificationItem> recent(int limit = 10);
    static Result markAllRead();
};

} // namespace pp
