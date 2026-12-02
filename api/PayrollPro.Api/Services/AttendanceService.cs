using System.Data;
using System.Globalization;
using Microsoft.EntityFrameworkCore;
using PayrollPro.Api.Data;

namespace PayrollPro.Api.Services;

// Name/Type/Time sudah ada sejak versi lama; Employee*, AttendanceStatus, CheckIn, CheckOut hanya tambahan (klien lama mengabaikannya).
public record ScanResult(bool Ok, int Status, string Code, string Message, string? Name = null, string? Type = null, string? Time = null,
                         string? EmployeeCode = null, string? AttendanceStatus = null, string? CheckIn = null, string? CheckOut = null);

// Aturan identik dengan OpsService::scan di aplikasi desktop:
// pindaian pertama hari ini = masuk (HADIR/TERLAMBAT), pindaian berikutnya = pulang (PULANG_CEPAT bila lebih awal).
public class AttendanceService(PayrollDb db, IConfiguration cfg, ILogger<AttendanceService> log)
{
    public const string DailyPrefix = "PPD:";   // isi QR harian = PPD:<guid> (40 byte, muat di encoder QR versi 3)

    public async Task<ScanResult> ScanAsync(string? tokenRaw, string? dailyRaw, string? device, string? sourceRaw, string? ip, CancellationToken ct)
    {
        if (!Guid.TryParse(tokenRaw?.Trim(), out var token) || token == Guid.Empty)
            return new(false, 400, "INVALID", "Kode QR tidak valid.");

        // QR harian = bukti hadir di kantor hari ini; token karyawan = identitas. Bila Scanner:RequireDailyQr=true, wajib ada.
        var hasDaily = !string.IsNullOrWhiteSpace(dailyRaw);
        if (hasDaily || cfg.GetValue("Scanner:RequireDailyQr", false))
        {
            if (!hasDaily)
                return new(false, 403, "DAILY_REQUIRED", "Scan QR harian di kantor dulu, lalu absen.");
            if (!await IsTodaysDailyQrAsync(dailyRaw!, ct))
                return new(false, 403, "DAILY_INVALID", "QR harian tidak berlaku. Pindai QR yang ditampilkan perusahaan hari ini.");
        }

        var emp = await db.Employees.AsNoTracking()
            .Where(e => e.QrToken == token && e.IsActive && e.EmploymentStatus != "RESIGN")
            .Select(e => new { e.EmployeeId, e.EmployeeCode, e.FullName })
            .FirstOrDefaultAsync(ct);
        if (emp is null)
            return new(false, 404, "UNKNOWN", "Kode QR tidak dikenal atau karyawan tidak aktif.");

        var (start, end, tolerance) = await LoadWorkHoursAsync(ct);
        var minGap = cfg.GetValue("Scanner:MinSecondsBetweenScans", 60);

        var now = DateTime.Now;                                          // sama dengan desktop (waktu lokal server)
        now = new DateTime(now.Ticks - now.Ticks % TimeSpan.TicksPerSecond);   // kolom DATETIME2(0)
        var today = DateOnly.FromDateTime(now);
        var devInfo = Trunc(device, 200);
        // Source hanya metadata asal client; autentikasi tetap memakai X-Scanner-Key.
        var source = sourceRaw is "QR_DESKTOP" or "QR_WEB" ? sourceRaw : "QR_UNKNOWN";
        if (hasDaily) source = source == "QR_DESKTOP" ? "DAILY_DESKTOP" : "DAILY_WEB";

        await using var tx = await db.Database.BeginTransactionAsync(IsolationLevel.ReadCommitted, ct);

        // Kunci baris hari ini agar dua pindaian bersamaan tidak membuat data ganda.
        var existing = (await db.Attendance
            .FromSqlInterpolated($"SELECT * FROM dbo.Attendance WITH (UPDLOCK, HOLDLOCK) WHERE employee_id = {emp.EmployeeId} AND work_date = {today}")
            .ToListAsync(ct)).FirstOrDefault();

        if (existing is null)
        {
            var late = Math.Max(0, MinutesBetween(start, TimeOnly.FromDateTime(now)) - tolerance);
            var att = new Attendance
            {
                EmployeeId = emp.EmployeeId, WorkDate = today, CheckIn = now,
                Status = late > 0 ? "TERLAMBAT" : "HADIR", LateMinutes = late, Method = "QR"
            };
            db.Attendance.Add(att);
            await db.SaveChangesAsync(ct);
            db.AttendanceLogs.Add(new AttendanceLog
            {
                AttendanceId = att.AttendanceId, EmployeeId = emp.EmployeeId, LogTime = now, LogType = "IN",
                Method = "QR", Source = source, QrToken = token, DeviceInfo = devInfo, IpAddress = Trunc(ip, 45)
            });
            await db.SaveChangesAsync(ct);
            await tx.CommitAsync(ct);
            log.LogInformation("Scan MASUK employee={Id} device={Device}", emp.EmployeeId, devInfo);
            return new(true, 200, "IN",
                $"{emp.FullName} — masuk {now:HH:mm}" + (late > 0 ? $" (terlambat {late} menit)" : ""),
                emp.FullName, "MASUK", Hms(now), emp.EmployeeCode, att.Status, Hms(now), null);
        }

        if (existing.Status is not ("HADIR" or "TERLAMBAT" or "PULANG_CEPAT"))
            return new(false, 409, "STATUS", $"{emp.FullName}: status hari ini sudah tercatat {existing.Status}.", emp.FullName, EmployeeCode: emp.EmployeeCode);
        if (existing.CheckOut is not null)
            return new(false, 409, "COMPLETE", $"{emp.FullName}: absensi hari ini sudah lengkap (masuk dan pulang).",
                emp.FullName, EmployeeCode: emp.EmployeeCode, AttendanceStatus: existing.Status,
                CheckIn: existing.CheckIn is { } c1 ? Hms(c1) : null, CheckOut: Hms(existing.CheckOut.Value));
        if (existing.CheckIn is { } ci && (now - ci).TotalSeconds < minGap)
            return new(false, 409, "TOO_SOON", $"{emp.FullName} baru saja masuk. Tunggu sebentar sebelum scan pulang.",
                emp.FullName, EmployeeCode: emp.EmployeeCode);

        var early = Math.Max(0, MinutesBetween(TimeOnly.FromDateTime(now), end));
        existing.CheckOut = now;
        existing.EarlyLeaveMinutes = early;
        if (existing.Status == "HADIR" && early > 0) existing.Status = "PULANG_CEPAT";
        db.AttendanceLogs.Add(new AttendanceLog
        {
            AttendanceId = existing.AttendanceId, EmployeeId = emp.EmployeeId, LogTime = now, LogType = "OUT",
            Method = "QR", Source = source, QrToken = token, DeviceInfo = devInfo, IpAddress = Trunc(ip, 45)
        });
        await db.SaveChangesAsync(ct);
        await tx.CommitAsync(ct);
        log.LogInformation("Scan PULANG employee={Id} device={Device}", emp.EmployeeId, devInfo);
        return new(true, 200, "OUT",
            $"{emp.FullName} — pulang {now:HH:mm}" + (early > 0 ? $" (pulang cepat {early} menit)" : ""),
            emp.FullName, "PULANG", Hms(now), emp.EmployeeCode, existing.Status,
            existing.CheckIn is { } cin ? Hms(cin) : null, Hms(now));
    }

    private static Guid? ParseDaily(string? raw)
    {
        var t = raw?.Trim();
        if (t is null) return null;
        if (t.StartsWith(DailyPrefix, StringComparison.OrdinalIgnoreCase)) t = t[DailyPrefix.Length..];
        return Guid.TryParse(t, out var g) && g != Guid.Empty ? g : null;
    }

    private async Task<bool> IsTodaysDailyQrAsync(string raw, CancellationToken ct)
    {
        if (ParseDaily(raw) is not { } g) return false;
        var today = DateOnly.FromDateTime(DateTime.Now);
        return await db.DailyQrs.AsNoTracking().AnyAsync(d => d.QrDate == today && d.Token == g, ct);
    }

    // QR harian perusahaan: dibuat otomatis saat pertama diminta hari itu. Isi QR = "PPD:<guid>".
    public async Task<object> GetDailyQrAsync(CancellationToken ct)
    {
        var today = DateOnly.FromDateTime(DateTime.Now);
        var row = await db.DailyQrs.AsNoTracking().FirstOrDefaultAsync(d => d.QrDate == today, ct);
        if (row is null)
        {
            try
            {
                db.DailyQrs.Add(new DailyQr { QrDate = today, Token = Guid.NewGuid() });
                await db.SaveChangesAsync(ct);
            }
            catch (DbUpdateException)   // dua permintaan bersamaan: yang kalah cukup membaca baris pemenang
            {
                db.ChangeTracker.Clear();
            }
            row = await db.DailyQrs.AsNoTracking().FirstAsync(d => d.QrDate == today, ct);
        }
        return new { date = today.ToString("yyyy-MM-dd"), payload = DailyPrefix + row.Token.ToString("D"), requireDaily = cfg.GetValue("Scanner:RequireDailyQr", false) };
    }

    // Identitas karyawan dari token pribadinya (untuk menampilkan nama sebelum scan) + status absen hari ini.
    public async Task<ScanResult> IdentifyAsync(string? tokenRaw, CancellationToken ct)
    {
        if (!Guid.TryParse(tokenRaw?.Trim(), out var token) || token == Guid.Empty)
            return new(false, 400, "INVALID", "Kode QR karyawan tidak valid.");
        var emp = await db.Employees.AsNoTracking()
            .Where(e => e.QrToken == token && e.IsActive && e.EmploymentStatus != "RESIGN")
            .Select(e => new { e.EmployeeId, e.EmployeeCode, e.FullName }).FirstOrDefaultAsync(ct);
        if (emp is null) return new(false, 404, "UNKNOWN", "Kode QR tidak dikenal atau karyawan tidak aktif.");
        var today = DateOnly.FromDateTime(DateTime.Now);
        var att = await db.Attendance.AsNoTracking().FirstOrDefaultAsync(a => a.EmployeeId == emp.EmployeeId && a.WorkDate == today, ct);
        return new(true, 200, "OK", emp.FullName, emp.FullName, null, null, emp.EmployeeCode, att?.Status,
                   att?.CheckIn is { } ci ? Hms(ci) : null, att?.CheckOut is { } co ? Hms(co) : null);
    }

    private static string Hms(DateTime d) => d.ToString("HH:mm:ss", CultureInfo.InvariantCulture);

    public async Task<List<object>> RecentAsync(int take, CancellationToken ct)
    {
        var today = DateTime.Today;
        var rows = await (from l in db.AttendanceLogs.AsNoTracking()
                          join e in db.Employees.AsNoTracking() on l.EmployeeId equals e.EmployeeId
                          where l.LogTime >= today && l.Method == "QR"
                          orderby l.LogTime descending
                          select new { l.LogId, l.EmployeeId, e.EmployeeCode, l.LogTime, l.LogType, e.FullName, l.DeviceInfo, l.Source })
                         .Take(take).ToListAsync(ct);
        return rows.Select(r => (object)new
        {
            id = r.LogId,
            employeeId = r.EmployeeId,
            code = r.EmployeeCode,
            time = r.LogTime.ToString("HH:mm:ss", CultureInfo.InvariantCulture),
            type = r.LogType == "IN" ? "MASUK" : "PULANG",
            name = r.FullName,
            device = r.DeviceInfo ?? "-",
            source = r.Source
        }).ToList();
    }

    // Daftar karyawan aktif + token QR (untuk halaman /qr/). Token = kredensial absensi, jadi endpoint-nya dijaga kunci admin.
    public async Task<List<object>> ActiveEmployeesAsync(string? q, int take, CancellationToken ct)
    {
        q = string.IsNullOrWhiteSpace(q) ? null : q.Trim();
        var query = from e in db.Employees.AsNoTracking()
                    join d in db.Departments.AsNoTracking() on e.DepartmentId equals d.DepartmentId
                    join p in db.Positions.AsNoTracking() on e.PositionId equals p.PositionId
                    where e.IsActive && e.EmploymentStatus != "RESIGN"
                    select new { e.EmployeeId, e.EmployeeCode, e.FullName, d.DepartmentName, p.PositionName, e.QrToken };
        if (q is not null) query = query.Where(x => x.FullName.Contains(q) || x.EmployeeCode.Contains(q));
        var rows = await query.OrderBy(x => x.FullName).Take(take).ToListAsync(ct);
        return rows.Select(r => (object)new
        {
            id = r.EmployeeId, code = r.EmployeeCode, name = r.FullName,
            department = r.DepartmentName, position = r.PositionName,
            token = r.QrToken.ToString("D")
        }).ToList();
    }

    private async Task<(TimeOnly start, TimeOnly end, int tol)> LoadWorkHoursAsync(CancellationToken ct)
    {
        var keys = new[] { "WORK_START_TIME", "WORK_END_TIME", "LATE_TOLERANCE_MINUTES" };
        var map = await db.CompanySettings.AsNoTracking().Where(s => keys.Contains(s.SettingKey))
            .ToDictionaryAsync(s => s.SettingKey, s => s.SettingValue, ct);
        TimeOnly Parse(string k, string def) =>
            TimeOnly.TryParseExact(map.GetValueOrDefault(k) ?? def, "HH:mm", CultureInfo.InvariantCulture, DateTimeStyles.None, out var t)
                ? t : TimeOnly.ParseExact(def, "HH:mm", CultureInfo.InvariantCulture);
        var tol = int.TryParse(map.GetValueOrDefault("LATE_TOLERANCE_MINUTES"), out var n) ? n : 10;
        return (Parse("WORK_START_TIME", "08:00"), Parse("WORK_END_TIME", "17:00"), tol);
    }

    private static int MinutesBetween(TimeOnly from, TimeOnly to) => (int)(to.ToTimeSpan() - from.ToTimeSpan()).TotalMinutes;
    private static string? Trunc(string? s, int max) => string.IsNullOrWhiteSpace(s) ? null : (s.Length <= max ? s : s[..max]);
}
