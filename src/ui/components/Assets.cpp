#include "Assets.h"

#include <QCoreApplication>
#include <QDebug>
#include <QHash>
#include <QPainter>

namespace pp::Assets {

QPixmap image(const QString& fileName) {
    static QHash<QString, QPixmap> cache;
    if (const auto it = cache.constFind(fileName); it != cache.constEnd()) return it.value();
    const QString path = QCoreApplication::applicationDirPath() + QStringLiteral("/resources/images/") + fileName;
    QPixmap pm(path);
    if (pm.isNull()) qWarning() << "Gambar tidak ditemukan:" << path;
    cache.insert(fileName, pm);
    return pm;
}

void drawCover(QPainter& p, const QRectF& rect, const QPixmap& pm, qreal fx, qreal fy) {
    if (pm.isNull() || rect.isEmpty()) return;
    const qreal scale = qMax(rect.width() / pm.width(), rect.height() / pm.height());
    const QSizeF src(rect.width() / scale, rect.height() / scale);
    const QRectF source(QPointF((pm.width() - src.width()) * fx, (pm.height() - src.height()) * fy), src);
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawPixmap(rect, pm, source);
    p.restore();
}

void drawFit(QPainter& p, const QRectF& rect, const QPixmap& pm) {
    if (pm.isNull() || rect.isEmpty()) return;
    const qreal dpr = p.device()->devicePixelRatioF();
    QPixmap scaled = pm.scaled((rect.size() * dpr).toSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(dpr);
    const QSizeF s = QSizeF(scaled.size()) / dpr;
    p.drawPixmap(rect.center() - QPointF(s.width() / 2, s.height() / 2), scaled);
}

} // namespace pp::Assets
