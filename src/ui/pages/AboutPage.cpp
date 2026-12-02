#include "AboutPage.h"

#include "database/Database.h"
#include "ui/components/Basics.h"

#include <QApplication>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSqlQuery>
#include <QSysInfo>
#include <QVBoxLayout>

namespace pp {

namespace {

struct TeamRole { const char* title; const char* desc; };

// Daftar peran tim. Tambah/ubah di sini; tata letak menyesuaikan sendiri (teks panjang otomatis turun baris,
// halaman bisa digulir bila isinya melebihi tinggi jendela).
const TeamRole kTeam[] = {
    {"Senior Software Architect",       "Bertanggung jawab atas arsitektur dan integrasi sistem."},
    {"Senior Software Engineer",        "Bertanggung jawab atas implementasi seluruh fitur."},
    {"Senior C++ & Qt 6 Developer",     "Bertanggung jawab atas aplikasi desktop PayrollPro."},
    {"Senior Backend Developer",        "Bertanggung jawab atas API, komunikasi server, dan proses bisnis."},
    {"Senior Database Engineer",        "Bertanggung jawab atas SQL Server, query, relasi, dan integritas data."},
    {"Senior UI/UX Designer",           "Menjaga konsistensi desain dan pengalaman pengguna."},
    {"Windows Security Engineer",       "Mengimplementasikan DPAPI dan keamanan kredensial."},
    {"Email & SMTP Engineer",           "Menangani Gmail SMTP, STARTTLS, OTP, dan pengiriman email."},
    {"Senior QA Engineer",              "Menguji seluruh fungsi dan integrasi."},
    {"Senior Bug Hunter / Debugging Engineer", "Mencari, menganalisis, dan memperbaiki bug secara menyeluruh."},
    {"Application Security Engineer",   "Mengaudit autentikasi, otorisasi, enkripsi, dan keamanan data."},
};

QLabel* wrapLabel(const QString& text, const char* objectName = nullptr) {
    auto* lb = new QLabel(text);
    if (objectName) lb->setObjectName(QString::fromLatin1(objectName));
    lb->setWordWrap(true);
    lb->setTextFormat(Qt::PlainText);
    lb->setTextInteractionFlags(Qt::TextSelectableByMouse);
    // Minimum pada sumbu tinggi + wordWrap => tinggi label dihitung dari lebar yang tersedia (tidak terpotong).
    lb->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::MinimumExpanding);
    return lb;
}

QFrame* makeCard() {
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    card->setMaximumWidth(720);
    card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    return card;
}

} // namespace

AboutPage::AboutPage(QWidget* parent) : QWidget(parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    // Seluruh halaman dibungkus area gulir: bila isi lebih tinggi dari jendela, muncul scrollbar
    // (sebelumnya isi terpotong/menumpuk).
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    outer->addWidget(scroll);

    auto* body = new QWidget;
    body->setObjectName(QStringLiteral("AboutBody"));
    body->setAutoFillBackground(false);
    body->setStyleSheet(QStringLiteral("QWidget#AboutBody { background: transparent; }"));
    scroll->setWidget(body);

    auto* root = new QVBoxLayout(body);
    root->setContentsMargins(24, 20, 24, 24);
    root->setSpacing(16);

    // ===== Kartu 1: identitas aplikasi =====
    auto* card = makeCard();
    auto* l = new QVBoxLayout(card);
    l->setContentsMargins(28, 26, 28, 26);
    l->setSpacing(16);

    auto* head = new QHBoxLayout;
    head->setSpacing(16);
    auto* logo = new LogoMark(64);
    logo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    head->addWidget(logo, 0, Qt::AlignTop);
    auto* tb = new QVBoxLayout;
    tb->setSpacing(4);
    auto* name = new QLabel(QStringLiteral("PayrollPro"));
    name->setObjectName(QStringLiteral("H1"));
    auto* desc = wrapLabel(QStringLiteral("Aplikasi manajemen karyawan, absensi, dan penggajian."), "Muted");
    tb->addWidget(name);
    tb->addWidget(desc);
    head->addLayout(tb, 1);
    l->addLayout(head);

    QString dbInfo = QStringLiteral("Tidak terhubung");
    QSqlQuery q(Database::db());
    if (q.exec(QStringLiteral("SELECT @@SERVERNAME, DB_NAME(), CAST(SERVERPROPERTY('ProductVersion') AS NVARCHAR(50))")) && q.next())
        dbInfo = QStringLiteral("%1 / %2 (SQL Server %3)").arg(q.value(0).toString(), q.value(1).toString(), q.value(2).toString());

    auto* form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setRowWrapPolicy(QFormLayout::DontWrapRows);
    form->setHorizontalSpacing(24);
    form->setVerticalSpacing(10);
    auto row = [&](const QString& k, const QString& v) {
        auto* kl = new QLabel(k);
        kl->setObjectName(QStringLiteral("Muted"));
        kl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        form->addRow(kl, wrapLabel(v));
    };
    row(QStringLiteral("Versi aplikasi"), QApplication::applicationVersion());
    row(QStringLiteral("Framework"), QStringLiteral("Qt %1 (C++17)").arg(QString::fromLatin1(qVersion())));
    row(QStringLiteral("Database"), dbInfo);
    row(QStringLiteral("Sistem operasi"), QSysInfo::prettyProductName());
    row(QStringLiteral("Pengembang"), QStringLiteral("Tim pengembang PayrollPro"));
    l->addLayout(form);

    // ===== Kartu 2: tim & peran =====
    auto* teamCard = makeCard();
    auto* tl = new QVBoxLayout(teamCard);
    tl->setContentsMargins(28, 24, 28, 24);
    tl->setSpacing(0);

    auto* title = new QLabel(QStringLiteral("Tim & Peran"));
    title->setObjectName(QStringLiteral("H2"));
    tl->addWidget(title);
    tl->addSpacing(12);

    const int n = static_cast<int>(sizeof(kTeam) / sizeof(kTeam[0]));
    for (int i = 0; i < n; ++i) {
        if (i > 0) {
            auto* sep = new QFrame;
            sep->setFrameShape(QFrame::HLine);
            sep->setFixedHeight(1);
            sep->setStyleSheet(QStringLiteral("QFrame { background: rgba(127,127,127,0.25); border: none; }"));
            tl->addSpacing(10);
            tl->addWidget(sep);
            tl->addSpacing(10);
        }
        auto* role = wrapLabel(QString::fromUtf8(kTeam[i].title));
        role->setStyleSheet(QStringLiteral("font-weight: 600;"));
        auto* what = wrapLabel(QString::fromUtf8(kTeam[i].desc), "Muted");
        tl->addWidget(role);
        tl->addSpacing(2);
        tl->addWidget(what);
    }

    // Kartu melebar sampai batas maksimum (720 px), sisanya ruang kosong di kanan.
    auto addCard = [&](QFrame* c) {
        auto* r = new QHBoxLayout;
        r->addWidget(c, 100);
        r->addStretch(1);
        root->addLayout(r);
    };
    addCard(card);
    addCard(teamCard);
    root->addStretch();
}

} // namespace pp
