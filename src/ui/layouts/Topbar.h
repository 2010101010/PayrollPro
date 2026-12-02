#pragma once
#include <QFrame>
#include <QHash>
#include <QStringList>

class QCompleter;
class QLabel;
class QLineEdit;
class QTimer;
class QToolButton;

namespace pp {

class Topbar : public QFrame {
    Q_OBJECT
public:
    explicit Topbar(QWidget* parent = nullptr);
    void setPage(const QString& title, const QStringList& crumbs);
    void setUnread(int count);
signals:
    void toggleSidebar();
    void navigateRequested(const QString& route);
    void logoutRequested();
    void themeToggleRequested();     // ganti tema gelap/terang
    void notificationsChanged();     // setelah "tandai semua dibaca"
private:
    void showNotifications();
    void showUserMenu();
    void updateClock();
    void goToSearch(const QString& text);

    QLabel* m_title;
    QLabel* m_crumbs;
    QLabel* m_time;
    QLabel* m_date;
    QLabel* m_badge;
    QToolButton* m_bell;
    QLineEdit* m_search;
    QCompleter* m_completer;
    QHash<QString, QString> m_searchRoutes;   // teks -> route
};

} // namespace pp
