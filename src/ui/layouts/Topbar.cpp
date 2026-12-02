#include "Topbar.h"

#include "security/SessionContext.h"
#include "services/NotificationService.h"
#include "ui/Theme.h"
#include "ui/components/Basics.h"
#include "ui/components/Icons.h"
#include "ui/components/Toast.h"
#include "ui/layouts/NavModel.h"
#include "utils/Format.h"

#include <QAbstractButton>
#include <QAction>
#include <QCompleter>
#include <QCursor>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QShortcut>
#include <QStringListModel>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace pp {

namespace {
class ThemeSwitch : public QAbstractButton {
public:
    explicit ThemeSwitch(bool on) {
        setCheckable(true);
        setChecked(on);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(42, 23);
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked() ? Theme::Neon : Theme::overlay(60));
        p.drawRoundedRect(QRectF(rect()), height() / 2.0, height() / 2.0);
        p.setBrush(Qt::white);
        p.drawEllipse(QRectF(isChecked() ? width() - height() + 2.5 : 2.5, 2.5, height() - 5, height() - 5));
    }
};
} // namespace

Topbar::Topbar(QWidget* parent) : QFrame(parent) {
    setObjectName(QStringLiteral("Topbar"));
    setFixedHeight(68);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(20, 0, 20, 0);
    row->setSpacing(10);

    auto* burger = new QToolButton;
    burger->setIcon(Icons::icon(QStringLiteral("menu"), Theme::Text, 22));
    burger->setToolTip(QStringLiteral("Perkecil / perbesar sidebar"));
    burger->setCursor(Qt::PointingHandCursor);
    connect(burger, &QToolButton::clicked, this, &Topbar::toggleSidebar);
    row->addWidget(burger);

    auto* chevron = new QLabel;
    chevron->setPixmap(Icons::pixmap(QStringLiteral("chevron-right"), Theme::Muted, 14));
    row->addWidget(chevron);
    auto* home = new QToolButton;
    home->setIcon(Icons::icon(QStringLiteral("home"), Theme::Text, 20));
    home->setToolTip(QStringLiteral("Dashboard"));
    home->setCursor(Qt::PointingHandCursor);
    connect(home, &QToolButton::clicked, this, [this] { emit navigateRequested(QStringLiteral("dashboard")); });
    row->addWidget(home);

    auto* titleBox = new QVBoxLayout;
    titleBox->setSpacing(0);
    m_title = new QLabel;
    m_title->setObjectName(QStringLiteral("H2"));
    m_crumbs = new QLabel;
    m_crumbs->setObjectName(QStringLiteral("Caption"));
    titleBox->addStretch();
    titleBox->addWidget(m_title);
    titleBox->addWidget(m_crumbs);
    titleBox->addStretch();
    row->addLayout(titleBox);
    row->addStretch(1);

    // Pencarian menu: mengetik lalu memilih/Enter membuka halaman yang dituju.
    m_search = new QLineEdit;
    m_search->setObjectName(QStringLiteral("Search"));
    m_search->setPlaceholderText(QStringLiteral("Cari menu… (Ctrl + K)"));
    m_search->setFixedWidth(270);
    auto* find = new QShortcut(QKeySequence(QStringLiteral("Ctrl+K")), this);
    find->setContext(Qt::WindowShortcut);
    connect(find, &QShortcut::activated, this, [this] { m_search->setFocus(); m_search->selectAll(); });
    m_search->addAction(Icons::icon(QStringLiteral("search"), Theme::Muted, 16), QLineEdit::LeadingPosition);
    m_search->setClearButtonEnabled(true);
    QStringList entries;
    for (const NavGroup& g : NavModel::groups()) {
        if (!NavModel::anyAllowed(g.perms)) continue;
        if (g.children.isEmpty()) {
            entries << g.title;
            m_searchRoutes.insert(g.title, g.id);
        } else {
            for (const NavChild& c : g.children) {
                if (!NavModel::anyAllowed(NavModel::effectivePerms(g, c))) continue;
                const QString t = g.title + QStringLiteral(" › ") + c.title;
                entries << t;
                m_searchRoutes.insert(t, c.route);
            }
        }
    }
    m_completer = new QCompleter(new QStringListModel(entries, this), this);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setFilterMode(Qt::MatchContains);
    m_completer->setMaxVisibleItems(8);
    m_search->setCompleter(m_completer);
    connect(m_completer, qOverload<const QString&>(&QCompleter::activated), this, &Topbar::goToSearch);
    connect(m_search, &QLineEdit::returnPressed, this, [this] {
        QString t = m_completer->currentCompletion();
        if (t.isEmpty()) t = m_search->text();
        goToSearch(t);
    });
    row->addWidget(m_search);

    // Jam & tanggal
    auto* clockIcon = new QLabel;
    clockIcon->setPixmap(Icons::pixmap(QStringLiteral("clock"), Theme::Text, 24));
    auto* clock = new QVBoxLayout;
    clock->setSpacing(0);
    m_time = new QLabel;
    m_time->setObjectName(QStringLiteral("H3"));
    m_time->setAlignment(Qt::AlignLeft);
    m_date = new QLabel;
    m_date->setObjectName(QStringLiteral("Caption"));
    m_date->setAlignment(Qt::AlignLeft);
    clock->addStretch();
    clock->addWidget(m_time);
    clock->addWidget(m_date);
    clock->addStretch();
    row->addSpacing(18);
    row->addWidget(clockIcon);
    row->addLayout(clock);
    row->addSpacing(14);
    auto* t = new QTimer(this);
    connect(t, &QTimer::timeout, this, &Topbar::updateClock);
    t->start(1000);
    updateClock();

    // Ganti tema: sakelar menyala = tema terang
    auto* sun = new QLabel;
    sun->setPixmap(Icons::pixmap(Theme::isDark() ? QStringLiteral("moon") : QStringLiteral("sun"),
                                 Theme::isDark() ? Theme::Text : QColor(245, 158, 11), 22));
    row->addWidget(sun);
    auto* themeBtn = new ThemeSwitch(!Theme::isDark());
    themeBtn->setToolTip(Theme::isDark() ? QStringLiteral("Ganti ke tema terang") : QStringLiteral("Ganti ke tema gelap"));
    // Antrean: jendela utama dibangun ulang, jadi tunggu sampai event klik selesai.
    connect(themeBtn, &QAbstractButton::clicked, this, &Topbar::themeToggleRequested, Qt::QueuedConnection);
    row->addWidget(themeBtn);
    row->addSpacing(8);

    // Notifikasi (dengan lencana jumlah belum dibaca)
    m_bell = new QToolButton;
    m_bell->setIcon(Icons::icon(QStringLiteral("bell"), Theme::Text, 22));
    m_bell->setToolTip(QStringLiteral("Notifikasi"));
    m_bell->setCursor(Qt::PointingHandCursor);
    m_bell->setFixedSize(40, 40);
    connect(m_bell, &QToolButton::clicked, this, &Topbar::showNotifications);
    m_badge = new QLabel(m_bell);
    m_badge->setAlignment(Qt::AlignCenter);
    m_badge->setStyleSheet(QStringLiteral("background:%1; color:white; border-radius:8px; font-size:10px; font-weight:700;")
                               .arg(Theme::Danger.name()));
    m_badge->setFixedHeight(16);
    m_badge->move(22, 3);
    m_badge->hide();
    row->addWidget(m_bell);

    // Menu pengguna (pengaturan dan keluar)
    auto* more = new QToolButton;
    more->setIcon(Icons::icon(QStringLiteral("chevron-down"), Theme::Text, 18));
    more->setToolTip(QStringLiteral("Menu pengguna"));
    more->setCursor(Qt::PointingHandCursor);
    more->setFixedSize(36, 40);
    connect(more, &QToolButton::clicked, this, &Topbar::showUserMenu);
    row->addWidget(more);
}

void Topbar::setPage(const QString& title, const QStringList& crumbs) {
    m_title->setText(title);
    // Jejak halaman hanya ditampilkan untuk submenu.
    const bool child = crumbs.size() > 2;
    m_crumbs->setText(child ? crumbs.mid(1).join(QStringLiteral("  ›  ")) : QString());
    m_crumbs->setVisible(child);
}

void Topbar::setUnread(int count) {
    m_badge->setVisible(count > 0);
    if (count > 0) {
        m_badge->setText(count > 99 ? QStringLiteral("99+") : QString::number(count));
        m_badge->setMinimumWidth(16);
        m_badge->adjustSize();
        m_badge->setFixedWidth(qMax(16, m_badge->width() + 4));
    }
}

void Topbar::updateClock() {
    const QDateTime now = QDateTime::currentDateTime();
    m_time->setText(Fmt::idLocale().toString(now, QStringLiteral("HH:mm:ss")));
    m_date->setText(Fmt::idLocale().toString(now.date(), QStringLiteral("d MMM yyyy, dddd")));
}

void Topbar::goToSearch(const QString& text) {
    const QString route = m_searchRoutes.value(text);
    if (route.isEmpty()) {
        Toast::notify(this, Toast::Info, QStringLiteral("Menu tidak ditemukan"),
                      QStringLiteral("Pilih salah satu hasil pencarian yang muncul."));
        return;
    }
    m_search->clear();
    emit navigateRequested(route);
}

void Topbar::showNotifications() {
    QMenu menu(this);
    const QList<NotificationItem> items = NotificationService::recent(10);
    if (items.isEmpty()) {
        QAction* none = menu.addAction(QStringLiteral("Tidak ada notifikasi"));
        none->setEnabled(false);
    } else {
        for (const NotificationItem& n : items) {
            const QString label = QStringLiteral("%1%2\n%3  ·  %4")
                                      .arg(n.read ? QString() : QStringLiteral("● "), n.title, n.message, n.createdText);
            QAction* a = menu.addAction(label);
            const QString type = n.type;
            connect(a, &QAction::triggered, this, [this, type] {
                if (type == QLatin1String("REGISTRASI_BARU")) emit navigateRequested(QStringLiteral("akun/persetujuan"));
            });
        }
        menu.addSeparator();
        QAction* all = menu.addAction(QStringLiteral("Tandai semua dibaca"));
        connect(all, &QAction::triggered, this, [this] {
            NotificationService::markAllRead();
            emit notificationsChanged();
        });
    }
    menu.exec(m_bell->mapToGlobal(QPoint(m_bell->width() - 330, m_bell->height() + 6)));
}

void Topbar::showUserMenu() {
    QMenu menu(this);
    const SessionContext& s = SessionContext::instance();
    QAction* head = menu.addAction(QStringLiteral("%1 (%2)").arg(s.fullName(), s.isAdmin() ? QStringLiteral("Admin") : QStringLiteral("Staf")));
    head->setEnabled(false);
    menu.addSeparator();
    if (NavModel::routeAllowed(QStringLiteral("pengaturan/profil"))) {
        QAction* settings = menu.addAction(Icons::icon(QStringLiteral("sliders"), Theme::Text, 16), QStringLiteral("Pengaturan"));
        connect(settings, &QAction::triggered, this, [this] { emit navigateRequested(QStringLiteral("pengaturan/profil")); });
    }
    QAction* out = menu.addAction(Icons::icon(QStringLiteral("logout"), Theme::Danger, 16), QStringLiteral("Keluar"));
    connect(out, &QAction::triggered, this, &Topbar::logoutRequested);
    menu.exec(QCursor::pos());
}

} // namespace pp
