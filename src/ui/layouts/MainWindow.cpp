#include "MainWindow.h"

#include "security/SessionContext.h"
#include "services/AdminService.h"
#include "services/AuthService.h"
#include "services/NotificationService.h"
#include "ui/components/Basics.h"
#include "ui/components/ConfirmDialog.h"
#include "ui/components/DataPage.h"
#include "ui/components/FadingStack.h"
#include "ui/components/Toast.h"
#include "ui/layouts/NavModel.h"
#include "ui/layouts/Sidebar.h"
#include "ui/layouts/Topbar.h"
#include "ui/modules/ModuleFactory.h"
#include "ui/pages/AboutPage.h"
#include "ui/pages/AccountsPage.h"
#include "ui/pages/DashboardPage.h"

#include <QApplication>
#include <QCloseEvent>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QShortcut>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

namespace pp {

MainWindow::MainWindow() {
    setWindowTitle(QStringLiteral("PayrollPro"));
    resize(1380, 840);
    setMinimumSize(1120, 700);

    auto* central = new QWidget;
    central->setObjectName(QStringLiteral("AppRoot"));
    central->setAttribute(Qt::WA_StyledBackground, true);
    setCentralWidget(central);
    auto* root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_sidebar = new Sidebar;
    root->addWidget(m_sidebar);

    auto* right = new QVBoxLayout;
    right->setSpacing(0);
    m_topbar = new Topbar;
    right->addWidget(m_topbar);
    m_stack = new FadingStack;
    right->addWidget(m_stack, 1);
    root->addLayout(right, 1);

    connect(m_sidebar, &Sidebar::routeRequested, this, &MainWindow::navigate);
    connect(m_sidebar, &Sidebar::logoutRequested, this, &MainWindow::requestLogout);
    connect(m_topbar, &Topbar::navigateRequested, this, &MainWindow::navigate);
    connect(m_topbar, &Topbar::toggleSidebar, m_sidebar, &Sidebar::toggleCollapsed);
    connect(m_topbar, &Topbar::logoutRequested, this, &MainWindow::requestLogout);
    connect(m_topbar, &Topbar::notificationsChanged, this, &MainWindow::refreshBadge);
    connect(m_topbar, &Topbar::themeToggleRequested, this, &MainWindow::themeToggleRequested);

    // F5 / Ctrl+R = muat ulang data halaman yang sedang dibuka
    auto* f5 = new QShortcut(QKeySequence(Qt::Key_F5), this);
    connect(f5, &QShortcut::activated, this, &MainWindow::refreshCurrent);
    auto* ctrlR = new QShortcut(QKeySequence(QStringLiteral("Ctrl+R")), this);
    connect(ctrlR, &QShortcut::activated, this, &MainWindow::refreshCurrent);

    // Pembaruan otomatis tiap 60 detik (senyap) agar data dari pengguna lain muncul tanpa harus menekan refresh.
    m_autoRefresh = new QTimer(this);
    connect(m_autoRefresh, &QTimer::timeout, this, [this] {
        if (isActiveWindow() && !QApplication::activeModalWidget()) refreshPage(false);
    });
    m_autoRefresh->start(60 * 1000);

    qApp->installEventFilter(this);   // mendeteksi aktivitas pengguna untuk sliding session timeout
    m_heartbeat = new QTimer(this);
    connect(m_heartbeat, &QTimer::timeout, this, &MainWindow::heartbeat);
    m_heartbeat->start(60 * 1000);

    // Pengumuman Admin: dicek berkala (polling), bukan push instan. Notifikasi tampil sesuai display_seconds (default 10 detik).
    m_broadcast = new QTimer(this);
    connect(m_broadcast, &QTimer::timeout, this, &MainWindow::pollBroadcasts);
    m_broadcast->start(10 * 1000);
    QTimer::singleShot(1200, this, &MainWindow::pollBroadcasts);

    navigate(QStringLiteral("dashboard"));
    refreshBadge();
}

QWidget* MainWindow::pageFor(const QString& route) {
    const bool isAccounts = route.startsWith(QLatin1String("akun/"));
    const QString key = isAccounts ? QStringLiteral("akun") : route;
    if (QWidget* w = m_pages.value(key)) return w;

    QWidget* page = nullptr;
    if (route == QLatin1String("dashboard")) {
        auto* d = new DashboardPage;
        connect(d, &DashboardPage::navigateRequested, this, &MainWindow::navigate);
        page = d;
    } else if (route == QLatin1String("about")) {
        page = new AboutPage;
    } else if (isAccounts) {
        m_accounts = new AccountsPage;
        connect(m_accounts, &AccountsPage::accountsChanged, this, &MainWindow::refreshBadge);
        page = m_accounts;
    } else if (QWidget* module = ModuleFactory::create(route)) {
        page = module;
    } else {
        // Route tanpa halaman: tampil jujur sebagai "belum tersedia".
        const NavGroup* g = nullptr; const NavChild* c = nullptr;
        NavModel::find(route, &g, &c);
        page = new EmptyState(EmptyState::Info, QStringLiteral("hourglass"), c ? c->title : (g ? g->title : route),
                              QStringLiteral("Halaman ini belum tersedia pada versi ini."));
    }
    m_pages.insert(key, page);
    m_stack->addWidget(page);
    return page;
}

void MainWindow::navigate(const QString& route) {
    const NavGroup* g = nullptr; const NavChild* c = nullptr;
    if (!NavModel::find(route, &g, &c)) return;
    if (!NavModel::routeAllowed(route)) {
        Toast::notify(this, Toast::Warning, QStringLiteral("Akses dibatasi"),
                      QStringLiteral("Anda tidak memiliki hak akses ke halaman ini."));
        return;
    }
    QWidget* page = pageFor(route);
    m_stack->fadeTo(page);
    // Halaman disimpan (cache): saat dibuka kembali, muat ulang bila datanya sudah lama agar tidak basi.
    if (auto* dp = qobject_cast<DataPage*>(page)) dp->refreshIfStale();
    for (DataPage* dp : page->findChildren<DataPage*>())
        if (dp->isVisibleTo(page)) dp->refreshIfStale();
    if (route == QLatin1String("dashboard")) {
        if (auto* d = qobject_cast<DashboardPage*>(page)) d->reload();
    } else if (route.startsWith(QLatin1String("akun/")) && m_accounts) {
        m_accounts->openRoute(route);
    }
    m_route = route;
    m_sidebar->setActiveRoute(route);
    QStringList crumbs{QStringLiteral("PayrollPro"), g->title};
    if (c) crumbs << c->title;
    m_topbar->setPage(c ? c->title : g->title, crumbs);
}

void MainWindow::pollBroadcasts() {
    for (const Broadcast& b : AdminService::pendingBroadcasts()) {
        Toast::notify(this, Toast::Info, QStringLiteral("Pengumuman: %1").arg(b.title),
                      b.message.size() > 280 ? b.message.left(280) + QStringLiteral("…") : b.message, qMax(3, b.seconds) * 1000);
        AdminService::markDelivered(b.id);
    }
}

void MainWindow::refreshCurrent() { refreshPage(true); }

void MainWindow::refreshPage(bool manual) {
    QWidget* page = m_stack->currentWidget();
    if (!page) return;
    if (manual) QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    if (auto* dp = qobject_cast<DataPage*>(page)) dp->refresh();
    for (DataPage* dp : page->findChildren<DataPage*>())
        if (dp->isVisibleTo(page)) dp->refresh();
    if (auto* d = qobject_cast<DashboardPage*>(page)) d->reload();
    if (m_accounts && page == m_accounts) m_accounts->reloadAll();
    refreshBadge();
    if (manual) {
        pollBroadcasts();
        QGuiApplication::restoreOverrideCursor();
        Toast::notify(this, Toast::Success, QStringLiteral("Data diperbarui"),
                      QStringLiteral("Dimuat ulang pukul %1.").arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss"))), 1800);
    }
}

void MainWindow::refreshBadge() { m_topbar->setUnread(NotificationService::unreadCount()); }

void MainWindow::heartbeat() {
    const bool ok = AuthService::checkSession(m_activity);
    m_activity = false;
    if (!ok) {
        SessionContext::instance().clear();
        emit loggedOut(QStringLiteral("Sesi Anda telah berakhir atau akun dinonaktifkan. Silakan masuk kembali."));
        return;
    }
    refreshBadge();
}

void MainWindow::requestLogout() {
    if (!ConfirmDialog::ask(this, QStringLiteral("Keluar dari PayrollPro"), QStringLiteral("Anda yakin ingin keluar?"),
                            QStringLiteral("Keluar"), true))
        return;
    AuthService::logout();
    emit loggedOut(QString());
}

bool MainWindow::eventFilter(QObject* obj, QEvent* ev) {
    const QEvent::Type t = ev->type();
    if (t == QEvent::MouseButtonPress || t == QEvent::KeyPress) m_activity = true;
    return QMainWindow::eventFilter(obj, ev);
}

void MainWindow::closeEvent(QCloseEvent* e) {
    AuthService::logout();   // mencabut sesi bila jendela ditutup langsung; aman dipanggil ulang
    e->accept();
}

} // namespace pp
