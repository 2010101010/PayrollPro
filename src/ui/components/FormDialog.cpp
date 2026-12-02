#include "FormDialog.h"

#include "ui/Theme.h"

#include <QCalendarWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSpinBox>
#include <QTimeEdit>
#include <QVBoxLayout>

namespace pp {

bool FormDialog::exec(QWidget* parent, const QString& title, const QList<FormField>& fields, QVariantMap* values,
                      const QString& okText, const std::function<QString(const QVariantMap&)>& validate) {
    QDialog dlg(parent, Qt::Dialog | Qt::FramelessWindowHint);
    dlg.setAttribute(Qt::WA_TranslucentBackground);
    dlg.setModal(true);
    auto* outer = new QVBoxLayout(&dlg);
    outer->setContentsMargins(24, 24, 24, 24);
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    card->setMinimumWidth(480);
    card->setMaximumWidth(560);
    Theme::addShadow(card, 40, 160, 12);
    outer->addWidget(card);
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(24, 22, 24, 20);
    lay->setSpacing(10);
    auto* t = new QLabel(title);
    t->setObjectName(QStringLiteral("H2"));
    lay->addWidget(t);

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    auto* body = new QWidget;
    body->setAutoFillBackground(false);
    auto* form = new QVBoxLayout(body);
    form->setContentsMargins(0, 0, 8, 0);
    form->setSpacing(10);

    QList<QWidget*> widgets;
    QList<QWidget*> boxes;
    for (const FormField& f : fields) {
        const QVariant init = values && values->contains(f.key) ? values->value(f.key) : f.def;
        QWidget* w = nullptr;
        switch (f.kind) {
        case FormField::Text: case FormField::Password: {
            auto* e = new QLineEdit(init.toString());
            if (f.maxLen > 0) e->setMaxLength(f.maxLen);
            if (f.kind == FormField::Password) e->setEchoMode(QLineEdit::Password);
            w = e; break; }
        case FormField::Multiline: {
            auto* e = new QPlainTextEdit(init.toString());
            e->setFixedHeight(88);
            w = e; break; }
        case FormField::Integer: {
            auto* e = new QSpinBox;
            e->setRange(int(f.min), int(qMin(f.max, 2e9)));
            e->setValue(init.toInt());
            w = e; break; }
        case FormField::Money: case FormField::Decimal: {
            auto* e = new QDoubleSpinBox;
            e->setRange(f.min, f.max);
            e->setDecimals(f.kind == FormField::Money ? 0 : 2);
            if (f.kind == FormField::Money) { e->setPrefix(QStringLiteral("Rp ")); e->setGroupSeparatorShown(true); }
            e->setValue(init.toDouble());
            w = e; break; }
        case FormField::Date: {
            auto* e = new QDateEdit(init.toDate().isValid() ? init.toDate() : QDate::currentDate());
            e->setCalendarPopup(true);
            e->calendarWidget()->setMinimumSize(320, 260);
            e->calendarWidget()->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);   // tanpa kolom nomor minggu
            e->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
            w = e; break; }
        case FormField::Time: {
            auto* e = new QTimeEdit(init.toTime().isValid() ? init.toTime() : QTime(8, 0));
            e->setDisplayFormat(QStringLiteral("HH:mm"));
            w = e; break; }
        case FormField::Combo: {
            auto* e = new QComboBox;
            for (const auto& o : f.options) e->addItem(o.first, o.second);
            e->setPlaceholderText(QStringLiteral("Pilih…"));   // kotak wajib yang belum dipilih tidak tampak kosong
            const int idx = e->findData(init);
            e->setCurrentIndex(idx >= 0 ? idx : (f.required ? -1 : 0));
            w = e; break; }
        case FormField::Check: {
            auto* e = new QCheckBox(f.label);
            e->setChecked(init.toBool());
            w = e; break; }
        }
        widgets.append(w);
        auto* box = new QWidget;
        box->setAutoFillBackground(false);
        auto* bl = new QVBoxLayout(box);
        bl->setContentsMargins(0, 0, 0, 0);
        bl->setSpacing(6);
        if (f.kind != FormField::Check) {
            auto* l = new QLabel(f.label + (f.required ? QStringLiteral(" *") : QString()));
            l->setObjectName(QStringLiteral("Caption"));
            bl->addWidget(l);
        }
        bl->addWidget(w);
        if (!f.hint.isEmpty()) {
            auto* h = new QLabel(f.hint);
            h->setObjectName(QStringLiteral("Caption"));
            h->setWordWrap(true);
            bl->addWidget(h);
        }
        form->addWidget(box);
        boxes.append(box);
    }

    // Kolom bersyarat (mis. jam masuk/pulang hanya untuk status Hadir/Terlambat/Pulang Cepat).
    auto refresh = [&fields, &widgets, &boxes]() {
        for (int i = 0; i < fields.size(); ++i) {
            if (fields[i].visibleKey.isEmpty()) continue;
            for (int j = 0; j < fields.size(); ++j) {
                if (fields[j].key != fields[i].visibleKey) continue;
                QVariant cur;
                if (auto* cb = qobject_cast<QComboBox*>(widgets[j])) cur = cb->currentData();
                boxes[i]->setVisible(fields[i].visibleValues.contains(cur));
                break;
            }
        }
    };
    for (int j = 0; j < fields.size(); ++j)
        if (auto* cb = qobject_cast<QComboBox*>(widgets[j]))
            QObject::connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [refresh](int) { refresh(); });
    refresh();
    form->addStretch();
    scroll->setWidget(body);
    // Tanpa tinggi minimum, area gulir memakai ukuran bawaan yang pendek sehingga formulir tampak terpotong.
    const QScreen* screen = parent ? parent->screen() : QGuiApplication::primaryScreen();
    const int room = qMax(160, screen->availableGeometry().height() - 250);
    body->ensurePolished();
    scroll->setMaximumHeight(qMin(560, room));
    scroll->setMinimumHeight(qMin(body->sizeHint().height() + 4, scroll->maximumHeight()));
    lay->addWidget(scroll);

    auto* err = new QLabel;
    err->setObjectName(QStringLiteral("Error"));
    err->setWordWrap(true);
    err->hide();
    lay->addWidget(err);

    auto* row = new QHBoxLayout;
    row->addStretch();
    auto* cancel = new QPushButton(QStringLiteral("Batal"));
    cancel->setProperty("variant", QStringLiteral("ghost"));
    auto* ok = new QPushButton(okText);
    ok->setProperty("variant", QStringLiteral("primary"));
    ok->setDefault(true);
    row->addWidget(cancel);
    row->addWidget(ok);
    lay->addLayout(row);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);

    QVariantMap result;
    QObject::connect(ok, &QPushButton::clicked, &dlg, [&] {
        QVariantMap out;
        for (int i = 0; i < fields.size(); ++i) {
            const FormField& f = fields[i];
            QWidget* w = widgets[i];
            QVariant v;
            switch (f.kind) {
            case FormField::Text: case FormField::Password: v = qobject_cast<QLineEdit*>(w)->text().trimmed(); break;
            case FormField::Multiline: v = qobject_cast<QPlainTextEdit*>(w)->toPlainText().trimmed(); break;
            case FormField::Integer: v = qobject_cast<QSpinBox*>(w)->value(); break;
            case FormField::Money: case FormField::Decimal: v = qobject_cast<QDoubleSpinBox*>(w)->value(); break;
            case FormField::Date: v = qobject_cast<QDateEdit*>(w)->date(); break;
            case FormField::Time: v = qobject_cast<QTimeEdit*>(w)->time(); break;
            case FormField::Combo: v = qobject_cast<QComboBox*>(w)->currentData(); break;
            case FormField::Check: v = qobject_cast<QCheckBox*>(w)->isChecked(); break;
            }
            if (f.required) {
                const bool empty = (f.kind == FormField::Combo) ? (qobject_cast<QComboBox*>(w)->currentIndex() < 0)
                                   : (f.kind == FormField::Text || f.kind == FormField::Password || f.kind == FormField::Multiline) ? v.toString().isEmpty()
                                   : false;
                if (empty) { err->setText(QStringLiteral("%1 wajib diisi.").arg(f.label)); err->show(); w->setFocus(); return; }
            }
            out.insert(f.key, v);
        }
        if (validate) {   // simpan di dalam dialog: bila gagal, pesan tampil di sini dan dialog tetap terbuka
            const QString m = validate(out);
            if (!m.isEmpty()) { err->setText(m); err->show(); return; }
        }
        err->hide();
        result = out;
        dlg.accept();
    });

    if (dlg.exec() != QDialog::Accepted) return false;
    if (values) *values = result;
    return true;
}

} // namespace pp
