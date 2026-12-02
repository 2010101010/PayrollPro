#pragma once
#include <QObject>
#include <QPointer>

namespace pp {

class LoginWindow;
class MainWindow;

// Mengatur peralihan antara jendela login dan jendela utama.
class AppController : public QObject {
    Q_OBJECT
public:
    explicit AppController(QObject* parent = nullptr);
    void start();
private:
    void showLogin(const QString& notice = QString());
    void showMain();
    void toggleTheme();
    MainWindow* buildMain();
    QPointer<LoginWindow> m_login;
    QPointer<MainWindow> m_main;
};

} // namespace pp
