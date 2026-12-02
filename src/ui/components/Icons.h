#pragma once
#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>

namespace pp {

// Ikon SVG garis (stroke) tertanam di kode, diwarnai saat dirender. Tidak butuh berkas eksternal.
class Icons {
public:
    static QPixmap pixmap(const QString& name, const QColor& color, int size = 20);
    static QIcon icon(const QString& name, const QColor& color, int size = 20);
};

} // namespace pp
