#include "NavButton.h"

#include "ui/components/Icons.h"

#include <QEnterEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QVariantAnimation>

namespace pp {

static QColor lerp(const QColor& a, const QColor& b, qreal t) {
    return QColor(qRound(a.red() + (b.red() - a.red()) * t), qRound(a.green() + (b.green() - a.green()) * t),
                  qRound(a.blue() + (b.blue() - a.blue()) * t));
}

NavButton::NavButton(const QString& title, const QString& icon, int level, bool expandable, QWidget* parent)
    : QAbstractButton(parent), m_title(title), m_icon(icon), m_level(level), m_expandable(expandable) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(160);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_hover = v.toReal();
        update();
    });
}

QSize NavButton::sizeHint() const { return QSize(200, m_level == 0 ? 40 : 34); }
// Lebar minimum nol: saat sidebar diperkecil tombol harus ikut menyempit agar ikonnya tetap di tengah dan terlihat.
QSize NavButton::minimumSizeHint() const { return QSize(0, sizeHint().height()); }

void NavButton::setActive(bool a) { if (m_active != a) { m_active = a; update(); } }
void NavButton::setExpanded(bool e) { if (m_expanded != e) { m_expanded = e; update(); } }

void NavButton::setCollapsedMode(bool c) {
    m_collapsed = c;
    setToolTip(c ? m_title : QString());   // tooltip hanya saat sidebar diperkecil
    update();
}

void NavButton::enterEvent(QEnterEvent* e) {
    QAbstractButton::enterEvent(e);
    m_anim->stop();
    m_anim->setStartValue(m_hover);
    m_anim->setEndValue(1.0);
    m_anim->start();
}

void NavButton::leaveEvent(QEvent* e) {
    QAbstractButton::leaveEvent(e);
    m_anim->stop();
    m_anim->setStartValue(m_hover);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void NavButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(8, 2, -8, -2);

    // Sidebar selalu biru tua (tema terang maupun gelap), jadi warnanya tetap.
    p.setPen(Qt::NoPen);
    if (m_active && m_level == 0) {
        QLinearGradient g(r.topLeft(), r.topRight());
        g.setColorAt(0, QColor(22, 100, 222));
        g.setColorAt(1, QColor(14, 66, 156));
        p.setBrush(g);
    } else {
        p.setBrush(m_active ? QColor(40, 120, 255, 80) : QColor(255, 255, 255, int(22 * m_hover)));
    }
    p.drawRoundedRect(r, 8, 8);
    if (m_active && m_level == 0) {
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(0, r.top(), 5, r.height()), 2, 2);
    }

    const QColor fg = m_active ? QColor(Qt::white) : lerp(QColor(196, 213, 245), QColor(Qt::white), m_hover);
    const QColor textColor = fg;

    int x = m_level == 0 ? 20 : 46;
    if (m_collapsed) x = (width() - 20) / 2;
    if (!m_icon.isEmpty()) p.drawPixmap(x, (height() - 20) / 2, Icons::pixmap(m_icon, fg, 20));

    if (!m_collapsed) {
        QFont f = font();
        f.setPixelSize(m_level == 0 ? 13 : 12);
        f.setWeight(m_active || m_level == 0 ? QFont::DemiBold : QFont::Medium);
        p.setFont(f);
        p.setPen(textColor);
        const int tx = m_icon.isEmpty() ? x : x + 32;
        const QRect tr(tx, 0, width() - tx - (m_expandable ? 44 : 20), height());
        p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft,
                   QFontMetrics(f).elidedText(m_title, Qt::ElideRight, tr.width()));
        if (m_expandable)
            p.drawPixmap(width() - 36, (height() - 16) / 2,
                         Icons::pixmap(m_expanded ? QStringLiteral("chevron-down") : QStringLiteral("chevron-right"),
                                       fg, 16));
    }
}

} // namespace pp
