#pragma once
#include "core/AppConfig.h"
#include <QSqlDatabase>
#include <QString>

namespace pp {

// Satu koneksi bernama untuk thread UI. (QSqlDatabase tidak boleh dipakai lintas thread;
// thread lain harus membuat koneksi sendiri.)
class Database {
public:
    static bool open(const DatabaseConfig& cfg, QString* error);
    static bool ensureOpen(QString* error = nullptr);   // sambung ulang bila koneksi putus
    static QSqlDatabase db();
    static void close();
};

} // namespace pp
