using System.Security.Cryptography;
using System.Text;
using System.Threading.RateLimiting;
using Microsoft.AspNetCore.HttpOverrides;
using Microsoft.EntityFrameworkCore;
using PayrollPro.Api.Data;
using PayrollPro.Api.Services;

var builder = WebApplication.CreateBuilder(args);

// Body request kecil saja (scan/identify cuma beberapa ratus byte): tolak muatan besar sebelum diproses.
builder.WebHost.ConfigureKestrel(o => o.Limits.MaxRequestBodySize = 16 * 1024);

builder.Services.AddDbContext<PayrollDb>(o =>
    o.UseSqlServer(builder.Configuration.GetConnectionString("PayrollPro")));
builder.Services.AddScoped<AttendanceService>();

// Pembatasan laju per IP (melindungi dari tebak-tebakan kunci/token).
var perMinute = builder.Configuration.GetValue("Scanner:RequestsPerMinutePerIp", 60);
builder.Services.AddRateLimiter(o =>
{
    o.RejectionStatusCode = StatusCodes.Status429TooManyRequests;
    o.AddPolicy("scan", ctx => RateLimitPartition.GetFixedWindowLimiter(
        ctx.Connection.RemoteIpAddress?.ToString() ?? "unknown",
        _ => new FixedWindowRateLimiterOptions { PermitLimit = perMinute, Window = TimeSpan.FromMinutes(1), QueueLimit = 0 }));
});

var app = builder.Build();

// Pemeriksaan kunci saat start: gagal cepat bila kunci scanner (di HP karyawan) sama dengan kunci admin (daftar semua token + QR harian).
{
    var scannerKey = app.Configuration["Scanner:Key"] ?? "";
    var adminKey = app.Configuration["Scanner:AdminKey"] ?? "";
    if (scannerKey.Length > 0 && scannerKey == adminKey)
        throw new InvalidOperationException("Scanner:Key dan Scanner:AdminKey tidak boleh sama. Kunci scanner ada di HP karyawan; kunci admin membuka QR harian dan semua token karyawan.");
    if (scannerKey.Length == 0 || adminKey.Length == 0)
        app.Logger.LogWarning("Scanner:Key atau Scanner:AdminKey belum diisi: endpoint terkait akan menolak semua permintaan.");
    if ((scannerKey.Length > 0 && scannerKey.Length < 20) || (adminKey.Length > 0 && adminKey.Length < 20))
        app.Logger.LogWarning("Kunci kurang dari 20 karakter. Server terbuka ke internet lewat Funnel: pakai kunci acak minimal 32 karakter.");
}

// Jangan bocorkan detail kesalahan (nama tabel, stack trace) ke klien; detail tetap tercatat di log server.
app.UseExceptionHandler(errApp => errApp.Run(async ctx =>
{
    ctx.Response.StatusCode = 500;
    ctx.Response.ContentType = "application/json";
    await ctx.Response.WriteAsync("{\"ok\":false,\"message\":\"Terjadi kesalahan di server.\"}");
}));

// Di belakang Tailscale Funnel, RemoteIpAddress selalu 127.0.0.1. Tanpa ini semua pengguna berbagi SATU batas laju
// (satu orang bisa memblokir semua), dan IP di log absensi salah. Hanya proxy loopback yang dipercaya (bawaan).
app.UseForwardedHeaders(new ForwardedHeadersOptions { ForwardedHeaders = ForwardedHeaders.XForwardedFor });

app.UseHttpsRedirection();
app.UseRateLimiter();

// Kamera hanya boleh dipakai halaman sendiri; cegah sniffing tipe konten.
app.Use(async (ctx, next) =>
{
    ctx.Response.Headers["Permissions-Policy"] = "camera=(self)";
    ctx.Response.Headers["X-Content-Type-Options"] = "nosniff";
    ctx.Response.Headers["Referrer-Policy"] = "no-referrer";
    ctx.Response.Headers["X-Frame-Options"] = "DENY";   // cegah halaman ditanam di situs lain (clickjacking)
    ctx.Response.Headers["Content-Security-Policy"] =
        "default-src 'self'; script-src 'self' 'unsafe-inline' https://cdn.jsdelivr.net; style-src 'self' 'unsafe-inline'; " +
        "img-src 'self' data: blob:; media-src 'self' blob:; connect-src 'self'; object-src 'none'; base-uri 'none'; form-action 'self'; frame-ancestors 'none'";
    if (ctx.Request.Path.StartsWithSegments("/api")) ctx.Response.Headers.CacheControl = "no-store";
    await next();
});

app.UseDefaultFiles();   // /scan/ -> /scan/index.html
app.UseStaticFiles();

bool KeyOk(HttpRequest req, string configKey = "Scanner:Key")
{
    var expected = app.Configuration[configKey];
    if (string.IsNullOrEmpty(expected)) return false;
    var given = req.Headers["X-Scanner-Key"].ToString();
    var a = SHA256.HashData(Encoding.UTF8.GetBytes(given));
    var b = SHA256.HashData(Encoding.UTF8.GetBytes(expected));
    return CryptographicOperations.FixedTimeEquals(a, b);
}

IResult Unauthorized401() => Results.Json(new { ok = false, message = "Kunci scanner salah atau belum diatur di server." }, statusCode: 401);

app.MapGet("/api/health", async (PayrollDb db, CancellationToken ct) =>
{
    var dbOk = await db.Database.CanConnectAsync(ct);
    return Results.Json(new { ok = dbOk, database = dbOk ? "terhubung" : "gagal", time = DateTime.Now },
        statusCode: dbOk ? 200 : 503);
});

app.MapPost("/api/attendance/scan", async (ScanRequest body, HttpContext ctx, AttendanceService svc, CancellationToken ct) =>
{
    if (!KeyOk(ctx.Request)) return Unauthorized401();
    var r = await svc.ScanAsync(body.Token, body.DailyToken, body.Device, body.Source, ctx.Connection.RemoteIpAddress?.ToString(), ct);
    return Results.Json(new
    {
        ok = r.Ok, code = r.Code, message = r.Message, name = r.Name, type = r.Type, time = r.Time,
        employeeCode = r.EmployeeCode, status = r.AttendanceStatus, checkIn = r.CheckIn, checkOut = r.CheckOut
    }, statusCode: r.Status);
}).RequireRateLimiting("scan");

app.MapGet("/api/attendance/today", async (HttpContext ctx, AttendanceService svc, CancellationToken ct) =>
{
    // Boleh memakai kunci scanner (desktop/HP) atau kunci admin (halaman /qr/).
    if (!KeyOk(ctx.Request) && !KeyOk(ctx.Request, "Scanner:AdminKey")) return Unauthorized401();
    return Results.Json(new { items = await svc.RecentAsync(20, ct) });
}).RequireRateLimiting("scan");

// Daftar karyawan + token untuk halaman /qr/. Memakai kunci TERPISAH (Scanner:AdminKey): kunci scanner di HP
// tidak boleh bisa mengambil token semua karyawan.
app.MapGet("/api/employees/active", async (string? q, HttpContext ctx, AttendanceService svc, CancellationToken ct) =>
{
    if (!KeyOk(ctx.Request, "Scanner:AdminKey")) return Results.Json(new { ok = false, message = "Kunci admin salah atau belum diatur di server." }, statusCode: 401);
    ctx.Response.Headers.CacheControl = "no-store";
    return Results.Json(new { items = await svc.ActiveEmployeesAsync(q, 500, ct) });
}).RequireRateLimiting("scan");

// QR harian perusahaan untuk layar kantor (/qr/). Kunci ADMIN: QR ini = bukti hadir, tidak boleh bisa diambil dari HP karyawan.
app.MapGet("/api/attendance/daily-qr", async (HttpContext ctx, AttendanceService svc, CancellationToken ct) =>
{
    if (!KeyOk(ctx.Request, "Scanner:AdminKey")) return Results.Json(new { ok = false, message = "Kunci admin salah atau belum diatur di server." }, statusCode: 401);
    ctx.Response.Headers.CacheControl = "no-store";
    return Results.Json(await svc.GetDailyQrAsync(ct));
}).RequireRateLimiting("scan");

// Nama + status absen hari ini dari token pribadi karyawan (kunci scanner), supaya HP bisa menampilkan siapa yang akan absen.
app.MapPost("/api/attendance/identify", async (IdentifyRequest body, HttpContext ctx, AttendanceService svc, CancellationToken ct) =>
{
    if (!KeyOk(ctx.Request)) return Unauthorized401();
    var r = await svc.IdentifyAsync(body.Token, ct);
    return Results.Json(new { ok = r.Ok, code = r.Code, message = r.Message, name = r.Name, employeeCode = r.EmployeeCode, status = r.AttendanceStatus, checkIn = r.CheckIn, checkOut = r.CheckOut }, statusCode: r.Status);
}).RequireRateLimiting("scan");

app.Run();

record ScanRequest(string? Token, string? DailyToken, string? Device, string? Source);
record IdentifyRequest(string? Token);
