#pragma once
#include <QHash>
#include <QMainWindow>

class QTimer;

namespace pp {

class AccountsPage;
class FadingStack;
class Sidebar;
class Topbar;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    QString currentRoute() const { return m_route; }
    void openRoute(const QString& route) { navigate(route); }
signals:
    void themeToggleRequested();
    void loggedOut(const QString& notice);   // notice kosong = logout biasa
protected:
    void closeEvent(QCloseEvent*) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;
private:
    void navigate(const QString& route);
    QWidget* pageFor(const QString& route);
    void requestLogout();
    void heartbeat();
    void refreshBadge();
    void pollBroadcasts();
    void refreshCurrent();            // F5 / tombol muat ulang: halaman aktif + notifikasi
    void refreshPage(bool manual);

    Sidebar* m_sidebar;
    Topbar* m_topbar;
    FadingStack* m_stack;
    QHash<QString, QWidget*> m_pages;
    AccountsPage* m_accounts = nullptr;
    QTimer* m_heartbeat;
    QTimer* m_broadcast;
    QTimer* m_autoRefresh;
    bool m_activity = false;
    QString m_route;
};

} // namespace pp
