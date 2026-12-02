#include "Sidebar.h"

#include "security/SessionContext.h"
#include "ui/components/Assets.h"
#include "ui/components/Basics.h"
#include "ui/components/Icons.h"
#include "ui/components/NavButton.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace pp {

Sidebar::Sidebar(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("Sidebar"));
    setFixedWidth(kExpandedWidth);
    setStyleSheet(QStringLiteral(
        "QFrame#Sidebar { background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #0B2152, stop:1 #05112E); border: none; }"
        "QScrollArea, QWidget#SideMenu { background: transparent; border: none; }"
        "QLabel#SideName { color: white; font-size: 18px; font-weight: 700; }"
        "QLabel#SideTag { color: #B9CBF2; font-size: 11px; }"
        "QFrame#SideProfile { background: rgba(20,60,130,170); border: 1px solid rgba(120,170,255,70); border-radius: 12px; }"
        "QLabel#SideUser { color: white; font-weight: 600; }"
        "QLabel#SideRole { color: #B9CBF2; font-size: 12px; }"
        "QScrollBar:vertical { width: 6px; } QScrollBar::handle:vertical { background: rgba(255,255,255,50); border-radius: 3px; }"));
    build();
    m_widthAnim = new QVariantAnimation(this);
    m_widthAnim->setDuration(220);
    m_widthAnim->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_widthAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { setFixedWidth(v.toInt()); });
}

void Sidebar::build() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // --- Header: logo dan nama aplikasi (sidebar diperkecil lewat tombol menu di topbar)
    auto* header = new QWidget;
    auto* hl = new QHBoxLayout(header);
    m_headerLayout = hl;
    hl->setContentsMargins(18, 14, 14, 12);
    hl->setSpacing(12);
    m_logo = new LogoMark(42);
    hl->addWidget(m_logo);
    m_brandText = new QWidget;
    auto* bl = new QVBoxLayout(m_brandText);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(0);
    auto* name = new QLabel(QStringLiteral("PayrollPro"));
    name->setObjectName(QStringLiteral("SideName"));
    auto* tag = new QLabel(QStringLiteral("HR & Payroll Solution"));
    tag->setObjectName(QStringLiteral("SideTag"));
    bl->addWidget(name);
    bl->addWidget(tag);
    hl->addWidget(m_brandText, 1);
    root->addWidget(header);

    // --- Menu (scrollable)
    auto* scroll = new QScrollArea;
    m_scroll = scroll;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    auto* menu = new QWidget;
    menu->setObjectName(QStringLiteral("SideMenu"));
    menu->setAutoFillBackground(false);
    m_menuLayout = new QVBoxLayout(menu);
    m_menuLayout->setContentsMargins(0, 4, 0, 8);
    m_menuLayout->setSpacing(1);

    const QList<NavGroup>& groups = NavModel::groups();
    for (const NavGroup& g : groups) {
        // Hanya tampilkan grup/anak yang diizinkan untuk role ini.
        if (!NavModel::anyAllowed(g.perms)) continue;
        QList<const NavChild*> visible;
        for (const NavChild& c : g.children)
            if (NavModel::anyAllowed(NavModel::effectivePerms(g, c))) visible.append(&c);
        if (!g.children.isEmpty() && visible.isEmpty()) continue;

        GroupUi ui;
        ui.group = &g;
        ui.head = new NavButton(g.title, g.icon, 0, !visible.isEmpty());
        m_menuLayout->addWidget(ui.head);

        if (!visible.isEmpty()) {
            ui.body = new QWidget;
            auto* bl2 = new QVBoxLayout(ui.body);
            bl2->setContentsMargins(0, 0, 0, 4);
            bl2->setSpacing(1);
            for (const NavChild* c : visible) {
                auto* kid = new NavButton(c->title, QString(), 1, false);
                bl2->addWidget(kid);
                ui.kids.append(kid);
                ui.kidModels.append(c);
                const QString route = c->route;
                connect(kid, &QAbstractButton::clicked, this, [this, route] { emit routeRequested(route); });
            }
            ui.body->setMaximumHeight(0);
            m_menuLayout->addWidget(ui.body);
        }
        m_groups.append(ui);
    }
    m_menuLayout->addStretch();
    scroll->setWidget(menu);
    menu->setAutoFillBackground(false);   // setWidget() menyalakannya kembali; foto sidebar harus tetap terlihat
    root->addWidget(scroll, 1);

    for (int i = 0; i < m_groups.size(); ++i) {
        NavButton* head = m_groups[i].head;
        const QString leafRoute = m_groups[i].group->children.isEmpty() ? m_groups[i].group->id : QString();
        connect(head, &QAbstractButton::clicked, this, [this, i, leafRoute] {
            if (!leafRoute.isEmpty()) { emit routeRequested(leafRoute); return; }
            if (m_collapsed) setCollapsed(false);          // submenu hanya terbaca saat sidebar terbuka
            setExpanded(i, !m_groups[i].expanded);
        });
    }

    // --- Profil pengguna + tombol keluar
    const SessionContext& s = SessionContext::instance();
    auto* profBox = new QHBoxLayout;
    profBox->setContentsMargins(12, 8, 12, 6);
    m_profileCard = new QFrame;
    m_profileCard->setObjectName(QStringLiteral("SideProfile"));
    auto* pl = new QHBoxLayout(m_profileCard);
    pl->setContentsMargins(7, 7, 7, 7);
    pl->setSpacing(10);
    auto* av = new QLabel;
    av->setPixmap(avatarPixmap(s.fullName(), 36));
    av->setFixedSize(36, 36);
    pl->addWidget(av, 0, Qt::AlignCenter);
    m_profileText = new QWidget;
    auto* ptl = new QVBoxLayout(m_profileText);
    ptl->setContentsMargins(0, 0, 0, 0);
    ptl->setSpacing(0);
    auto* pn = new QLabel(s.fullName());
    pn->setObjectName(QStringLiteral("SideUser"));
    pn->setMinimumWidth(0);
    pn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    pn->setToolTip(s.fullName());
    auto* pr = new QLabel(s.isAdmin() ? QStringLiteral("Administrator") : QStringLiteral("Staf"));
    pr->setObjectName(QStringLiteral("SideRole"));
    ptl->addWidget(pn);
    ptl->addWidget(pr);
    pl->addWidget(m_profileText, 1);
    auto* online = new QLabel;
    online->setFixedSize(8, 8);
    online->setStyleSheet(QStringLiteral("background: #22D37A; border-radius: 4px;"));
    online->setToolTip(QStringLiteral("Sedang masuk"));
    pl->addWidget(online, 0, Qt::AlignTop);
    m_onlineDot = online;
    profBox->addWidget(m_profileCard);
    root->addLayout(profBox);

    m_logoutBtn = new NavButton(QStringLiteral("Keluar"), QStringLiteral("logout"), 0, false);
    connect(m_logoutBtn, &QAbstractButton::clicked, this, &Sidebar::logoutRequested);
    root->addWidget(m_logoutBtn);
    root->addSpacing(8);
}

void Sidebar::paintEvent(QPaintEvent* e) {
    QFrame::paintEvent(e);   // latar gradien dari style sheet
    const QPixmap city = Assets::image(QStringLiteral("sidebar_city.jpg"));
    if (city.isNull()) return;
    // Foto gedung di bagian bawah, memudar ke atas agar menu tetap terbaca.
    const int h = qRound(width() * qreal(city.height()) / city.width());
    const QRect r(0, height() - h - 40, width(), h);
    QPainter p(this);
    p.setOpacity(0.75);
    Assets::drawCover(p, r, city);
    p.setOpacity(1.0);
    QLinearGradient top(0, r.top(), 0, r.top() + h * 0.55);
    top.setColorAt(0, QColor(8, 26, 66, 255));
    top.setColorAt(1, QColor(8, 26, 66, 0));
    p.fillRect(QRectF(0, r.top(), width(), h * 0.55), top);
    QLinearGradient bottom(0, r.bottom() - h * 0.3, 0, r.bottom() + 1);
    bottom.setColorAt(0, QColor(5, 18, 48, 0));
    bottom.setColorAt(1, QColor(5, 18, 48, 255));
    p.fillRect(QRectF(0, r.bottom() - h * 0.3, width(), h * 0.3 + 1), bottom);
}

void Sidebar::setExpanded(int index, bool expanded, bool animate) {
    GroupUi& g = m_groups[index];
    if (!g.body || g.expanded == expanded) return;
    g.expanded = expanded;
    g.head->setExpanded(expanded);
    const int target = expanded ? g.body->layout()->sizeHint().height() : 0;
    if (!animate) { g.body->setMaximumHeight(target); return; }
    auto* a = new QPropertyAnimation(g.body, "maximumHeight", g.body);
    a->setDuration(200);
    a->setEasingCurve(QEasingCurve::InOutCubic);
    a->setStartValue(g.body->maximumHeight() > 100000 ? target : g.body->maximumHeight());
    a->setEndValue(target);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void Sidebar::setActiveRoute(const QString& route) {
    m_activeRoute = route;
    for (int i = 0; i < m_groups.size(); ++i) {
        GroupUi& g = m_groups[i];
        bool containsActive = false;
        for (int k = 0; k < g.kids.size(); ++k) {
            const bool on = g.kidModels[k]->route == route;
            g.kids[k]->setActive(on);
            containsActive |= on;
        }
        g.head->setActive(g.group->children.isEmpty() ? g.group->id == route : containsActive);
        if (containsActive && !m_collapsed) setExpanded(i, true);
        if (g.head->isActive()) {
            // Pastikan menu aktif terlihat pada layar yang pendek (setelah animasi buka selesai).
            NavButton* head = g.head;
            QTimer::singleShot(240, this, [this, head] { m_scroll->ensureWidgetVisible(head, 0, 8); });
        }
    }
}

void Sidebar::toggleCollapsed() { setCollapsed(!m_collapsed); }

void Sidebar::setCollapsed(bool c) {
    if (c == m_collapsed) return;
    m_collapsed = c;
    m_brandText->setVisible(!c);
    m_profileText->setVisible(!c);
    m_onlineDot->setVisible(!c);
    m_logoutBtn->setCollapsedMode(c);
    m_headerLayout->setContentsMargins(c ? 17 : 18, 14, c ? 17 : 14, 12);
    // Saat sempit, batang gulir disembunyikan (roda mouse tetap berfungsi) agar tidak menutupi ikon.
    m_scroll->setVerticalScrollBarPolicy(c ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    for (int i = 0; i < m_groups.size(); ++i) {
        m_groups[i].head->setCollapsedMode(c);
        if (c) setExpanded(i, false, false);
    }
    m_widthAnim->stop();
    m_widthAnim->setStartValue(width());
    m_widthAnim->setEndValue(c ? kCollapsedWidth : kExpandedWidth);
    m_widthAnim->start();
    if (!c) setActiveRoute(m_activeRoute);   // buka kembali grup yang aktif
}

} // namespace pp
