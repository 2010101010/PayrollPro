#pragma once
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace pp {

class FadingStack;
class Spinner;
class EmptyState;

// Jendela login + registrasi (tanpa OTP). Registrasi menghasilkan akun PENDING yang menunggu persetujuan Admin.
class LoginWindow : public QWidget {
    Q_OBJECT
public:
    explicit LoginWindow(QWidget* parent = nullptr);
    void showNotice(const QString& message);   // mis. "Sesi berakhir"
signals:
    void loginSucceeded();
private:
    QWidget* buildBrand();
    QWidget* buildRight();
    QWidget* buildLoginPage();
    QWidget* buildRegisterPage();
    QWidget* buildSuccessPage();
    void doLogin();
    void doRegister();
    void setBusy(bool busy);
    void showError(const QString& msg);
    void clearError();
    void updateClock();

    FadingStack* m_stack;
    QWidget* m_loginPage;
    QWidget* m_registerPage;
    QWidget* m_successPage;
    EmptyState* m_success;

    QLineEdit* m_user;
    QLineEdit* m_pass;
    QCheckBox* m_remember;
    QLabel* m_error;
    QPushButton* m_loginBtn;
    Spinner* m_spinner;

    QLineEdit *m_rName, *m_rUser, *m_rEmail, *m_rPhone, *m_rPass, *m_rPass2;
    QLabel* m_rError;
    QPushButton* m_rBtn;
    Spinner* m_rSpinner;

    QLabel* m_time;
    QLabel* m_date;
};

} // namespace pp
