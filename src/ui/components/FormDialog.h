#pragma once
#include <QList>
#include <functional>
#include <QPair>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

class QWidget;

namespace pp {

struct FormField {
    enum Kind { Text, Multiline, Integer, Money, Decimal, Date, Time, Combo, Password, Check };
    QString key, label;
    Kind kind = Text;
    bool required = false;
    int maxLen = 0;
    double min = 0, max = 1e12;
    QList<QPair<QString, QVariant>> options;   // untuk Combo: (teks, nilai)
    QVariant def;
    QString hint;
    // Tampilkan kolom ini hanya bila nilai kolom Combo 'visibleKey' termasuk salah satu 'visibleValues'.
    QString visibleKey;
    QVariantList visibleValues;
};

// Dialog formulir bertema gelap dengan validasi. values: nilai awal (masuk) dan hasil (keluar).
class FormDialog {
public:
    static bool exec(QWidget* parent, const QString& title, const QList<FormField>& fields, QVariantMap* values,
                     const QString& okText = QStringLiteral("Simpan"),
                     const std::function<QString(const QVariantMap&)>& validate = nullptr);   // validate: pesan error = dialog tetap terbuka
};

} // namespace pp
