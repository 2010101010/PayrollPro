#include "AccountsPage.h"

#include "security/SessionContext.h"
#include "ui/components/TableFit.h"
#include "ui/Theme.h"
#include "ui/components/Basics.h"
#include "ui/components/ConfirmDialog.h"
#include "ui/components/Icons.h"
#include "ui/components/PasswordDialogs.h"
#include "ui/components/Toast.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace pp {

namespace {
QTableWidget* makeTable(const QStringList& headers) {
    auto* t = new QTableWidget(0, headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(56);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setShowGrid(false);
    t->setAlternatingRowColors(true);
    t->setFocusPolicy(Qt::NoFocus);
    t->horizontalHeader()->setStretchLastSection(false);
    t->horizontalHeader()->setHighlightSections(false);
    return t;
}

QWidget* badgeCell(const QString& text, const QString& kind) {
    auto* w = new QWidget;
    auto* l = new QHBoxLayout(w);
    l->setContentsMargins(12, 0, 8, 0);
    auto* b = new QLabel(text);
    b->setProperty("badge", kind);
    b->ensurePolished();
    b->setMinimumWidth(b->sizeHint().width());
    l->addWidget(b, 0, Qt::AlignLeft | Qt::AlignVCenter);
    l->addStretch();
    return w;
}

QPushButton* smallButton(const QString& text, const QString& variant) {
    auto* b = new QPushButton(text);
    b->setProperty("variant", variant);
    b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet(QStringLiteral("padding: 6px 12px;"));
    return b;
}

QWidget* actionCell(const QList<QPushButton*>& buttons) {
    auto* w = new QWidget;
    auto* l = new QHBoxLayout(w);
    l->setContentsMargins(12, 0, 8, 0);
    l->setSpacing(8);
    for (auto* b : buttons) l->addWidget(b);
    l->addStretch();
    return w;
}

QTableWidgetItem* item(const QString& text, const QString& tooltip = QString()) {
    auto* it = new QTableWidgetItem(text);
    if (!tooltip.isEmpty()) it->setToolTip(tooltip);
    return it;
}

void stretchColumns(QTableWidget* t, int stretchCol) {
    TableFit::install(t, stretchCol);
}

QString statusText(const QString& s) {
    if (s == QLatin1String("APPROVED")) return QStringLiteral("Aktif");
    if (s == QLatin1String("PENDING")) return QStringLiteral("Menunggu");
    if (s == QLatin1String("REJECTED")) return QStringLiteral("Ditolak");
    return QStringLiteral("Nonaktif");
}
QString statusKind(const QString& s) {
    if (s == QLatin1String("APPROVED")) return QStringLiteral("success");
    if (s == QLatin1String("PENDING")) return QStringLiteral("warning");
    return QStringLiteral("danger");
}
} // namespace

AccountsPage::AccountsPage(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    m_tabs = new QTabWidget;
    const SessionContext& s = SessionContext::instance();
    if (s.has(QStringLiteral("user.approve"))) {
        m_pendingTab = buildPendingTab();
        m_tabs->addTab(m_pendingTab, QStringLiteral("Persetujuan Akun"));
    }
    if (s.has(QStringLiteral("user.manage"))) {
        m_usersTab = buildUsersTab();
        m_tabs->addTab(m_usersTab, QStringLiteral("Daftar Akun"));
    }
    root->addWidget(m_tabs);
    if (m_pendingTab) reloadPending();
    if (m_usersTab) reloadUsers();
}

void AccountsPage::reloadAll() {
    if (m_pendingTab) reloadPending();
    if (m_usersTab) reloadUsers();
}

QWidget* AccountsPage::buildPendingTab() {
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    l->setContentsMargins(0, 8, 0, 0);

    auto* bar = new QHBoxLayout;
    auto* info = new QLabel(QStringLiteral("Akun baru berstatus PENDING dan tidak dapat login sampai disetujui."));
    info->setObjectName(QStringLiteral("Muted"));
    bar->addWidget(info);
    bar->addStretch();
    auto* refresh = new QPushButton(QStringLiteral(" Muat ulang"));
    refresh->setIcon(Icons::icon(QStringLiteral("refresh"), Theme::Text, 16));
    refresh->setCursor(Qt::PointingHandCursor);
    connect(refresh, &QPushButton::clicked, this, &AccountsPage::reloadPending);
    bar->addWidget(refresh);
    l->addLayout(bar);

    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(8, 8, 8, 8);
    m_pendingStack = new QStackedWidget;
    m_pendingTable = makeTable({QStringLiteral("Nama Lengkap"), QStringLiteral("Username"), QStringLiteral("Email"),
                                QStringLiteral("Telepon"), QStringLiteral("Waktu Daftar"), QStringLiteral("Aksi")});
    stretchColumns(m_pendingTable, 0);
    m_pendingEmpty = new EmptyState(EmptyState::Success, QStringLiteral("check-circle"), QStringLiteral("Tidak ada registrasi menunggu"),
                                    QStringLiteral("Semua pendaftaran sudah diproses."));
    m_pendingError = new EmptyState(EmptyState::Error, QStringLiteral("alert"), QStringLiteral("Gagal memuat data"),
                                    QStringLiteral("Terjadi kesalahan saat mengambil data."), QStringLiteral("Coba lagi"));
    connect(m_pendingError, &EmptyState::actionClicked, this, &AccountsPage::reloadPending);
    m_pendingStack->addWidget(m_pendingTable);
    m_pendingStack->addWidget(m_pendingEmpty);
    m_pendingStack->addWidget(m_pendingError);
    cl->addWidget(m_pendingStack);
    l->addWidget(card, 1);
    return w;
}

QWidget* AccountsPage::buildUsersTab() {
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    l->setContentsMargins(0, 8, 0, 0);

    auto* bar = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setPlaceholderText(QStringLiteral("Cari nama, username, atau email…"));
    m_search->setFixedWidth(320);
    m_search->addAction(Icons::icon(QStringLiteral("search"), Theme::Muted, 16), QLineEdit::LeadingPosition);
    m_filter = new QComboBox;
    m_filter->addItem(QStringLiteral("Semua status"), QString());
    m_filter->addItem(QStringLiteral("Aktif"), QStringLiteral("APPROVED"));
    m_filter->addItem(QStringLiteral("Menunggu"), QStringLiteral("PENDING"));
    m_filter->addItem(QStringLiteral("Ditolak"), QStringLiteral("REJECTED"));
    m_filter->addItem(QStringLiteral("Nonaktif"), QStringLiteral("INACTIVE"));
    bar->addWidget(m_search);
    bar->addWidget(m_filter);
    bar->addStretch();
    l->addLayout(bar);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(300);
    connect(m_searchTimer, &QTimer::timeout, this, &AccountsPage::reloadUsers);
    connect(m_search, &QLineEdit::textChanged, m_searchTimer, qOverload<>(&QTimer::start));
    connect(m_filter, qOverload<int>(&QComboBox::currentIndexChanged), this, &AccountsPage::reloadUsers);

    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(8, 8, 8, 8);
    m_usersStack = new QStackedWidget;
    m_usersTable = makeTable({QStringLiteral("Nama Lengkap"), QStringLiteral("Username"), QStringLiteral("Role"),
                              QStringLiteral("Status"), QStringLiteral("Karyawan"), QStringLiteral("Login Terakhir"), QStringLiteral("Aksi")});
    stretchColumns(m_usersTable, 0);
    m_usersEmpty = new EmptyState(EmptyState::Empty, QStringLiteral("inbox"), QStringLiteral("Tidak ada akun"),
                                  QStringLiteral("Tidak ada akun yang cocok dengan filter atau pencarian."));
    m_usersError = new EmptyState(EmptyState::Error, QStringLiteral("alert"), QStringLiteral("Gagal memuat data"),
                                  QStringLiteral("Terjadi kesalahan saat mengambil data."), QStringLiteral("Coba lagi"));
    connect(m_usersError, &EmptyState::actionClicked, this, &AccountsPage::reloadUsers);
    m_usersStack->addWidget(m_usersTable);
    m_usersStack->addWidget(m_usersEmpty);
    m_usersStack->addWidget(m_usersError);
    cl->addWidget(m_usersStack, 1);
    m_pager = new PaginationBar;
    connect(m_pager, &PaginationBar::pageChanged, this, &AccountsPage::renderUsers);
    cl->addWidget(m_pager);
    l->addWidget(card, 1);
    return w;
}

void AccountsPage::openRoute(const QString& route) {
    if (route == QLatin1String("akun/persetujuan") && m_pendingTab) {
        m_tabs->setCurrentWidget(m_pendingTab);
        reloadPending();
    } else if (m_usersTab) {
        m_tabs->setCurrentWidget(m_usersTab);
        const QSignalBlocker block(m_filter);
        m_filter->setCurrentIndex(route == QLatin1String("akun/penolakan") ? m_filter->findData(QStringLiteral("REJECTED")) : 0);
        reloadUsers();
    }
}

// ---------------------------------------------------------------------------------------------
void AccountsPage::reloadPending() {
    Result st;
    m_pending = AuthService::listPending(&st);
    if (!st.ok) { m_pendingStack->setCurrentWidget(m_pendingError); return; }
    m_pendingTable->setRowCount(0);
    if (m_pending.isEmpty()) { m_pendingStack->setCurrentWidget(m_pendingEmpty); return; }
    m_pendingTable->setRowCount(m_pending.size());
    for (int r = 0; r < m_pending.size(); ++r) {
        const PendingUser& u = m_pending[r];
        m_pendingTable->setItem(r, 0, item(u.fullName));
        m_pendingTable->setItem(r, 1, item(u.username));
        m_pendingTable->setItem(r, 2, item(u.email.isEmpty() ? QStringLiteral("-") : u.email));
        m_pendingTable->setItem(r, 3, item(u.phone.isEmpty() ? QStringLiteral("-") : u.phone));
        m_pendingTable->setItem(r, 4, item(u.createdAtText));
        auto* ok = smallButton(QStringLiteral("Setujui"), QStringLiteral("success"));
        auto* no = smallButton(QStringLiteral("Tolak"), QStringLiteral("danger"));
        connect(ok, &QPushButton::clicked, this, [this, u] { approve(u); });
        connect(no, &QPushButton::clicked, this, [this, u] { reject(u); });
        m_pendingTable->setCellWidget(r, 5, actionCell({ok, no}));
    }
    m_pendingStack->setCurrentWidget(m_pendingTable);
    TableFit::apply(m_pendingTable);
}

void AccountsPage::reloadUsers() {
    Result st;
    m_users = AuthService::listUsers(m_filter->currentData().toString(), m_search->text(), &st);
    if (!st.ok) { m_usersStack->setCurrentWidget(m_usersError); return; }
    m_pager->setTotal(m_users.size(), kPageSize);
    m_pager->setPage(0);
    renderUsers();
}

void AccountsPage::renderUsers() {
    m_usersTable->setRowCount(0);
    if (m_users.isEmpty()) { m_usersStack->setCurrentWidget(m_usersEmpty); return; }
    const int from = m_pager->page() * kPageSize;
    const int to = qMin(from + kPageSize, int(m_users.size()));
    m_usersTable->setRowCount(to - from);
    const int me = SessionContext::instance().userId();
    for (int r = from; r < to; ++r) {
        const UserRow& u = m_users[r];
        const int row = r - from;
        m_usersTable->setItem(row, 0, item(u.fullName, u.email));
        m_usersTable->setItem(row, 1, item(u.username));
        m_usersTable->setCellWidget(row, 2, badgeCell(u.roleCode == QLatin1String("ADMIN") ? QStringLiteral("Admin") : QStringLiteral("Staf"),
                                                      u.roleCode == QLatin1String("ADMIN") ? QStringLiteral("info") : QStringLiteral("success")));
        m_usersTable->setCellWidget(row, 3, badgeCell(statusText(u.status), statusKind(u.status)));
        const QString linked = u.employeeId > 0 ? u.employeeLabel : QStringLiteral("Belum ditautkan");
        m_usersTable->setItem(row, 4, item(linked, linked));
        m_usersTable->setItem(row, 5, item(u.lastLoginText));

        QList<QPushButton*> btns;
        const bool self = u.userId == me;
        const bool usable = u.status == QLatin1String("APPROVED") || u.status == QLatin1String("INACTIVE");
        if (usable) {   // menautkan karyawan juga boleh untuk akun sendiri
            auto* link = smallButton(QStringLiteral("Tautkan"), QStringLiteral("ghost"));
            connect(link, &QPushButton::clicked, this, [this, u] { linkEmployee(u); });
            btns << link;
        }
        if (!self && usable) {
            auto* role = smallButton(QStringLiteral("Role"), QStringLiteral("ghost"));
            connect(role, &QPushButton::clicked, this, [this, u] { changeRole(u); });
            const bool active = u.status == QLatin1String("APPROVED");
            auto* tog = smallButton(active ? QStringLiteral("Nonaktifkan") : QStringLiteral("Aktifkan"),
                                    active ? QStringLiteral("danger") : QStringLiteral("success"));
            connect(tog, &QPushButton::clicked, this, [this, u] { toggleActive(u); });
            auto* reset = smallButton(QStringLiteral("Reset PW"), QStringLiteral("ghost"));
            connect(reset, &QPushButton::clicked, this, [this, u] { resetPassword(u); });
            btns << role << reset << tog;
        }
        m_usersTable->setCellWidget(row, 6, actionCell(btns));
    }
    m_usersStack->setCurrentWidget(m_usersTable);
    TableFit::apply(m_usersTable);
}

// ---------------------------------------------------------------------------------------------
void AccountsPage::approve(const PendingUser& u) {
    if (!ConfirmDialog::ask(this, QStringLiteral("Setujui akun"),
                            QStringLiteral("Setujui akun %1 (%2)? Pengguna akan dapat login sebagai Staf.").arg(u.fullName, u.username),
                            QStringLiteral("Setujui")))
        return;
    const Result r = AuthService::approveUser(u.userId);
    Toast::notify(this, r.ok ? Toast::Success : Toast::Error, r.ok ? QStringLiteral("Akun disetujui") : QStringLiteral("Gagal"), r.message);
    reloadPending();
    if (m_usersTab) reloadUsers();
    emit accountsChanged();
}

void AccountsPage::reject(const PendingUser& u) {
    bool ok = false;
    const QString reason = ConfirmDialog::askText(this, QStringLiteral("Tolak akun"),
                                                  QStringLiteral("Tolak pendaftaran %1 (%2)?").arg(u.fullName, u.username),
                                                  QStringLiteral("Alasan penolakan (opsional)"), &ok, QStringLiteral("Tolak"));
    if (!ok) return;
    const Result r = AuthService::rejectUser(u.userId, reason);
    Toast::notify(this, r.ok ? Toast::Success : Toast::Error, r.ok ? QStringLiteral("Akun ditolak") : QStringLiteral("Gagal"), r.message);
    reloadPending();
    if (m_usersTab) reloadUsers();
    emit accountsChanged();
}

void AccountsPage::toggleActive(const UserRow& u) {
    const bool activate = u.status == QLatin1String("INACTIVE");
    if (!ConfirmDialog::ask(this, activate ? QStringLiteral("Aktifkan akun") : QStringLiteral("Nonaktifkan akun"),
                            activate ? QStringLiteral("Aktifkan kembali akun %1?").arg(u.username)
                                     : QStringLiteral("Nonaktifkan akun %1? Sesi yang sedang berjalan akan dicabut.").arg(u.username),
                            activate ? QStringLiteral("Aktifkan") : QStringLiteral("Nonaktifkan"), !activate))
        return;
    const Result r = AuthService::setAccountActive(u.userId, activate);
    Toast::notify(this, r.ok ? Toast::Success : Toast::Error, r.ok ? QStringLiteral("Berhasil") : QStringLiteral("Tidak dapat diproses"), r.message);
    reloadUsers();
}

void AccountsPage::changeRole(const UserRow& u) {
    bool ok = false;
    const int cur = u.roleCode == QLatin1String("ADMIN") ? 0 : 1;
    const QString choice = ConfirmDialog::askChoice(this, QStringLiteral("Ubah role"),
                                                    QStringLiteral("Pilih role untuk %1:").arg(u.username),
                                                    {QStringLiteral("Admin"), QStringLiteral("Staf")}, cur, &ok);
    if (!ok) return;
    const Result r = AuthService::changeRole(u.userId, choice == QLatin1String("Admin") ? QStringLiteral("ADMIN") : QStringLiteral("STAF"));
    Toast::notify(this, r.ok ? Toast::Success : Toast::Error, r.ok ? QStringLiteral("Berhasil") : QStringLiteral("Tidak dapat diproses"), r.message);
    reloadUsers();
}

void AccountsPage::linkEmployee(const UserRow& u) {
    Result st;
    const QList<EmployeeChoice> list = AuthService::linkableEmployees(u.userId, &st);
    if (!st.ok) {
        Toast::notify(this, Toast::Error, QStringLiteral("Tidak dapat diproses"), st.message);
        return;
    }
    QStringList items{QStringLiteral("(Tidak ditautkan)")};
    QList<int> ids{0};
    for (const EmployeeChoice& e : list) { items << e.label; ids << e.employeeId; }
    // Karyawan tertaut yang sudah nonaktif tidak ada di daftar; pertahankan agar tidak terlepas tanpa sengaja.
    if (u.employeeId > 0 && !ids.contains(u.employeeId)) { items << u.employeeLabel; ids << u.employeeId; }

    bool ok = false;
    const QString choice = ConfirmDialog::askChoice(this, QStringLiteral("Tautkan ke karyawan"),
                                                    QStringLiteral("Pilih data karyawan untuk akun %1:").arg(u.username),
                                                    items, int(ids.indexOf(u.employeeId)), &ok);
    if (!ok) return;
    const int selected = ids.value(items.indexOf(choice), 0);
    if (selected == u.employeeId) return;
    const Result r = AuthService::linkEmployee(u.userId, selected);
    Toast::notify(this, r.ok ? Toast::Success : Toast::Error, r.ok ? QStringLiteral("Berhasil") : QStringLiteral("Tidak dapat diproses"), r.message);
    reloadUsers();
}

void AccountsPage::resetPassword(const UserRow& u) {
    if (!ConfirmDialog::ask(this, QStringLiteral("Reset password"),
                            QStringLiteral("Reset password akun %1 (%2)? Password lama tidak berlaku lagi, sesi aktifnya dicabut, "
                                           "dan pengguna wajib membuat password baru saat login berikutnya.").arg(u.fullName, u.username),
                            QStringLiteral("Reset"), true))
        return;
    QString temp;
    const Result r = AuthService::adminResetPassword(u.userId, &temp);
    if (!r.ok) {
        Toast::notify(this, Toast::Error, QStringLiteral("Tidak dapat diproses"), r.message);
        return;
    }
    Toast::notify(this, Toast::Success, QStringLiteral("Password direset"), r.message);
    PasswordDialogs::showTemporaryPassword(this, u.username, temp);
    reloadUsers();
}

} // namespace pp
