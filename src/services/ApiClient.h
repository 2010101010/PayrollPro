#pragma once
#include "core/AppConfig.h"
#include "utils/Result.h"

#include <QList>
#include <QString>
#include <QVariantMap>

namespace pp {

// Klien HTTPS ke PayrollPro.Api (Qt Network). Pemanggilan bersifat blocking singkat dengan timeout
// (event loop lokal) agar cocok dengan service sinkron yang sudah ada.
class ApiClient {
public:
    static void configure(const ApiConfig& cfg);
    static bool enabled();

    // POST /api/attendance/scan. 'message' diisi pesan sukses dari server.
    static Result scan(const QString& token, QString* message, const QString& dailyToken = QString());
    // GET /api/attendance/today -> daftar pindaian terbaru (time, type, name, device).
    static QList<QVariantMap> today(Result* st);
};

} // namespace pp
