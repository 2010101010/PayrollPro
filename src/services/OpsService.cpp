#include "OpsService.h"

#include "services/ApiClient.h"
#include "services/Guard.h"

#include <QUuid>
#include <cmath>

namespace pp {

using namespace Guard;

DateRange OpsService::rangeFor(const QString& key) {
    const QDate t = QDate::currentDate();
    if (key == QLatin1String("thismonth")) return {QDate(t.year(), t.month(), 1), t};
    if (key == QLatin1String("lastmonth")) { const QDate f = QDate(t.year(), t.month(), 1).addMonths(-1); return {f, f.addMonths(1).addDays(-1)}; }
    if (key == QLatin1String("year")) return {t.addDays(-365), t};
    return {t.addDays(-30), t};
}

Options OpsService::rangeOptions() {
    return {{QStringLiteral("30 hari terakhir"), QStringLiteral("30d")}, {QStringLiteral("Bulan ini"), QStringLiteral("thismonth")},
            {QStringLiteral("Bulan lalu"), QStringLiteral("lastmonth")}, {QStringLiteral("1 tahun terakhir"), QStringLiteral("year")}};
}

namespace {
// Karyawan yang boleh dilihat: semua bila punya izin 'manage', selain itu hanya milik sendiri.
bool scopeEmployee(const QString& managePerm, const QString& ownPerm, int* employeeId, Result* st) {
    *employeeId = 0;
    if (has(managePerm)) return true;
    if (!has(ownPerm)) { *st = need(managePerm); return false; }
    *employeeId = myEmployeeId();
    if (*employeeId == 0) { *st = Result::fail(QStringLiteral("NO_EMPLOYEE"), QStringLiteral("Akun Anda belum ditautkan ke data karyawan. Hubungi Admin.")); return false; }
    return true;
}
int minutesBetween(const QTime& a, const QTime& b) { return int(a.secsTo(b) / 60); }
} // namespace

// ============================== ABSENSI ======================================================
QList<QVariantMap> OpsService::attendance(const QString& search, const QString& range, const QString& status, Result* st) {
    *st = Result::success();
    int emp = 0;
    if (!scopeEmployee(QStringLiteral("attendance.manage"), QStringLiteral("attendance.view_own"), &emp, st)) return {};
    DateRange dr = rangeFor(range);
    // Izin/Sakit/Cuti boleh dicatat untuk tanggal mendatang, sehingga batas akhir tidak boleh berhenti di hari ini.
    // 'status' boleh kosong (semua) atau beberapa kode dipisah koma, mis. "IZIN,CUTI".
    const bool mayBeFuture = status.isEmpty() || status.contains(QLatin1String("IZIN")) || status.contains(QLatin1String("SAKIT"))
                             || status.contains(QLatin1String("CUTI"));
    if (mayBeFuture) {
        if (range == QLatin1String("thismonth")) dr.to = dr.from.addMonths(1).addDays(-1);
        else if (range != QLatin1String("lastmonth")) dr.to = QDate(9999, 12, 31);
    }
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT a.attendance_id, a.employee_id, e.employee_code, e.full_name, a.work_date, a.check_in, a.check_out, a.status, "
        "       a.late_minutes, a.early_leave_minutes, a.method, ISNULL(a.notes, N'') AS notes "
        "FROM dbo.Attendance a JOIN dbo.Employees e ON e.employee_id = a.employee_id "
        "WHERE a.work_date BETWEEN ? AND ? AND (? = '' OR CHARINDEX(',' + a.status + ',', ',' + ? + ',') > 0) AND (? = 0 OR a.employee_id = ?) "
        "  AND (? = N'' OR e.full_name LIKE ? OR e.employee_code LIKE ?) ORDER BY a.work_date DESC, e.full_name"),
        {dr.from, dr.to, Sql::text(status), Sql::text(status), emp, emp, search.trimmed(), lk, lk});
    if (!r.ok) *st = dbFail(r.message);
    return r.rows;
}

Result OpsService::saveAttendance(const QVariantMap& v) {
    if (Result g = need(QStringLiteral("attendance.manage")); !g.ok) return g;
    const int emp = v.value("employee_id").toInt();
    const QDate date = v.value("work_date").toDate();
    QString status = v.value("status").toString();
    static const QStringList valid = {"HADIR", "TERLAMBAT", "PULANG_CEPAT", "IZIN", "SAKIT", "CUTI", "ALPA"};
    if (emp <= 0 || !date.isValid() || !valid.contains(status)) return invalid(QStringLiteral("Karyawan, tanggal, dan status wajib valid."));

    const bool present = status == QLatin1String("HADIR") || status == QLatin1String("TERLAMBAT") || status == QLatin1String("PULANG_CEPAT");
    const bool leave = status == QLatin1String("IZIN") || status == QLatin1String("SAKIT") || status == QLatin1String("CUTI");
    // Izin/Sakit/Cuti boleh diajukan untuk tanggal mendatang; status kehadiran dan Alpa tidak.
    if (!leave && date > QDate::currentDate()) return invalid(QStringLiteral("Tanggal absensi tidak boleh di masa depan."));

    if (leave) {
        const QDate toIn = v.value("to_date").toDate();
        const QDate lastDay = (toIn.isValid() && toIn > date) ? toIn : date;
        if (date.daysTo(lastDay) > 30) return invalid(QStringLiteral("Rentang maksimal 31 hari per pencatatan."));
        QList<QDate> days;
        for (QDate d = date; d <= lastDay; d = d.addDays(1)) {
            if (lastDay > date && d.dayOfWeek() >= 6) continue;   // lewati Sabtu/Minggu pada rentang beberapa hari
            days.append(d);
        }
        if (days.isEmpty()) return invalid(QStringLiteral("Rentang tanggal hanya berisi akhir pekan."));

        const QVariant notes = Sql::orNull(v.value("notes").toString());
        QString msg;
        int added = 0, converted = 0;
        QStringList skipped;
        if (!Sql::begin()) return dbFail();
        for (const QDate& d : days) {
            const Sql::Rows ex = Sql::select(QStringLiteral("SELECT attendance_id, status FROM dbo.Attendance WHERE employee_id = ? AND work_date = ?"), {emp, d});
            if (!ex.ok) { Sql::rollback(); return dbFail(ex.message); }
            if (!ex.rows.isEmpty()) {
                const QString cur = ex.rows.first().value("status").toString();
                if (cur == QLatin1String("ALPA")) {   // Alpa yang ditandai sebelumnya boleh diubah menjadi Izin/Sakit/Cuti
                    if (!Sql::exec(QStringLiteral("UPDATE dbo.Attendance SET status = ?, check_in = NULL, check_out = NULL, late_minutes = 0, early_leave_minutes = 0, method = 'MANUAL', notes = ? WHERE attendance_id = ?"),
                                   {status, notes, ex.rows.first().value("attendance_id")}, &msg)) { Sql::rollback(); return dbFail(msg); }
                    ++converted;
                } else {
                    skipped << QStringLiteral("%1 (%2)").arg(d.toString(QStringLiteral("dd/MM/yyyy")), cur);
                }
                continue;
            }
            if (!Sql::exec(QStringLiteral(
                    "INSERT INTO dbo.Attendance (employee_id, work_date, check_in, check_out, status, late_minutes, early_leave_minutes, method, notes, created_by) "
                    "VALUES (?,?,?,?,?,?,?, 'MANUAL', ?, ?)"),
                    {emp, d, Sql::null(), Sql::null(), status, 0, 0, notes, SessionContext::instance().userId()}, &msg)) { Sql::rollback(); return dbFail(msg); }
            ++added;
        }
        if (added + converted == 0) {
            Sql::rollback();
            return invalid(QStringLiteral("Absensi karyawan ini sudah ada pada: %1.").arg(skipped.join(QStringLiteral(", "))));
        }
        if (!Sql::commit()) { Sql::rollback(); return dbFail(); }
        AuditService::log(QStringLiteral("CREATE"), QStringLiteral("Attendance"), QString::number(emp),
                          QStringLiteral("%1 %2 s.d. %3 (%4 hari)").arg(status, date.toString(Qt::ISODate), lastDay.toString(Qt::ISODate)).arg(added + converted));
        QString info = QStringLiteral("%1 disimpan untuk %2 hari.").arg(status).arg(added + converted);
        if (!skipped.isEmpty()) info += QStringLiteral(" Dilewati karena sudah ada data: %1.").arg(skipped.join(QStringLiteral(", ")));
        return Result::success(info);
    }

    QVariant in = Sql::null(), out = Sql::null();
    int late = 0, early = 0;
    if (present) {
        const QTime tin = v.value("check_in").toTime(), tout = v.value("check_out").toTime();
        if (tout <= tin) return invalid(QStringLiteral("Jam pulang harus setelah jam masuk."));
        in = QDateTime(date, tin);
        out = QDateTime(date, tout);
        const QTime start = QTime::fromString(setting(QStringLiteral("WORK_START_TIME"), QStringLiteral("08:00")), QStringLiteral("HH:mm"));
        const QTime end = QTime::fromString(setting(QStringLiteral("WORK_END_TIME"), QStringLiteral("17:00")), QStringLiteral("HH:mm"));
        const int tol = setting(QStringLiteral("LATE_TOLERANCE_MINUTES"), QStringLiteral("10")).toInt();
        late = qMax(0, minutesBetween(start, tin) - tol);
        early = qMax(0, minutesBetween(tout, end));
        status = late > 0 ? QStringLiteral("TERLAMBAT") : (early > 0 ? QStringLiteral("PULANG_CEPAT") : QStringLiteral("HADIR"));
    }
    QString msg;
    if (!Sql::exec(QStringLiteral(
            "INSERT INTO dbo.Attendance (employee_id, work_date, check_in, check_out, status, late_minutes, early_leave_minutes, method, notes, created_by) "
            "VALUES (?,?,?,?,?,?,?, 'MANUAL', ?, ?)"),
            {emp, date, in, out, status, late, early, Sql::orNull(v.value("notes").toString()), SessionContext::instance().userId()}, &msg))
        return dbFail(msg.contains(QStringLiteral("duplikat")) ? QStringLiteral("Absensi karyawan ini pada tanggal tersebut sudah ada.") : msg);
    AuditService::log(QStringLiteral("CREATE"), QStringLiteral("Attendance"), QString::number(emp), QStringLiteral("Absensi manual %1 (%2)").arg(date.toString(Qt::ISODate), status));
    return Result::success(QStringLiteral("Absensi disimpan (status: %1).").arg(status));
}

QString OpsService::myQrToken() {
    const int emp = myEmployeeId();
    if (emp == 0) return QString();
    const Sql::Rows r = Sql::select(QStringLiteral("SELECT CAST(qr_token AS NVARCHAR(40)) AS t FROM dbo.Employees WHERE employee_id = ?"), {emp});
    return r.rows.isEmpty() ? QString() : r.rows.first().value("t").toString();
}

QVariantMap OpsService::qrCard(int employeeId, Result* st) {
    *st = need(QStringLiteral("attendance.scan"));
    if (!st->ok) return {};
    if (!has(QStringLiteral("attendance.manage")) && employeeId != myEmployeeId()) {
        *st = Result::fail(QStringLiteral("FORBIDDEN"), QStringLiteral("Anda hanya dapat menampilkan kode QR milik Anda sendiri."));
        return {};
    }
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT e.employee_code, e.full_name, d.department_name, p.position_name, CAST(e.qr_token AS NVARCHAR(40)) AS token "
        "FROM dbo.Employees e JOIN dbo.Departments d ON d.department_id = e.department_id "
        "JOIN dbo.Positions p ON p.position_id = e.position_id "
        "WHERE e.employee_id = ? AND e.is_active = 1 AND e.employment_status <> 'RESIGN'"), {employeeId});
    if (!r.ok) { *st = dbFail(r.message); return {}; }
    if (r.rows.isEmpty()) { *st = invalid(QStringLiteral("Karyawan tidak ditemukan atau tidak aktif.")); return {}; }
    *st = Result::success();
    QVariantMap m = r.rows.first();
    m.insert(QStringLiteral("token"), m.value(QStringLiteral("token")).toString().toLower());   // GUID huruf kecil, sama dengan yang dikirim ke API
    return m;
}

QString OpsService::dailyQr(Result* st) {
    *st = need(QStringLiteral("attendance.manage"));
    if (!st->ok) return {};
    const QDate today = QDate::currentDate();
    QString msg;
    // Baris dibuat sekali per tanggal; bila dua klien berebut, kegagalan duplikat diabaikan lalu baris pemenang dibaca.
    Sql::exec(QStringLiteral("IF NOT EXISTS (SELECT 1 FROM dbo.DailyQr WHERE qr_date = ?) INSERT INTO dbo.DailyQr (qr_date) VALUES (?)"), {today, today}, &msg);
    const Sql::Rows r = Sql::select(QStringLiteral("SELECT CAST(token AS NVARCHAR(40)) AS t FROM dbo.DailyQr WHERE qr_date = ?"), {today});
    if (!r.ok) { *st = dbFail(r.message); return {}; }
    if (r.rows.isEmpty()) { *st = dbFail(msg.isEmpty() ? QStringLiteral("QR harian belum bisa dibuat. Jalankan migrations/006_Daily_QR.sql.") : msg); return {}; }
    *st = Result::success();
    return QStringLiteral("PPD:") + r.rows.first().value(QStringLiteral("t")).toString().toLower();
}

Result OpsService::scan(const QString& tokenIn, QString* message, const QString& dailyIn) {
    if (Result g = need(QStringLiteral("attendance.scan")); !g.ok) return g;
    const QUuid token = QUuid::fromString(tokenIn.trimmed());
    if (token.isNull()) return invalid(QStringLiteral("Kode QR tidak valid."));

    // QR harian = bukti hadir di kantor hari ini (token karyawan tetap identitasnya).
    QString dailyTok;
    if (!dailyIn.trimmed().isEmpty()) {
        QString d = dailyIn.trimmed();
        if (d.startsWith(QLatin1String("PPD:"), Qt::CaseInsensitive)) d = d.mid(4);
        const QUuid du = QUuid::fromString(d);
        if (du.isNull()) return invalid(QStringLiteral("QR harian tidak valid."));
        dailyTok = du.toString(QUuid::WithoutBraces);
        const Sql::Rows dr = Sql::select(QStringLiteral("SELECT 1 AS ok FROM dbo.DailyQr WHERE qr_date = ? AND token = ?"), {QDate::currentDate(), dailyTok});
        if (!dr.ok) return dbFail(dr.message);
        if (dr.rows.isEmpty()) return Result::fail(QStringLiteral("DAILY_INVALID"), QStringLiteral("QR harian tidak berlaku. Pindai QR yang ditampilkan perusahaan hari ini."));
    }

    const Sql::Rows e = Sql::select(QStringLiteral("SELECT employee_id, full_name FROM dbo.Employees WHERE qr_token = ? AND is_active = 1 AND employment_status <> 'RESIGN'"),
                                    {token.toString(QUuid::WithoutBraces)});
    if (e.rows.isEmpty()) return invalid(QStringLiteral("Kode QR tidak dikenal atau karyawan tidak aktif."));
    const int emp = e.rows.first().value("employee_id").toInt();
    const QString name = e.rows.first().value("full_name").toString();
    if (!has(QStringLiteral("attendance.manage")) && emp != myEmployeeId())
        return Result::fail(QStringLiteral("FORBIDDEN"), QStringLiteral("Anda hanya dapat absen dengan kode QR milik Anda sendiri."));

    // Karyawan biasa wajib memakai QR harian (tanpa itu, kode pribadinya yang tampil di layar sendiri cukup untuk "absen" dari mana saja).
    // Admin/HR (scanner kios) tetap boleh memindai kartu karyawan tanpa QR harian.
    if (dailyTok.isEmpty() && !has(QStringLiteral("attendance.manage")))
        return Result::fail(QStringLiteral("DAILY_REQUIRED"), QStringLiteral("Pindai QR harian perusahaan dulu untuk absen."));

    // Mode API: pencatatan masuk/pulang dilakukan server (aturan sama dengan scanner HP).
    if (ApiClient::enabled()) {
        QString dailyForApi = dailyTok;
        if (dailyForApi.isEmpty() && has(QStringLiteral("attendance.manage"))) {   // admin/HR mencatat atas nama karyawan: pakai QR harian hari ini
            Result dst;
            const QString payload = dailyQr(&dst);
            if (dst.ok) dailyForApi = payload;
        }
        return ApiClient::scan(token.toString(QUuid::WithoutBraces), message, dailyForApi);
    }

    const QDateTime now = QDateTime::currentDateTime();
    const QTime start = QTime::fromString(setting(QStringLiteral("WORK_START_TIME"), QStringLiteral("08:00")), QStringLiteral("HH:mm"));
    const QTime end = QTime::fromString(setting(QStringLiteral("WORK_END_TIME"), QStringLiteral("17:00")), QStringLiteral("HH:mm"));
    const int tol = setting(QStringLiteral("LATE_TOLERANCE_MINUTES"), QStringLiteral("10")).toInt();

    if (!Sql::begin()) return dbFail();
    const Sql::Rows ex = Sql::select(QStringLiteral("SELECT attendance_id, check_in, check_out, status FROM dbo.Attendance WITH (UPDLOCK, HOLDLOCK) WHERE employee_id = ? AND work_date = ?"),
                                     {emp, now.date()});
    QString msg;
    auto fail = [&](const QString& m) { Sql::rollback(); return Result::fail(QStringLiteral("SCAN"), m); };
    if (ex.rows.isEmpty()) {
        const int late = qMax(0, minutesBetween(start, now.time()) - tol);
        const QString status = late > 0 ? QStringLiteral("TERLAMBAT") : QStringLiteral("HADIR");
        if (!Sql::exec(QStringLiteral("INSERT INTO dbo.Attendance (employee_id, work_date, check_in, status, late_minutes, method) VALUES (?,?,?,?,?, 'QR')"),
                       {emp, now.date(), now, status, late}, &msg)) { Sql::rollback(); return dbFail(msg); }
        const Sql::Rows id = Sql::select(QStringLiteral("SELECT attendance_id FROM dbo.Attendance WHERE employee_id = ? AND work_date = ?"), {emp, now.date()});
        if (dailyTok.isEmpty())
            Sql::exec(QStringLiteral("INSERT INTO dbo.AttendanceLogs (attendance_id, employee_id, log_time, log_type, method, qr_token) VALUES (?,?,?, 'IN', 'QR', ?)"),
                      {id.rows.value(0).value("attendance_id"), emp, now, token.toString(QUuid::WithoutBraces)}, &msg);
        else
            Sql::exec(QStringLiteral("INSERT INTO dbo.AttendanceLogs (attendance_id, employee_id, log_time, log_type, method, source, qr_token) VALUES (?,?,?, 'IN', 'QR', 'DAILY_DESKTOP', ?)"),
                      {id.rows.value(0).value("attendance_id"), emp, now, token.toString(QUuid::WithoutBraces)}, &msg);
        if (!Sql::commit()) { Sql::rollback(); return dbFail(); }
        if (message) *message = QStringLiteral("%1 — masuk %2%3").arg(name, now.time().toString(QStringLiteral("HH:mm")), late > 0 ? QStringLiteral(" (terlambat %1 menit)").arg(late) : QString());
        return Result::success();
    }
    const QVariantMap row = ex.rows.first();
    const QString cur = row.value("status").toString();
    if (cur != QLatin1String("HADIR") && cur != QLatin1String("TERLAMBAT")) return fail(QStringLiteral("Status hari ini sudah tercatat: %1.").arg(cur));
    if (!row.value("check_out").isNull()) return fail(QStringLiteral("Absensi hari ini sudah lengkap (masuk dan pulang)."));
    const int early = qMax(0, minutesBetween(now.time(), end));
    const QString status = (cur == QLatin1String("HADIR") && early > 0) ? QStringLiteral("PULANG_CEPAT") : cur;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.Attendance SET check_out = ?, early_leave_minutes = ?, status = ? WHERE attendance_id = ?"),
                   {now, early, status, row.value("attendance_id")}, &msg)) { Sql::rollback(); return dbFail(msg); }
    if (dailyTok.isEmpty())
        Sql::exec(QStringLiteral("INSERT INTO dbo.AttendanceLogs (attendance_id, employee_id, log_time, log_type, method, qr_token) VALUES (?,?,?, 'OUT', 'QR', ?)"),
                  {row.value("attendance_id"), emp, now, token.toString(QUuid::WithoutBraces)}, &msg);
    else
        Sql::exec(QStringLiteral("INSERT INTO dbo.AttendanceLogs (attendance_id, employee_id, log_time, log_type, method, source, qr_token) VALUES (?,?,?, 'OUT', 'QR', 'DAILY_DESKTOP', ?)"),
                  {row.value("attendance_id"), emp, now, token.toString(QUuid::WithoutBraces)}, &msg);
    if (!Sql::commit()) { Sql::rollback(); return dbFail(); }
    if (message) *message = QStringLiteral("%1 — pulang %2%3").arg(name, now.time().toString(QStringLiteral("HH:mm")), early > 0 ? QStringLiteral(" (pulang cepat %1 menit)").arg(early) : QString());
    return Result::success();
}

QList<QVariantMap> OpsService::attendanceRecap(const QString& monthKey, const QString& search, Result* st) {
    *st = need(QStringLiteral("attendance.manage"));
    if (!st->ok) return {};
    const QDate from = QDate::fromString(monthKey + QStringLiteral("-01"), Qt::ISODate);
    if (!from.isValid()) { *st = invalid(QStringLiteral("Periode tidak valid.")); return {}; }
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT e.employee_code, e.full_name, "
        "  SUM(CASE WHEN a.status = 'HADIR' THEN 1 ELSE 0 END) AS hadir, SUM(CASE WHEN a.status = 'TERLAMBAT' THEN 1 ELSE 0 END) AS terlambat, "
        "  SUM(CASE WHEN a.status = 'PULANG_CEPAT' THEN 1 ELSE 0 END) AS pulang_cepat, SUM(CASE WHEN a.status = 'IZIN' THEN 1 ELSE 0 END) AS izin, "
        "  SUM(CASE WHEN a.status = 'SAKIT' THEN 1 ELSE 0 END) AS sakit, SUM(CASE WHEN a.status = 'CUTI' THEN 1 ELSE 0 END) AS cuti, "
        "  SUM(CASE WHEN a.status = 'ALPA' THEN 1 ELSE 0 END) AS alpa, ISNULL(SUM(a.late_minutes), 0) AS late_minutes "
        "FROM dbo.Employees e LEFT JOIN dbo.Attendance a ON a.employee_id = e.employee_id AND a.work_date BETWEEN ? AND ? "
        "WHERE e.is_active = 1 AND (? = N'' OR e.full_name LIKE ? OR e.employee_code LIKE ?) "
        "GROUP BY e.employee_id, e.employee_code, e.full_name ORDER BY e.full_name"),
        {from, from.addMonths(1).addDays(-1), search.trimmed(), lk, lk});
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

// ============================== LEMBUR =======================================================
QList<QVariantMap> OpsService::overtime(const QString& search, const QString& status, const QString& range, Result* st) {
    *st = Result::success();
    int emp = 0;
    if (!scopeEmployee(QStringLiteral("overtime.approve"), QStringLiteral("overtime.request"), &emp, st)) return {};
    const DateRange dr = rangeFor(range);
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT o.overtime_id, e.employee_code, e.full_name, o.overtime_date, o.start_time, o.end_time, o.hours, o.reason, "
        "       o.hourly_rate, o.amount, o.status, ISNULL(o.rejection_reason, N'') AS rejection_reason, o.payroll_id "
        "FROM dbo.Overtime o JOIN dbo.Employees e ON e.employee_id = o.employee_id "
        "WHERE o.overtime_date BETWEEN ? AND ? AND (? = '' OR o.status = ?) AND (? = 0 OR o.employee_id = ?) "
        "  AND (? = N'' OR e.full_name LIKE ? OR e.employee_code LIKE ?) ORDER BY o.overtime_date DESC, o.overtime_id DESC"),
        {dr.from, dr.to, Sql::text(status), Sql::text(status), emp, emp, search.trimmed(), lk, lk});
    if (!r.ok) *st = dbFail(r.message);
    return r.rows;
}

Result OpsService::submitOvertime(const QVariantMap& v) {
    if (!has(QStringLiteral("overtime.request")) && !has(QStringLiteral("overtime.approve"))) return need(QStringLiteral("overtime.request"));
    int emp = myEmployeeId();
    if (has(QStringLiteral("overtime.approve")) && v.value("employee_id").toInt() > 0) emp = v.value("employee_id").toInt();
    if (emp == 0) return Result::fail(QStringLiteral("NO_EMPLOYEE"), QStringLiteral("Akun Anda belum ditautkan ke data karyawan. Hubungi Admin."));
    const QDate date = v.value("overtime_date").toDate();
    const QTime a = v.value("start_time").toTime(), b = v.value("end_time").toTime();
    const QString reason = v.value("reason").toString().trimmed();
    if (!date.isValid() || date > QDate::currentDate()) return invalid(QStringLiteral("Tanggal lembur tidak boleh di masa depan."));
    if (a == b) return invalid(QStringLiteral("Jam selesai tidak boleh sama dengan jam mulai."));
    // Jam selesai lebih awal dari jam mulai = lembur melewati tengah malam (selesai keesokan harinya).
    int minutes = a.secsTo(b) / 60;
    if (minutes <= 0) minutes += 24 * 60;
    if (minutes > 12 * 60) return invalid(QStringLiteral("Durasi lembur maksimal 12 jam per pengajuan."));
    if (reason.size() < 5) return invalid(QStringLiteral("Alasan lembur minimal 5 karakter."));

    // Jenis hari menentukan tarif (PP 35/2021): hari istirahat mingguan (Minggu; plus Sabtu bila 5 hari kerja)
    // dan hari libur resmi (tabel PublicHolidays) dibayar dengan pengali lebih tinggi.
    const int workDays = setting(QStringLiteral("WORK_DAYS_PER_WEEK"), QStringLiteral("6")).toInt() == 5 ? 5 : 6;
    const int dow = date.dayOfWeek();   // 1 = Senin ... 7 = Minggu
    bool holiday = (dow == 7) || (workDays == 5 && dow == 6);
    if (!holiday) holiday = !Sql::select(QStringLiteral("SELECT 1 AS x FROM dbo.PublicHolidays WHERE holiday_date = ?"), {date}).rows.isEmpty();
    const QString dayType = holiday ? QStringLiteral("LIBUR") : QStringLiteral("HARI_KERJA");

    if (!holiday) {
        // Batas lembur hari kerja: 4 jam/hari dan 18 jam/minggu (PP 35/2021 Pasal 26), termasuk pengajuan yang masih menunggu.
        const QDate monday = date.addDays(1 - dow);
        const QDate sunday = monday.addDays(6);
        const Sql::Rows sums = Sql::select(QStringLiteral(
            "SELECT ISNULL(SUM(CASE WHEN overtime_date = ? THEN minutes_total END), 0) AS day_min, ISNULL(SUM(minutes_total), 0) AS week_min "
            "FROM dbo.Overtime WHERE employee_id = ? AND day_type = 'HARI_KERJA' AND status IN ('PENDING','APPROVED') AND overtime_date BETWEEN ? AND ?"),
            {date, emp, monday, sunday});
        if (!sums.ok) return dbFail(sums.message);
        const int dayMin = sums.rows.isEmpty() ? 0 : sums.rows.first().value(QStringLiteral("day_min")).toInt();
        const int weekMin = sums.rows.isEmpty() ? 0 : sums.rows.first().value(QStringLiteral("week_min")).toInt();
        if (dayMin + minutes > 4 * 60)
            return invalid(QStringLiteral("Lembur pada hari kerja maksimal 4 jam per hari (PP 35/2021). Total tanggal ini akan menjadi %1 jam.").arg((dayMin + minutes) / 60.0, 0, 'f', 1));
        if (weekMin + minutes > 18 * 60)
            return invalid(QStringLiteral("Lembur pada hari kerja maksimal 18 jam per minggu (PP 35/2021). Total minggu ini akan menjadi %1 jam.").arg((weekMin + minutes) / 60.0, 0, 'f', 1));
    }

    QString msg;
    if (!Sql::exec(QStringLiteral("INSERT INTO dbo.Overtime (employee_id, overtime_date, start_time, end_time, reason, day_type) VALUES (?,?,?,?,?,?)"),
                   {emp, date, a, b, reason, dayType}, &msg)) return dbFail(msg);
    notifyAdmins(QStringLiteral("LEMBUR_BARU"), QStringLiteral("Pengajuan lembur baru"), QStringLiteral("Pengajuan lembur tanggal %1 menunggu persetujuan.").arg(date.toString(Qt::ISODate)), QStringLiteral("OVERTIME"), 0);
    AuditService::log(QStringLiteral("CREATE"), QStringLiteral("Overtime"), QString::number(emp), QStringLiteral("Pengajuan lembur %1").arg(date.toString(Qt::ISODate)));
    return Result::success(QStringLiteral("Pengajuan lembur terkirim dan menunggu persetujuan."));
}

namespace {
// Pemisahan tugas: pemohon tidak boleh menyetujui/menolak pengajuannya sendiri.
Result notOwnRequest(const QString& table, const QString& idColumn, qint64 id) {
    const int me = myEmployeeId();
    if (me <= 0) return Result::success();
    const Sql::Rows r = Sql::select(QStringLiteral("SELECT employee_id FROM dbo.%1 WHERE %2 = ?").arg(table, idColumn), {id});
    if (!r.rows.isEmpty() && r.rows.first().value(QStringLiteral("employee_id")).toInt() == me) {
        AuditService::log(QStringLiteral("AKSES_DITOLAK"), table, QString::number(id), QStringLiteral("Percobaan menyetujui pengajuan sendiri"));
        return Result::fail(QStringLiteral("SELF_APPROVAL"),
                            QStringLiteral("Anda tidak dapat menyetujui atau menolak pengajuan milik sendiri. Minta Admin lain untuk memprosesnya."));
    }
    return Result::success();
}
} // namespace

Result OpsService::reviewOvertime(qint64 id, bool approve, const QString& reason) {
    if (Result g = need(QStringLiteral("overtime.approve")); !g.ok) return g;
    if (Result o = notOwnRequest(QStringLiteral("Overtime"), QStringLiteral("overtime_id"), id); !o.ok) return o;
    QString msg;
    if (!Sql::exec(QStringLiteral("EXEC dbo.usp_ReviewOvertime ?, ?, ?, ?"),
                   {id, approve ? 1 : 0, SessionContext::instance().userId(), Sql::orNull(reason)}, &msg)) return dbFail(msg);
    return Result::success(approve ? QStringLiteral("Lembur disetujui dan nominal dihitung.") : QStringLiteral("Lembur ditolak."));
}

// ============================== TUNJANGAN ====================================================
QList<QVariantMap> OpsService::allowanceTypes(const QString& search, Result* st) {
    *st = need(QStringLiteral("allowance.manage"));
    if (!st->ok) return {};
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT allowance_type_id, type_name, ISNULL(description, N'') AS description, default_amount, is_active "
        "FROM dbo.AllowanceTypes WHERE (? = N'' OR type_name LIKE ?) ORDER BY type_name"), {search.trimmed(), lk});
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

Result OpsService::saveAllowanceType(const QVariantMap& v, int id) {
    if (Result g = need(QStringLiteral("allowance.manage")); !g.ok) return g;
    const QString name = v.value("type_name").toString().trimmed();
    if (name.isEmpty()) return invalid(QStringLiteral("Nama tunjangan wajib diisi."));
    if (v.value("default_amount").toDouble() < 0) return invalid(QStringLiteral("Nominal tidak boleh negatif."));
    QString msg;
    const bool ok = id == 0
        ? Sql::exec(QStringLiteral("INSERT INTO dbo.AllowanceTypes (type_name, description, default_amount) VALUES (?,?,?)"),
                    {name, Sql::orNull(v.value("description").toString()), v.value("default_amount").toDouble()}, &msg)
        : Sql::exec(QStringLiteral("UPDATE dbo.AllowanceTypes SET type_name=?, description=?, default_amount=?, is_active=? WHERE allowance_type_id=?"),
                    {name, Sql::orNull(v.value("description").toString()), v.value("default_amount").toDouble(), v.value("is_active", true).toBool() ? 1 : 0, id}, &msg);
    if (!ok) return dbFail(msg);
    AuditService::log(id == 0 ? QStringLiteral("CREATE") : QStringLiteral("UPDATE"), QStringLiteral("AllowanceTypes"), name, QString());
    return Result::success(QStringLiteral("Jenis tunjangan disimpan."));
}

Options OpsService::allowanceTypeOptions() {
    Options o;
    for (const auto& r : Sql::select(QStringLiteral("SELECT allowance_type_id, type_name FROM dbo.AllowanceTypes WHERE is_active = 1 ORDER BY type_name")).rows)
        o.append({r.value("type_name").toString(), r.value("allowance_type_id")});
    return o;
}

QList<QVariantMap> OpsService::allowances(const QString& search, bool activeOnly, Result* st) {
    *st = need(QStringLiteral("allowance.manage"));
    if (!st->ok) return {};
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT a.allowance_id, e.employee_code, e.full_name, t.type_name, a.amount, a.effective_from, a.effective_to, ISNULL(a.notes, N'') AS notes "
        "FROM dbo.Allowances a JOIN dbo.Employees e ON e.employee_id = a.employee_id JOIN dbo.AllowanceTypes t ON t.allowance_type_id = a.allowance_type_id "
        "WHERE (? = 0 OR (a.effective_to IS NULL OR a.effective_to >= CAST(SYSDATETIME() AS DATE))) "
        "  AND (? = N'' OR e.full_name LIKE ? OR e.employee_code LIKE ? OR t.type_name LIKE ?) "
        "ORDER BY e.full_name, a.effective_from DESC"),
        {activeOnly ? 1 : 0, search.trimmed(), lk, lk, lk});
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

Result OpsService::addAllowance(const QVariantMap& v) {
    if (Result g = need(QStringLiteral("allowance.manage")); !g.ok) return g;
    if (v.value("employee_id").toInt() <= 0 || v.value("allowance_type_id").toInt() <= 0) return invalid(QStringLiteral("Karyawan dan jenis tunjangan wajib dipilih."));
    if (v.value("amount").toDouble() <= 0) return invalid(QStringLiteral("Nominal harus lebih dari 0."));
    QString msg;
    if (!Sql::exec(QStringLiteral("INSERT INTO dbo.Allowances (employee_id, allowance_type_id, amount, effective_from, notes, created_by) VALUES (?,?,?,?,?,?)"),
                   {v.value("employee_id").toInt(), v.value("allowance_type_id").toInt(), v.value("amount").toDouble(), v.value("effective_from").toDate(),
                    Sql::orNull(v.value("notes").toString()), SessionContext::instance().userId()}, &msg)) return dbFail(msg);
    AuditService::log(QStringLiteral("CREATE"), QStringLiteral("Allowances"), v.value("employee_id").toString(), QStringLiteral("Tunjangan ditambahkan"));
    return Result::success(QStringLiteral("Tunjangan ditambahkan."));
}

// Mengubah nominal dengan menjaga riwayat: baris lama ditutup kemarin, baris baru berlaku hari ini.
Result OpsService::changeAllowanceAmount(qint64 id, double amount) {
    if (Result g = need(QStringLiteral("allowance.manage")); !g.ok) return g;
    if (amount <= 0) return invalid(QStringLiteral("Nominal harus lebih dari 0."));
    if (!Sql::begin()) return dbFail();
    QString msg;
    const Sql::Rows cur = Sql::select(QStringLiteral("SELECT employee_id, allowance_type_id, effective_from, notes FROM dbo.Allowances WITH (UPDLOCK) WHERE allowance_id = ? AND effective_to IS NULL"), {id});
    if (cur.rows.isEmpty()) { Sql::rollback(); return Result::fail(QStringLiteral("STATE"), QStringLiteral("Hanya tunjangan yang sedang berlaku yang dapat diubah nominalnya.")); }
    const QVariantMap c = cur.rows.first();
    const QDate today = QDate::currentDate();
    bool ok;
    if (c.value("effective_from").toDate() >= today) {
        ok = Sql::exec(QStringLiteral("UPDATE dbo.Allowances SET amount = ? WHERE allowance_id = ?"), {amount, id}, &msg);
    } else {
        ok = Sql::exec(QStringLiteral("UPDATE dbo.Allowances SET effective_to = ? WHERE allowance_id = ?"), {today.addDays(-1), id}, &msg)
          && Sql::exec(QStringLiteral("INSERT INTO dbo.Allowances (employee_id, allowance_type_id, amount, effective_from, notes, created_by) VALUES (?,?,?,?,?,?)"),
                       {c.value("employee_id"), c.value("allowance_type_id"), amount, today, c.value("notes"), SessionContext::instance().userId()}, &msg);
    }
    if (!ok || !Sql::commit()) { Sql::rollback(); return dbFail(msg); }
    AuditService::log(QStringLiteral("UPDATE"), QStringLiteral("Allowances"), QString::number(id), QStringLiteral("Nominal tunjangan diubah menjadi %1").arg(amount));
    return Result::success(QStringLiteral("Nominal diperbarui. Riwayat nominal lama tetap tersimpan."));
}

// ============================== KASBON =======================================================
QList<QVariantMap> OpsService::cashAdvances(const QString& search, const QString& status, Result* st) {
    *st = Result::success();
    int emp = 0;
    if (!scopeEmployee(QStringLiteral("cashadvance.approve"), QStringLiteral("cashadvance.request"), &emp, st)) return {};
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT c.cash_advance_id, e.employee_code, e.full_name, c.request_date, c.amount, c.installment_count, c.installment_amount, "
        "       c.remaining_balance, CASE WHEN c.status = 'BERJALAN' THEN CEILING(c.remaining_balance / c.installment_amount) ELSE 0 END AS installments_left, "
        "       ISNULL(c.reason, N'') AS reason, c.status, ISNULL(c.rejection_reason, N'') AS rejection_reason "
        "FROM dbo.CashAdvances c JOIN dbo.Employees e ON e.employee_id = c.employee_id "
        "WHERE (? = '' OR c.status = ?) AND (? = 0 OR c.employee_id = ?) AND (? = N'' OR e.full_name LIKE ? OR e.employee_code LIKE ?) "
        "ORDER BY c.request_date DESC, c.cash_advance_id DESC"),
        {Sql::text(status), Sql::text(status), emp, emp, search.trimmed(), lk, lk});
    if (!r.ok) *st = dbFail(r.message);
    return r.rows;
}

Result OpsService::submitCashAdvance(const QVariantMap& v) {
    if (!has(QStringLiteral("cashadvance.request")) && !has(QStringLiteral("cashadvance.approve"))) return need(QStringLiteral("cashadvance.request"));
    int emp = myEmployeeId();
    if (has(QStringLiteral("cashadvance.approve")) && v.value("employee_id").toInt() > 0) emp = v.value("employee_id").toInt();
    if (emp == 0) return Result::fail(QStringLiteral("NO_EMPLOYEE"), QStringLiteral("Akun Anda belum ditautkan ke data karyawan. Hubungi Admin."));
    const double amount = v.value("amount").toDouble();
    const int n = v.value("installment_count").toInt();
    if (amount <= 0) return invalid(QStringLiteral("Nominal kasbon harus lebih dari 0."));
    if (n < 1 || n > 36) return invalid(QStringLiteral("Jumlah cicilan 1-36 kali."));
    const Sql::Rows open = Sql::select(QStringLiteral("SELECT COUNT(*) AS n FROM dbo.CashAdvances WHERE employee_id = ? AND status IN ('PENDING','BERJALAN')"), {emp});
    if (!open.rows.isEmpty() && open.rows.first().value("n").toInt() > 0)
        return Result::fail(QStringLiteral("OPEN"), QStringLiteral("Masih ada kasbon yang menunggu persetujuan atau belum lunas."));
    const double inst = std::ceil(amount / n);
    QString msg;
    if (!Sql::exec(QStringLiteral("INSERT INTO dbo.CashAdvances (employee_id, amount, installment_count, installment_amount, reason) VALUES (?,?,?,?,?)"),
                   {emp, amount, n, inst, Sql::orNull(v.value("reason").toString())}, &msg)) return dbFail(msg);
    notifyAdmins(QStringLiteral("KASBON_BARU"), QStringLiteral("Pengajuan kasbon baru"), QStringLiteral("Pengajuan kasbon menunggu persetujuan."), QStringLiteral("CASHADVANCE"), 0);
    AuditService::log(QStringLiteral("CREATE"), QStringLiteral("CashAdvances"), QString::number(emp), QStringLiteral("Pengajuan kasbon %1").arg(amount));
    return Result::success(QStringLiteral("Pengajuan kasbon terkirim. Cicilan: %1 x per bulan.").arg(n));
}

Result OpsService::reviewCashAdvance(qint64 id, bool approve, const QString& reason) {
    if (Result g = need(QStringLiteral("cashadvance.approve")); !g.ok) return g;
    if (Result o = notOwnRequest(QStringLiteral("CashAdvances"), QStringLiteral("cash_advance_id"), id); !o.ok) return o;
    QString msg; int n = 0;
    const bool ok = approve
        ? Sql::exec(QStringLiteral("UPDATE dbo.CashAdvances SET status='BERJALAN', remaining_balance = amount, approved_by=?, approved_at=SYSUTCDATETIME() WHERE cash_advance_id=? AND status='PENDING'"),
                    {SessionContext::instance().userId(), id}, &msg, &n)
        : Sql::exec(QStringLiteral("UPDATE dbo.CashAdvances SET status='REJECTED', approved_by=?, approved_at=SYSUTCDATETIME(), rejection_reason=? WHERE cash_advance_id=? AND status='PENDING'"),
                    {SessionContext::instance().userId(), Sql::orNull(reason), id}, &msg, &n);
    if (!ok) return dbFail(msg);
    if (n != 1) return Result::fail(QStringLiteral("STATE"), QStringLiteral("Pengajuan tidak ditemukan atau sudah diproses."));
    AuditService::log(approve ? QStringLiteral("APPROVE") : QStringLiteral("REJECT"), QStringLiteral("CashAdvances"), QString::number(id), QString());
    return Result::success(approve ? QStringLiteral("Kasbon disetujui. Cicilan akan dipotong otomatis saat penggajian.") : QStringLiteral("Kasbon ditolak."));
}

Result OpsService::payCashAdvance(qint64 id, double amount) {
    if (Result g = need(QStringLiteral("cashadvance.approve")); !g.ok) return g;
    if (amount <= 0) return invalid(QStringLiteral("Nominal pembayaran harus lebih dari 0."));
    if (!Sql::begin()) return dbFail();
    QString msg; int n = 0;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.CashAdvances SET remaining_balance = remaining_balance - ?, "
                                  "status = CASE WHEN remaining_balance - ? <= 0 THEN 'LUNAS' ELSE status END "
                                  "WHERE cash_advance_id = ? AND status = 'BERJALAN' AND remaining_balance >= ?"), {amount, amount, id, amount}, &msg, &n)
        || n != 1) {
        Sql::rollback();
        return n == 0 ? Result::fail(QStringLiteral("STATE"), QStringLiteral("Kasbon tidak aktif atau nominal melebihi sisa utang.")) : dbFail(msg);
    }
    if (!Sql::exec(QStringLiteral("INSERT INTO dbo.CashAdvancePayments (cash_advance_id, amount, payment_method, created_by) VALUES (?,?, 'TUNAI', ?)"),
                   {id, amount, SessionContext::instance().userId()}, &msg) || !Sql::commit()) { Sql::rollback(); return dbFail(msg); }
    AuditService::log(QStringLiteral("UPDATE"), QStringLiteral("CashAdvances"), QString::number(id), QStringLiteral("Pembayaran kasbon tunai %1").arg(amount));
    return Result::success(QStringLiteral("Pembayaran kasbon dicatat."));
}

} // namespace pp
