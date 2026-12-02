#include "ModuleFactory.h"
#include "ModuleUtil.h"

#include "services/Guard.h"
#include "services/PayrollService.h"
#include "ui/components/Toast.h"
#include "utils/Format.h"

#include <QDialog>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QPushButton>
#include <QTextBrowser>
#include <QTextDocument>
#include <QVBoxLayout>

namespace pp {

using namespace mod;

namespace {

bool savePdf(QWidget* parent, const QString& html, const QString& suggested) {
    const QString path = QFileDialog::getSaveFileName(parent, QStringLiteral("Simpan PDF"), suggested, QStringLiteral("PDF (*.pdf)"));
    if (path.isEmpty()) return false;
    QTextDocument doc;
    doc.setHtml(html);
    QPdfWriter w(path);
    w.setPageSize(QPageSize(QPageSize::A4));
    w.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    doc.print(&w);
    Toast::notify(parent, Toast::Success, QStringLiteral("PDF tersimpan"), path);
    return true;
}

void showSlip(DataPage* p, qint64 payrollId, const QString& who) {
    Result st;
    const QString html = PayrollService::slipHtml(payrollId, &st);
    if (!st.ok) { p->report(st); return; }
    QDialog dlg(p);
    dlg.setWindowTitle(QStringLiteral("Slip Gaji — %1").arg(who));
    dlg.resize(720, 640);
    auto* l = new QVBoxLayout(&dlg);
    auto* view = new QTextBrowser;
    view->setStyleSheet(QStringLiteral("QTextBrowser { background: #ffffff; color: #111111; border-radius: 8px; }"));
    view->setHtml(html);
    l->addWidget(view, 1);
    auto* row = new QHBoxLayout;
    row->addStretch();
    auto* pdf = new QPushButton(QStringLiteral("Simpan / Cetak PDF"));
    pdf->setProperty("variant", QStringLiteral("primary"));
    auto* close = new QPushButton(QStringLiteral("Tutup"));
    row->addWidget(close);
    row->addWidget(pdf);
    l->addLayout(row);
    QObject::connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    QObject::connect(pdf, &QPushButton::clicked, &dlg, [&] { savePdf(&dlg, html, QStringLiteral("slip-gaji-%1.pdf").arg(who)); });
    dlg.exec();
}

QList<Col> payrollColumns() {
    return {{"employee_code", "Kode"}, {"full_name", "Nama", Col::Text, 0, true}, {"basic_salary", "Gaji Pokok", Col::Money},
            {"total_allowance", "Tunjangan", Col::Money}, {"total_overtime", "Lembur", Col::Money}, {"total_deduction", "Potongan", Col::Money},
            {"total_cashadvance", "Kasbon", Col::Money}, {"net_salary", "Gaji Bersih", Col::Money}, {"status", "Status", Col::Badge}, {"notes", "Catatan"}};
}

QString netSummary(const QList<QVariantMap>& rows) {
    double t = 0;
    for (const auto& r : rows) t += r.value("net_salary").toDouble();
    return QStringLiteral("%1 slip  ·  Total gaji bersih: %2").arg(rows.size()).arg(Fmt::rupiah(t));
}

QList<QVariantMap> loadPayroll(const QString& s, const QVariantList& f, Result* r) {
    return PayrollService::payroll(s, f.value(0).toString(), f.value(1).toString(), r);
}

Options payrollStatusFilter() {
    return {{QStringLiteral("Semua status"), QString()}, {QStringLiteral("Draft"), QStringLiteral("DRAFT")},
            {QStringLiteral("Final"), QStringLiteral("FINALIZED")}, {QStringLiteral("Dibayar"), QStringLiteral("PAID")}};
}

QWidget* calcPage() {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = payrollColumns();
    c.filters = {filter(PayrollService::periodOptions(12)), filter(payrollStatusFilter())};
    c.load = loadPayroll;
    c.summary = netSummary;
    c.emptyTitle = QStringLiteral("Belum ada perhitungan");
    c.emptyText = QStringLiteral("Pilih periode lalu klik “Hitung Gaji” untuk membuat draft penggajian.");
    auto period = [](DataPage* p) { return p->filterValue(0).toString(); };
    c.toolButtons = {
        {"Hitung Gaji", "primary", "cash", [period](DataPage* p) {
             if (ConfirmDialog::ask(p, QStringLiteral("Hitung gaji"), QStringLiteral("Hitung (atau hitung ulang) draft gaji periode %1? Draft lama periode ini akan diganti; slip yang sudah final tidak berubah.").arg(period(p)), QStringLiteral("Hitung")))
                 done(p, PayrollService::generate(period(p)));
         }},
        {"Siapkan THR", "ghost", "cash", [period](DataPage* p) {
             if (ConfirmDialog::ask(p, QStringLiteral("Siapkan THR"), QStringLiteral("Hitung THR keagamaan untuk periode %1? Karyawan dengan masa kerja 12 bulan atau lebih menerima 1 bulan upah (gaji pokok + tunjangan); masa kerja 1-11 bulan secara proporsional. Setelah ini klik Hitung Gaji.").arg(period(p)), QStringLiteral("Siapkan")))
                 done(p, PayrollService::prepareThr(period(p)));
         }},
        {"Finalisasi", "success", "check", [period](DataPage* p) {
             if (ConfirmDialog::ask(p, QStringLiteral("Finalisasi penggajian"), QStringLiteral("Finalisasi periode %1? Cicilan kasbon dipotong, lembur ditandai terbayar, dan draft tidak bisa dihitung ulang.").arg(period(p)), QStringLiteral("Finalisasi")))
                 done(p, PayrollService::finalize(period(p)));
         }},
        {"Tandai Dibayar", "ghost", "wallet", [period](DataPage* p) {
             if (ConfirmDialog::ask(p, QStringLiteral("Tandai dibayar"), QStringLiteral("Tandai semua slip final periode %1 sebagai sudah dibayar?").arg(period(p)), QStringLiteral("Tandai")))
                 done(p, PayrollService::markPaid(period(p)));
         }}};
    return new DataPage(c);
}

QWidget* componentPage(const QStringList& types, const QString& amountTitle) {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = {{"employee_code", "Kode"}, {"full_name", "Nama", Col::Text, 0, true}, {"description", "Keterangan"}, {"amount", amountTitle, Col::Money}, {"status", "Status Slip", Col::Badge}};
    c.filters = {filter(PayrollService::periodOptions(12))};
    c.load = [types](const QString& s, const QVariantList& f, Result* r) { return PayrollService::components(types, f.value(0).toString(), s, r); };
    c.summary = [amountTitle](const QList<QVariantMap>& rows) {
        double t = 0; for (const auto& r : rows) t += r.value("amount").toDouble();
        return QStringLiteral("Total %1: %2").arg(amountTitle.toLower(), Fmt::rupiah(t));
    };
    c.emptyTitle = QStringLiteral("Belum ada data");
    c.emptyText = QStringLiteral("Komponen muncul setelah gaji periode ini dihitung di menu Perhitungan Gaji.");
    return new DataPage(c);
}

QWidget* slipPage(bool history) {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = payrollColumns();
    c.columns.removeLast();   // kolom catatan tidak perlu di sini
    c.filters = {filter(PayrollService::periodOptions(history ? 24 : 12))};
    if (history) c.filters << filter(payrollStatusFilter());
    c.load = [](const QString& s, const QVariantList& f, Result* r) { return PayrollService::payroll(s, f.value(0).toString(), f.value(1).toString(), r); };
    c.summary = netSummary;
    c.emptyTitle = QStringLiteral("Belum ada slip gaji");
    c.emptyText = QStringLiteral("Slip tersedia setelah penggajian periode ini difinalisasi oleh Admin.");
    c.actions = {{"Lihat Slip", "ghost", {}, [](const QVariantMap& r, DataPage* p) { showSlip(p, r.value("payroll_id").toLongLong(), r.value("full_name").toString()); }}};
    return new DataPage(c);
}

QWidget* reportPage() {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = payrollColumns();
    c.filters = {filter(PayrollService::periodOptions(24)), filter(payrollStatusFilter())};
    c.load = loadPayroll;
    c.summary = netSummary;
    c.toolButtons = {
        {"Ekspor CSV", "ghost", "plus", [](DataPage* p) {
             const QString path = QFileDialog::getSaveFileName(p, QStringLiteral("Ekspor CSV"), QStringLiteral("penggajian-%1.csv").arg(p->filterValue(0).toString()), QStringLiteral("CSV (*.csv)"));
             if (path.isEmpty()) return;
             QString err;
             if (p->exportCsv(path, &err)) Toast::notify(p, Toast::Success, QStringLiteral("CSV tersimpan"), path);
             else Toast::notify(p, Toast::Error, QStringLiteral("Gagal menyimpan"), err);
         }},
        {"Cetak / Ekspor PDF", "primary", "cash", [](DataPage* p) {
             Result st;
             const QString html = PayrollService::reportHtml(p->filterValue(0).toString(), &st);
             if (!st.ok) { p->report(st); return; }
             savePdf(p, html, QStringLiteral("rekap-penggajian-%1.pdf").arg(p->filterValue(0).toString()));
         }}};
    return new DataPage(c);
}

} // namespace

QWidget* createPayrollModule(const QString& route) {
    if (route == QLatin1String("penggajian/hitung")) return calcPage();
    if (route == QLatin1String("penggajian/pokok")) return componentPage({"GAJI_POKOK"}, QStringLiteral("Gaji Pokok"));
    if (route == QLatin1String("penggajian/tunjangan")) return componentPage({"TUNJANGAN"}, QStringLiteral("Tunjangan"));
    if (route == QLatin1String("penggajian/potongan")) return componentPage({"POTONGAN"}, QStringLiteral("Potongan"));
    if (route == QLatin1String("penggajian/lembur")) return componentPage({"LEMBUR"}, QStringLiteral("Lembur"));
    if (route == QLatin1String("penggajian/kasbon")) return componentPage({"KASBON"}, QStringLiteral("Cicilan Kasbon"));
    if (route == QLatin1String("penggajian/slip")) return slipPage(false);
    if (route == QLatin1String("penggajian/riwayat")) return slipPage(true);
    if (route == QLatin1String("penggajian/laporan")) return reportPage();
    return nullptr;
}

} // namespace pp
