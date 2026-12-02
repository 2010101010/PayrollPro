#include "SessionContext.h"

namespace pp {

SessionContext& SessionContext::instance() {
    static SessionContext s;
    return s;
}

void SessionContext::begin(int userId, const QString& username, const QString& fullName, const QString& roleCode,
                           const QSet<QString>& permissions, const QString& sessionTokenHash) {
    m_userId = userId;
    m_username = username;
    m_fullName = fullName;
    m_roleCode = roleCode;
    m_permissions = permissions;
    m_tokenHash = sessionTokenHash;
}

void SessionContext::clear() {
    m_userId = 0;
    m_username.clear();
    m_fullName.clear();
    m_roleCode.clear();
    m_tokenHash.clear();
    m_permissions.clear();
}

} // namespace pp
