#include "LoginWindow.h"

#include "services/AuthService.h"
#include "services/Guard.h"
#include "ui/Theme.h"
#include "ui/components/Assets.h"
#include "ui/components/Basics.h"
#include "ui/components/FadingStack.h"
#include "ui/components/Icons.h"
#include "ui/components/PasswordDialogs.h"
#include "utils/Format.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMessageBox>
#include <QPainter>
#include <QPolygonF>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>
#include <initializer_list>
#include <utility>

namespace pp {

namespace {

// Panel kiri: foto suasana kantor, judul digambar di atasnya agar tetap tajam di semua ukuran jendela.
class BrandPanel : public QWidget {
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        QLinearGradient bg(0, 0, 0, height());
        bg.setColorAt(0, QColor(6, 24, 68));
        bg.setColorAt(1, QColor(20, 52, 118));
        p.fillRect(rect(), bg);
        Assets::drawCover(p, rect(), Assets::image(QStringLiteral("login_office.jpg")), 0.55, 1.0);

        QLinearGradient shade(0, 0, width() * 0.85, height() * 0.5);
        shade.setColorAt(0, QColor(3, 15, 50, 120));
        shade.setColorAt(1, QColor(3, 15, 50, 0));
        p.fillRect(rect(), shade);

        const qreal s = qBound(0.6, qMin(width() / 760.0, height() / 940.0), 1.25);
        const qreal x = 72 * s;
        const QColor cyan(24, 232, 255);
        auto font = [&](qreal px, QFont::Weight w) {
            QFont f = this->font();
            f.setFamily(Theme::fontFamily());
            f.setPixelSize(qRound(px * s));
            f.setWeight(w);
            return f;
        };
        // Menggambar potongan teks berurutan dengan warna berbeda.
        auto line = [&](qreal baseline, const QFont& f, std::initializer_list<std::pair<QString, QColor>> parts) {
            p.setFont(f);
            qreal cx = x;
            for (const auto& part : parts) {
                p.setPen(part.second);
                p.drawText(QPointF(cx, baseline), part.first);
                cx += QFontMetricsF(f).horizontalAdvance(part.first);
            }
        };

        const QPixmap logo = Assets::image(QStringLiteral("logo.png"));
        qreal nameX = x;
        if (!logo.isNull()) {
            const qreal h = 86 * s, w = h * logo.width() / logo.height();
            Assets::drawFit(p, QRectF(x, 92 * s, w, h), logo);
            nameX = x + w + 22 * s;
        }
        const QFont brand = font(54, QFont::Bold);
        p.setFont(brand);
        p.setPen(Qt::white);
        p.drawText(QPointF(nameX, 153 * s), QStringLiteral("Payroll"));
        p.setPen(cyan);
        p.drawText(QPointF(nameX + QFontMetricsF(brand).horizontalAdvance(QStringLiteral("Payroll")), 153 * s), QStringLiteral("Pro"));

        const QFont head = font(52, QFont::Bold);
        line(298 * s, head, {{QStringLiteral("Penggajian yang rapi,"), Qt::white}});
        line(360 * s, head, {{QStringLiteral("cepat, dan "), Qt::white}, {QStringLiteral("terkendali."), cyan}});

        const QFont sub = font(27, QFont::Normal);
        line(420 * s, sub, {{QStringLiteral("Kelola karyawan, absensi, lembur, kasbon,"), QColor(232, 240, 255)}});
        line(454 * s, sub, {{QStringLiteral("dan slip gaji dalam satu aplikasi."), QColor(232, 240, 255)}});

        QLinearGradient bar(x, 0, x + 165 * s, 0);
        bar.setColorAt(0, cyan);
        bar.setColorAt(1, QColor(24, 160, 255, 0));
        p.fillRect(QRectF(x, 488 * s, 165 * s, 6 * s), bar);
    }
};

// Latar panel kanan: biru sangat muda dengan garis cahaya diagonal.
class LoginBackdrop : public QWidget {
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient bg(0, 0, width(), height());
        bg.setColorAt(0, QColor(222, 235, 253));
        bg.setColorAt(0.5, QColor(244, 248, 255));
        bg.setColorAt(1, QColor(219, 231, 251));
        p.fillRect(rect(), bg);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 110));
        const qreal w = width(), h = height();
        p.drawPolygon(QPolygonF({QPointF(w * 0.62, 0), QPointF(w * 0.80, 0), QPointF(w * 0.18, h), QPointF(0, h)}));
        p.drawPolygon(QPolygonF({QPointF(w, h * 0.30), QPointF(w, h * 0.46), QPointF(w * 0.55, h), QPointF(w * 0.40, h)}));
    }
};

// Garis pemisah tipis di kiri-kanan teks "Belum punya akun?".
QFrame* hairline() {
    auto* f = new QFrame;
    f->setObjectName(QStringLiteral("Divider"));
    return f;
}

// Informasi bantuan sebelum masuk. Pesan tidak dapat dikirim tanpa akun, jadi hanya menampilkan petunjuk dan kontak.
void showStaffServiceHelp(QWidget* parent) {
    const QString company = Guard::setting(QStringLiteral("COMPANY_NAME"));
    const QString phone = Guard::setting(QStringLiteral("COMPANY_PHONE")).trimmed();
    const QString email = Guard::setting(QStringLiteral("COMPANY_EMAIL")).trimmed();
    const QString unset = QStringLiteral("belum diisi");

    QMessageBox box(parent);
    box.setWindowTitle(QStringLiteral("Staff Service"));
    box.setIconPixmap(Icons::pixmap(QStringLiteral("headset"), Theme::Neon, 40));
    box.setTextFormat(Qt::RichText);
    box.setText(QStringLiteral(
        "<b>Butuh bantuan masuk?</b>"
        "<ul>"
        "<li>Akun baru baru bisa dipakai setelah disetujui Admin.</li>"
        "<li>Beberapa kali salah password membuat akun terkunci sementara.</li>"
        "<li>Setelah masuk, gunakan menu <b>Staff Service</b> untuk mengirim pesan atau laporan.</li>"
        "</ul>"
        "<b>%1</b><br>Telepon: %2<br>Email: %3")
        .arg((company.isEmpty() ? QStringLiteral("Kontak perusahaan") : company).toHtmlEscaped(),
             (phone.isEmpty() ? unset : phone).toHtmlEscaped(), (email.isEmpty() ? unset : email).toHtmlEscaped()));
    box.setStandardButtons(QMessageBox::Close);
    box.button(QMessageBox::Close)->setText(QStringLiteral("Tutup"));
    box.exec();
}

QWidget* labeled(const QString& label, QLineEdit* edit) {
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(6);
    auto* t = new QLabel(label);
    t->setObjectName(QStringLiteral("Caption"));
    l->addWidget(t);
    l->addWidget(edit);
    return w;
}

void setInvalid(QLineEdit* e, bool invalid) {
    e->setProperty("invalid", invalid);
    Theme::repolish(e);
}

void attachEye(QLineEdit* edit) {
    edit->setEchoMode(QLineEdit::Password);
    QAction* eye = edit->addAction(Icons::icon(QStringLiteral("eye"), Theme::Muted, 18), QLineEdit::TrailingPosition);
    eye->setToolTip(QStringLiteral("Tampilkan / sembunyikan password"));
    QObject::connect(eye, &QAction::triggered, edit, [edit, eye] {
        const bool hidden = edit->echoMode() == QLineEdit::Password;
        edit->setEchoMode(hidden ? QLineEdit::Normal : QLineEdit::Password);
        eye->setIcon(Icons::icon(hidden ? QStringLiteral("eye-off") : QStringLiteral("eye"), Theme::Muted, 18));
    });
}

QPushButton* primaryButton(const QString& text, Spinner** spinnerOut) {
    auto* b = new QPushButton(text);
    b->setProperty("variant", QStringLiteral("primary"));
    b->setMinimumHeight(46);
    b->setCursor(Qt::PointingHandCursor);
    auto* l = new QHBoxLayout(b);
    l->setContentsMargins(14, 0, 14, 0);
    l->addStretch();
    auto* sp = new Spinner(18, Qt::white, b);
    l->addWidget(sp);
    *spinnerOut = sp;
    return b;
}

} // namespace

LoginWindow::LoginWindow(QWidget* parent) : QWidget(parent) {
    setWindowTitle(QStringLiteral("PayrollPro v%1").arg(QApplication::applicationVersion()));
    setMinimumSize(1040, 660);
    const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
    resize(qMin(1280, avail.width()), qMin(800, avail.height() - 40));
    setStyleSheet(QStringLiteral(
        "QFrame#LoginCard { background: white; border: 1px solid #D8E3F8; border-radius: 20px; }"
        "QFrame#LoginCard QLineEdit { background: white; border: 1px solid #C3CFEC; border-radius: 10px; padding: 0 10px; min-height: 42px; font-size: 14px; }"
        "QFrame#LoginCard QWidget#RegisterPage QLineEdit { min-height: 34px; font-size: 13px; }"
        "QFrame#LoginCard QLineEdit:focus { border: 1px solid #1464F0; }"
        "QFrame#LoginCard QLineEdit[invalid=\"true\"] { border: 1px solid #DC2626; }"
        "QFrame#LoginCard QPushButton[variant=\"primary\"] { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #0A36B8, stop:0.55 #0B6CF5, stop:1 #25C8FF);"
        " border: none; border-radius: 10px; color: white; font-size: 16px; }"
        "QFrame#LoginCard QPushButton[variant=\"primary\"]:hover { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #1347D6, stop:0.55 #2480FF, stop:1 #45D4FF); }"
        "QFrame#LoginCard QCheckBox::indicator { width: 20px; height: 20px; background: white; border: 1px solid #B6C4E6; }"
        "QFrame#LoginCard QCheckBox::indicator:checked { background: #1464F0; border-color: #1464F0; }"
        "QLabel#LoginTitle { font-size: 25px; font-weight: 700; color: #0B1F66; }"
        "QLabel#LoginSub { font-size: 15px; color: #5266A0; }"
        "QLabel#LoginBrand { font-size: 36px; font-weight: 700; }"
        "QLabel#LoginMeta { font-size: 14px; color: #142C8C; }"));

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(buildBrand(), 54);
    root->addWidget(buildRight(), 46);

    auto* t = new QTimer(this);
    connect(t, &QTimer::timeout, this, &LoginWindow::updateClock);
    t->start(1000);
    updateClock();

    QSettings s;
    if (s.value(QStringLiteral("login/remember"), false).toBool()) {
        m_user->setText(s.value(QStringLiteral("login/username")).toString());
        m_remember->setChecked(true);
        m_pass->setFocus();
    } else {
        m_user->setFocus();
    }
}

QWidget* LoginWindow::buildBrand() { return new BrandPanel; }

QWidget* LoginWindow::buildRight() {
    auto* w = new LoginBackdrop;
    auto* l = new QVBoxLayout(w);
    l->setContentsMargins(24, 14, 32, 14);

    // Tanggal | jam
    auto* top = new QHBoxLayout;
    top->setSpacing(10);
    top->addStretch();
    auto* cal = new QLabel;
    cal->setPixmap(Icons::pixmap(QStringLiteral("calendar"), QColor(20, 44, 140), 22));
    m_date = new QLabel;
    m_date->setObjectName(QStringLiteral("LoginMeta"));
    auto* sep = new QLabel(QStringLiteral("|"));
    sep->setObjectName(QStringLiteral("LoginMeta"));
    m_time = new QLabel;
    m_time->setObjectName(QStringLiteral("LoginMeta"));
    top->addWidget(cal);
    top->addWidget(m_date);
    top->addWidget(sep);
    top->addWidget(m_time);
    l->addLayout(top);
    l->addStretch(1);

    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("LoginCard"));
    card->setMinimumWidth(400);
    card->setMaximumWidth(540);
    Theme::addShadow(card, 50, 150, 14);
    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(0, 0, 0, 0);
    m_stack = new FadingStack;
    m_loginPage = buildLoginPage();
    m_registerPage = buildRegisterPage();
    m_successPage = buildSuccessPage();
    m_stack->addWidget(m_loginPage);
    m_stack->addWidget(m_registerPage);
    m_stack->addWidget(m_successPage);
    cl->addWidget(m_stack);
    auto* center = new QHBoxLayout;
    center->addStretch(1);
    center->addWidget(card, 20);
    center->addStretch(1);
    l->addLayout(center);
    l->addStretch(1);

    auto* foot = new QLabel(QStringLiteral("© PayrollPro — akun baru aktif setelah disetujui Admin"));
    foot->setObjectName(QStringLiteral("LoginMeta"));
    foot->setAlignment(Qt::AlignCenter);
    foot->setWordWrap(true);
    l->addWidget(foot);
    return w;
}

QWidget* LoginWindow::buildLoginPage() {
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    l->setContentsMargins(40, 18, 40, 16);
    l->setSpacing(8);
    l->addStretch();

    auto* brand = new QHBoxLayout;
    brand->setSpacing(14);
    brand->addStretch();
    brand->addWidget(new LogoMark(56));
    auto* name = new QLabel(QStringLiteral("<span style='color:#0B2A8F'>Payroll</span><span style='color:#16B4F5'>Pro</span>"));
    name->setObjectName(QStringLiteral("LoginBrand"));
    brand->addWidget(name);
    brand->addStretch();
    l->addLayout(brand);

    auto* h = new QLabel(QStringLiteral("Selamat datang kembali"));
    h->setObjectName(QStringLiteral("LoginTitle"));
    h->setAlignment(Qt::AlignCenter);
    auto* sub = new QLabel(QStringLiteral("Masuk untuk melanjutkan ke PayrollPro."));
    sub->setObjectName(QStringLiteral("LoginSub"));
    sub->setAlignment(Qt::AlignCenter);
    l->addWidget(h);
    l->addWidget(sub);
    l->addSpacing(4);

    const QColor fieldIcon(66, 82, 150);
    m_user = new QLineEdit;
    m_user->setPlaceholderText(QStringLiteral("Username"));
    m_user->addAction(Icons::icon(QStringLiteral("user"), fieldIcon, 20), QLineEdit::LeadingPosition);
    m_pass = new QLineEdit;
    m_pass->setPlaceholderText(QStringLiteral("Password"));
    m_pass->addAction(Icons::icon(QStringLiteral("lock"), fieldIcon, 20), QLineEdit::LeadingPosition);
    attachEye(m_pass);
    l->addWidget(m_user);
    l->addWidget(m_pass);

    m_remember = new QCheckBox(QStringLiteral("Ingat username saya"));
    l->addWidget(m_remember);

    m_error = new QLabel;
    m_error->setObjectName(QStringLiteral("Error"));
    m_error->setWordWrap(true);
    m_error->hide();
    l->addWidget(m_error);

    m_loginBtn = primaryButton(QStringLiteral("  Masuk"), &m_spinner);
    m_loginBtn->setIcon(Icons::icon(QStringLiteral("login"), Qt::white, 22));
    m_loginBtn->setIconSize(QSize(22, 22));
    m_loginBtn->setDefault(true);
    l->addWidget(m_loginBtn);
    l->addSpacing(6);

    auto* reg = new QHBoxLayout;
    reg->setSpacing(6);
    reg->addWidget(hairline(), 1);
    reg->addSpacing(10);
    auto* q = new QLabel(QStringLiteral("Belum punya akun?"));
    auto* link = new QPushButton(QStringLiteral("Daftar"));
    link->setProperty("variant", QStringLiteral("link"));
    link->setCursor(Qt::PointingHandCursor);
    link->setAutoDefault(false);
    reg->addWidget(q);
    reg->addWidget(link);
    reg->addSpacing(10);
    reg->addWidget(hairline(), 1);
    l->addLayout(reg);

    auto* help = new QHBoxLayout;
    help->setSpacing(14);
    help->addStretch();
    auto* hs = new QLabel;
    hs->setPixmap(Icons::pixmap(QStringLiteral("headset"), Theme::Neon, 36));
    help->addWidget(hs);
    auto* helpText = new QVBoxLayout;
    helpText->setSpacing(0);
    helpText->addWidget(new QLabel(QStringLiteral("Butuh bantuan masuk?")));
    auto* helpLink = new QPushButton(QStringLiteral("Hubungi Staff Service"));
    helpLink->setProperty("variant", QStringLiteral("link"));
    helpLink->setStyleSheet(QStringLiteral("text-align: left; text-decoration: underline; padding: 2px 0;"));
    helpLink->setCursor(Qt::PointingHandCursor);
    helpLink->setAutoDefault(false);
    helpText->addWidget(helpLink);
    help->addLayout(helpText);
    help->addStretch();
    l->addLayout(help);
    l->addStretch();

    connect(m_loginBtn, &QPushButton::clicked, this, &LoginWindow::doLogin);
    connect(m_user, &QLineEdit::returnPressed, this, [this] { m_pass->setFocus(); });
    connect(m_pass, &QLineEdit::returnPressed, this, &LoginWindow::doLogin);
    connect(m_user, &QLineEdit::textEdited, this, [this] { clearError(); });
    connect(m_pass, &QLineEdit::textEdited, this, [this] { clearError(); });
    connect(link, &QPushButton::clicked, this, [this] { m_rError->hide(); m_stack->fadeTo(m_registerPage); });
    connect(helpLink, &QPushButton::clicked, this, [this] { showStaffServiceHelp(this); });
    return w;
}

QWidget* LoginWindow::buildRegisterPage() {
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    w->setObjectName(QStringLiteral("RegisterPage"));
    l->setContentsMargins(36, 22, 36, 20);
    l->setSpacing(10);

    auto* h = new QLabel(QStringLiteral("Buat akun baru"));
    h->setObjectName(QStringLiteral("H1"));
    auto* sub = new QLabel(QStringLiteral("Akun Anda akan berstatus menunggu sampai Admin menyetujui."));
    sub->setObjectName(QStringLiteral("Muted"));
    sub->setWordWrap(true);
    l->addWidget(h);
    l->addWidget(sub);

    m_rName = new QLineEdit;  m_rName->setPlaceholderText(QStringLiteral("Nama lengkap"));
    m_rUser = new QLineEdit;  m_rUser->setPlaceholderText(QStringLiteral("4-30 karakter"));
    m_rEmail = new QLineEdit; m_rEmail->setPlaceholderText(QStringLiteral("opsional"));
    m_rPhone = new QLineEdit; m_rPhone->setPlaceholderText(QStringLiteral("opsional"));
    m_rPass = new QLineEdit;  m_rPass->setPlaceholderText(QStringLiteral("Min. 10 karakter"));
    m_rPass2 = new QLineEdit; m_rPass2->setPlaceholderText(QStringLiteral("Ulangi password"));
    attachEye(m_rPass);
    attachEye(m_rPass2);

    auto* g = new QGridLayout;
    g->setHorizontalSpacing(12);
    g->setVerticalSpacing(10);
    g->addWidget(labeled(QStringLiteral("Nama lengkap"), m_rName), 0, 0, 1, 2);
    g->addWidget(labeled(QStringLiteral("Username"), m_rUser), 1, 0);
    g->addWidget(labeled(QStringLiteral("Telepon"), m_rPhone), 1, 1);
    g->addWidget(labeled(QStringLiteral("Email"), m_rEmail), 2, 0, 1, 2);
    g->addWidget(labeled(QStringLiteral("Password"), m_rPass), 3, 0);
    g->addWidget(labeled(QStringLiteral("Konfirmasi password"), m_rPass2), 3, 1);
    l->addLayout(g);

    auto* hint = new QLabel(QStringLiteral("Password minimal 10 karakter dengan kombinasi huruf dan angka."));
    hint->setObjectName(QStringLiteral("Caption"));
    l->addWidget(hint);

    m_rError = new QLabel;
    m_rError->setObjectName(QStringLiteral("Error"));
    m_rError->setWordWrap(true);
    m_rError->hide();
    l->addWidget(m_rError);

    m_rBtn = primaryButton(QStringLiteral("Daftar"), &m_rSpinner);
    m_rBtn->setMinimumHeight(44);
    l->addWidget(m_rBtn);

    auto* back = new QPushButton(QStringLiteral("Sudah punya akun? Masuk"));
    back->setProperty("variant", QStringLiteral("link"));
    back->setCursor(Qt::PointingHandCursor);
    l->addWidget(back, 0, Qt::AlignHCenter);

    connect(m_rBtn, &QPushButton::clicked, this, &LoginWindow::doRegister);
    connect(m_rPass2, &QLineEdit::returnPressed, this, &LoginWindow::doRegister);
    connect(back, &QPushButton::clicked, this, [this] { m_stack->fadeTo(m_loginPage); });
    return w;
}

QWidget* LoginWindow::buildSuccessPage() {
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    l->setContentsMargins(36, 40, 36, 36);
    m_success = new EmptyState(EmptyState::Success, QStringLiteral("check-circle"), QStringLiteral("Registrasi berhasil"),
                               QString(), QStringLiteral("Kembali ke halaman masuk"));
    connect(m_success, &EmptyState::actionClicked, this, [this] { m_stack->fadeTo(m_loginPage); });
    l->addWidget(m_success);
    return w;
}

// ---------------------------------------------------------------------------------------------
void LoginWindow::updateClock() {
    const QDateTime now = QDateTime::currentDateTime();
    m_time->setText(Fmt::idLocale().toString(now, QStringLiteral("HH:mm:ss")));
    m_date->setText(Fmt::idLocale().toString(now.date(), QStringLiteral("dddd, d MMMM yyyy")));
}

void LoginWindow::showNotice(const QString& message) { showError(message); }

void LoginWindow::showError(const QString& msg) { m_error->setText(msg); m_error->show(); }

void LoginWindow::clearError() {
    m_error->hide();
    setInvalid(m_user, false);
    setInvalid(m_pass, false);
}

void LoginWindow::setBusy(bool busy) {
    m_loginBtn->setEnabled(!busy);
    m_loginBtn->setText(busy ? QStringLiteral("  Memproses…") : QStringLiteral("  Masuk"));
    m_user->setEnabled(!busy);
    m_pass->setEnabled(!busy);
    if (busy) m_spinner->start(); else m_spinner->stop();
}

void LoginWindow::doLogin() {
    clearError();
    const QString u = m_user->text().trimmed();
    const QString p = m_pass->text();
    const bool noUser = u.isEmpty(), noPass = p.isEmpty();
    setInvalid(m_user, noUser);
    setInvalid(m_pass, noPass);
    if (noUser || noPass) { showError(QStringLiteral("Username dan password wajib diisi.")); return; }

    setBusy(true);
    // Verifikasi password (PBKDF2) berjalan di thread UI; tampilan "Memproses…" digambar lebih dulu.
    QTimer::singleShot(40, this, [this, u, p] {
        const LoginResult r = AuthService::login(u, p);
        setBusy(false);
        if (!r.result.ok) {
            showError(r.result.message);
            if (r.result.code == QLatin1String("BAD_CREDENTIALS")) { setInvalid(m_user, true); setInvalid(m_pass, true); }
            m_pass->selectAll();
            m_pass->setFocus();
            return;
        }
        if (r.mustChangePassword && !PasswordDialogs::runForcedChange(this, p)) {
            AuthService::logout();   // batal -> sesi dicabut, tetap di halaman login
            m_pass->clear();
            showError(QStringLiteral("Anda harus mengganti password sebelum dapat menggunakan aplikasi."));
            return;
        }
        QSettings s;
        s.setValue(QStringLiteral("login/remember"), m_remember->isChecked());
        if (m_remember->isChecked()) s.setValue(QStringLiteral("login/username"), u);   // hanya username, tidak pernah password
        else s.remove(QStringLiteral("login/username"));
        m_pass->clear();
        emit loginSucceeded();
    });
}

void LoginWindow::doRegister() {
    m_rError->hide();
    RegistrationData d;
    d.fullName = m_rName->text(); d.username = m_rUser->text(); d.email = m_rEmail->text();
    d.phone = m_rPhone->text(); d.password = m_rPass->text(); d.confirmPassword = m_rPass2->text();

    m_rBtn->setEnabled(false);
    m_rBtn->setText(QStringLiteral("Memproses…"));
    m_rSpinner->start();
    QTimer::singleShot(40, this, [this, d] {
        const Result r = AuthService::registerUser(d);
        m_rSpinner->stop();
        m_rBtn->setEnabled(true);
        m_rBtn->setText(QStringLiteral("Daftar"));
        if (!r.ok) { m_rError->setText(r.message); m_rError->show(); return; }
        for (auto* e : {m_rName, m_rUser, m_rEmail, m_rPhone, m_rPass, m_rPass2}) e->clear();
        m_success->setContent(QStringLiteral("Registrasi berhasil"), r.message);
        m_stack->fadeTo(m_successPage);
    });
}

} // namespace pp
