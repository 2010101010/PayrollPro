#pragma once
#include "utils/Result.h"
#include <QList>
#include <QString>

namespace pp {

struct LoginResult {
    Result result;
    bool mustChangePassword = false;
};

struct RegistrationData {
    QString username, fullName, email, phone, password, confirmPassword;
};

struct FirstAdminData {
    QString username, fullName, password, confirmPassword;
};

struct PendingUser {
    int userId = 0;
    QString username, fullName, email, phone;
    QString createdAtText;
};

struct UserRow {
    int userId = 0;
    QString username, fullName, email, roleCode, status, lastLoginText;
    int employeeId = 0;       // 0 = belum ditautkan ke data karyawan
    QString employeeLabel;    // "KODE - Nama" karyawan tertaut
};

struct EmployeeChoice {
    int employeeId = 0;
    QString label;
};

// Semua query memakai parameter (prepare/bind). Pesan ke pengguna tidak membocorkan detail SQL.
class AuthService {
public:
    static LoginResult login(const QString& username, const QString& password, const QString& clientIp = QString());
    static void logout();

    static Result registerUser(const RegistrationData& d);

    // Pengaturan awal: akun Admin bawaan skrip database masih berstatus password 'SETUP_REQUIRED'.
    // Pengguna pertama yang menjalankan aplikasi menentukan username, nama, dan password Admin.
    static bool adminSetupRequired();
    static Result setupFirstAdmin(const FirstAdminData& d);

    // Ganti password milik sendiri (sesi aktif). Dipakai juga untuk ganti password wajib setelah reset Admin.
    static Result changeOwnPassword(const QString& currentPassword, const QString& newPassword, const QString& confirmPassword);

    // Memerlukan permission user.approve pada sesi aktif.
    static QList<PendingUser> listPending(Result* status = nullptr);
    static Result approveUser(int userId);
    static Result rejectUser(int userId, const QString& reason);

    // Memerlukan permission user.manage.
    static QList<UserRow> listUsers(const QString& statusFilter, const QString& search, Result* status = nullptr);
    static Result setAccountActive(int userId, bool active);
    static Result changeRole(int userId, const QString& roleCode);   // ADMIN | STAF
    // Tautan akun <-> karyawan (dipakai halaman "milik sendiri": absensi, lembur, kasbon, slip gaji).
    // Pilihan = karyawan aktif yang belum tertaut ke akun lain.
    static QList<EmployeeChoice> linkableEmployees(int userId, Result* status = nullptr);
    static Result linkEmployee(int userId, int employeeId);          // employeeId 0 = lepas tautan
    // Reset oleh Admin: membuat password sementara (dikembalikan lewat temporaryPasswordOut, hanya sekali),
    // memaksa penggantian saat login berikutnya, membuka kunci akun, dan mencabut sesi aktif.
    static Result adminResetPassword(int userId, QString* temporaryPasswordOut);

    // Manajemen sesi: false bila sesi dicabut/kedaluwarsa/akun tidak lagi APPROVED.
    // extend=true memperpanjang masa berlaku (sliding timeout) dan dipanggil hanya jika ada aktivitas pengguna.
    static bool checkSession(bool extend);
};

} // namespace pp
