#pragma once
#include <QSet>
#include <QString>

namespace pp {

// Identitas & hak akses pengguna yang sedang login pada proses ini.
// Service wajib memanggil has() sebelum operasi sensitif; menyembunyikan menu di UI saja tidak cukup.
class SessionContext {
public:
    static SessionContext& instance();

    void begin(int userId, const QString& username, const QString& fullName, const QString& roleCode,
               const QSet<QString>& permissions, const QString& sessionTokenHash);
    void clear();

    bool isAuthenticated() const { return m_userId > 0; }
    int userId() const { return m_userId; }
    QString username() const { return m_username; }
    QString fullName() const { return m_fullName; }
    QString roleCode() const { return m_roleCode; }
    bool isAdmin() const { return m_roleCode == QLatin1String("ADMIN"); }
    QString sessionTokenHash() const { return m_tokenHash; }
    bool has(const QString& permissionCode) const { return m_permissions.contains(permissionCode); }

private:
    SessionContext() = default;
    int m_userId = 0;
    QString m_username, m_fullName, m_roleCode, m_tokenHash;
    QSet<QString> m_permissions;
};

} // namespace pp
