#include "DashboardService.h"

#include "database/Database.h"
#include "security/SessionContext.h"
#include "utils/Format.h"

#include <QDate>
#include <QDebug>
#include <QHash>
#include <QSqlError>
#include <QSqlQuery>
#include <tuple>

namespace pp {

namespace {
bool run(QSqlQuery& q) {
    if (q.exec()) return true;
    qWarning() << "Dashboard query gagal:" << q.lastError().text();
    return false;
}

QString actionLabel(const QString& a) {
    static const QHash<QString, QString> m = {
        {"LOGIN", "masuk ke aplikasi"}, {"LOGOUT", "keluar dari aplikasi"}, {"LOGIN_GAGAL", "gagal login"},
        {"LOGIN_DITOLAK", "login ditolak"}, {"REGISTRASI", "mendaftar akun"}, {"APPROVE", "menyetujui"},
        {"REJECT", "menolak"}, {"ACTIVATE", "mengaktifkan akun"}, {"DEACTIVATE", "menonaktifkan akun"},
        {"ROLE_CHANGE", "mengubah role"}, {"PAYROLL_GENERATE", "menghitung gaji"}, {"PAYROLL_FINALIZE", "memfinalisasi gaji"},
        {"ANNOUNCEMENT_SEND", "mengirim pengumuman"}, {"AKSES_DITOLAK", "akses ditolak"}, {"ADMIN_SETUP", "mengatur password admin"}};
    return m.value(a, a);
}
} // namespace

DashboardData DashboardService::load(Result* status) {
    DashboardData d;
    const SessionContext& s = SessionContext::instance();
    auto fail = [&]() {
        if (status) *status = Result::fail(QStringLiteral("DB_ERROR"), QStringLiteral("Gagal memuat data dashboard dari database."));
        return d;
    };

    const QLocale loc = Fmt::idLocale();

    if (s.has(QStringLiteral("employee.view"))) {
        d.hasStats = true;
        QSqlQuery q(Database::db());
        q.prepare(QStringLiteral("SELECT COUNT(*) FROM dbo.Employees WHERE is_active = 1"));
        if (!run(q) || !q.next()) return fail();
        d.totalEmployees = q.value(0).toInt();

        // Dua belas periode penggajian final/terbayar terakhir.
        QSqlQuery pq(Database::db());
        pq.prepare(QStringLiteral(
            "SELECT TOP 12 period_year, period_month, SUM(net_salary), COUNT(DISTINCT employee_id) FROM dbo.Payroll "
            "WHERE status IN ('FINALIZED','PAID') GROUP BY period_year, period_month "
            "ORDER BY period_year DESC, period_month DESC"));
        if (!run(pq)) return fail();
        QList<std::tuple<int, int, double, int>> rows;
        while (pq.next()) rows.prepend({pq.value(0).toInt(), pq.value(1).toInt(), pq.value(2).toDouble(), pq.value(3).toInt()});
        for (const auto& [y, m, total, count] : rows) {
            d.payrollLabels << loc.monthName(m, QLocale::ShortFormat);
            d.payrollValues << total;
            d.payrollCounts << count;
        }
        if (!rows.isEmpty()) {
            const auto& [y, m, total, count] = rows.last();
            d.lastPayrollTotal = total;
            d.lastPayrollPeriod = QStringLiteral("%1 %2").arg(loc.monthName(m, QLocale::LongFormat)).arg(y);
        }

        // Kehadiran 7 hari terakhir.
        QSqlQuery aq(Database::db());
        aq.prepare(QStringLiteral(
            "SELECT work_date, COUNT(*) FROM dbo.Attendance "
            "WHERE work_date >= DATEADD(DAY, -6, CAST(SYSDATETIME() AS DATE)) AND status IN ('HADIR','TERLAMBAT','PULANG_CEPAT') "
            "GROUP BY work_date"));
        if (!run(aq)) return fail();
        QHash<QDate, int> byDate;
        while (aq.next()) byDate[aq.value(0).toDate()] = aq.value(1).toInt();
        const QDate today = QDate::currentDate();
        for (int i = 6; i >= 0; --i) {
            const QDate day = today.addDays(-i);
            d.attendanceLabels << QStringLiteral("%1 %2").arg(loc.dayName(day.dayOfWeek(), QLocale::ShortFormat)).arg(day.day());
            d.attendanceValues << byDate.value(day, 0);
        }
        d.presentToday = byDate.value(today, 0);

        // Status kehadiran hari ini.
        QSqlQuery sq(Database::db());
        sq.prepare(QStringLiteral("SELECT status, COUNT(*) FROM dbo.Attendance WHERE work_date = ? GROUP BY status"));
        sq.addBindValue(today);
        if (!run(sq)) return fail();
        while (sq.next()) {
            const QString st = sq.value(0).toString();
            const int n = sq.value(1).toInt();
            if (st == QLatin1String("IZIN") || st == QLatin1String("CUTI")) d.leaveToday += n;
            else if (st == QLatin1String("SAKIT")) d.sickToday += n;
            else if (st == QLatin1String("ALPA")) d.absentToday += n;
        }

        QSqlQuery os(Database::db());
        os.prepare(QStringLiteral(
            "SELECT overtime_date, SUM(hours) FROM dbo.Overtime WHERE status = 'APPROVED' "
            "AND overtime_date >= DATEADD(DAY, -6, CAST(SYSDATETIME() AS DATE)) GROUP BY overtime_date"));
        if (!run(os)) return fail();
        QHash<QDate, double> hoursByDate;
        while (os.next()) hoursByDate[os.value(0).toDate()] = os.value(1).toDouble();
        for (int i = 6; i >= 0; --i) d.overtimeValues << hoursByDate.value(today.addDays(-i), 0.0);

        QSqlQuery oq(Database::db());
        oq.prepare(QStringLiteral(
            "SELECT ISNULL(SUM(hours), 0) FROM dbo.Overtime WHERE status = 'APPROVED' "
            "AND overtime_date >= DATEFROMPARTS(YEAR(SYSDATETIME()), MONTH(SYSDATETIME()), 1)"));
        if (!run(oq) || !oq.next()) return fail();
        d.overtimeHoursMonth = oq.value(0).toDouble();
    }

    if (s.has(QStringLiteral("user.approve"))) {
        d.canApprove = true;
        QSqlQuery q(Database::db());
        q.prepare(QStringLiteral("SELECT COUNT(*) FROM dbo.Users WHERE account_status = 'PENDING'"));
        if (!run(q) || !q.next()) return fail();
        d.pendingRegistrations = q.value(0).toInt();

        // created_at disimpan dalam UTC.
        QSqlQuery rq(Database::db());
        rq.prepare(QStringLiteral("SELECT created_at FROM dbo.Users WHERE created_at >= DATEADD(DAY, -7, SYSUTCDATETIME())"));
        if (!run(rq)) return fail();
        QHash<QString, int> byDay;
        while (rq.next()) byDay[Fmt::utcToLocal(rq.value(0), QStringLiteral("yyyyMMdd"))]++;
        for (int i = 6; i >= 0; --i)
            d.registrationValues << byDay.value(QDate::currentDate().addDays(-i).toString(QStringLiteral("yyyyMMdd")), 0);
    }

    if (s.has(QStringLiteral("auditlog.view"))) {
        d.hasActivities = true;
        QSqlQuery q(Database::db());
        q.prepare(QStringLiteral(
            "SELECT TOP 8 ISNULL(username, N'Sistem'), action_type, ISNULL(description, N''), created_at "
            "FROM dbo.AuditLogs ORDER BY created_at DESC, audit_id DESC"));
        if (!run(q)) return fail();
        while (q.next()) {
            DashboardData::Activity a;
            const QString who = q.value(0).toString();
            const QString desc = q.value(2).toString();
            a.type = q.value(1).toString();
            a.title = actionLabel(a.type);
            if (!a.title.isEmpty()) a.title[0] = a.title.at(0).toUpper();
            a.detail = desc.isEmpty() ? who : who + QStringLiteral(" · ") + desc;
            const bool isToday = Fmt::utcToLocal(q.value(3), QStringLiteral("yyyyMMdd"))
                                 == QDate::currentDate().toString(QStringLiteral("yyyyMMdd"));
            a.when = Fmt::utcToLocal(q.value(3), isToday ? QStringLiteral("HH:mm") : QStringLiteral("dd MMM"));
            d.activities.append(a);
        }
    }

    if (s.has(QStringLiteral("announcement.view"))) {
        QSqlQuery q(Database::db());
        q.prepare(QStringLiteral(
            "SELECT TOP 5 title, message, sent_at FROM dbo.Announcements WHERE is_deleted = 0 ORDER BY sent_at DESC"));
        if (!run(q)) return fail();
        while (q.next()) {
            DashboardData::Announcement a;
            a.title = q.value(0).toString(); a.message = q.value(1).toString();
            a.when = Fmt::utcToLocal(q.value(2));
            d.announcements.append(a);
        }
    }

    if (status) *status = Result::success();
    return d;
}

} // namespace pp
