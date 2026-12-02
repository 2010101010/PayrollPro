#include "Basics.h"

#include <QGuiApplication>

#include "ui/Theme.h"
#include "ui/components/Assets.h"
#include "ui/components/Icons.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace pp {

QPixmap avatarPixmap(const QString& fullName, int size) {
    const qreal dpr = qApp ? qApp->devicePixelRatio() : 1.0;
    QPixmap pm(qRound(size * dpr), qRound(size * dpr));
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(dpr);

    QString initials;
    const QStringList parts = fullName.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (int i = 0; i < parts.size() && i < 2; ++i) initials += parts[i].left(1).toUpper();
    if (initials.isEmpty()) initials = QStringLiteral("?");

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, size, size);
    g.setColorAt(0, QColor(45, 123, 255));
    g.setColorAt(1, QColor(0, 194, 255));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(QRectF(0, 0, size, size));
    QFont f = p.font();
    f.setPixelSize(qRound(size * 0.38));
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, 0, size, size), Qt::AlignCenter, initials);
    return pm;
}

// ---------------------------------------------------------------------------------------------
LogoMark::LogoMark(int size, QWidget* parent) : QWidget(parent) { setFixedSize(size, size); }

void LogoMark::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPixmap logo = Assets::image(QStringLiteral("logo.png"));
    if (!logo.isNull()) {
        Assets::drawFit(p, rect(), logo);
        return;
    }
    QLinearGradient g(0, 0, width(), height());
    g.setColorAt(0, QColor(45, 123, 255));
    g.setColorAt(1, QColor(0, 212, 255));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(rect(), width() * 0.28, width() * 0.28);
    QFont f = p.font();
    f.setPixelSize(qRound(width() * 0.5));
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(rect(), Qt::AlignCenter, QStringLiteral("P"));
}

// ---------------------------------------------------------------------------------------------
Spinner::Spinner(int size, const QColor& color, QWidget* parent) : QWidget(parent), m_color(color) {
    setFixedSize(size, size);
    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(360.0);
    m_anim->setDuration(900);
    m_anim->setLoopCount(-1);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_angle = v.toReal();
        update();
    });
    hide();
}

void Spinner::start() { show(); m_anim->start(); }
void Spinner::stop() { m_anim->stop(); hide(); }

void Spinner::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(m_color, 2.2);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.drawArc(QRectF(rect()).adjusted(2, 2, -2, -2), int(-m_angle * 16), 100 * 16);
}

// ---------------------------------------------------------------------------------------------
Skeleton::Skeleton(int height, QWidget* parent) : QWidget(parent) {
    setFixedHeight(height);
    m_anim = new QVariantAnimation(this);
    m_anim->setStartValue(-0.3);
    m_anim->setEndValue(1.3);
    m_anim->setDuration(1300);
    m_anim->setLoopCount(-1);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_pos = v.toReal();
        update();
    });
}

void Skeleton::showEvent(QShowEvent*) { m_anim->start(); }
void Skeleton::hideEvent(QHideEvent*) { m_anim->stop(); }

void Skeleton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(width() * (m_pos - 0.3), 0, width() * (m_pos + 0.3), 0);
    g.setColorAt(0, Theme::overlay(10));
    g.setColorAt(0.5, Theme::overlay(34));
    g.setColorAt(1, Theme::overlay(10));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(rect(), 8, 8);
}

// ---------------------------------------------------------------------------------------------
EmptyState::EmptyState(Kind kind, const QString& icon, const QString& title, const QString& text,
                       const QString& actionText, QWidget* parent)
    : QWidget(parent) {
    QColor accent = Theme::Neon;
    if (kind == Error) accent = Theme::Danger;
    else if (kind == Success) accent = Theme::Success;
    else if (kind == Empty) accent = Theme::Muted;

    auto* lay = new QVBoxLayout(this);
    lay->setAlignment(Qt::AlignCenter);
    lay->setSpacing(10);

    auto* ic = new QLabel;
    ic->setFixedSize(72, 72);
    ic->setAlignment(Qt::AlignCenter);
    ic->setStyleSheet(QStringLiteral("background: rgba(%1,%2,%3,28); border-radius: 36px;")
                          .arg(accent.red()).arg(accent.green()).arg(accent.blue()));
    ic->setPixmap(Icons::pixmap(icon, accent, 32));
    lay->addWidget(ic, 0, Qt::AlignHCenter);

    m_title = new QLabel(title);
    m_title->setObjectName(QStringLiteral("H2"));
    m_title->setAlignment(Qt::AlignCenter);
    lay->addWidget(m_title);

    m_text = new QLabel(text);
    m_text->setObjectName(QStringLiteral("Muted"));
    m_text->setAlignment(Qt::AlignCenter);
    m_text->setWordWrap(true);
    m_text->setMaximumWidth(420);
    lay->addWidget(m_text, 0, Qt::AlignHCenter);

    if (!actionText.isEmpty()) {
        auto* b = new QPushButton(actionText);
        b->setProperty("variant", QStringLiteral("primary"));
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, &EmptyState::actionClicked);
        lay->addSpacing(6);
        lay->addWidget(b, 0, Qt::AlignHCenter);
    }
}

void EmptyState::setContent(const QString& title, const QString& text) {
    m_title->setText(title);
    m_text->setText(text);
}

// ---------------------------------------------------------------------------------------------
PaginationBar::PaginationBar(QWidget* parent) : QWidget(parent) {
    auto* l = new QHBoxLayout(this);
    l->setContentsMargins(0, 8, 0, 0);
    m_label = new QLabel;
    m_label->setObjectName(QStringLiteral("Caption"));
    m_prev = new QPushButton;
    m_next = new QPushButton;
    m_prev->setIcon(Icons::icon(QStringLiteral("chevron-left"), Theme::Text, 16));
    m_next->setIcon(Icons::icon(QStringLiteral("chevron-right"), Theme::Text, 16));
    m_prev->setToolTip(QStringLiteral("Halaman sebelumnya"));
    m_next->setToolTip(QStringLiteral("Halaman berikutnya"));
    for (auto* b : {m_prev, m_next}) { b->setProperty("variant", QStringLiteral("ghost")); b->setCursor(Qt::PointingHandCursor); }
    l->addWidget(m_label);
    l->addStretch();
    l->addWidget(m_prev);
    l->addWidget(m_next);
    connect(m_prev, &QPushButton::clicked, this, [this] { setPage(m_page - 1); });
    connect(m_next, &QPushButton::clicked, this, [this] { setPage(m_page + 1); });
    refresh();
}

void PaginationBar::setTotal(int totalItems, int pageSize) {
    m_total = totalItems;
    m_size = qMax(1, pageSize);
    const int pages = qMax(1, (m_total + m_size - 1) / m_size);
    if (m_page >= pages) m_page = pages - 1;
    refresh();
}

void PaginationBar::setPage(int page) {
    const int pages = qMax(1, (m_total + m_size - 1) / m_size);
    page = qBound(0, page, pages - 1);
    if (page == m_page) return;
    m_page = page;
    refresh();
    emit pageChanged(m_page);
}

void PaginationBar::refresh() {
    const int pages = qMax(1, (m_total + m_size - 1) / m_size);
    m_label->setText(QStringLiteral("Halaman %1 dari %2  ·  %3 data").arg(m_page + 1).arg(pages).arg(m_total));
    m_prev->setEnabled(m_page > 0);
    m_next->setEnabled(m_page < pages - 1);
}

} // namespace pp
