#pragma once
#include <QString>

class QWidget;

namespace pp {

// Dialog terkait kredensial (tema gelap mengikuti QSS aplikasi).
class PasswordDialogs {
public:
    // Pengaturan awal: pengguna membuat username, nama lengkap, dan password Admin pertama.
    // false bila dibatalkan.
    static bool runFirstAdminSetup(QWidget* parent = nullptr);

    // Ganti password wajib (mis. setelah direset Admin). currentPassword = password yang baru dipakai login.
    // false bila dibatalkan.
    static bool runForcedChange(QWidget* parent, const QString& currentPassword);

    // Menampilkan password sementara hasil reset Admin (hanya sekali) dengan tombol salin.
    static void showTemporaryPassword(QWidget* parent, const QString& username, const QString& password);
};

} // namespace pp
