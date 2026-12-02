#include "ModuleFactory.h"
#include "ModuleUtil.h"

#include "services/ApiClient.h"
#include "services/Guard.h"
#include "services/OpsService.h"
#include "services/PayrollService.h"
#include "ui/Theme.h"
#include "ui/components/Icons.h"
#include "ui/components/Toast.h"
#include "utils/Format.h"
#include "utils/QrEncoder.h"

#include <QComboBox>
#include <QDate>
#include <QLocale>
#include <QCompleter>
#include <QFrame>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <functional>
#include <memory>
#include <algorithm>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QTimer>
#include <QPushButton>
#include <QVBoxLayout>

namespace pp {

using namespace mod;

namespace {

Options statusOptions(const QString& allLabel, const QStringList& values) {
    Options o = withFirst(allLabel, {});
    for (const QString& v : values) o.append({v, v});
    return o;
}

// ------------------------------- Absensi ----------------------------------------------------
QWidget* attendancePage(const QString& fixedStatus, bool allowAdd, const QString& addLabel, const QStringList& addStatuses) {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = {{"employee_code", "Kode"}, {"full_name", "Nama", Col::Text, 0, true}, {"work_date", "Tanggal", Col::Date},
                 {"check_in", "Masuk", Col::Time}, {"check_out", "Pulang", Col::Time}, {"status", "Status", Col::Badge},
                 {"late_minutes", "Telat (mnt)", Col::Number}, {"method", "Metode"}, {"notes", "Catatan"}};
    Options range = OpsService::rangeOptions();
    const bool showsLeave = fixedStatus.isEmpty() || fixedStatus.contains(QStringLiteral("IZIN")) || fixedStatus == QLatin1String("SAKIT");
    if (showsLeave) {   // daftar ini juga memuat tanggal mendatang
        range[0].first = QStringLiteral("30 hari terakhir & mendatang");
        range[3].first = QStringLiteral("1 tahun terakhir & mendatang");
    }
    c.filters = {filter(range)};
    if (fixedStatus.isEmpty())
        c.filters << filter(statusOptions(QStringLiteral("Semua status"), {"HADIR", "TERLAMBAT", "PULANG_CEPAT", "IZIN", "SAKIT", "CUTI", "ALPA"}));
    c.load = [fixedStatus](const QString& s, const QVariantList& f, Result* r) {
        return OpsService::attendance(s, f.value(0).toString(), fixedStatus.isEmpty() ? f.value(1).toString() : fixedStatus, r);
    };
    if (allowAdd && Guard::has(QStringLiteral("attendance.manage"))) {
        c.addText = addLabel;
        c.onAdd = [addStatuses, addLabel, fixedStatus](DataPage* p) {
            QList<FormField> f;
            FormField e = field("employee_id", "Karyawan", FormField::Combo, true);
            e.options = HrService::employeeOptions();
            f << e;
            FormField d = field("work_date", "Tanggal", FormField::Date, true);
            d.def = QDate::currentDate();
            f << d;
            FormField st = field("status", "Status", FormField::Combo, true);
            for (const QString& s : addStatuses) st.options.append({s, s});
            st.def = addStatuses.value(0);
            f << st;
            // Rentang tanggal untuk Izin/Sakit/Cuti beberapa hari (Sabtu/Minggu dilewati bila rentang > 1 hari).
            FormField to = field("to_date", "Sampai tanggal (opsional, untuk beberapa hari)", FormField::Date, false);
            to.def = QDate::currentDate();
            to.visibleKey = QStringLiteral("status");
            to.visibleValues = {QStringLiteral("IZIN"), QStringLiteral("SAKIT"), QStringLiteral("CUTI")};
            f << to;
            const QVariantList presentSt = {QStringLiteral("HADIR"), QStringLiteral("TERLAMBAT"), QStringLiteral("PULANG_CEPAT")};
            FormField in = field("check_in", "Jam masuk", FormField::Time);
            in.def = QTime(8, 0);
            in.visibleKey = QStringLiteral("status");
            in.visibleValues = presentSt;
            FormField out = field("check_out", "Jam pulang", FormField::Time);
            out.def = QTime(17, 0);
            out.visibleKey = QStringLiteral("status");
            out.visibleValues = presentSt;
            in.hint = QStringLiteral("Status Hadir/Terlambat/Pulang Cepat dihitung otomatis dari jam kerja di Pengaturan.");
            f << in << out << field("notes", "Catatan", FormField::Text, false, 250);
            runForm(p, addLabel, f, {}, [](const QVariantMap& v) { return OpsService::saveAttendance(v); });
        };
    }
    return new DataPage(c);
}

QWidget* recapPage() {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = {{"employee_code", "Kode"}, {"full_name", "Nama", Col::Text, 0, true}, {"hadir", "Hadir", Col::Number}, {"terlambat", "Terlambat", Col::Number},
                 {"pulang_cepat", "Pulang Cepat", Col::Number}, {"izin", "Izin", Col::Number}, {"sakit", "Sakit", Col::Number},
                 {"cuti", "Cuti", Col::Number}, {"alpa", "Alpa", Col::Number}, {"late_minutes", "Total Telat (mnt)", Col::Number}};
    c.filters = {filter(PayrollService::periodOptions(12))};
    c.load = [](const QString& s, const QVariantList& f, Result* r) { return OpsService::attendanceRecap(f.value(0).toString(), s, r); };
    return new DataPage(c);
}

// Gambar QR dari teks (zona tenang 4 modul). 'scale' = piksel per modul.
QImage qrImage(const QString& text, int scale) {
    const auto grid = QrEncoder::encode(text.toStdString());
    if (grid.empty()) return {};
    const int quiet = 4, n = int(grid.size()), px = (n + 2 * quiet) * scale;
    QImage img(px, px, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    for (int r = 0; r < n; ++r)
        for (int c = 0; c < n; ++c)
            if (grid[size_t(r)][size_t(c)]) p.drawRect((c + quiet) * scale, (r + quiet) * scale, scale, scale);
    return img;
}

QWidget* qrPage() {
    auto* w = new QWidget;
    auto* root = new QVBoxLayout(w);
    root->setContentsMargins(24, 20, 24, 20);
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    card->setMaximumWidth(640);
    auto* l = new QVBoxLayout(card);
    l->setContentsMargins(28, 24, 28, 24);
    l->setSpacing(12);
    auto* h = new QLabel(QStringLiteral("Absensi QR Code"));
    h->setObjectName(QStringLiteral("H1"));
    auto* sub = new QLabel(QStringLiteral("QR harian perusahaan tampil di kanan (berganti tiap hari). Karyawan memindainya lewat HP (halaman /scan/), atau di sini dengan scanner keyboard / tempel kode. Pindaian pertama hari ini = masuk, pindaian berikutnya = pulang."));
    sub->setObjectName(QStringLiteral("Muted"));
    sub->setWordWrap(true);
    l->addWidget(h);
    l->addWidget(sub);

    // --- QR harian perusahaan (admin/HR): tampilkan di layar kantor ---
    QFrame* dailyCard = nullptr;
    if (Guard::has(QStringLiteral("attendance.manage"))) {
        dailyCard = new QFrame;
        dailyCard->setObjectName(QStringLiteral("Card"));
        dailyCard->setMinimumWidth(460);
        auto* dl = new QVBoxLayout(dailyCard);
        dl->setContentsMargins(28, 24, 28, 24);
        dl->setSpacing(12);
        auto* dailyTitle = new QLabel(QStringLiteral("QR Absensi Hari Ini"));
        dailyTitle->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 700;"));
        dailyTitle->setAlignment(Qt::AlignCenter);
        auto* dailyDate = new QLabel;
        dailyDate->setObjectName(QStringLiteral("Muted"));
        dailyDate->setAlignment(Qt::AlignCenter);
        auto* dailyImg = new QLabel;
        dailyImg->setAlignment(Qt::AlignCenter);
        dl->addWidget(dailyTitle);
        dl->addWidget(dailyDate);
        dl->addWidget(dailyImg, 0, Qt::AlignHCenter);
        dl->addStretch(1);
        auto lastDay = std::make_shared<QDate>();
        auto loadDaily = [w, dailyDate, dailyImg, lastDay] {
            if (!w->isVisible() && lastDay->isValid()) return;
            Result st;
            const QString payload = OpsService::dailyQr(&st);
            if (!st.ok) { dailyDate->setText(st.message); dailyImg->clear(); return; }
            const QImage img = qrImage(payload, 10);     // 37 modul x 10 px = 370 px
            if (img.isNull()) { dailyDate->setText(QStringLiteral("QR harian gagal dibuat.")); return; }
            dailyImg->setPixmap(QPixmap::fromImage(img));
            dailyImg->setFixedSize(img.size());          // ukuran tetap: layout tidak boleh memotong/menyusutkan QR
            *lastDay = QDate::currentDate();
            dailyDate->setText(QLocale(QLocale::Indonesian).toString(*lastDay, QStringLiteral("dddd, d MMMM yyyy")));
        };
        loadDaily();
        auto* dailyTimer = new QTimer(w);              // ganti otomatis saat tanggal berubah
        QObject::connect(dailyTimer, &QTimer::timeout, w, [loadDaily, lastDay] { if (*lastDay != QDate::currentDate()) loadDaily(); });
        dailyTimer->start(60000);
    }

    // --- pilih karyawan ---
    auto* who = new QComboBox;
    who->setEditable(true);
    who->setInsertPolicy(QComboBox::NoInsert);
    who->lineEdit()->setPlaceholderText(QStringLiteral("Cari / pilih karyawan…"));
    who->addItem(QStringLiteral("— pilih karyawan —"), 0);
    const bool manager = Guard::has(QStringLiteral("attendance.manage"));
    if (manager) {
        for (const auto& o : HrService::employeeOptions()) who->addItem(o.first, o.second);
    } else {
        Result st;
        const int me = Guard::myEmployeeId();
        const QVariantMap c = OpsService::qrCard(me, &st);
        if (st.ok) who->addItem(QStringLiteral("%1 — %2").arg(c.value("employee_code").toString(), c.value("full_name").toString()), me);
    }
    if (auto* comp = who->completer()) {
        comp->setFilterMode(Qt::MatchContains);
        comp->setCaseSensitivity(Qt::CaseInsensitive);
    }
    auto* whoCap = new QLabel(QStringLiteral("Karyawan"));
    whoCap->setObjectName(QStringLiteral("Caption"));
    l->addWidget(whoCap);
    l->addWidget(who);

    // --- identitas + gambar QR ---
    auto* nameLbl = new QLabel(QStringLiteral("Belum ada karyawan dipilih"));
    nameLbl->setStyleSheet(QStringLiteral("font-size: 20px; font-weight: 700;"));
    nameLbl->setAlignment(Qt::AlignCenter);
    auto* metaLbl = new QLabel;
    metaLbl->setObjectName(QStringLiteral("Muted"));
    metaLbl->setAlignment(Qt::AlignCenter);
    auto* qrLbl = new QLabel;
    qrLbl->setAlignment(Qt::AlignCenter);
    qrLbl->hide();
    l->addWidget(nameLbl);
    l->addWidget(metaLbl);
    l->addWidget(qrLbl, 0, Qt::AlignHCenter);

    auto selToken = std::make_shared<QString>();
    auto selName = std::make_shared<QString>();
    auto selCode = std::make_shared<QString>();
    QObject::connect(who, QOverload<int>::of(&QComboBox::currentIndexChanged), w,
                     [who, nameLbl, metaLbl, qrLbl, selToken, selName, selCode](int) {
        selToken->clear(); selName->clear(); selCode->clear();
        qrLbl->hide();
        const int id = who->currentData().toInt();
        if (id <= 0) { nameLbl->setText(QStringLiteral("Belum ada karyawan dipilih")); metaLbl->clear(); return; }
        Result st;
        const QVariantMap c = OpsService::qrCard(id, &st);
        if (!st.ok) { nameLbl->setText(st.message); metaLbl->clear(); return; }
        *selToken = c.value("token").toString();
        *selName = c.value("full_name").toString();
        *selCode = c.value("employee_code").toString();
        nameLbl->setText(*selName);
        metaLbl->setText(QStringLiteral("%1  ·  %2  ·  %3").arg(*selCode, c.value("department_name").toString(), c.value("position_name").toString()));
        const QImage img = qrImage(*selToken, 8);
        if (img.isNull()) return;
        qrLbl->setPixmap(QPixmap::fromImage(img));
        qrLbl->show();
    });
    if (!manager && who->count() > 1) who->setCurrentIndex(1);   // karyawan biasa: langsung kartu sendiri

    // --- input scanner keyboard / tempel kode ---
    auto* input = new QLineEdit;
    input->setPlaceholderText(QStringLiteral("Pindai QR harian (PPD:…) atau tempel kode… (kosong = catat karyawan terpilih)"));
    input->addAction(Icons::icon(QStringLiteral("qr"), Theme::Muted, 18), QLineEdit::LeadingPosition);
    auto* btn = new QPushButton(QStringLiteral("Catat Absensi"));
    btn->setProperty("variant", QStringLiteral("primary"));
    btn->setMinimumHeight(44);
    btn->setCursor(Qt::PointingHandCursor);
    auto* result = new QLabel;
    result->setWordWrap(true);
    result->hide();
    l->addWidget(input);
    l->addWidget(btn);
    l->addWidget(result);

    auto refreshFeed = std::make_shared<std::function<void()>>();
    if (ApiClient::enabled() && Guard::has(QStringLiteral("attendance.manage"))) {
        auto* ft = new QLabel(QStringLiteral("Pindaian terbaru dari scanner HP (diperbarui tiap 5 detik):"));
        ft->setObjectName(QStringLiteral("Caption"));
        auto* feed = new QListWidget;
        feed->setMinimumHeight(180);
        l->addWidget(ft);
        l->addWidget(feed);
        auto* timer = new QTimer(w);
        *refreshFeed = [w, feed] {
            if (!w->isVisible()) return;
            Result st;
            const QList<QVariantMap> items = ApiClient::today(&st);
            if (!st.ok) return;
            feed->clear();
            for (const QVariantMap& it : items)
                feed->addItem(QStringLiteral("%1  %2  %3  (%4)").arg(it.value(QStringLiteral("time")).toString(),
                              it.value(QStringLiteral("type")).toString(), it.value(QStringLiteral("name")).toString(),
                              it.value(QStringLiteral("device")).toString()));
        };
        QObject::connect(timer, &QTimer::timeout, w, [refreshFeed] { (*refreshFeed)(); });
        timer->start(5000);
    }

    auto doScan = [w, input, result, selToken, selName, selCode, refreshFeed] {
        QString token = input->text().trimmed();
        if (token.isEmpty() && !Guard::has(QStringLiteral("attendance.manage"))) {   // karyawan biasa: wajib pindai QR harian
            result->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(Theme::Danger.name()));
            result->setText(QStringLiteral("Pindai atau tempel QR harian perusahaan dulu, lalu tekan Catat Absensi."));
            result->show();
            return;
        }
        if (token.isEmpty()) {                      // tanpa kode: catat karyawan yang sedang dipilih
            if (selToken->isEmpty()) {
                result->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(Theme::Danger.name()));
                result->setText(QStringLiteral("Pilih karyawan, atau pindai/tempel kode QR terlebih dahulu."));
                result->show();
                return;
            }
            if (!ConfirmDialog::ask(w, QStringLiteral("Catat absensi"),
                                    QStringLiteral("Catat absensi untuk %1 (%2) sekarang?").arg(*selName, *selCode), QStringLiteral("Catat")))
                return;
            token = *selToken;
        }
        QString daily;
        if (token.startsWith(QLatin1String("PPD:"), Qt::CaseInsensitive)) {   // QR harian: identitas = karyawan yang terpilih
            if (selToken->isEmpty()) {
                result->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(Theme::Danger.name()));
                result->setText(QStringLiteral("Pilih karyawan dulu, lalu pindai QR harian."));
                result->show();
                return;
            }
            daily = token;
            token = *selToken;
        }
        QString msg;
        const Result r = OpsService::scan(token, &msg, daily);
        result->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg((r.ok ? Theme::Success : Theme::Danger).name()));
        result->setText(r.ok ? QStringLiteral("✔ ") + msg : r.message);
        result->show();
        Toast::notify(w, r.ok ? Toast::Success : Toast::Error, r.ok ? QStringLiteral("Absensi tercatat") : QStringLiteral("Absensi gagal"), r.ok ? msg : r.message);
        if (r.ok) input->clear();
        if (*refreshFeed) (*refreshFeed)();
        input->setFocus();
    };
    QObject::connect(btn, &QPushButton::clicked, w, doScan);
    QObject::connect(input, &QLineEdit::returnPressed, w, doScan);
    auto* cardRow = new QHBoxLayout;       // kartu melebar sampai batas maksimumnya, sisanya ruang kosong
    cardRow->addWidget(card, 100, Qt::AlignTop);
    if (dailyCard) cardRow->addWidget(dailyCard, 0, Qt::AlignTop);   // QR harian di sisi kanan
    cardRow->addStretch(1);
    root->addLayout(cardRow);
    root->addStretch();
    return w;
}

// ------------------------------- Lembur -----------------------------------------------------
QWidget* overtimePage(const QString& kind) {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = {{"employee_code", "Kode"}, {"full_name", "Nama", Col::Text, 0, true}, {"overtime_date", "Tanggal", Col::Date},
                 {"start_time", "Mulai", Col::Time}, {"end_time", "Selesai", Col::Time}, {"hours", "Jam", Col::Number, 2},
                 {"reason", "Alasan"}, {"hourly_rate", "Tarif/jam", Col::Money}, {"amount", "Nominal", Col::Money}, {"status", "Status", Col::Badge}};
    Options range = OpsService::rangeOptions();
    if (kind == QLatin1String("persetujuan")) std::rotate(range.begin(), range.end() - 1, range.end());   // "1 tahun terakhir" di depan
    c.filters = {filter(range)};
    QString fixed;
    if (kind == QLatin1String("persetujuan")) fixed = QStringLiteral("PENDING");
    else if (kind == QLatin1String("perhitungan")) fixed = QStringLiteral("APPROVED");
    else c.filters << filter(statusOptions(QStringLiteral("Semua status"), {"PENDING", "APPROVED", "REJECTED"}));
    c.load = [fixed](const QString& s, const QVariantList& f, Result* r) {
        return OpsService::overtime(s, fixed.isEmpty() ? f.value(1).toString() : fixed, f.value(0).toString(), r);
    };
    if (kind == QLatin1String("perhitungan"))
        c.summary = [](const QList<QVariantMap>& rows) {
            double hours = 0, amount = 0;
            for (const auto& r : rows) { hours += r.value("hours").toDouble(); amount += r.value("amount").toDouble(); }
            return QStringLiteral("Total: %1 jam  ·  %2").arg(Fmt::idLocale().toString(hours, 'f', 2), Fmt::rupiah(amount));
        };
    if (kind == QLatin1String("pengajuan")) {
        c.addText = QStringLiteral("Ajukan Lembur");
        c.onAdd = [](DataPage* p) {
            QList<FormField> f;
            if (Guard::has(QStringLiteral("overtime.approve"))) {
                FormField e = field("employee_id", "Karyawan", FormField::Combo, true);
                e.options = HrService::employeeOptions();
                f << e;
            }
            FormField d = field("overtime_date", "Tanggal", FormField::Date, true);
            d.def = QDate::currentDate();
            FormField a = field("start_time", "Jam mulai", FormField::Time); a.def = QTime(17, 0);
            FormField b = field("end_time", "Jam selesai", FormField::Time); b.def = QTime(19, 0);
            f << d << a << b << field("reason", "Alasan lembur", FormField::Multiline, true, 250);
            runForm(p, QStringLiteral("Pengajuan Lembur"), f, {}, [](const QVariantMap& v) { return OpsService::submitOvertime(v); });
        };
    }
    if (kind == QLatin1String("persetujuan"))
        c.actions = {
            {"Setujui", "success", {}, [](const QVariantMap& r, DataPage* p) {
                 if (ConfirmDialog::ask(p, QStringLiteral("Setujui lembur"), QStringLiteral("Setujui lembur %1 (%2 jam)?").arg(r.value("full_name").toString(), r.value("hours").toString()), QStringLiteral("Setujui")))
                     done(p, OpsService::reviewOvertime(r.value("overtime_id").toLongLong(), true, QString()));
             }},
            {"Tolak", "danger", {}, [](const QVariantMap& r, DataPage* p) {
                 bool ok = false;
                 const QString reason = ConfirmDialog::askText(p, QStringLiteral("Tolak lembur"), QStringLiteral("Tolak lembur %1?").arg(r.value("full_name").toString()), QStringLiteral("Alasan penolakan (opsional)"), &ok, QStringLiteral("Tolak"));
                 if (ok) done(p, OpsService::reviewOvertime(r.value("overtime_id").toLongLong(), false, reason));
             }}};
    return new DataPage(c);
}

// ------------------------------- Tunjangan --------------------------------------------------
QWidget* allowanceTypesPage() {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari jenis tunjangan…");
    c.addText = QStringLiteral("Tambah Jenis");
    c.columns = {{"type_name", "Jenis Tunjangan", Col::Text, 0, true}, {"description", "Keterangan"}, {"default_amount", "Nominal Default", Col::Money}, {"is_active", "Status", Col::Badge}};
    c.load = [](const QString& s, const QVariantList&, Result* r) { return OpsService::allowanceTypes(s, r); };
    auto fields = [](bool edit) {
        QList<FormField> f{field("type_name", "Nama Tunjangan", FormField::Text, true, 100), field("description", "Keterangan", FormField::Text, false, 250),
                           field("default_amount", "Nominal default", FormField::Money)};
        if (edit) f << field("is_active", "Aktif", FormField::Check);
        return f;
    };
    c.onAdd = [fields](DataPage* p) { runForm(p, QStringLiteral("Tambah Jenis Tunjangan"), fields(false), {}, [](const QVariantMap& v) { return OpsService::saveAllowanceType(v, 0); }); };
    c.actions = {{"Edit", "ghost", {}, [fields](const QVariantMap& r, DataPage* p) {
        const int id = r.value("allowance_type_id").toInt();
        runForm(p, QStringLiteral("Edit Jenis Tunjangan"), fields(true), r, [id](const QVariantMap& v) { return OpsService::saveAllowanceType(v, id); });
    }}};
    return new DataPage(c);
}

QWidget* allowancesPage(const QString& kind) {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari karyawan atau jenis tunjangan…");
    c.columns = {{"employee_code", "Kode"}, {"full_name", "Karyawan", Col::Text, 0, true}, {"type_name", "Jenis"}, {"amount", "Nominal", Col::Money},
                 {"effective_from", "Berlaku dari", Col::Date}, {"effective_to", "Sampai", Col::Date}, {"notes", "Catatan"}};
    const bool activeOnly = kind != QLatin1String("riwayat");
    c.load = [activeOnly](const QString& s, const QVariantList&, Result* r) { return OpsService::allowances(s, activeOnly, r); };
    if (kind == QLatin1String("tambah")) {
        c.addText = QStringLiteral("Tambah Tunjangan");
        c.onAdd = [](DataPage* p) {
            QList<FormField> f;
            FormField e = field("employee_id", "Karyawan", FormField::Combo, true); e.options = HrService::employeeOptions();
            FormField t = field("allowance_type_id", "Jenis tunjangan", FormField::Combo, true); t.options = OpsService::allowanceTypeOptions();
            FormField d = field("effective_from", "Berlaku dari", FormField::Date, true); d.def = QDate::currentDate();
            f << e << t << field("amount", "Nominal", FormField::Money, true) << d << field("notes", "Catatan", FormField::Text, false, 250);
            runForm(p, QStringLiteral("Tambah Tunjangan Karyawan"), f, {}, [](const QVariantMap& v) { return OpsService::addAllowance(v); });
        };
    }
    if (kind == QLatin1String("nominal"))
        c.actions = {{"Ubah Nominal", "ghost", [](const QVariantMap& r) { return r.value("effective_to").isNull(); }, [](const QVariantMap& r, DataPage* p) {
            FormField a = field("amount", "Nominal baru", FormField::Money, true);
            a.def = r.value("amount");
            a.hint = QStringLiteral("Nominal lama tetap tersimpan sebagai riwayat; nominal baru berlaku mulai hari ini.");
            runForm(p, QStringLiteral("Ubah Nominal Tunjangan"), {a}, {}, [id = r.value("allowance_id").toLongLong()](const QVariantMap& v) { return OpsService::changeAllowanceAmount(id, v.value("amount").toDouble()); });
        }}};
    return new DataPage(c);
}

// ------------------------------- Kasbon -----------------------------------------------------
QWidget* cashAdvancePage(const QString& kind) {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = {{"employee_code", "Kode"}, {"full_name", "Karyawan", Col::Text, 0, true}, {"request_date", "Tanggal", Col::Date}, {"amount", "Kasbon", Col::Money},
                 {"installment_count", "Cicilan (x)", Col::Number}, {"installment_amount", "Per Cicilan", Col::Money}, {"remaining_balance", "Sisa Utang", Col::Money},
                 {"installments_left", "Sisa Cicilan (x)", Col::Number}, {"status", "Status", Col::Badge}};
    QString fixed;
    if (kind == QLatin1String("persetujuan")) fixed = QStringLiteral("PENDING");
    else if (kind == QLatin1String("pembayaran") || kind == QLatin1String("sisa")) fixed = QStringLiteral("BERJALAN");
    else c.filters = {filter(statusOptions(QStringLiteral("Semua status"), {"PENDING", "BERJALAN", "LUNAS", "REJECTED"}))};
    c.load = [fixed](const QString& s, const QVariantList& f, Result* r) { return OpsService::cashAdvances(s, fixed.isEmpty() ? f.value(0).toString() : fixed, r); };
    if (kind == QLatin1String("sisa"))
        c.summary = [](const QList<QVariantMap>& rows) {
            double t = 0; for (const auto& r : rows) t += r.value("remaining_balance").toDouble();
            return QStringLiteral("Total sisa utang: %1").arg(Fmt::rupiah(t));
        };
    if (kind == QLatin1String("pengajuan")) {
        c.addText = QStringLiteral("Ajukan Kasbon");
        c.onAdd = [](DataPage* p) {
            QList<FormField> f;
            if (Guard::has(QStringLiteral("cashadvance.approve"))) {
                FormField e = field("employee_id", "Karyawan", FormField::Combo, true); e.options = HrService::employeeOptions();
                f << e;
            }
            FormField n = field("installment_count", "Jumlah cicilan (bulan)", FormField::Integer, true);
            n.min = 1; n.max = 36; n.def = 3;
            n.hint = QStringLiteral("Cicilan dipotong otomatis dari gaji tiap bulan.");
            f << field("amount", "Nominal kasbon", FormField::Money, true) << n << field("reason", "Keperluan", FormField::Text, false, 250);
            runForm(p, QStringLiteral("Pengajuan Kasbon"), f, {}, [](const QVariantMap& v) { return OpsService::submitCashAdvance(v); });
        };
    }
    if (kind == QLatin1String("persetujuan"))
        c.actions = {
            {"Setujui", "success", {}, [](const QVariantMap& r, DataPage* p) {
                 if (ConfirmDialog::ask(p, QStringLiteral("Setujui kasbon"), QStringLiteral("Setujui kasbon %1 sebesar %2?").arg(r.value("full_name").toString(), Fmt::rupiah(r.value("amount").toDouble())), QStringLiteral("Setujui")))
                     done(p, OpsService::reviewCashAdvance(r.value("cash_advance_id").toLongLong(), true, QString()));
             }},
            {"Tolak", "danger", {}, [](const QVariantMap& r, DataPage* p) {
                 bool ok = false;
                 const QString reason = ConfirmDialog::askText(p, QStringLiteral("Tolak kasbon"), QStringLiteral("Tolak kasbon %1?").arg(r.value("full_name").toString()), QStringLiteral("Alasan penolakan (opsional)"), &ok, QStringLiteral("Tolak"));
                 if (ok) done(p, OpsService::reviewCashAdvance(r.value("cash_advance_id").toLongLong(), false, reason));
             }}};
    if (kind == QLatin1String("pembayaran"))
        c.actions = {{"Catat Pembayaran", "success", {}, [](const QVariantMap& r, DataPage* p) {
            FormField a = field("amount", "Nominal dibayar", FormField::Money, true);
            a.def = r.value("installment_amount");
            a.hint = QStringLiteral("Sisa utang: %1. Pembayaran tunai ini mengurangi sisa utang.").arg(Fmt::rupiah(r.value("remaining_balance").toDouble()));
            runForm(p, QStringLiteral("Catat Pembayaran Kasbon"), {a}, {}, [id = r.value("cash_advance_id").toLongLong()](const QVariantMap& v) { return OpsService::payCashAdvance(id, v.value("amount").toDouble()); });
        }}};
    return new DataPage(c);
}

} // namespace

QWidget* createOpsModule(const QString& route) {
    if (route == QLatin1String("absensi/data")) return attendancePage({}, true, QStringLiteral("Tambah Absensi Manual"), {"HADIR", "TERLAMBAT", "PULANG_CEPAT", "IZIN", "SAKIT", "CUTI", "ALPA"});
    if (route == QLatin1String("absensi/qr")) return qrPage();
    if (route == QLatin1String("absensi/riwayat")) return attendancePage({}, false, {}, {});
    if (route == QLatin1String("absensi/rekap")) return recapPage();
    if (route == QLatin1String("absensi/izin")) return attendancePage(QStringLiteral("IZIN,CUTI"), true, QStringLiteral("Catat Izin"), {"IZIN", "CUTI"});
    if (route == QLatin1String("absensi/sakit")) return attendancePage(QStringLiteral("SAKIT"), true, QStringLiteral("Catat Sakit"), {"SAKIT"});
    if (route == QLatin1String("absensi/terlambat")) return attendancePage(QStringLiteral("TERLAMBAT"), false, {}, {});
    if (route == QLatin1String("absensi/pulangcepat")) return attendancePage(QStringLiteral("PULANG_CEPAT"), false, {}, {});
    if (route.startsWith(QLatin1String("lembur/"))) return overtimePage(route.mid(7));
    if (route == QLatin1String("tunjangan/jenis")) return allowanceTypesPage();
    if (route == QLatin1String("tunjangan/tambah") || route == QLatin1String("tunjangan/nominal") || route == QLatin1String("tunjangan/riwayat")) return allowancesPage(route.mid(10));
    if (route.startsWith(QLatin1String("kasbon/"))) return cashAdvancePage(route.mid(7));
    return nullptr;
}

} // namespace pp
