#pragma once
#include "services/HrService.h"
#include "ui/components/ConfirmDialog.h"
#include "ui/components/DataPage.h"
#include "ui/components/FormDialog.h"
#include <QDate>
#include <functional>

namespace pp::mod {

inline Options withFirst(const QString& label, const Options& o) {
    Options r;
    r.append({label, QVariant(QStringLiteral(""))});
    r += o;
    return r;
}

inline FilterSpec filter(const Options& o) { FilterSpec f; f.options = o; return f; }

inline FormField field(const QString& key, const QString& label, FormField::Kind kind, bool required = false, int maxLen = 0) {
    FormField f;
    f.key = key; f.label = label; f.kind = kind; f.required = required; f.maxLen = maxLen;
    return f;
}

// Membuka formulir dan menyimpan lewat 'save'. Bila gagal, pesan error tampil DI DALAM formulir
// (formulir tetap terbuka dengan isian terakhir); bila berhasil, formulir menutup dan daftar dimuat ulang.
inline void runForm(DataPage* p, const QString& title, const QList<FormField>& fields, QVariantMap initial,
                    const std::function<Result(const QVariantMap&)>& save) {
    Result last = Result::success();
    QVariantMap v = initial;
    const bool accepted = FormDialog::exec(p, title, fields, &v, QStringLiteral("Simpan"),
        [&](const QVariantMap& vals) -> QString {
            last = save(vals);
            if (last.ok) return QString();
            return last.message.isEmpty() ? QStringLiteral("Data gagal disimpan.") : last.message;
        });
    if (!accepted) return;
    p->report(last);
    p->reload();
}

inline void done(DataPage* p, const Result& r) { p->report(r); if (r.ok) p->reload(); }

} // namespace pp::mod
