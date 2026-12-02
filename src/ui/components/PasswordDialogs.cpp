#include "PasswordDialogs.h"

#include "services/AuthService.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QList>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace pp {

namespace {

QLineEdit* passwordEdit(const QString& placeholder) {
    auto* e = new QLineEdit;
    e->setEchoMode(QLineEdit::Password);
    e->setPlaceholderText(placeholder);
    return e;
}

QLabel* titleLabel(const QString& text) {
    auto* l = new QLabel(text);
    l->setObjectName(QStringLiteral("H2"));
    return l;
}

QLabel* mutedLabel(const QString& text) {
    auto* l = new QLabel(text);
    l->setObjectName(QStringLiteral("Muted"));
    l->setWordWrap(true);
    return l;
}

QLabel* errorLabel() {
    auto* l = new QLabel;
    l->setWordWrap(true);
    l->setStyleSheet(QStringLiteral("color: #f87171;"));
    l->hide();
    return l;
}

QPushButton* makeButton(const QString& text, const QString& variant) {
    auto* b = new QPushButton(text);
    b->setProperty("variant", variant);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

void showError(QLabel* label, const QString& message) {
    label->setText(message);
    label->show();
}

// Kotak centang "Tampilkan password" untuk beberapa kolom sekaligus.
QCheckBox* makeRevealBox(const QList<QLineEdit*>& edits) {
    auto* box = new QCheckBox(QStringLiteral("Tampilkan password"));
    QObject::connect(box, &QCheckBox::toggled, box, [edits](bool on) {
        for (QLineEdit* e : edits) e->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    return box;
}

} // namespace

// ---------------------------------------------------------------------------------------------
bool PasswordDialogs::runFirstAdminSetup(QWidget* parent) {
    QDialog dlg(parent);
    dlg.setWindowTitle(QStringLiteral("Pengaturan Awal PayrollPro"));
    dlg.setModal(true);
    dlg.setMinimumWidth(440);

    auto* lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(28, 24, 28, 22);
    lay->setSpacing(8);
    lay->addWidget(titleLabel(QStringLiteral("Buat akun Admin pertama")));
    lay->addWidget(mutedLabel(QStringLiteral(
        "Belum ada akun Admin yang siap dipakai. Tentukan username dan password Anda sendiri; "
        "akun ini akan menjadi pemilik sistem.")));

    lay->addSpacing(6);
    lay->addWidget(new QLabel(QStringLiteral("Username")));
    auto* user = new QLineEdit;
    user->setPlaceholderText(QStringLiteral("4-30 karakter: huruf, angka, titik, strip, garis bawah"));
    lay->addWidget(user);

    lay->addWidget(new QLabel(QStringLiteral("Nama lengkap")));
    auto* name = new QLineEdit;
    name->setPlaceholderText(QStringLiteral("Nama Anda"));
    lay->addWidget(name);

    lay->addWidget(new QLabel(QStringLiteral("Password")));
    auto* pw = passwordEdit(QStringLiteral("Minimal 10 karakter, huruf dan angka"));
    lay->addWidget(pw);

    lay->addWidget(new QLabel(QStringLiteral("Ulangi password")));
    auto* pw2 = passwordEdit(QStringLiteral("Ketik ulang password"));
    lay->addWidget(pw2);

    lay->addWidget(makeRevealBox({pw, pw2}));

    auto* err = errorLabel();
    lay->addWidget(err);

    auto* row = new QHBoxLayout;
    row->addStretch();
    auto* cancel = makeButton(QStringLiteral("Keluar"), QStringLiteral("ghost"));
    auto* ok = makeButton(QStringLiteral("Buat Akun Admin"), QStringLiteral("primary"));
    ok->setDefault(true);
    row->addWidget(cancel);
    row->addWidget(ok);
    lay->addSpacing(6);
    lay->addLayout(row);

    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, [&dlg, user, name, pw, pw2, err, ok] {
        err->hide();
        ok->setEnabled(false);
        ok->setText(QStringLiteral("Memproses…"));
        QApplication::processEvents();   // hashing PBKDF2 berjalan di thread UI
        FirstAdminData d;
        d.username = user->text();
        d.fullName = name->text();
        d.password = pw->text();
        d.confirmPassword = pw2->text();
        const Result r = AuthService::setupFirstAdmin(d);
        ok->setEnabled(true);
        ok->setText(QStringLiteral("Buat Akun Admin"));
        if (!r.ok) { showError(err, r.message); return; }
        dlg.accept();
    });

    user->setFocus();
    return dlg.exec() == QDialog::Accepted;
}

// ---------------------------------------------------------------------------------------------
bool PasswordDialogs::runForcedChange(QWidget* parent, const QString& currentPassword) {
    QDialog dlg(parent);
    dlg.setWindowTitle(QStringLiteral("Ganti Password"));
    dlg.setModal(true);
    dlg.setMinimumWidth(420);

    auto* lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(28, 24, 28, 22);
    lay->setSpacing(8);
    lay->addWidget(titleLabel(QStringLiteral("Buat password baru")));
    lay->addWidget(mutedLabel(QStringLiteral(
        "Password Anda diatur oleh Admin. Demi keamanan, buat password baru yang hanya Anda yang tahu "
        "sebelum melanjutkan.")));

    lay->addSpacing(6);
    lay->addWidget(new QLabel(QStringLiteral("Password baru")));
    auto* pw = passwordEdit(QStringLiteral("Minimal 10 karakter, huruf dan angka"));
    lay->addWidget(pw);
    lay->addWidget(new QLabel(QStringLiteral("Ulangi password baru")));
    auto* pw2 = passwordEdit(QStringLiteral("Ketik ulang password baru"));
    lay->addWidget(pw2);
    lay->addWidget(makeRevealBox({pw, pw2}));

    auto* err = errorLabel();
    lay->addWidget(err);

    auto* row = new QHBoxLayout;
    row->addStretch();
    auto* cancel = makeButton(QStringLiteral("Batal"), QStringLiteral("ghost"));
    auto* ok = makeButton(QStringLiteral("Simpan Password"), QStringLiteral("primary"));
    ok->setDefault(true);
    row->addWidget(cancel);
    row->addWidget(ok);
    lay->addSpacing(6);
    lay->addLayout(row);

    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, [&dlg, pw, pw2, err, ok, currentPassword] {
        err->hide();
        ok->setEnabled(false);
        QApplication::processEvents();
        const Result r = AuthService::changeOwnPassword(currentPassword, pw->text(), pw2->text());
        ok->setEnabled(true);
        if (!r.ok) { showError(err, r.message); return; }
        dlg.accept();
    });

    pw->setFocus();
    return dlg.exec() == QDialog::Accepted;
}

// ---------------------------------------------------------------------------------------------
void PasswordDialogs::showTemporaryPassword(QWidget* parent, const QString& username, const QString& password) {
    QDialog dlg(parent);
    dlg.setWindowTitle(QStringLiteral("Password Sementara"));
    dlg.setModal(true);
    dlg.setMinimumWidth(440);

    auto* lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(28, 24, 28, 22);
    lay->setSpacing(8);
    lay->addWidget(titleLabel(QStringLiteral("Password sementara untuk %1").arg(username)));
    lay->addWidget(mutedLabel(QStringLiteral(
        "Berikan password ini kepada pengguna secara langsung. Password hanya ditampilkan SEKALI dan tidak "
        "disimpan dalam bentuk asli. Pengguna akan diminta menggantinya saat login berikutnya.")));

    auto* field = new QLineEdit(password);
    field->setReadOnly(true);
    field->setStyleSheet(QStringLiteral("font-size: 18px; letter-spacing: 1px;"));
    lay->addSpacing(6);
    lay->addWidget(field);

    auto* row = new QHBoxLayout;
    row->addStretch();
    auto* copy = makeButton(QStringLiteral("Salin"), QStringLiteral("ghost"));
    auto* done = makeButton(QStringLiteral("Selesai"), QStringLiteral("primary"));
    done->setDefault(true);
    row->addWidget(copy);
    row->addWidget(done);
    lay->addSpacing(6);
    lay->addLayout(row);

    QObject::connect(copy, &QPushButton::clicked, &dlg, [field, copy] {
        QApplication::clipboard()->setText(field->text());
        copy->setText(QStringLiteral("Tersalin"));
    });
    QObject::connect(done, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.exec();
}

} // namespace pp
