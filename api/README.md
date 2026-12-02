# PayrollPro.Api — API absensi QR (ASP.NET Core 8 + EF Core + SQL Server)

Menghubungkan scanner HP (`/scan/`) dan aplikasi desktop Qt ke database **PayrollPro** yang sudah ada.
Tidak ada migrasi EF. Untuk membedakan asal scan, jalankan `database/migrations/005_QR_AttendanceLog_Source.sql` satu kali pada database yang sudah ada. Aturan masuk/pulang sama dengan `OpsService::scan` di desktop.

## Endpoint
| Method | Path | Keterangan |
|---|---|---|
| GET | `/scan/` | Halaman scanner kamera HP (HTML/CSS/JS) |
| GET | `/api/health` | Cek server + koneksi database |
| POST | `/api/attendance/scan` | Body `{ "token": "<GUID>", "device": "...", "source": "QR_WEB atau QR_DESKTOP" }`, header `X-Scanner-Key` |
| GET | `/api/attendance/today` | 20 pindaian QR terbaru hari ini (id, employeeId, code, name, type, time, device, source). Header `X-Scanner-Key` **atau** `X-Scanner-Key: <AdminKey>` |
| GET | `/api/employees/active?q=` | **(baru v0.7.1)** Karyawan aktif + `token` QR, untuk halaman `/qr/`. Header `X-Scanner-Key` berisi **`Scanner:AdminKey`** (kunci terpisah) |
| GET | `/api/attendance/daily-qr` | **(baru v0.8.0)** QR harian perusahaan: `{ date, payload: "PPD:<guid>", requireDaily }`. Dibuat otomatis saat pertama diminta hari itu. Header `X-Scanner-Key` berisi **`Scanner:AdminKey`** |
| POST | `/api/attendance/identify` | **(baru v0.8.0)** Body `{ "token": "<GUID karyawan>" }` -> nama, kode, status absen hari ini (untuk kartu "siapa yang absen" di HP). Header `X-Scanner-Key` |
| GET | `/qr/` | **(baru)** Halaman tampilan QR: pilih karyawan → QR + nama/kode tampil → konfirmasi otomatis saat dipindai |

`POST /api/attendance/scan` menerima field opsional `dailyToken` (isi QR harian, dengan atau tanpa awalan `PPD:`). Bila ada, harus sama dengan QR hari ini, kalau tidak 403 `DAILY_INVALID`. Set `Scanner:RequireDailyQr=true` agar scan tanpa QR harian ditolak (403 `DAILY_REQUIRED`); bawaan `false` supaya alur lama (scanner kios) tetap jalan. Log memakai `source` = `DAILY_WEB` / `DAILY_DESKTOP`.

Balasan `POST /api/attendance/scan` kini juga memuat `employeeCode`, `status`, `checkIn`, `checkOut` (field lama `ok, code, message, name, type, time` tidak berubah).

Kode balasan scan: 200 sukses, 400 kode tidak valid, 401 kunci salah, 404 karyawan tidak dikenal/tidak aktif,
409 sudah lengkap / status hari ini bukan hadir / terlalu cepat setelah masuk, 429 terlalu banyak permintaan.

## Persiapan (sekali)
1. Pasang **.NET 8 SDK**. Database PayrollPro harus sudah terpasang (lihat README utama).
2. Akun yang menjalankan API butuh akses ke database. Untuk Windows Authentication, jalankan di SSMS
   (ganti nama akun): `database/maintenance/007_Grant_Windows_Login.sql`. Untuk SQL login, ubah
   `ConnectionStrings:PayrollPro` lewat variabel lingkungan `ConnectionStrings__PayrollPro` (jangan taruh password di file).
   Hak minimal siap pakai: `database/maintenance/010_Grant_API_Least_Privilege.sql`. Checklist lengkap: `SECURITY_CHECKLIST.md`. Akun ini hanya perlu SELECT pada `Employees`, `Departments`, `Positions` dan `CompanySettings`, serta SELECT/INSERT/UPDATE pada `Attendance`
   dan SELECT/INSERT pada `AttendanceLogs`, serta **SELECT/INSERT pada `DailyQr`** (v0.8.0). Jalankan `database/migrations/006_Daily_QR.sql` satu kali.
3. **Kunci scanner** (wajib, kalau kosong semua scan ditolak):
   ```bat
   setx Scanner__Key "isi-kunci-panjang-acak"
   setx PAYROLLPRO_SCANNER_KEY "isi-kunci-yang-sama"
   ```
   (yang kedua dipakai aplikasi desktop). Buka ulang terminal/Qt Creator setelah `setx`.
3b. **Kunci admin untuk halaman `/qr/`** (token semua karyawan ada di balik kunci ini; beda dari kunci scanner HP):
   ```bat
   setx Scanner__AdminKey "kunci-admin-panjang-acak-lain"
   ```
   Akun database API juga perlu `SELECT` pada `Departments` dan `Positions` (untuk menampilkan departemen/jabatan di kartu QR).
4. **Sertifikat HTTPS** (kamera HP hanya jalan di HTTPS yang dipercaya). Contoh dengan [mkcert](https://github.com/FiloSottile/mkcert):
   ```bat
   mkcert -install
   mkcert -pkcs12 -p12-file api\PayrollPro.Api\certs\payrollpro.pfx localhost 127.0.0.1 192.168.1.10
   setx Kestrel__Endpoints__Https__Certificate__Password "changeit"
   ```
   Ganti `192.168.1.10` dengan IP/nama host PC server. Agar HP percaya sertifikat, salin `rootCA.pem`
   (`mkcert -CAROOT`) ke HP lalu pasang sebagai sertifikat CA tepercaya. Di produksi pakai sertifikat dari CA publik/internal perusahaan.
5. Buka port **5443** di Windows Firewall (jaringan privat) agar HP bisa mengakses.
6. (Opsional, tanpa internet) unduh `jsQR.js` dari https://github.com/cozmo/jsQR dan simpan di `wwwroot/scan/jsQR.js`.
   Chrome Android memakai `BarcodeDetector` bawaan; jsQR hanya cadangan untuk browser lain (mis. iOS Safari).

## Menjalankan
```bat
cd api\PayrollPro.Api
dotnet run
```
Lalu buka `https://<IP-server>:5443/scan/` di HP, isi kunci scanner, ketuk **Mulai Kamera**.

## Desktop
Di `config/payrollpro.ini` bagian `[api]`: `enabled=true`, `base_url=https://<IP-server>:5443`.
Halaman Absensi > QR lalu mencatat lewat API dan menampilkan pindaian terbaru dari HP.
Sertifikat dev self-signed: `ignore_ssl_errors=true` (jangan dipakai di produksi).
