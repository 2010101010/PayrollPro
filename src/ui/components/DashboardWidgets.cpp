#include "DashboardWidgets.h"

#include "ui/Theme.h"
#include "ui/components/Assets.h"
#include "ui/components/Icons.h"

#include <QHBoxLayout>
#include <QHelpEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>

namespace pp {

namespace {
QFont sized(const QFont& base, int px, QFont::Weight weight = QFont::Normal) {
    QFont f = base;
    f.setPixelSize(px);
    f.setWeight(weight);
    return f;
}

void drawElided(QPainter& p, const QRectF& r, const QString& text, int flags = Qt::AlignLeft | Qt::AlignVCenter) {
    p.drawText(r, flags, QFontMetrics(p.font()).elidedText(text, Qt::ElideRight, int(r.width())));
}
} // namespace

// ---------------------------------------------------------------------------------------------
void BannerBody::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), Theme::Bg);
    const QRectF banner(0, 0, width(), 200);
    const QPixmap pm = Assets::image(QStringLiteral("dashboard_banner.jpg"));
    if (!pm.isNull()) {
        Assets::drawCover(p, banner, pm, 1.0, 0.35);
    } else {
        QLinearGradient g(0, 0, width(), 0);
        g.setColorAt(0, Theme::Surface2);
        g.setColorAt(1, Theme::withAlpha(Theme::Neon, 70));
        p.fillRect(banner, g);
    }
    // Sisi kiri diredupkan agar judul terbaca; tema gelap meredupkan seluruh foto.
    if (Theme::isDark()) p.fillRect(banner, Theme::withAlpha(Theme::Bg, 150));
    QLinearGradient left(0, 0, width() * 0.65, 0);
    left.setColorAt(0, Theme::withAlpha(Theme::Bg, 235));
    left.setColorAt(1, Theme::withAlpha(Theme::Bg, 0));
    p.fillRect(banner, left);
    QLinearGradient fade(0, 120, 0, 200);
    fade.setColorAt(0, Theme::withAlpha(Theme::Bg, 0));
    fade.setColorAt(1, Theme::Bg);
    p.fillRect(QRectF(0, 120, width(), 81), fade);
}

// ---------------------------------------------------------------------------------------------
StatTile::StatTile(const QString& title, const QString& icon, const QColor& accent, QWidget* parent)
    : QAbstractButton(parent), m_title(title), m_icon(icon), m_accent(accent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFocusPolicy(Qt::NoFocus);
    Theme::addShadow(this, 24, 80, 6);
}

void StatTile::setValue(const QString& value, const QString& shortValue) {
    m_value = value;
    m_short = shortValue;
    setToolTip(m_title + QStringLiteral(": ") + value);
    update();
}

void StatTile::setHint(const QString& hint, const QColor& color) {
    m_hint = hint;
    m_hintColor = color;
    update();
}

void StatTile::setSeries(const QVector<double>& series) {
    m_series = series;
    update();
}

void StatTile::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QLinearGradient bg(r.topLeft(), r.bottomRight());
    bg.setColorAt(0, Theme::Surface);
    bg.setColorAt(1, Theme::isDark() ? Theme::Surface2 : QColor(255 - (255 - m_accent.red()) / 11,
                                                                255 - (255 - m_accent.green()) / 11,
                                                                255 - (255 - m_accent.blue()) / 11));
    p.setBrush(bg);
    p.setPen(QPen(Theme::Border, 1));
    p.drawRoundedRect(r, 14, 14);

    const bool narrow = width() < 182;
    const int box = narrow ? 36 : width() < 230 ? 44 : 54;
    const QRectF icon(14, narrow ? 12 : 18, box, box);
    p.setPen(Qt::NoPen);
    p.setBrush(m_accent);
    p.drawRoundedRect(icon, 12, 12);
    const int is = narrow ? 20 : 28;
    p.drawPixmap(QPointF(icon.center().x() - is / 2.0, icon.center().y() - is / 2.0), Icons::pixmap(m_icon, Qt::white, is));

    const qreal tx = icon.right() + 10, tw = width() - tx - 8;
    p.setPen(Theme::Text);
    p.setFont(sized(font(), 12));
    if (narrow) p.drawText(QRectF(tx, 10, tw, 40), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, m_title);
    else {
        int tp = 12;   // judul dikecilkan sedikit sebelum terpaksa disingkat
        while (tp > 10 && QFontMetrics(sized(font(), tp)).horizontalAdvance(m_title) > tw) --tp;
        p.setFont(sized(font(), tp));
        drawElided(p, QRectF(tx, 18, tw, 18), m_title);
    }

    // Nilai mengecil bila tidak muat; sebagai pilihan terakhir dipakai bentuk ringkas.
    const QRectF vr = narrow ? QRectF(14, 54, width() - 24, 28) : QRectF(tx, 40, tw, 30);
    int px = 22;
    while (px > 15 && QFontMetrics(sized(font(), px, QFont::Bold)).horizontalAdvance(m_value) > vr.width()) --px;
    p.setFont(sized(font(), px, QFont::Bold));
    const bool fits = QFontMetrics(p.font()).horizontalAdvance(m_value) <= vr.width();
    drawElided(p, vr, fits || m_short.isEmpty() ? m_value : m_short);

    p.setFont(sized(font(), 11));
    p.setPen(m_hintColor.isValid() ? m_hintColor : Theme::Muted);
    const bool spark = m_series.size() >= 2 && std::any_of(m_series.begin(), m_series.end(), [](double v) { return v > 0; });
    const QRectF hr = narrow ? QRectF(14, 86, width() - 24, 18) : QRectF(tx, 74, tw, 18);
    drawElided(p, hr, m_hint);

    if (!spark) return;
    const QRectF s(width() * 0.45, height() - 22, width() * 0.55 - 10, 16);
    const double mx = *std::max_element(m_series.begin(), m_series.end());
    const double mn = *std::min_element(m_series.begin(), m_series.end());
    QPainterPath line;
    for (int i = 0; i < m_series.size(); ++i) {
        const double t = mx > mn ? (m_series[i] - mn) / (mx - mn) : 0.5;
        const QPointF pt(s.left() + s.width() * i / (m_series.size() - 1), s.bottom() - s.height() * t);
        if (i == 0) line.moveTo(pt); else line.lineTo(pt);
    }
    QPainterPath area = line;
    area.lineTo(s.right(), height() - 3);
    area.lineTo(s.left(), height() - 3);
    area.closeSubpath();
    p.fillPath(area, Theme::withAlpha(m_accent, 28));
    p.strokePath(line, QPen(m_accent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}

// ---------------------------------------------------------------------------------------------
DonutChart::DonutChart(QWidget* parent) : QWidget(parent) {}

void DonutChart::setData(const QList<Slice>& slices, int total) {
    m_slices = slices;
    m_total = total;
    update();
}

void DonutChart::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    int recorded = 0;
    for (const Slice& s : m_slices) recorded += s.value;
    const int base = qMax(m_total, recorded);

    // Legenda di samping cincin bila cukup lebar, di bawahnya bila sempit.
    const bool side = width() >= 270;
    const qreal d = side ? qMin(width() - 130, height() - 20) : qMin(width() - 20, height() - 96);
    const QRectF ring = side ? QRectF(6, (height() - d) / 2, d, d) : QRectF((width() - d) / 2, 4, d, d);
    const qreal thick = d * 0.13;
    const QRectF arc = ring.adjusted(thick / 2, thick / 2, -thick / 2, -thick / 2);

    p.setPen(QPen(Theme::overlay(22), thick, Qt::SolidLine, Qt::FlatCap));
    p.drawEllipse(arc);
    double angle = 90.0;
    for (const Slice& s : m_slices) {
        if (s.value <= 0 || base <= 0) continue;
        const double span = 360.0 * s.value / base;
        p.setPen(QPen(s.color, thick, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(arc, qRound(angle * 16), -qRound(span * 16));
        angle -= span;
    }

    const int hadir = m_slices.isEmpty() ? 0 : m_slices.first().value;
    p.setPen(Theme::Text);
    p.setFont(sized(font(), qMax(16, int(d * 0.17)), QFont::Bold));
    const QString pct = base > 0 ? QStringLiteral("%1%").arg(100.0 * hadir / base, 0, 'f', 1) : QStringLiteral("—");
    p.drawText(ring.adjusted(0, -12, 0, -12), Qt::AlignCenter, pct);
    p.setFont(sized(font(), 11));
    p.drawText(ring.adjusted(0, d * 0.25, 0, d * 0.25), Qt::AlignCenter, QStringLiteral("Kehadiran"));

    p.setFont(sized(font(), 12));
    for (int i = 0; i < m_slices.size(); ++i) {
        const Slice& s = m_slices[i];
        QRectF row;
        if (side) {
            const qreal top = (height() - m_slices.size() * 30) / 2.0;
            row = QRectF(ring.right() + 16, top + i * 30, width() - ring.right() - 20, 30);
        } else {
            const qreal w = width() / 2.0;
            row = QRectF((i % 2) * w + 8, ring.bottom() + 12 + (i / 2) * 26, w - 16, 26);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(s.color);
        p.drawEllipse(QPointF(row.left() + 5, row.center().y()), 5.0, 5.0);
        p.setPen(Theme::Text);
        p.drawText(row.adjusted(16, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, s.label);
        p.drawText(row, Qt::AlignVCenter | Qt::AlignRight, QString::number(s.value));
    }
}

// ---------------------------------------------------------------------------------------------
ActivityTimeline::ActivityTimeline(const QList<DashboardData::Activity>& items, QWidget* parent)
    : QWidget(parent), m_items(items) {
    setMinimumHeight(static_cast<int>(m_items.size()) * 54);
}

void ActivityTimeline::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    for (int i = 0; i < m_items.size(); ++i) {
        const auto& a = m_items[i];
        const qreal y = i * 54;
        QString icon = QStringLiteral("info");
        QColor color(20, 120, 240);
        if (a.type.startsWith(QLatin1String("PAYROLL"))) { icon = QStringLiteral("check"); color = QColor(22, 163, 90); }
        else if (a.type == QLatin1String("LOGIN") || a.type == QLatin1String("LOGOUT")) { icon = QStringLiteral("user"); }
        else if (a.type == QLatin1String("REGISTRASI") || a.type == QLatin1String("APPROVE") || a.type == QLatin1String("ACTIVATE")) {
            icon = QStringLiteral("user-plus"); color = QColor(124, 77, 230);
        } else if (a.type == QLatin1String("REJECT") || a.type == QLatin1String("LOGIN_GAGAL") || a.type == QLatin1String("LOGIN_DITOLAK")
                   || a.type == QLatin1String("AKSES_DITOLAK") || a.type == QLatin1String("DEACTIVATE")) {
            icon = QStringLiteral("alert"); color = QColor(245, 130, 20);
        }
        if (i + 1 < m_items.size()) {
            p.setPen(QPen(Theme::Border, 2));
            p.drawLine(QPointF(15, y + 34), QPointF(15, y + 56));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(15, y + 18), 14.0, 14.0);
        p.drawPixmap(QPointF(7, y + 10), Icons::pixmap(icon, Qt::white, 16));

        p.setFont(sized(font(), 11));
        const int tw = QFontMetrics(p.font()).horizontalAdvance(a.when) + 4;
        p.setPen(Theme::Muted);
        p.drawText(QRectF(width() - tw, y + 2, tw, 18), Qt::AlignRight | Qt::AlignVCenter, a.when);
        drawElided(p, QRectF(40, y + 20, width() - 42, 18), a.detail);
        p.setPen(Theme::Text);
        p.setFont(sized(font(), 12, QFont::DemiBold));
        drawElided(p, QRectF(40, y + 2, width() - 46 - tw, 18), a.title);
    }
}

bool ActivityTimeline::event(QEvent* e) {
    if (e->type() == QEvent::ToolTip) {
        auto* h = static_cast<QHelpEvent*>(e);
        const int i = h->pos().y() / 54;
        if (i >= 0 && i < m_items.size())
            QToolTip::showText(h->globalPos(), m_items[i].title + QLatin1Char('\n') + m_items[i].detail, this);
        else
            QToolTip::hideText();
        return true;
    }
    return QWidget::event(e);
}

// ---------------------------------------------------------------------------------------------
ActionTile::ActionTile(const QString& title, const QString& icon, const QColor& accent, QWidget* parent)
    : QAbstractButton(parent), m_title(title), m_icon(icon), m_accent(accent) {
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setToolTip(title);
}

void ActionTile::enterEvent(QEnterEvent* e) { QAbstractButton::enterEvent(e); update(); }
void ActionTile::leaveEvent(QEvent* e) { QAbstractButton::leaveEvent(e); update(); }

void ActionTile::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const bool hot = underMouse() || hasFocus();
    p.setBrush(Theme::withAlpha(m_accent, hot ? 55 : 24));
    p.setPen(QPen(Theme::withAlpha(m_accent, hot ? 160 : 55), 1));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);
    p.drawPixmap(QPointF((width() - 32) / 2.0, 18), Icons::pixmap(m_icon, m_accent, 32));
    p.setPen(Theme::Text);
    p.setFont(sized(font(), width() < 78 ? 10 : 12, QFont::Medium));
    p.drawText(QRectF(3, 58, width() - 6, 44), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_title);
}

// ---------------------------------------------------------------------------------------------
PromoCard::PromoCard(QWidget* parent) : QFrame(parent) {
    setMinimumSize(230, 180);
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(20, 18, 20, 18);
    l->setSpacing(6);
    auto* title = new QLabel(QStringLiteral("PayrollPro<br><span style='font-size:14px'>Solusi HR &amp; Payroll Terpercaya</span>"));
    title->setStyleSheet(QStringLiteral("color: white; font-size: 18px; font-weight: 700;"));
    title->setWordWrap(true);
    auto* text = new QLabel(QStringLiteral("Mendukung pengelolaan SDM perusahaan secara profesional dan efisien."));
    text->setStyleSheet(QStringLiteral("color: #D5E4FF; font-size: 11px;"));
    text->setWordWrap(true);
    text->setMaximumWidth(190);
    auto* about = new QPushButton(QStringLiteral("Tentang Aplikasi  →"));
    about->setCursor(Qt::PointingHandCursor);
    about->setStyleSheet(QStringLiteral(
        "QPushButton { background: #1673F5; color: white; border: none; border-radius: 15px; padding: 7px 16px; }"
        "QPushButton:hover { background: #3A8CFF; }"));
    connect(about, &QPushButton::clicked, this, &PromoCard::aboutClicked);
    l->addWidget(title);
    l->addWidget(text);
    l->addStretch();
    l->addWidget(about, 0, Qt::AlignLeft);
}

void PromoCard::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(rect()), 16, 16);
    p.setClipPath(clip);
    QLinearGradient bg(0, 0, width(), height());
    bg.setColorAt(0, QColor(8, 28, 70));
    bg.setColorAt(1, QColor(10, 55, 125));
    p.fillRect(rect(), bg);
    const QPixmap chart = Assets::image(QStringLiteral("promo_chart.png"));
    if (chart.isNull()) return;
    const qreal h = qMin<qreal>(height() * 0.66, width() * 0.36);
    const qreal w = h * chart.width() / chart.height();
    const QRectF target(width() - w, height() - h, w, h);
    // Tepi kiri gambar dilebur ke warna latar.
    QPixmap soft(chart.size());
    soft.fill(Qt::transparent);
    QPainter sp(&soft);
    sp.drawPixmap(0, 0, chart);
    sp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    QLinearGradient mx(0, 0, chart.width() * 0.4, 0);
    mx.setColorAt(0, QColor(0, 0, 0, 0));
    mx.setColorAt(1, QColor(0, 0, 0, 255));
    sp.fillRect(soft.rect(), mx);
    QLinearGradient my(0, 0, 0, chart.height() * 0.25);
    my.setColorAt(0, QColor(0, 0, 0, 0));
    my.setColorAt(1, QColor(0, 0, 0, 255));
    sp.fillRect(soft.rect(), my);
    sp.end();
    p.drawPixmap(target, soft, soft.rect());
}

} // namespace pp
