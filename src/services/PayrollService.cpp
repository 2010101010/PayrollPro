#include "PayrollService.h"

#include "services/Guard.h"
#include "utils/Format.h"

#include <QDate>

namespace pp {

using namespace Guard;

Options PayrollService::periodOptions(int months) {
    Options o;
    QDate d(QDate::currentDate().year(), QDate::currentDate().month(), 1);
    for (int i = 0; i < months; ++i, d = d.addMonths(-1))
        o.append({QStringLiteral("%1 %2").arg(Fmt::idLocale().monthName(d.month(), QLocale::LongFormat)).arg(d.year()), d.toString(QStringLiteral("yyyy-MM"))});
    return o;
}

namespace {
bool parsePeriod(const QString& p, int* y, int* m) {
    const QDate d = QDate::fromString(p + QStringLiteral("-01"), Qt::ISODate);
    if (!d.isValid()) return false;
    *y = d.year(); *m = d.month();
    return true;
}
bool canSeeAll() { return has(QStringLiteral("payroll.process")) || has(QStringLiteral("payroll.view_all")); }
QString money(const QVariant& v) { return Fmt::rupiah(v.toDouble()); }
} // namespace

QList<QVariantMap> PayrollService::payroll(const QString& search, const QString& period, const QString& status, Result* st) {
    *st = Result::success();
    int y, m;
    if (!parsePeriod(period, &y, &m)) { *st = invalid(QStringLiteral("Periode tidak valid.")); return {}; }
    int emp = 0;
    if (!canSeeAll()) {
        if (!has(QStringLiteral("payslip.view_own"))) { *st = need(QStringLiteral("payroll.view_all")); return {}; }
        emp = myEmployeeId();
        if (emp == 0) { *st = Result::fail(QStringLiteral("NO_EMPLOYEE"), QStringLiteral("Akun Anda belum ditautkan ke data karyawan. Hubungi Admin.")); return {}; }
    }
    const QString lk = like(search);
    // Staf hanya melihat slip yang sudah difinalisasi.
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT p.payroll_id, e.employee_code, e.full_name, p.period_year, p.period_month, p.basic_salary, p.total_allowance, p.total_overtime, "
        "       p.total_deduction, p.total_cashadvance, p.gross_salary, p.net_salary, p.status, ISNULL(p.notes, N'') AS notes "
        "FROM dbo.Payroll p JOIN dbo.Employees e ON e.employee_id = p.employee_id "
        "WHERE p.period_year = ? AND p.period_month = ? AND (? = '' OR p.status = ?) AND (? = 0 OR p.employee_id = ?) "
        "  AND (? = 1 OR p.status IN ('FINALIZED','PAID')) AND (? = N'' OR e.full_name LIKE ? OR e.employee_code LIKE ?) ORDER BY e.full_name"),
        {y, m, Sql::text(status), Sql::text(status), emp, emp, canSeeAll() ? 1 : 0, search.trimmed(), lk, lk});
    if (!r.ok) *st = dbFail(r.message);
    return r.rows;
}

QList<QVariantMap> PayrollService::components(const QStringList& types, const QString& period, const QString& search, Result* st) {
    *st = canSeeAll() ? Result::success() : need(QStringLiteral("payroll.view_all"));
    if (!st->ok) return {};
    int y, m;
    if (!parsePeriod(period, &y, &m)) { *st = invalid(QStringLiteral("Periode tidak valid.")); return {}; }
    // Daftar tipe komponen berasal dari kode (bukan input pengguna); tetap dikirim sebagai parameter.
    QStringList ph;
    QVariantList params{y, m};
    for (const QString& t : types) { ph << QStringLiteral("?"); params << t; }
    const QString lk = like(search);
    params << search.trimmed() << lk << lk;
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT e.employee_code, e.full_name, d.component_type, d.description, d.amount, p.status "
        "FROM dbo.PayrollDetails d JOIN dbo.Payroll p ON p.payroll_id = d.payroll_id JOIN dbo.Employees e ON e.employee_id = p.employee_id "
        "WHERE p.period_year = ? AND p.period_month = ? AND d.component_type IN (%1) "
        "  AND (? = N'' OR e.full_name LIKE ? OR e.employee_code LIKE ?) ORDER BY e.full_name, d.detail_id").arg(ph.join(QLatin1Char(','))), params);
    if (!r.ok) *st = dbFail(r.message);
    return r.rows;
}

Result PayrollService::generate(const QString& period) {
    if (Result g = need(QStringLiteral("payroll.process")); !g.ok) return g;
    int y, m;
    if (!parsePeriod(period, &y, &m)) return invalid(QStringLiteral("Periode tidak valid."));
    QString msg;
    if (!Sql::exec(QStringLiteral("EXEC dbo.usp_GeneratePayroll ?, ?, ?"), {m, y, SessionContext::instance().userId()}, &msg)) return dbFail(msg);
    return Result::success(QStringLiteral("Perhitungan gaji periode %1 selesai (draft). Periksa lalu finalisasi.").arg(period));
}

Result PayrollService::prepareThr(const QString& period) {
    if (Result g = need(QStringLiteral("payroll.process")); !g.ok) return g;
    int y, m;
    if (!parsePeriod(period, &y, &m)) return invalid(QStringLiteral("Periode tidak valid."));
    const Sql::Rows r = Sql::select(QStringLiteral("EXEC dbo.usp_PrepareThr ?, ?, ?"), {m, y, SessionContext::instance().userId()});
    if (!r.ok) return dbFail(r.message);
    const int n = r.rows.isEmpty() ? 0 : r.rows.first().value(QStringLiteral("thr_prepared")).toInt();
    return Result::success(QStringLiteral("THR periode %1 disiapkan untuk %2 karyawan. Klik \"Hitung Gaji\" agar THR masuk ke draft penggajian.").arg(period).arg(n));
}

Result PayrollService::finalize(const QString& period) {
    if (Result g = need(QStringLiteral("payroll.process")); !g.ok) return g;
    int y, m;
    if (!parsePeriod(period, &y, &m)) return invalid(QStringLiteral("Periode tidak valid."));
    QString msg;
    if (!Sql::exec(QStringLiteral("EXEC dbo.usp_FinalizePayroll ?, ?, ?"), {m, y, SessionContext::instance().userId()}, &msg)) return dbFail(msg);
    return Result::success(QStringLiteral("Penggajian periode %1 difinalisasi. Slip gaji kini tersedia.").arg(period));
}

Result PayrollService::markPaid(const QString& period) {
    if (Result g = need(QStringLiteral("payroll.process")); !g.ok) return g;
    int y, m;
    if (!parsePeriod(period, &y, &m)) return invalid(QStringLiteral("Periode tidak valid."));
    QString msg; int n = 0;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.Payroll SET status = 'PAID', paid_at = SYSUTCDATETIME() WHERE status = 'FINALIZED' AND period_year = ? AND period_month = ?"), {y, m}, &msg, &n)) return dbFail(msg);
    if (n == 0) return Result::fail(QStringLiteral("STATE"), QStringLiteral("Tidak ada slip berstatus Final pada periode ini."));
    AuditService::log(QStringLiteral("PAYROLL_PAY"), QStringLiteral("Payroll"), period, QStringLiteral("%1 slip ditandai dibayar").arg(n));
    return Result::success(QStringLiteral("%1 slip ditandai sudah dibayar.").arg(n));
}

QString PayrollService::slipHtml(qint64 payrollId, Result* st) {
    *st = Result::success();
    const Sql::Rows h = Sql::select(QStringLiteral(
        "SELECT p.payroll_id, p.employee_id, p.period_year, p.period_month, p.basic_salary, p.total_allowance, p.total_overtime, p.total_deduction, "
        "       p.total_cashadvance, p.gross_salary, p.net_salary, p.status, e.employee_code, e.full_name, ISNULL(e.bank_name, N'-') AS bank_name, "
        "       ISNULL(e.bank_account, N'-') AS bank_account, d.department_name, ps.position_name "
        "FROM dbo.Payroll p JOIN dbo.Employees e ON e.employee_id = p.employee_id JOIN dbo.Departments d ON d.department_id = e.department_id "
        "JOIN dbo.Positions ps ON ps.position_id = e.position_id WHERE p.payroll_id = ?"), {payrollId});
    if (h.rows.isEmpty()) { *st = Result::fail(QStringLiteral("NOT_FOUND"), QStringLiteral("Slip gaji tidak ditemukan.")); return {}; }
    const QVariantMap p = h.rows.first();
    if (!canSeeAll()) {
        if (!has(QStringLiteral("payslip.view_own")) || p.value("employee_id").toInt() != myEmployeeId() || p.value("status").toString() == QLatin1String("DRAFT")) {
            *st = need(QStringLiteral("payroll.view_all"));
            if (st->ok) *st = Result::fail(QStringLiteral("FORBIDDEN"), QStringLiteral("Slip ini tidak dapat Anda akses."));
            return {};
        }
    }
    const Sql::Rows d = Sql::select(QStringLiteral("SELECT component_type, description, amount FROM dbo.PayrollDetails WHERE payroll_id = ? ORDER BY detail_id"), {payrollId});
    QString earn, ded;
    for (const QVariantMap& r : d.rows) {
        const QString t = r.value("component_type").toString();
        const QString line = QStringLiteral("<tr><td>%1</td><td align='right'>%2</td></tr>").arg(r.value("description").toString().toHtmlEscaped(), money(r.value("amount")));
        if (t == QLatin1String("POTONGAN") || t == QLatin1String("KASBON")) ded += line; else earn += line;
    }
    const QString company = setting(QStringLiteral("COMPANY_NAME"), QStringLiteral("PayrollPro")).toHtmlEscaped();
    const QString period = QStringLiteral("%1 %2").arg(Fmt::idLocale().monthName(p.value("period_month").toInt(), QLocale::LongFormat)).arg(p.value("period_year").toInt());
    return QStringLiteral(
        "<div style='font-family:Segoe UI,Arial; color:#111; background:#fff;'>"
        "<h2 style='margin:0'>%1</h2><div style='color:#555'>SLIP GAJI — %2</div><hr>"
        "<table width='100%'><tr><td>Kode</td><td>: %3</td><td>Departemen</td><td>: %4</td></tr>"
        "<tr><td>Nama</td><td>: %5</td><td>Jabatan</td><td>: %6</td></tr>"
        "<tr><td>Bank</td><td>: %7 %8</td><td>Status</td><td>: %9</td></tr></table><br>"
        "<b>Penghasilan</b><table width='100%' cellpadding='3'>%10</table>"
        "<table width='100%'><tr><td><b>Total Penghasilan</b></td><td align='right'><b>%11</b></td></tr></table><br>"
        "<b>Potongan</b><table width='100%' cellpadding='3'>%12</table>"
        "<table width='100%'><tr><td><b>Total Potongan</b></td><td align='right'><b>%13</b></td></tr></table><hr>"
        "<table width='100%'><tr><td style='font-size:16px'><b>GAJI BERSIH</b></td><td align='right' style='font-size:16px'><b>%14</b></td></tr></table>"
        "<div style='color:#777; font-size:11px'>Dokumen ini dihasilkan oleh PayrollPro.</div></div>")
        .arg(company, period, p.value("employee_code").toString().toHtmlEscaped(), p.value("department_name").toString().toHtmlEscaped(),
             p.value("full_name").toString().toHtmlEscaped(), p.value("position_name").toString().toHtmlEscaped(),
             p.value("bank_name").toString().toHtmlEscaped(), p.value("bank_account").toString().toHtmlEscaped(), p.value("status").toString())
        .arg(earn.isEmpty() ? QStringLiteral("<tr><td>-</td><td></td></tr>") : earn, money(p.value("gross_salary")),
             ded.isEmpty() ? QStringLiteral("<tr><td>-</td><td align='right'>Rp 0</td></tr>") : ded,
             money(p.value("total_deduction").toDouble() + p.value("total_cashadvance").toDouble()), money(p.value("net_salary")));
}

QString PayrollService::reportHtml(const QString& period, Result* st) {
    Result inner;
    const QList<QVariantMap> rows = payroll(QString(), period, QString(), &inner);
    *st = inner;
    if (!inner.ok) return {};
    if (!canSeeAll()) { *st = need(QStringLiteral("payroll.view_all")); return {}; }
    QString body;
    double total = 0;
    for (const QVariantMap& r : rows) {
        total += r.value("net_salary").toDouble();
        body += QStringLiteral("<tr><td>%1</td><td>%2</td><td align='right'>%3</td><td align='right'>%4</td><td align='right'>%5</td><td align='right'>%6</td><td align='right'>%7</td><td align='right'><b>%8</b></td></tr>")
                    .arg(r.value("employee_code").toString().toHtmlEscaped(), r.value("full_name").toString().toHtmlEscaped(), money(r.value("basic_salary")),
                         money(r.value("total_allowance")), money(r.value("total_overtime")), money(r.value("total_deduction")), money(r.value("total_cashadvance")))
                    .arg(money(r.value("net_salary")));
    }
    return QStringLiteral("<div style='font-family:Segoe UI,Arial; font-size:9pt; color:#111'><h2>%1 — Rekap Penggajian %2</h2>"
                          "<table width='100%' border='1' cellspacing='0' cellpadding='4'>"
                          "<tr style='background:#eee'><th>Kode</th><th>Nama</th><th>Gaji Pokok</th><th>Tunjangan</th><th>Lembur</th><th>Potongan</th><th>Kasbon</th><th>Bersih</th></tr>%3</table>"
                          "<p><b>Total gaji bersih: %4</b></p></div>")
        .arg(setting(QStringLiteral("COMPANY_NAME"), QStringLiteral("PayrollPro")).toHtmlEscaped(), period.toHtmlEscaped(), body, money(total));
}

} // namespace pp
