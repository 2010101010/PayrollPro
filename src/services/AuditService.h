#pragma once
#include <QString>

namespace pp {

class AuditService {
public:
    // userId < 0 -> pakai pengguna sesi aktif (atau NULL bila belum login).
    // Kegagalan menulis audit dicatat ke log aplikasi tetapi tidak membatalkan operasi pemanggil.
    static void log(const QString& action, const QString& entity = QString(), const QString& entityId = QString(),
                    const QString& description = QString(), int userId = -1, const QString& username = QString(),
                    const QString& ip = QString());
};

} // namespace pp
