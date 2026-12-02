#include "AuthService.h"

#include "database/Database.h"
#include "database/Sql.h"
#include "security/PasswordHasher.h"
#include "security/SessionContext.h"
#include "services/AuditService.h"
#include "utils/Format.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QRegularExpression>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QSysInfo>
#include <QVariant>

namespace pp {

namespace {

const QString kSetupSentinel = QStringLiteral("SETUP_REQUIRED");

Result dbFail(const QSqlQuery& q) {
    qWarning() << "Kesalahan database:" << q.lastError().text();   // detail hanya ke log, bukan ke pengguna
    return Result::fail(QStringLiteral("DB_ERROR"),
                        QStringLiteral("Terjadi kesalahan pada database. Silakan coba lagi atau hubungi administrator."));
}

int settingInt(const QString& key, int def) {
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("SELECT setting_value FROM dbo.CompanySettings WHERE setting_key = ?"));
    q.addBindValue(key);
    if (q.exec() && q.next()) {
        bool ok = false;
        const int v = q.value(0).toString().toInt(&ok);
        if (ok) return v;
    }
    return def;
}

// Hash tiruan agar waktu respons untuk username tidak dikenal mirip dengan username yang ada.
const QString& dummyHash() {
    static const QString h = PasswordHasher::hash(QStringLiteral("dummy-password-for-timing"));
    return h;
}

Result forbidden(const QString& action) {
    AuditService::log(QStringLiteral("AKSES_DITOLAK"), QString(), QString(), action);
    return Result::fail(QStringLiteral("FORBIDDEN"), QStringLiteral("Anda tidak memiliki hak akses untuk tindakan ini."));
}

bool rollbackFalse(QSqlDatabase& db) { db.rollback(); return false; }

} // namespace

// ---------------------------------------------------------------------------------------------
LoginResult AuthService::login(const QString& usernameIn, const QString& password, const QString& clientIp) {
    const QString username = usernameIn.trimmed();
    if (username.isEmpty() || password.isEmpty())
        return {Result::fail(QStringLiteral("VALIDATION"), QStringLiteral("Username dan password wajib diisi.")), false};

    QString connErr;
    if (!Database::ensureOpen(&connErr))
        return {Result::fail(QStringLiteral("DB_UNAVAILABLE"), QStringLiteral("Tidak dapat terhubung ke database.")), false};

    const QString badCreds = QStringLiteral("Username atau password salah.");

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "SELECT u.user_id, u.password_hash, u.full_name, u.account_status, u.must_change_password, "
        "       u.failed_login_count, CASE WHEN u.locked_until > SYSUTCDATETIME() THEN 1 ELSE 0 END AS is_locked, "
        "       r.role_code, u.role_id, u.username "
        "FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id WHERE u.username = ?"));
    q.addBindValue(username);
    if (!q.exec()) return {dbFail(q), false};

    if (!q.next()) {
        PasswordHasher::verify(password, dummyHash());
        AuditService::log(QStringLiteral("LOGIN_GAGAL"), QStringLiteral("Users"), QString(),
                          QStringLiteral("Username tidak dikenal"), 0, username.left(50), clientIp);
        return {Result::fail(QStringLiteral("BAD_CREDENTIALS"), badCreds), false};
    }

    const int userId = q.value(0).toInt();
    const QString storedHash = q.value(1).toString();
    const QString fullName = q.value(2).toString();
    const QString status = q.value(3).toString();
    const bool mustChange = q.value(4).toBool();
    const bool locked = q.value(6).toInt() == 1;
    const QString roleCode = q.value(7).toString();
    const int roleId = q.value(8).toInt();
    const QString canonicalName = q.value(9).toString();

    if (storedHash == kSetupSentinel)
        return {Result::fail(QStringLiteral("SETUP_REQUIRED"),
                             QStringLiteral("Password akun ini belum diatur. Lakukan pengaturan awal terlebih dahulu.")), false};

    if (locked) {
        AuditService::log(QStringLiteral("LOGIN_DITOLAK"), QStringLiteral("Users"), QString::number(userId),
                          QStringLiteral("Akun terkunci sementara"), userId, canonicalName, clientIp);
        return {Result::fail(QStringLiteral("LOCKED"),
                             QStringLiteral("Akun dikunci sementara karena terlalu banyak percobaan gagal. Coba lagi beberapa menit lagi.")), false};
    }

    if (!PasswordHasher::verify(password, storedHash)) {
        const int maxFailed = settingInt(QStringLiteral("MAX_FAILED_LOGINS"), 5);
        const int lockMin = settingInt(QStringLiteral("LOCKOUT_MINUTES"), 15);
        QSqlQuery u(Database::db());
        u.prepare(QStringLiteral(
            "UPDATE dbo.Users SET "
            " locked_until = CASE WHEN failed_login_count + 1 >= ? THEN DATEADD(MINUTE, ?, SYSUTCDATETIME()) ELSE locked_until END, "
            " failed_login_count = CASE WHEN failed_login_count + 1 >= ? THEN 0 ELSE failed_login_count + 1 END "
            "WHERE user_id = ?"));
        u.addBindValue(maxFailed); u.addBindValue(lockMin); u.addBindValue(maxFailed); u.addBindValue(userId);
        if (!u.exec()) qWarning() << "Gagal memperbarui hitungan login gagal:" << u.lastError().text();
        AuditService::log(QStringLiteral("LOGIN_GAGAL"), QStringLiteral("Users"), QString::number(userId),
                          QStringLiteral("Password salah"), userId, canonicalName, clientIp);
        return {Result::fail(QStringLiteral("BAD_CREDENTIALS"), badCreds), false};
    }

    // Password benar -> baru periksa status akun.
    if (status != QLatin1String("APPROVED")) {
        QString msg;
        if (status == QLatin1String("PENDING"))
            msg = QStringLiteral("Akun Anda masih menunggu persetujuan Admin.");
        else if (status == QLatin1String("REJECTED"))
            msg = QStringLiteral("Pendaftaran akun Anda ditolak. Hubungi Admin untuk informasi lebih lanjut.");
        else
            msg = QStringLiteral("Akun Anda dinonaktifkan. Hubungi Admin.");
        AuditService::log(QStringLiteral("LOGIN_DITOLAK"), QStringLiteral("Users"), QString::number(userId),
                          QStringLiteral("Status akun: %1").arg(status), userId, canonicalName, clientIp);
        return {Result::fail(QStringLiteral("ACCOUNT_%1").arg(status), msg), false};
    }

    // Peningkatan hash otomatis bila parameter lama.
    if (PasswordHasher::needsRehash(storedHash)) {
        QSqlQuery rh(Database::db());
        rh.prepare(QStringLiteral("UPDATE dbo.Users SET password_hash = ? WHERE user_id = ?"));
        rh.addBindValue(PasswordHasher::hash(password)); rh.addBindValue(userId);
        rh.exec();
    }

    // Buat sesi. Hanya hash SHA-256 token yang disimpan.
    const QByteArray token = PasswordHasher::randomBytes(32);
    const QString tokenHash = QString::fromLatin1(QCryptographicHash::hash(token, QCryptographicHash::Sha256).toHex());
    const int timeout = settingInt(QStringLiteral("SESSION_TIMEOUT_MINUTES"), 60);

    QSqlDatabase db = Database::db();
    if (!db.transaction()) return {dbFail(QSqlQuery(db)), false};

    QSqlQuery s(db);
    s.prepare(QStringLiteral(
        "INSERT INTO dbo.UserSessions (user_id, token_hash, ip_address, device_info, expires_at, last_seen_at) "
        "VALUES (?, ?, ?, ?, DATEADD(MINUTE, ?, SYSUTCDATETIME()), SYSUTCDATETIME())"));
    s.addBindValue(userId); s.addBindValue(tokenHash);
    s.addBindValue(clientIp.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(clientIp));
    s.addBindValue(QSysInfo::prettyProductName().left(200));
    s.addBindValue(timeout);
    if (!s.exec()) { rollbackFalse(db); return {dbFail(s), false}; }

    QSqlQuery u(db);
    u.prepare(QStringLiteral("UPDATE dbo.Users SET failed_login_count = 0, locked_until = NULL, last_login_at = SYSUTCDATETIME() WHERE user_id = ?"));
    u.addBindValue(userId);
    if (!u.exec()) { rollbackFalse(db); return {dbFail(u), false}; }

    QSet<QString> perms;
    QSqlQuery p(db);
    p.prepare(QStringLiteral(
        "SELECT p.permission_code FROM dbo.RolePermissions rp "
        "JOIN dbo.Permissions p ON p.permission_id = rp.permission_id WHERE rp.role_id = ?"));
    p.addBindValue(roleId);
    if (!p.exec()) { rollbackFalse(db); return {dbFail(p), false}; }
    while (p.next()) perms.insert(p.value(0).toString());

    if (!db.commit()) { rollbackFalse(db); return {dbFail(QSqlQuery(db)), false}; }

    SessionContext::instance().begin(userId, canonicalName, fullName, roleCode, perms, tokenHash);
    AuditService::log(QStringLiteral("LOGIN"), QStringLiteral("Users"), QString::number(userId),
                      QStringLiteral("Login berhasil"), userId, canonicalName, clientIp);
    return {Result::success(), mustChange};
}

void AuthService::logout() {
    SessionContext& s = SessionContext::instance();
    if (!s.isAuthenticated()) return;
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("UPDATE dbo.UserSessions SET revoked_at = SYSUTCDATETIME() WHERE token_hash = ? AND revoked_at IS NULL"));
    q.addBindValue(s.sessionTokenHash());
    q.exec();
    AuditService::log(QStringLiteral("LOGOUT"), QStringLiteral("Users"), QString::number(s.userId()), QStringLiteral("Logout"));
    s.clear();
}

// ---------------------------------------------------------------------------------------------
Result AuthService::registerUser(const RegistrationData& d) {
    const QString username = d.username.trimmed();
    const QString fullName = d.fullName.trimmed();
    const QString email = d.email.trimmed();
    const QString phone = d.phone.trimmed();

    static const QRegularExpression userRe(QStringLiteral("^[A-Za-z0-9._-]{4,30}$"));
    static const QRegularExpression emailRe(QStringLiteral("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$"));
    static const QRegularExpression phoneRe(QStringLiteral("^[0-9+\\-\\s]{6,25}$"));

    auto bad = [](const QString& m) { return Result::fail(QStringLiteral("VALIDATION"), m); };
    if (!userRe.match(username).hasMatch())
        return bad(QStringLiteral("Username 4-30 karakter: huruf, angka, titik, garis bawah, atau strip."));
    if (fullName.size() < 3 || fullName.size() > 150) return bad(QStringLiteral("Nama lengkap 3-150 karakter."));
    if (!email.isEmpty() && (email.size() > 150 || !emailRe.match(email).hasMatch())) return bad(QStringLiteral("Format email tidak valid."));
    if (!phone.isEmpty() && !phoneRe.match(phone).hasMatch()) return bad(QStringLiteral("Format nomor telepon tidak valid."));
    if (d.password != d.confirmPassword) return bad(QStringLiteral("Konfirmasi password tidak sama."));
    const QString pwErr = PasswordHasher::validateStrength(d.password);
    if (!pwErr.isEmpty()) return bad(pwErr);

    if (!Database::ensureOpen())
        return Result::fail(QStringLiteral("DB_UNAVAILABLE"), QStringLiteral("Tidak dapat terhubung ke database."));

    const QString hash = PasswordHasher::hash(d.password);   // dihitung di luar transaksi (mahal)

    QSqlDatabase db = Database::db();
    if (!db.transaction()) return dbFail(QSqlQuery(db));

    QSqlQuery chk(db);
    chk.prepare(QStringLiteral("SELECT username, email FROM dbo.Users WITH (UPDLOCK, HOLDLOCK) WHERE username = ? OR (? <> N'' AND email = ?)"));
    chk.addBindValue(username); chk.addBindValue(email); chk.addBindValue(email);
    if (!chk.exec()) { db.rollback(); return dbFail(chk); }
    if (chk.next()) {
        db.rollback();
        return Result::fail(QStringLiteral("DUPLICATE"), QStringLiteral("Username atau email sudah digunakan."));
    }

    QSqlQuery ins(db);
    ins.prepare(QStringLiteral(
        "INSERT INTO dbo.Users (username, password_hash, full_name, email, phone, role_id, account_status) "
        "VALUES (?, ?, ?, ?, ?, (SELECT role_id FROM dbo.Roles WHERE role_code = 'STAF'), 'PENDING')"));
    ins.addBindValue(username); ins.addBindValue(hash); ins.addBindValue(fullName);
    ins.addBindValue(email.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(email));
    ins.addBindValue(phone.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(phone));
    if (!ins.exec()) { db.rollback(); return dbFail(ins); }

    // Ambil id (tabel punya trigger, jadi OUTPUT tanpa INTO tidak boleh dipakai).
    QSqlQuery idq(db);
    idq.prepare(QStringLiteral("SELECT user_id FROM dbo.Users WHERE username = ?"));
    idq.addBindValue(username);
    if (!idq.exec() || !idq.next()) { db.rollback(); return dbFail(idq); }
    const int newId = idq.value(0).toInt();

    // Notifikasi ke semua Admin aktif.
    QSqlQuery n(db);
    n.prepare(QStringLiteral(
        "INSERT INTO dbo.Notifications (user_id, notif_type, title, message, reference_type, reference_id) "
        "SELECT u.user_id, 'REGISTRASI_BARU', N'Registrasi akun baru', ?, 'USER', ? "
        "FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id "
        "WHERE r.role_code = 'ADMIN' AND u.account_status = 'APPROVED'"));
    n.addBindValue(QStringLiteral("%1 (%2) menunggu persetujuan.").arg(fullName, username));
    n.addBindValue(newId);
    if (!n.exec()) { db.rollback(); return dbFail(n); }

    AuditService::log(QStringLiteral("REGISTRASI"), QStringLiteral("Users"), QString::number(newId),
                      QStringLiteral("Registrasi akun baru (PENDING)"), newId, username);
    if (!db.commit()) { db.rollback(); return dbFail(QSqlQuery(db)); }

    return Result::success(QStringLiteral("Registrasi berhasil. Akun Anda menunggu persetujuan Admin sebelum dapat digunakan."));
}

// ---------------------------------------------------------------------------------------------
bool AuthService::adminSetupRequired() {
    if (!Database::ensureOpen()) return false;
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id "
        "WHERE r.role_code = 'ADMIN' AND u.password_hash = ?"));
    q.addBindValue(kSetupSentinel);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

Result AuthService::setupFirstAdmin(const FirstAdminData& d) {
    const QString username = d.username.trimmed();
    const QString fullName = d.fullName.trimmed();

    static const QRegularExpression userRe(QStringLiteral("^[A-Za-z0-9._-]{4,30}$"));
    auto bad = [](const QString& m) { return Result::fail(QStringLiteral("VALIDATION"), m); };
    if (!userRe.match(username).hasMatch())
        return bad(QStringLiteral("Username 4-30 karakter: huruf, angka, titik, garis bawah, atau strip."));
    if (fullName.size() < 3 || fullName.size() > 150) return bad(QStringLiteral("Nama lengkap 3-150 karakter."));
    if (d.password != d.confirmPassword) return bad(QStringLiteral("Konfirmasi password tidak sama."));
    const QString pwErr = PasswordHasher::validateStrength(d.password);
    if (!pwErr.isEmpty()) return bad(pwErr);
    if (d.password.contains(username, Qt::CaseInsensitive))
        return bad(QStringLiteral("Password tidak boleh mengandung username."));

    if (!Database::ensureOpen())
        return Result::fail(QStringLiteral("DB_UNAVAILABLE"), QStringLiteral("Tidak dapat terhubung ke database."));

    const QString hash = PasswordHasher::hash(d.password);

    // Username tidak boleh dipakai akun lain (akun yang sedang disiapkan boleh memakai namanya sendiri).
    QSqlQuery chk(Database::db());
    chk.prepare(QStringLiteral("SELECT COUNT(*) FROM dbo.Users WHERE username = ? AND password_hash <> ?"));
    chk.addBindValue(username); chk.addBindValue(kSetupSentinel);
    if (!chk.exec() || !chk.next()) return dbFail(chk);
    if (chk.value(0).toInt() > 0) return Result::fail(QStringLiteral("DUPLICATE"), QStringLiteral("Username sudah digunakan."));

    // Atomik: hanya berhasil sekali, selama akun Admin bawaan masih SETUP_REQUIRED.
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "UPDATE dbo.Users SET username = ?, full_name = ?, password_hash = ?, must_change_password = 0, "
        "       failed_login_count = 0, locked_until = NULL "
        "WHERE password_hash = ? AND user_id = ("
        "  SELECT TOP 1 u.user_id FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id "
        "  WHERE r.role_code = 'ADMIN' AND u.password_hash = ? ORDER BY u.user_id)"));
    q.addBindValue(username); q.addBindValue(fullName); q.addBindValue(hash);
    q.addBindValue(kSetupSentinel); q.addBindValue(kSetupSentinel);
    if (!q.exec()) return dbFail(q);
    if (q.numRowsAffected() != 1)
        return Result::fail(QStringLiteral("ALREADY_SETUP"), QStringLiteral("Akun Admin sudah pernah diatur."));
    AuditService::log(QStringLiteral("ADMIN_SETUP"), QStringLiteral("Users"), QString(),
                      QStringLiteral("Akun Admin awal dibuat"), 0, username);
    return Result::success(QStringLiteral("Akun Admin berhasil dibuat. Silakan login."));
}

Result AuthService::changeOwnPassword(const QString& currentPassword, const QString& newPassword, const QString& confirmPassword) {
    const SessionContext& s = SessionContext::instance();
    if (!s.isAuthenticated())
        return Result::fail(QStringLiteral("UNAUTHENTICATED"), QStringLiteral("Sesi tidak valid. Silakan login ulang."));
    if (newPassword != confirmPassword)
        return Result::fail(QStringLiteral("VALIDATION"), QStringLiteral("Konfirmasi password tidak sama."));
    const QString err = PasswordHasher::validateStrength(newPassword);
    if (!err.isEmpty()) return Result::fail(QStringLiteral("VALIDATION"), err);
    if (newPassword == currentPassword)
        return Result::fail(QStringLiteral("VALIDATION"), QStringLiteral("Password baru harus berbeda dari password saat ini."));
    if (newPassword.contains(s.username(), Qt::CaseInsensitive))
        return Result::fail(QStringLiteral("VALIDATION"), QStringLiteral("Password tidak boleh mengandung username."));

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("SELECT password_hash FROM dbo.Users WHERE user_id = ?"));
    q.addBindValue(s.userId());
    if (!q.exec()) return dbFail(q);
    if (!q.next() || !PasswordHasher::verify(currentPassword, q.value(0).toString()))
        return Result::fail(QStringLiteral("BAD_CREDENTIALS"), QStringLiteral("Password saat ini salah."));

    QSqlQuery u(Database::db());
    u.prepare(QStringLiteral("UPDATE dbo.Users SET password_hash = ?, must_change_password = 0 WHERE user_id = ?"));
    u.addBindValue(PasswordHasher::hash(newPassword)); u.addBindValue(s.userId());
    if (!u.exec()) return dbFail(u);

    // Cabut sesi lain milik akun ini; sesi yang sedang dipakai tetap berlaku.
    QSqlQuery r(Database::db());
    r.prepare(QStringLiteral("UPDATE dbo.UserSessions SET revoked_at = SYSUTCDATETIME() "
                             "WHERE user_id = ? AND token_hash <> ? AND revoked_at IS NULL"));
    r.addBindValue(s.userId()); r.addBindValue(s.sessionTokenHash());
    r.exec();

    AuditService::log(QStringLiteral("PASSWORD_CHANGE"), QStringLiteral("Users"), QString::number(s.userId()),
                      QStringLiteral("Password diganti oleh pemilik akun"));
    return Result::success(QStringLiteral("Password berhasil diganti."));
}

// ---------------------------------------------------------------------------------------------
QList<PendingUser> AuthService::listPending(Result* status) {
    QList<PendingUser> out;
    if (!SessionContext::instance().has(QStringLiteral("user.approve"))) {
        if (status) *status = forbidden(QStringLiteral("Melihat daftar registrasi PENDING"));
        return out;
    }
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "SELECT user_id, username, full_name, ISNULL(email, N''), ISNULL(phone, ''), "
        "       CONVERT(NVARCHAR(19), created_at, 120) "
        "FROM dbo.Users WHERE account_status = 'PENDING' ORDER BY created_at"));
    if (!q.exec()) { if (status) *status = dbFail(q); return out; }
    while (q.next()) {
        PendingUser u;
        u.userId = q.value(0).toInt(); u.username = q.value(1).toString(); u.fullName = q.value(2).toString();
        u.email = q.value(3).toString(); u.phone = q.value(4).toString(); u.createdAtText = q.value(5).toString();
        out.append(u);
    }
    if (status) *status = Result::success();
    return out;
}

Result AuthService::approveUser(int userId) {
    const SessionContext& s = SessionContext::instance();
    if (!s.has(QStringLiteral("user.approve"))) return forbidden(QStringLiteral("Menyetujui akun"));

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "UPDATE dbo.Users SET account_status = 'APPROVED', approved_by = ?, approved_at = SYSUTCDATETIME(), rejection_reason = NULL "
        "WHERE user_id = ? AND account_status = 'PENDING'"));
    q.addBindValue(s.userId()); q.addBindValue(userId);
    if (!q.exec()) return dbFail(q);
    if (q.numRowsAffected() != 1)
        return Result::fail(QStringLiteral("NOT_PENDING"), QStringLiteral("Akun tidak ditemukan atau sudah diproses."));
    AuditService::log(QStringLiteral("APPROVE"), QStringLiteral("Users"), QString::number(userId), QStringLiteral("Registrasi disetujui"));
    return Result::success(QStringLiteral("Akun disetujui."));
}

Result AuthService::rejectUser(int userId, const QString& reason) {
    const SessionContext& s = SessionContext::instance();
    if (!s.has(QStringLiteral("user.approve"))) return forbidden(QStringLiteral("Menolak akun"));

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "UPDATE dbo.Users SET account_status = 'REJECTED', approved_by = ?, approved_at = SYSUTCDATETIME(), rejection_reason = ? "
        "WHERE user_id = ? AND account_status = 'PENDING'"));
    q.addBindValue(s.userId());
    q.addBindValue(reason.trimmed().isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(reason.trimmed().left(250)));
    q.addBindValue(userId);
    if (!q.exec()) return dbFail(q);
    if (q.numRowsAffected() != 1)
        return Result::fail(QStringLiteral("NOT_PENDING"), QStringLiteral("Akun tidak ditemukan atau sudah diproses."));
    AuditService::log(QStringLiteral("REJECT"), QStringLiteral("Users"), QString::number(userId), QStringLiteral("Registrasi ditolak"));
    return Result::success(QStringLiteral("Akun ditolak."));
}


// ---------------------------------------------------------------------------------------------
namespace {
int otherActiveAdmins(int excludeUserId) {
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id "
        "WHERE r.role_code = 'ADMIN' AND u.account_status = 'APPROVED' AND u.user_id <> ?"));
    q.addBindValue(excludeUserId);
    return (q.exec() && q.next()) ? q.value(0).toInt() : 0;
}
void revokeSessions(int userId) {
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("UPDATE dbo.UserSessions SET revoked_at = SYSUTCDATETIME() WHERE user_id = ? AND revoked_at IS NULL"));
    q.addBindValue(userId);
    q.exec();
}
} // namespace

QList<UserRow> AuthService::listUsers(const QString& statusFilter, const QString& search, Result* status) {
    QList<UserRow> out;
    if (!SessionContext::instance().has(QStringLiteral("user.manage"))) {
        if (status) *status = forbidden(QStringLiteral("Melihat daftar akun"));
        return out;
    }
    QString like = search.trimmed();
    like.replace(QLatin1Char('['), QStringLiteral("[[]")).replace(QLatin1Char('%'), QStringLiteral("[%]"))
        .replace(QLatin1Char('_'), QStringLiteral("[_]"));
    like = QLatin1Char('%') + like + QLatin1Char('%');

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "SELECT TOP 500 u.user_id, u.username, u.full_name, ISNULL(u.email, N''), r.role_code, u.account_status, u.last_login_at, "
        "       ISNULL(u.employee_id, 0), ISNULL(e.employee_code + N' - ' + e.full_name, N'') "
        "FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id "
        "LEFT JOIN dbo.Employees e ON e.employee_id = u.employee_id "
        "WHERE (? = '' OR u.account_status = ?) "
        "  AND (? = N'' OR u.username LIKE ? OR u.full_name LIKE ? OR u.email LIKE ?) "
        "ORDER BY u.created_at DESC"));
    q.addBindValue(Sql::text(statusFilter)); q.addBindValue(Sql::text(statusFilter));
    q.addBindValue(search.trimmed()); q.addBindValue(like); q.addBindValue(like); q.addBindValue(like);
    if (!q.exec()) { if (status) *status = dbFail(q); return out; }
    while (q.next()) {
        UserRow r;
        r.userId = q.value(0).toInt(); r.username = q.value(1).toString(); r.fullName = q.value(2).toString();
        r.email = q.value(3).toString(); r.roleCode = q.value(4).toString(); r.status = q.value(5).toString();
        r.lastLoginText = q.value(6).isNull() ? QStringLiteral("Belum pernah") : Fmt::utcToLocal(q.value(6));
        r.employeeId = q.value(7).toInt(); r.employeeLabel = q.value(8).toString();
        out.append(r);
    }
    if (status) *status = Result::success();
    return out;
}

Result AuthService::setAccountActive(int userId, bool active) {
    const SessionContext& s = SessionContext::instance();
    if (!s.has(QStringLiteral("user.manage"))) return forbidden(QStringLiteral("Mengubah status aktif akun"));
    if (userId == s.userId())
        return Result::fail(QStringLiteral("SELF"), QStringLiteral("Anda tidak dapat menonaktifkan akun Anda sendiri."));

    if (!active) {
        QSqlQuery r(Database::db());
        r.prepare(QStringLiteral("SELECT r.role_code FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id WHERE u.user_id = ?"));
        r.addBindValue(userId);
        if (r.exec() && r.next() && r.value(0).toString() == QLatin1String("ADMIN") && otherActiveAdmins(userId) < 1)
            return Result::fail(QStringLiteral("LAST_ADMIN"), QStringLiteral("Tidak dapat menonaktifkan Admin terakhir."));
    }

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("UPDATE dbo.Users SET account_status = ? WHERE user_id = ? AND account_status = ?"));
    q.addBindValue(active ? QStringLiteral("APPROVED") : QStringLiteral("INACTIVE"));
    q.addBindValue(userId);
    q.addBindValue(active ? QStringLiteral("INACTIVE") : QStringLiteral("APPROVED"));
    if (!q.exec()) return dbFail(q);
    if (q.numRowsAffected() != 1)
        return Result::fail(QStringLiteral("STATE"), QStringLiteral("Status akun tidak dapat diubah dari kondisi saat ini."));
    if (!active) revokeSessions(userId);
    AuditService::log(active ? QStringLiteral("ACTIVATE") : QStringLiteral("DEACTIVATE"), QStringLiteral("Users"),
                      QString::number(userId), active ? QStringLiteral("Akun diaktifkan") : QStringLiteral("Akun dinonaktifkan"));
    return Result::success(active ? QStringLiteral("Akun diaktifkan.") : QStringLiteral("Akun dinonaktifkan."));
}

Result AuthService::changeRole(int userId, const QString& roleCode) {
    const SessionContext& s = SessionContext::instance();
    if (!s.has(QStringLiteral("user.manage"))) return forbidden(QStringLiteral("Mengubah role"));
    if (roleCode != QLatin1String("ADMIN") && roleCode != QLatin1String("STAF"))
        return Result::fail(QStringLiteral("VALIDATION"), QStringLiteral("Role tidak valid."));
    if (userId == s.userId())
        return Result::fail(QStringLiteral("SELF"), QStringLiteral("Anda tidak dapat mengubah role akun Anda sendiri."));

    QSqlQuery cur(Database::db());
    cur.prepare(QStringLiteral("SELECT r.role_code FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id WHERE u.user_id = ?"));
    cur.addBindValue(userId);
    if (!cur.exec() || !cur.next())
        return Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Akun tidak ditemukan."));
    const QString oldRole = cur.value(0).toString();
    if (oldRole == roleCode) return Result::success(QStringLiteral("Role tidak berubah."));
    if (oldRole == QLatin1String("ADMIN") && otherActiveAdmins(userId) < 1)
        return Result::fail(QStringLiteral("LAST_ADMIN"), QStringLiteral("Tidak dapat menurunkan Admin terakhir."));

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("UPDATE dbo.Users SET role_id = (SELECT role_id FROM dbo.Roles WHERE role_code = ?) WHERE user_id = ?"));
    q.addBindValue(roleCode); q.addBindValue(userId);
    if (!q.exec()) return dbFail(q);
    revokeSessions(userId);   // hak akses baru berlaku pada login berikutnya
    AuditService::log(QStringLiteral("ROLE_CHANGE"), QStringLiteral("Users"), QString::number(userId),
                      QStringLiteral("Role %1 -> %2").arg(oldRole, roleCode));
    return Result::success(QStringLiteral("Role diubah. Pengguna perlu login ulang."));
}

QList<EmployeeChoice> AuthService::linkableEmployees(int userId, Result* status) {
    QList<EmployeeChoice> out;
    if (!SessionContext::instance().has(QStringLiteral("user.manage"))) {
        if (status) *status = forbidden(QStringLiteral("Melihat daftar karyawan untuk ditautkan"));
        return out;
    }
    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral(
        "SELECT e.employee_id, e.employee_code + N' - ' + e.full_name FROM dbo.Employees e "
        "WHERE e.is_active = 1 AND NOT EXISTS (SELECT 1 FROM dbo.Users u WHERE u.employee_id = e.employee_id AND u.user_id <> ?) "
        "ORDER BY e.full_name"));
    q.addBindValue(userId);
    if (!q.exec()) { if (status) *status = dbFail(q); return out; }
    while (q.next()) out.append({q.value(0).toInt(), q.value(1).toString()});
    if (status) *status = Result::success();
    return out;
}

Result AuthService::linkEmployee(int userId, int employeeId) {
    if (!SessionContext::instance().has(QStringLiteral("user.manage"))) return forbidden(QStringLiteral("Menautkan akun ke karyawan"));

    if (employeeId > 0) {
        QSqlQuery chk(Database::db());
        chk.prepare(QStringLiteral(
            "SELECT (SELECT COUNT(*) FROM dbo.Employees WHERE employee_id = ? AND is_active = 1), "
            "       (SELECT COUNT(*) FROM dbo.Users WHERE employee_id = ? AND user_id <> ?)"));
        chk.addBindValue(employeeId); chk.addBindValue(employeeId); chk.addBindValue(userId);
        if (!chk.exec() || !chk.next()) return dbFail(chk);
        if (chk.value(0).toInt() == 0)
            return Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Karyawan tidak ditemukan atau tidak aktif."));
        if (chk.value(1).toInt() > 0)
            return Result::fail(QStringLiteral("STATE"), QStringLiteral("Karyawan ini sudah tertaut ke akun lain."));
    }

    QSqlQuery q(Database::db());
    q.prepare(QStringLiteral("UPDATE dbo.Users SET employee_id = ? WHERE user_id = ?"));
    q.addBindValue(employeeId > 0 ? QVariant(employeeId) : QVariant(QMetaType(QMetaType::Int)));
    q.addBindValue(userId);
    if (!q.exec()) return dbFail(q);
    if (q.numRowsAffected() != 1) return Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Akun tidak ditemukan."));
    AuditService::log(QStringLiteral("UPDATE"), QStringLiteral("Users"), QString::number(userId),
                      employeeId > 0 ? QStringLiteral("Akun ditautkan ke karyawan id %1").arg(employeeId)
                                     : QStringLiteral("Tautan karyawan dilepas"));
    return Result::success(employeeId > 0 ? QStringLiteral("Akun ditautkan. Pengguna cukup menekan Coba lagi atau memuat ulang halaman.")
                                          : QStringLiteral("Tautan karyawan dilepas."));
}

Result AuthService::adminResetPassword(int userId, QString* temporaryPasswordOut) {
    const SessionContext& s = SessionContext::instance();
    if (!s.has(QStringLiteral("user.manage"))) return forbidden(QStringLiteral("Reset password akun"));
    if (userId == s.userId())
        return Result::fail(QStringLiteral("SELF"), QStringLiteral("Untuk akun sendiri, gunakan fitur ganti password."));

    QSqlQuery chk(Database::db());
    chk.prepare(QStringLiteral("SELECT username, account_status FROM dbo.Users WHERE user_id = ?"));
    chk.addBindValue(userId);
    if (!chk.exec()) return dbFail(chk);
    if (!chk.next()) return Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Akun tidak ditemukan."));
    const QString target = chk.value(0).toString();
    const QString status = chk.value(1).toString();
    if (status != QLatin1String("APPROVED") && status != QLatin1String("INACTIVE"))
        return Result::fail(QStringLiteral("STATE"), QStringLiteral("Password hanya dapat direset untuk akun yang sudah disetujui."));

    // Password sementara acak: huruf & angka tanpa karakter yang mudah tertukar.
    static const char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnpqrstuvwxyz23456789";
    const int alen = static_cast<int>(sizeof(kAlphabet)) - 1;
    QString temp;
    do {
        temp.clear();
        const QByteArray rnd = PasswordHasher::randomBytes(14);
        for (const char ch : rnd) temp.append(QLatin1Char(kAlphabet[static_cast<unsigned char>(ch) % alen]));
    } while (!PasswordHasher::validateStrength(temp).isEmpty());

    QSqlQuery u(Database::db());
    u.prepare(QStringLiteral(
        "UPDATE dbo.Users SET password_hash = ?, must_change_password = 1, failed_login_count = 0, locked_until = NULL "
        "WHERE user_id = ?"));
    u.addBindValue(PasswordHasher::hash(temp)); u.addBindValue(userId);
    if (!u.exec()) return dbFail(u);
    if (u.numRowsAffected() != 1) return Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Akun tidak ditemukan."));

    revokeSessions(userId);
    AuditService::log(QStringLiteral("PASSWORD_RESET"), QStringLiteral("Users"), QString::number(userId),
                      QStringLiteral("Password direset oleh Admin untuk %1").arg(target));   // password TIDAK dicatat
    if (temporaryPasswordOut) *temporaryPasswordOut = temp;
    return Result::success(QStringLiteral("Password direset. Pengguna wajib menggantinya saat login berikutnya."));
}

bool AuthService::checkSession(bool extend) {
    const SessionContext& s = SessionContext::instance();
    if (!s.isAuthenticated()) return false;
    QSqlQuery q(Database::db());
    if (extend) {
        q.prepare(QStringLiteral(
            "UPDATE us SET last_seen_at = SYSUTCDATETIME(), expires_at = DATEADD(MINUTE, ?, SYSUTCDATETIME()) "
            "FROM dbo.UserSessions us JOIN dbo.Users u ON u.user_id = us.user_id "
            "WHERE us.token_hash = ? AND us.revoked_at IS NULL AND us.expires_at > SYSUTCDATETIME() AND u.account_status = 'APPROVED'"));
        q.addBindValue(settingInt(QStringLiteral("SESSION_TIMEOUT_MINUTES"), 60));
        q.addBindValue(s.sessionTokenHash());
        if (!q.exec()) return true;   // gangguan koneksi sementara tidak boleh memutus sesi
        return q.numRowsAffected() == 1;
    }
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM dbo.UserSessions us JOIN dbo.Users u ON u.user_id = us.user_id "
        "WHERE us.token_hash = ? AND us.revoked_at IS NULL AND us.expires_at > SYSUTCDATETIME() AND u.account_status = 'APPROVED'"));
    q.addBindValue(s.sessionTokenHash());
    if (!q.exec() || !q.next()) return true;
    return q.value(0).toInt() == 1;
}

} // namespace pp
