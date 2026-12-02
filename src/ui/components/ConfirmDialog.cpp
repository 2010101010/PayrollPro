#include "ConfirmDialog.h"

#include "ui/Theme.h"

#include <QComboBox>
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace pp {

namespace {

// Membangun dialog tanpa bingkai dengan kartu di tengah. 'extra' (opsional) disisipkan di bawah teks.
QDialog* makeDialog(QWidget* parent, const QString& title, const QString& text, QWidget* extra,
                    const QString& confirmText, bool danger) {
    auto* dlg = new QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint);
    dlg->setAttribute(Qt::WA_TranslucentBackground);
    dlg->setModal(true);

    auto* outer = new QVBoxLayout(dlg);
    outer->setContentsMargins(24, 24, 24, 24);
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    card->setMinimumWidth(400);
    card->setMaximumWidth(460);
    Theme::addShadow(card, 40, 160, 12);
    outer->addWidget(card);

    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(24, 22, 24, 20);
    lay->setSpacing(10);
    auto* t = new QLabel(title);
    t->setObjectName(QStringLiteral("H2"));
    lay->addWidget(t);
    if (!text.isEmpty()) {
        auto* m = new QLabel(text);
        m->setObjectName(QStringLiteral("Muted"));
        m->setWordWrap(true);
        lay->addWidget(m);
    }
    if (extra) lay->addWidget(extra);
    lay->addSpacing(8);

    auto* row = new QHBoxLayout;
    row->addStretch();
    auto* cancel = new QPushButton(QStringLiteral("Batal"));
    cancel->setProperty("variant", QStringLiteral("ghost"));
    auto* ok = new QPushButton(confirmText);
    ok->setProperty("variant", danger ? QStringLiteral("danger") : QStringLiteral("primary"));
    ok->setDefault(true);
    cancel->setCursor(Qt::PointingHandCursor);
    ok->setCursor(Qt::PointingHandCursor);
    row->addWidget(cancel);
    row->addWidget(ok);
    lay->addLayout(row);
    QObject::connect(cancel, &QPushButton::clicked, dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, dlg, &QDialog::accept);
    return dlg;
}

} // namespace

bool ConfirmDialog::ask(QWidget* parent, const QString& title, const QString& text,
                        const QString& confirmText, bool danger) {
    QDialog* dlg = makeDialog(parent, title, text, nullptr, confirmText, danger);
    const bool ok = dlg->exec() == QDialog::Accepted;
    delete dlg;
    return ok;
}

QString ConfirmDialog::askText(QWidget* parent, const QString& title, const QString& label,
                               const QString& placeholder, bool* ok, const QString& confirmText) {
    auto* edit = new QLineEdit;
    edit->setPlaceholderText(placeholder);
    QDialog* dlg = makeDialog(parent, title, label, edit, confirmText, false);
    edit->setFocus();
    const bool accepted = dlg->exec() == QDialog::Accepted;
    const QString v = edit->text();
    delete dlg;
    if (ok) *ok = accepted;
    return accepted ? v : QString();
}

QString ConfirmDialog::askChoice(QWidget* parent, const QString& title, const QString& label,
                                 const QStringList& items, int current, bool* ok) {
    auto* box = new QComboBox;
    box->addItems(items);
    box->setCurrentIndex(qBound(0, current, qMax(0, int(items.size()) - 1)));
    QDialog* dlg = makeDialog(parent, title, label, box, QStringLiteral("Simpan"), false);
    const bool accepted = dlg->exec() == QDialog::Accepted;
    const QString v = box->currentText();
    delete dlg;
    if (ok) *ok = accepted;
    return accepted ? v : QString();
}

} // namespace pp
