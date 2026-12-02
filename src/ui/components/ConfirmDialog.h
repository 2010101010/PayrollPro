#pragma once
#include <QString>
#include <QStringList>

class QWidget;

namespace pp {

// Dialog bertema gelap (menggantikan QMessageBox/QInputDialog bawaan).
class ConfirmDialog {
public:
    static bool ask(QWidget* parent, const QString& title, const QString& text,
                    const QString& confirmText = QStringLiteral("Ya"), bool danger = false);
    // Mengembalikan teks; *ok=false bila dibatalkan.
    static QString askText(QWidget* parent, const QString& title, const QString& label,
                           const QString& placeholder, bool* ok, const QString& confirmText = QStringLiteral("Simpan"));
    static QString askChoice(QWidget* parent, const QString& title, const QString& label,
                             const QStringList& items, int current, bool* ok);
};

} // namespace pp
