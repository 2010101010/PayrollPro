#include "DashboardPage.h"

#include "security/SessionContext.h"
#include "ui/Theme.h"
#include "ui/components/Basics.h"
#include "ui/components/ChartWidget.h"
#include "ui/components/DashboardWidgets.h"
#include "ui/components/Icons.h"
#include "ui/layouts/NavModel.h"
#include "utils/Format.h"

#include <QComboBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace pp {

namespace {
QFrame* makeCard(const QString& title, QWidget* inner, const QString& icon, QWidget* headerRight = nullptr) {
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* l = new QVBoxLayout(card);
    l->setContentsMargins(18, 14, 18, 16);
    l->setSpacing(10);
    auto* head = new QHBoxLayout;
    head->setSpacing(8);
    auto* ic = new QLabel;
    ic->setPixmap(Icons::pixmap(icon, Theme::Text, 18));
    head->addWidget(ic);
    auto* t = new QLabel(title);
    t->setObjectName(QStringLiteral("H2"));
    head->addWidget(t);
    head->addStretch();
    if (headerRight) head->addWidget(headerRight);
    l->addLayout(head);
    l->addWidget(inner, 1);
    return card;
}

QPushButton* seeAllButton() {
    auto* b = new QPushButton(QStringLiteral("Lihat Semua  →"));
    b->setProperty("variant", QStringLiteral("link"));
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QLabel* mutedLabel(const QString& text) {
    auto* l = new QLabel(text);
    l->setObjectName(QStringLiteral("Muted"));
    l->setWordWrap(true);
    return l;
}

// Perubahan persen terhadap nilai sebelumnya; hanya ditampilkan bila ada pembanding.
void setTrend(StatTile* tile, double now, double before, const QString& versus, const QString& fallback) {
    if (before <= 0) { tile->setHint(fallback); return; }
    const double pct = (now - before) / before * 100.0;
    const QString arrow = pct > 0.05 ? QStringLiteral("↑") : pct < -0.05 ? QStringLiteral("↓") : QStringLiteral("→");
    tile->setHint(QStringLiteral("%1 %2% %3").arg(arrow, Fmt::idLocale().toString(qAbs(pct), 'f', 1), versus),
                  pct > 0.05 ? Theme::Success : pct < -0.05 ? Theme::Danger : Theme::Muted);
}

QWidget* announcementBox(const DashboardData::Announcement& a) {
    auto* box = new QFrame;
    box->setObjectName(QStringLiteral("AnnBox"));
    box->setStyleSheet(QStringLiteral("QFrame#AnnBox { background: rgba(20,110,240,22); border: 1px solid rgba(20,110,240,70); border-radius: 10px; }"));
    auto* l = new QVBoxLayout(box);
    l->setContentsMargins(12, 8, 8, 10);
    l->setSpacing(4);
    auto* head = new QHBoxLayout;
    auto* pin = new QLabel;
    pin->setPixmap(Icons::pixmap(QStringLiteral("pin"), Theme::Danger, 15));
    head->addWidget(pin);
    auto* t = new QLabel(a.title);
    t->setTextFormat(Qt::PlainText);
    t->setWordWrap(true);
    t->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(Theme::Neon.name()));
    head->addWidget(t, 1);
    auto* close = new QToolButton;
    close->setIcon(Icons::icon(QStringLiteral("x"), Theme::Neon, 14));
    close->setToolTip(QStringLiteral("Sembunyikan"));
    close->setCursor(Qt::PointingHandCursor);
    QObject::connect(close, &QToolButton::clicked, box, &QWidget::hide);
    head->addWidget(close, 0, Qt::AlignTop);
    l->addLayout(head);
    auto* m = new QLabel(a.message.left(160) + (a.message.size() > 160 ? QStringLiteral("…") : QString()));
    m->setTextFormat(Qt::PlainText);
    m->setWordWrap(true);
    l->addWidget(m);
    auto* w = new QLabel(a.when);
    w->setObjectName(QStringLiteral("Caption"));
    l->addWidget(w);
    return box;
}

void showAllAnnouncements(QWidget* parent, const QList<DashboardData::Announcement>& items) {
    QDialog dlg(parent);
    dlg.setWindowTitle(QStringLiteral("Pengumuman"));
    dlg.resize(520, 440);
    auto* l = new QVBoxLayout(&dlg);
    auto* view = new QTextBrowser;
    QString html;
    for (const auto& a : items)
        html += QStringLiteral("<h3>%1</h3><p>%2</p><p><i>%3</i></p><hr>")
                    .arg(a.title.toHtmlEscaped(), a.message.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>")),
                         a.when.toHtmlEscaped());
    view->setHtml(html.isEmpty() ? QStringLiteral("<p>Belum ada pengumuman.</p>") : html);
    l->addWidget(view);
    auto* close = new QPushButton(QStringLiteral("Tutup"));
    QObject::connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    l->addWidget(close, 0, Qt::AlignRight);
    dlg.exec();
}
} // namespace

DashboardPage::DashboardPage(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    m_stack = new QStackedWidget;
    m_error = new EmptyState(EmptyState::Error, QStringLiteral("alert"), QStringLiteral("Gagal memuat dashboard"),
                             QStringLiteral("Data tidak dapat diambil dari database. Periksa koneksi lalu coba lagi."),
                             QStringLiteral("Coba lagi"));
    connect(m_error, &EmptyState::actionClicked, this, &DashboardPage::reload);
    m_stack->addWidget(m_error);
    root->addWidget(m_stack);

    reload();
}

QWidget* DashboardPage::buildSkeleton() {
    auto* w = new QWidget;
    auto* l = new QVBoxLayout(w);
    l->setContentsMargins(22, 22, 22, 22);
    l->setSpacing(16);
    l->addWidget(new Skeleton(70));
    auto* row = new QHBoxLayout;
    row->setSpacing(16);
    for (int i = 0; i < 4; ++i) row->addWidget(new Skeleton(118));
    l->addLayout(row);
    auto* row2 = new QHBoxLayout;
    row2->setSpacing(16);
    row2->addWidget(new Skeleton(250));
    row2->addWidget(new Skeleton(250));
    l->addLayout(row2);
    l->addStretch();
    return w;
}

void DashboardPage::reload() {
    // Kerangka pemuatan hanya saat belum ada isi, agar pembaruan otomatis tidak berkedip.
    if (!m_content || m_stack->currentWidget() == m_error) {
        if (m_skeleton) { m_stack->removeWidget(m_skeleton); m_skeleton->deleteLater(); }
        m_skeleton = buildSkeleton();
        m_stack->addWidget(m_skeleton);
        m_stack->setCurrentWidget(m_skeleton);
    }
    QTimer::singleShot(0, this, &DashboardPage::load);   // beri kesempatan skeleton tergambar dulu
}

void DashboardPage::load() {
    Result st;
    const DashboardData d = DashboardService::load(&st);
    if (!st.ok) { m_stack->setCurrentWidget(m_error); return; }
    int scrollPos = 0;
    if (auto* old = qobject_cast<QScrollArea*>(m_content)) scrollPos = old->verticalScrollBar()->value();
    if (m_content) { m_stack->removeWidget(m_content); m_content->deleteLater(); }
    m_content = buildContent(d);
    m_stack->addWidget(m_content);
    m_stack->setCurrentWidget(m_content);
    if (scrollPos > 0) {
        auto* area = static_cast<QScrollArea*>(m_content);
        QTimer::singleShot(0, area, [area, scrollPos] { area->verticalScrollBar()->setValue(scrollPos); });
    }
}

QWidget* DashboardPage::buildContent(const DashboardData& d) {
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* body = new BannerBody;
    auto* root = new QVBoxLayout(body);
    root->setContentsMargins(22, 14, 22, 22);
    root->setSpacing(14);

    // --- Judul di atas foto
    auto* hero = new QWidget;
    hero->setMinimumHeight(88);
    auto* hl = new QHBoxLayout(hero);
    hl->setContentsMargins(4, 0, 0, 0);
    auto* box = new QVBoxLayout;
    box->setSpacing(4);
    box->addStretch();
    auto* hello = new QLabel(QStringLiteral("Selamat Datang, %1").arg(SessionContext::instance().fullName()));
    hello->setTextFormat(Qt::PlainText);
    hello->setStyleSheet(QStringLiteral("font-size: 28px; font-weight: 700;"));
    auto* sub = new QLabel(QStringLiteral("Kelola SDM dan penggajian dengan lebih mudah dan efisien"));
    sub->setStyleSheet(QStringLiteral("font-size: 15px;"));
    box->addWidget(hello);
    box->addWidget(sub);
    box->addStretch();
    hl->addLayout(box);
    hl->addStretch();
    auto* refresh = new QToolButton;
    refresh->setIcon(Icons::icon(QStringLiteral("refresh"), Theme::Text, 18));
    refresh->setToolTip(QStringLiteral("Muat ulang (F5)"));
    refresh->setCursor(Qt::PointingHandCursor);
    refresh->setStyleSheet(QStringLiteral("background: %1; border: 1px solid %2;").arg(Theme::Surface.name(), Theme::Border.name()));
    connect(refresh, &QToolButton::clicked, this, &DashboardPage::reload);
    hl->addWidget(refresh, 0, Qt::AlignTop);
    root->addWidget(hero);

    const QLocale loc = Fmt::idLocale();
    auto goTo = [this](StatTile* tile, const QString& route) {
        if (!NavModel::routeAllowed(route)) return;
        tile->setCursor(Qt::PointingHandCursor);
        connect(tile, &QAbstractButton::clicked, this, [this, route] { emit navigateRequested(route); });
    };

    // --- Kartu ringkasan
    if (d.hasStats || d.canApprove) {
        auto* cards = new QHBoxLayout;
        cards->setSpacing(12);
        if (d.hasStats) {
            auto* emp = new StatTile(QStringLiteral("Total Karyawan"), QStringLiteral("users"), QColor(20, 120, 240));
            emp->setValue(loc.toString(d.totalEmployees));
            emp->setHint(QStringLiteral("Karyawan aktif"));
            emp->setSeries(d.payrollCounts);
            goTo(emp, QStringLiteral("karyawan/data"));
            cards->addWidget(emp, 1);

            auto* pay = new StatTile(QStringLiteral("Total Penggajian"), QStringLiteral("wallet"), QColor(22, 163, 90));
            if (d.lastPayrollPeriod.isEmpty()) {
                pay->setValue(QStringLiteral("—"));
                pay->setHint(QStringLiteral("Belum ada penggajian final"));
            } else {
                pay->setValue(Fmt::rupiah(d.lastPayrollTotal), Fmt::rupiahShort(d.lastPayrollTotal));
                const int n = d.payrollValues.size();
                setTrend(pay, d.lastPayrollTotal, n > 1 ? d.payrollValues[n - 2] : 0, QString(), d.lastPayrollPeriod);
            }
            pay->setSeries(d.payrollValues);
            goTo(pay, QStringLiteral("penggajian/riwayat"));
            cards->addWidget(pay, 1);

            auto* att = new StatTile(QStringLiteral("Absensi Hari Ini"), QStringLiteral("calendar"), QColor(124, 77, 230));
            att->setValue(loc.toString(d.presentToday));
            const int n = d.attendanceValues.size();
            setTrend(att, d.presentToday, n > 1 ? d.attendanceValues[n - 2] : 0, QStringLiteral("vs kemarin"),
                     QStringLiteral("dari %1 karyawan").arg(d.totalEmployees));
            att->setSeries(d.attendanceValues);
            goTo(att, QStringLiteral("absensi/data"));
            cards->addWidget(att, 1);

            auto* ot = new StatTile(QStringLiteral("Total Lembur"), QStringLiteral("clock"), QColor(245, 130, 20));
            ot->setValue(QStringLiteral("%1 jam").arg(loc.toString(d.overtimeHoursMonth, 'f', 1)));
            ot->setHint(QStringLiteral("Bulan ini"));
            ot->setSeries(d.overtimeValues);
            goTo(ot, QStringLiteral("lembur/riwayat"));
            cards->addWidget(ot, 1);
        }
        if (d.canApprove) {
            auto* pend = new StatTile(QStringLiteral("Menunggu Persetujuan"), QStringLiteral("hourglass"), QColor(28, 160, 180));
            pend->setValue(loc.toString(d.pendingRegistrations));
            pend->setHint(d.pendingRegistrations > 0 ? QStringLiteral("Akun baru") : QStringLiteral("Tidak ada antrean"));
            pend->setSeries(d.registrationValues);
            goTo(pend, QStringLiteral("akun/persetujuan"));
            cards->addWidget(pend, 1);
        }
        root->addLayout(cards);
    }

    // --- Grafik penggajian, status kehadiran, aktivitas
    if (d.hasStats || d.hasActivities) {
        auto* middle = new QHBoxLayout;
        middle->setSpacing(14);
        if (d.hasStats) {
            auto* chart = new ChartWidget(ChartWidget::Bar);
            chart->setMinimumHeight(240);
            auto* range = new QComboBox;
            range->addItem(QStringLiteral("3 Bulan Terakhir"), 3);
            range->addItem(QStringLiteral("6 Bulan Terakhir"), 6);
            range->addItem(QStringLiteral("12 Bulan Terakhir"), 12);
            const QStringList labels = d.payrollLabels;
            const QVector<double> values = d.payrollValues, counts = d.payrollCounts;
            auto show = [chart, labels, values, counts](int months) {
                const int from = qMax(0, int(values.size()) - months);
                chart->setData(labels.mid(from), values.mid(from), [](double v) { return Fmt::rupiahShort(v); });
                chart->setSecondary(counts.mid(from), QStringLiteral("Total Gaji"), QStringLiteral("Jumlah Karyawan"));
            };
            range->setCurrentIndex(range->findData(m_months));
            show(m_months);
            connect(range, &QComboBox::currentIndexChanged, this, [this, range, show](int) {
                m_months = range->currentData().toInt();
                show(m_months);
            });
            middle->addWidget(makeCard(QStringLiteral("Grafik Penggajian"), chart, QStringLiteral("chart"), range), 9);

            auto* donut = new DonutChart;
            donut->setData({{QStringLiteral("Hadir"), d.presentToday, QColor(22, 163, 90)},
                            {QStringLiteral("Izin"), d.leaveToday, QColor(30, 155, 240)},
                            {QStringLiteral("Sakit"), d.sickToday, QColor(245, 158, 11)},
                            {QStringLiteral("Alpha"), d.absentToday, QColor(229, 57, 70)}},
                           d.totalEmployees);
            middle->addWidget(makeCard(QStringLiteral("Status Kehadiran"), donut, QStringLiteral("users")), 5);
        }
        if (d.hasActivities) {
            QWidget* list = d.activities.isEmpty()
                                ? static_cast<QWidget*>(mutedLabel(QStringLiteral("Belum ada aktivitas tercatat.")))
                                : static_cast<QWidget*>(new ActivityTimeline(d.activities.mid(0, 5)));
            QPushButton* all = nullptr;
            if (NavModel::routeAllowed(QStringLiteral("audit/aktivitas"))) {
                all = seeAllButton();
                connect(all, &QPushButton::clicked, this, [this] { emit navigateRequested(QStringLiteral("audit/aktivitas")); });
            }
            middle->addWidget(makeCard(QStringLiteral("Aktivitas Terbaru"), list, QStringLiteral("activity"), all), 6);
        }
        root->addLayout(middle);
    }

    // --- Quick Actions, pengumuman, tentang aplikasi
    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(14);

    struct Q { const char* title; const char* icon; const char* route; const char* perm; QRgb color; };
    static const Q actions[] = {
        {"Tambah Karyawan", "user-plus", "karyawan/data", "employee.manage", 0xFF1478F0},
        {"Kelola Absensi", "calendar", "absensi/data", "", 0xFF16A35A},
        {"Proses Penggajian", "calculator", "penggajian/hitung", "", 0xFF7C4DE6},
        {"Layanan Staff", "headset", "cs/pesan", "", 0xFFF58214},
        {"Layanan Staff", "headset", "cs/riwayat", "cs.manage", 0xFFF58214},
        {"Absensi QR Code", "qr", "absensi/qr", "", 0xFF16A35A},
        {"Pengajuan Lembur", "moon", "lembur/pengajuan", "", 0xFF7C4DE6},
        {"Pengajuan Kasbon", "wallet", "kasbon/pengajuan", "", 0xFF1478F0},
        {"Slip Gaji", "cash", "penggajian/slip", "", 0xFF1CA0B4}};
    auto* qa = new QWidget;
    auto* ql = new QHBoxLayout(qa);
    ql->setContentsMargins(0, 0, 0, 0);
    ql->setSpacing(8);
    QStringList used;
    for (const Q& a : actions) {
        const QString route = QString::fromLatin1(a.route), title = QString::fromUtf8(a.title);
        const QString perm = QString::fromLatin1(a.perm);
        if (used.size() >= 4 || used.contains(title) || !NavModel::routeAllowed(route)) continue;
        if (!perm.isEmpty() && !SessionContext::instance().has(perm)) continue;
        auto* tile = new ActionTile(title, QString::fromLatin1(a.icon), QColor::fromRgb(a.color));
        connect(tile, &QAbstractButton::clicked, this, [this, route] { emit navigateRequested(route); });
        ql->addWidget(tile, 1);
        used << title;
    }
    if (used.isEmpty()) ql->addWidget(mutedLabel(QStringLiteral("Tidak ada aksi cepat untuk role Anda.")));
    bottom->addWidget(makeCard(QStringLiteral("Quick Actions"), qa, QStringLiteral("zap")), 4);

    auto* annList = new QWidget;
    auto* al = new QVBoxLayout(annList);
    al->setContentsMargins(0, 0, 0, 0);
    al->setSpacing(8);
    if (d.announcements.isEmpty()) al->addWidget(mutedLabel(QStringLiteral("Belum ada pengumuman dari Admin.")));
    else al->addWidget(announcementBox(d.announcements.first()));
    al->addStretch();
    QPushButton* allAnn = nullptr;
    if (!d.announcements.isEmpty()) {
        allAnn = seeAllButton();
        const QList<DashboardData::Announcement> items = d.announcements;
        // Salinan data dipakai karena dashboard dapat dimuat ulang saat dialog terbuka.
        connect(allAnn, &QPushButton::clicked, this, [this, items] { showAllAnnouncements(window(), items); });
    }
    bottom->addWidget(makeCard(QStringLiteral("Pengumuman"), annList, QStringLiteral("megaphone"), allAnn), 4);

    auto* promo = new PromoCard;
    connect(promo, &PromoCard::aboutClicked, this, [this] { emit navigateRequested(QStringLiteral("about")); });
    bottom->addWidget(promo, 4);

    root->addLayout(bottom);
    root->addStretch();
    scroll->setWidget(body);
    return scroll;
}

} // namespace pp
