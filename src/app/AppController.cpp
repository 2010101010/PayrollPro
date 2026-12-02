#include "AppController.h"

#include "ui/Theme.h"
#include "ui/layouts/MainWindow.h"
#include "ui/pages/LoginWindow.h"

#include <QApplication>

namespace pp {

namespace {
// Terapkan mode tema ke seluruh aplikasi hanya bila berubah.
void applyMode(Theme::Mode m) {
    if (Theme::mode() == m) return;
    Theme::setMode(m);
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance())) Theme::apply(*app);
}
} // namespace

AppController::AppController(QObject* parent) : QObject(parent) {}

void AppController::start() { showLogin(); }

void AppController::showLogin(const QString& notice) {
    applyMode(Theme::Mode::Light);   // halaman login dirancang terang; tema pilihan pengguna berlaku setelah masuk
    auto* login = new LoginWindow;
    login->setAttribute(Qt::WA_DeleteOnClose);
    connect(login, &LoginWindow::loginSucceeded, this, &AppController::showMain);
    login->show();
    if (!notice.isEmpty()) login->showNotice(notice);
    QPointer<MainWindow> old = m_main;
    m_login = login;
    if (old) { old->hide(); old->deleteLater(); }   // jendela baru sudah tampil sebelum yang lama ditutup
}

MainWindow* AppController::buildMain() {
    auto* main = new MainWindow;
    main->setAttribute(Qt::WA_DeleteOnClose, false);
    connect(main, &MainWindow::loggedOut, this, &AppController::showLogin);
    connect(main, &MainWindow::themeToggleRequested, this, &AppController::toggleTheme);
    return main;
}

void AppController::showMain() {
    applyMode(Theme::savedMode());   // tema terakhir yang dipilih pengguna (disimpan di komputer ini)
    auto* main = buildMain();
    main->show();
    QPointer<LoginWindow> old = m_login;
    m_main = main;
    if (old) old->close();
}

// Ganti tema: warna ikon dan gambar dasar dibuat saat widget dibuat, jadi jendela utama dibangun ulang
// dengan palet baru. Sesi login tetap; halaman terakhir dan ukuran jendela dipertahankan.
void AppController::toggleTheme() {
    QPointer<MainWindow> old = m_main;
    if (!old) return;
    const QString route = old->currentRoute();
    const QRect geo = old->geometry();
    const bool maximized = old->isMaximized();

    applyMode(Theme::isDark() ? Theme::Mode::Light : Theme::Mode::Dark);
    Theme::saveMode();

    auto* main = buildMain();
    if (!route.isEmpty()) main->openRoute(route);
    main->setGeometry(geo);
    if (maximized) main->showMaximized(); else main->show();
    m_main = main;
    old->hide();           // jendela baru sudah tampil sebelum yang lama disembunyikan
    old->deleteLater();
}

} // namespace pp
