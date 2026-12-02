#pragma once
#include "services/AuthService.h"
#include <QList>
#include <QWidget>

class QComboBox;
class QLineEdit;
class QStackedWidget;
class QTabWidget;
class QTableWidget;
class QTimer;

namespace pp {

class EmptyState;
class PaginationBar;

// Akun Pengguna: persetujuan registrasi + daftar akun (role, aktivasi/penonaktifan, filter, pagination).
class AccountsPage : public QWidget {
    Q_OBJECT
public:
    explicit AccountsPage(QWidget* parent = nullptr);
    void openRoute(const QString& route);
    void reloadAll();   // muat ulang semua tab yang ada
signals:
    void accountsChanged();
private:
    QWidget* buildPendingTab();
    QWidget* buildUsersTab();
    void reloadPending();
    void reloadUsers();
    void renderUsers();
    void approve(const PendingUser& u);
    void reject(const PendingUser& u);
    void toggleActive(const UserRow& u);
    void changeRole(const UserRow& u);
    void linkEmployee(const UserRow& u);
    void resetPassword(const UserRow& u);

    QTabWidget* m_tabs;
    QWidget* m_pendingTab = nullptr;
    QWidget* m_usersTab = nullptr;

    QStackedWidget* m_pendingStack;
    QTableWidget* m_pendingTable;
    EmptyState* m_pendingEmpty;
    EmptyState* m_pendingError;
    QList<PendingUser> m_pending;

    QComboBox* m_filter;
    QLineEdit* m_search;
    QTimer* m_searchTimer;
    QStackedWidget* m_usersStack;
    QTableWidget* m_usersTable;
    EmptyState* m_usersEmpty;
    EmptyState* m_usersError;
    PaginationBar* m_pager;
    QList<UserRow> m_users;
    static constexpr int kPageSize = 12;
};

} // namespace pp
