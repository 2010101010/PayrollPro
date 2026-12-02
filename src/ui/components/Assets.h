#pragma once
#include <QPixmap>
#include <QRectF>
#include <QString>

class QPainter;

namespace pp::Assets {

// Gambar dekoratif dari folder resources/images di samping .exe. Mengembalikan pixmap kosong bila tidak ada,
// sehingga pemanggil harus menyediakan tampilan pengganti (warna polos / gradien).
QPixmap image(const QString& fileName);

// Gambar mengisi penuh rect tanpa gepeng (bagian berlebih dipotong). fx/fy: titik fokus 0..1.
void drawCover(QPainter& p, const QRectF& rect, const QPixmap& pm, qreal fx = 0.5, qreal fy = 0.5);

// Menggambar gambar utuh (proporsi tetap) di tengah rect. Diperkecil dengan perataan area agar tepinya halus.
void drawFit(QPainter& p, const QRectF& rect, const QPixmap& pm);

} // namespace pp::Assets
