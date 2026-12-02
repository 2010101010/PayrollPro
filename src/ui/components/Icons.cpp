#include "Icons.h"

#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QSvgRenderer>

namespace pp {

namespace {
const QHash<QString, QString>& paths() {
    static const QHash<QString, QString> h = {
        {"login", "<path d='M15 3h4a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2h-4'/><path d='M10 17l5-5-5-5'/><path d='M15 12H3'/>"},
        {"headset", "<path d='M4 15v-3a8 8 0 0 1 16 0v3'/><rect x='3' y='13' width='4' height='6' rx='1.5'/><rect x='17' y='13' width='4' height='6' rx='1.5'/><path d='M19 19c0 1.8-2.5 2.5-6 2.5'/>"},
        {"arrow-right", "<path d='M5 12h14'/><path d='M13 6l6 6-6 6'/>"},
        {"pin", "<path d='M12 17v5'/><path d='M8 3h8l-1 7 3 4H6l3-4z'/>"},
        {"calculator", "<rect x='5' y='2' width='14' height='20' rx='2'/><path d='M8 6h8'/><path d='M8 11h.01'/><path d='M12 11h.01'/><path d='M16 11h.01'/><path d='M8 15h.01'/><path d='M12 15h.01'/><path d='M16 15h.01'/><path d='M8 18h.01'/><path d='M12 18h.01'/><path d='M16 18h.01'/>"},
        {"home", "<path d='M3 11l9-8 9 8'/><path d='M5 9.5V21h14V9.5'/><path d='M10 21v-6h4v6'/>"},
        {"users", "<circle cx='9' cy='7' r='4'/><path d='M2 21v-1a6 6 0 0 1 6-6h2a6 6 0 0 1 6 6v1'/><path d='M16 3.1a4 4 0 0 1 0 7.8'/><path d='M22 21v-1a6 6 0 0 0-4-5.6'/>"},
        {"user", "<circle cx='12' cy='8' r='4'/><path d='M4 21v-1a8 8 0 0 1 16 0v1'/>"},
        {"user-plus", "<circle cx='9' cy='7' r='4'/><path d='M2 21v-1a6 6 0 0 1 6-6h2a6 6 0 0 1 6 6v1'/><path d='M19 8v6'/><path d='M22 11h-6'/>"},
        {"clock", "<circle cx='12' cy='12' r='9'/><path d='M12 7v5l3 2'/>"},
        {"sun", "<circle cx='12' cy='12' r='4'/><path d='M12 2v2'/><path d='M12 20v2'/><path d='M4.9 4.9l1.4 1.4'/><path d='M17.7 17.7l1.4 1.4'/><path d='M2 12h2'/><path d='M20 12h2'/><path d='M6.3 17.7l-1.4 1.4'/><path d='M19.1 4.9l-1.4 1.4'/>"},
        {"moon", "<path d='M21 12.8A9 9 0 1 1 11.2 3 7 7 0 0 0 21 12.8z'/>"},
        {"gift", "<path d='M20 12v9H4v-9'/><path d='M2 7h20v5H2z'/><path d='M12 22V7'/><path d='M12 7H7.5a2.5 2.5 0 1 1 0-5C11 2 12 7 12 7z'/><path d='M12 7h4.5a2.5 2.5 0 1 0 0-5C13 2 12 7 12 7z'/>"},
        {"wallet", "<path d='M20 12V8H6a2 2 0 0 1 0-4h12v4'/><path d='M4 6v12a2 2 0 0 0 2 2h14v-4'/><path d='M18 12a2 2 0 0 0 0 4h4v-4z'/>"},
        {"cash", "<rect x='2' y='6' width='20' height='12' rx='2'/><circle cx='12' cy='12' r='2.5'/><path d='M6 12h.01'/><path d='M18 12h.01'/>"},
        {"shield", "<path d='M12 2l8 3v6c0 5-3.5 9-8 11-4.5-2-8-6-8-11V5z'/><path d='M9 12l2 2 4-4'/>"},
        {"sliders", "<path d='M4 21v-7'/><path d='M4 10V3'/><path d='M12 21v-9'/><path d='M12 8V3'/><path d='M20 21v-5'/><path d='M20 12V3'/><path d='M1 14h6'/><path d='M9 8h6'/><path d='M17 16h6'/>"},
        {"message", "<path d='M21 15a2 2 0 0 1-2 2H7l-4 4V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z'/>"},
        {"info", "<circle cx='12' cy='12' r='9'/><path d='M12 16v-4'/><path d='M12 8h.01'/>"},
        {"bell", "<path d='M18 8a6 6 0 0 0-12 0c0 7-3 9-3 9h18s-3-2-3-9'/><path d='M13.7 21a2 2 0 0 1-3.4 0'/>"},
        {"search", "<circle cx='11' cy='11' r='7'/><path d='M21 21l-4.3-4.3'/>"},
        {"logout", "<path d='M9 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h4'/><path d='M16 17l5-5-5-5'/><path d='M21 12H9'/>"},
        {"chevron-down", "<path d='M6 9l6 6 6-6'/>"},
        {"chevron-up", "<path d='M6 15l6-6 6 6'/>"},
        {"chevron-right", "<path d='M9 18l6-6-6-6'/>"},
        {"chevron-left", "<path d='M15 18l-6-6 6-6'/>"},
        {"menu", "<path d='M3 6h18'/><path d='M3 12h18'/><path d='M3 18h18'/>"},
        {"panel-left", "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M9 3v18'/>"},
        {"eye", "<path d='M1 12s4-8 11-8 11 8 11 8-4 8-11 8-11-8-11-8z'/><circle cx='12' cy='12' r='3'/>"},
        {"eye-off", "<path d='M1 12s4-8 11-8 11 8 11 8-4 8-11 8-11-8-11-8z'/><circle cx='12' cy='12' r='3'/><path d='M3 3l18 18'/>"},
        {"check", "<path d='M20 6L9 17l-5-5'/>"},
        {"check-circle", "<circle cx='12' cy='12' r='9'/><path d='M8 12l3 3 5-6'/>"},
        {"x", "<path d='M18 6L6 18'/><path d='M6 6l12 12'/>"},
        {"alert", "<path d='M10.3 3.9L1.8 18a2 2 0 0 0 1.7 3h17a2 2 0 0 0 1.7-3L13.7 3.9a2 2 0 0 0-3.4 0z'/><path d='M12 9v4'/><path d='M12 17h.01'/>"},
        {"lock", "<rect x='3' y='11' width='18' height='11' rx='2'/><path d='M7 11V7a5 5 0 0 1 10 0v4'/>"},
        {"mail", "<rect x='2' y='4' width='20' height='16' rx='2'/><path d='M2 7l10 7 10-7'/>"},
        {"phone", "<rect x='6' y='2' width='12' height='20' rx='2'/><path d='M12 18h.01'/>"},
        {"qr", "<path d='M3 3h7v7H3z'/><path d='M14 3h7v7h-7z'/><path d='M3 14h7v7H3z'/><path d='M14 14h3v3h-3z'/><path d='M20 14v7h-3'/>"},
        {"chart", "<path d='M3 3v18h18'/><path d='M7 15l4-4 3 3 5-6'/>"},
        {"plus", "<path d='M12 5v14'/><path d='M5 12h14'/>"},
        {"refresh", "<path d='M23 4v6h-6'/><path d='M1 20v-6h6'/><path d='M3.5 9a9 9 0 0 1 14.9-3.4L23 10'/><path d='M1 14l4.6 4.4A9 9 0 0 0 20.5 15'/>"},
        {"building", "<path d='M3 21h18'/><path d='M5 21V5a2 2 0 0 1 2-2h10a2 2 0 0 1 2 2v16'/><path d='M9 7h2'/><path d='M13 7h2'/><path d='M9 11h2'/><path d='M13 11h2'/><path d='M10 21v-4h4v4'/>"},
        {"calendar", "<rect x='3' y='4' width='18' height='18' rx='2'/><path d='M16 2v4'/><path d='M8 2v4'/><path d='M3 10h18'/>"},
        {"megaphone", "<path d='M3 11v2a1 1 0 0 0 1 1h2l5 4V6L6 10H4a1 1 0 0 0-1 1z'/><path d='M15 9a4 4 0 0 1 0 6'/><path d='M18 6.5a8 8 0 0 1 0 11'/>"},
        {"activity", "<path d='M22 12h-4l-3 9L9 3l-3 9H2'/>"},
        {"zap", "<path d='M13 2L3 14h9l-1 8 10-12h-9l1-8z'/>"},
        {"database", "<path d='M4 6c0 1.7 3.6 3 8 3s8-1.3 8-3-3.6-3-8-3-8 1.3-8 3z'/><path d='M4 6v6c0 1.7 3.6 3 8 3s8-1.3 8-3V6'/><path d='M4 12v6c0 1.7 3.6 3 8 3s8-1.3 8-3v-6'/>"},
        {"inbox", "<path d='M22 12h-6l-2 3h-4l-2-3H2'/><path d='M5.5 5h13L22 12v6a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2v-6z'/>"},
        {"hourglass", "<path d='M6 2h12'/><path d='M6 22h12'/><path d='M6 2v4l6 6-6 6v4'/><path d='M18 2v4l-6 6 6 6v4'/>"},
    };
    return h;
}
} // namespace

QPixmap Icons::pixmap(const QString& name, const QColor& color, int size) {
    static QHash<QString, QPixmap> cache;
    const qreal dpr = qApp ? qApp->devicePixelRatio() : 1.0;
    const QString key = QStringLiteral("%1|%2|%3|%4").arg(name, color.name(QColor::HexArgb)).arg(size).arg(dpr);
    if (const auto it = cache.constFind(key); it != cache.constEnd()) return it.value();

    const int px = qRound(size * dpr);
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(dpr);

    const QString body = paths().value(name);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    if (body.isEmpty()) {                         // ikon tidak dikenal -> lingkaran
        p.setPen(QPen(color, 1.8));
        p.drawEllipse(QRectF(3, 3, size - 6, size - 6));
    } else {
        const QString svg = QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' "
            "stroke-opacity='%2' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>%3</svg>")
            .arg(color.name(), QString::number(color.alphaF(), 'f', 3), body);
        QSvgRenderer r(svg.toUtf8());
        r.render(&p, QRectF(0, 0, size, size));
    }
    p.end();
    cache.insert(key, pm);
    return pm;
}

QIcon Icons::icon(const QString& name, const QColor& color, int size) {
    return QIcon(pixmap(name, color, size));
}

} // namespace pp
