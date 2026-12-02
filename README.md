# PayrollPro (Qt 6.10 MinGW / C++17 / SQL Server + ASP.NET Core API) — v0.7.0

## Prasyarat
- Qt 6.10 kit **MinGW 64-bit** (satu-satunya kit yang didukung) dengan modul Qt SQL (plugin QODBC ikut terpasang secara default)
- CMake 3.21+ (bawaan Qt Creator)
- Microsoft ODBC Driver 18 for SQL Server (atau 17: ganti `driver=` di config)
- SQL Server 2016+ (Express cukup)

## Instalasi database cepat (disarankan)
Di SSMS (Windows Authentication, server `localhost\SQLEXPRESS`): buka dan jalankan **sekali**
`database/install/000_Install_Lengkap.sql` (menggabungkan skema 001 + migrasi 003 + akses akun Windows).
Mulai ulang dari kosong: jalankan `database/install/000_Reset_Database.sql` (menghapus semua data), lalu skrip install.

## Langkah (cara manual, berurutan)
1. Jalankan di SSMS, berurutan (gunakan SSMS, bukan `sqlcmd`, karena butuh `QUOTED_IDENTIFIER ON`):
   a. `database/schema/001_PayrollPro_Full.sql`
   b. `database/migrations/003_Compliance_v0_6.sql` (PPh 21, BPJS, lembur bertingkat, THR, status PTKP). Aplikasi menolak
      berjalan bila migrasi ini belum dijalankan. Jalankan di awal tahun pajak (lihat catatan di kepala skripnya).
   c. (opsional) `database/migrations/004_Hardening_Optional.sql`: login SQL khusus aplikasi, audit log hanya-tambah.
2. Konfigurasi: `config/payrollpro.ini` dibuat otomatis dari `payrollpro.ini.example` saat pertama dijalankan.
   - SQL Server Express memakai named instance: `server=localhost\\SQLEXPRESS` (dua backslash karena format INI).
     Bila `server=localhost` gagal, aplikasi mencoba `localhost\SQLEXPRESS` otomatis (kemudahan pengembangan;
     di produksi tulis server secara eksplisit).
   - SQL Authentication: `trusted_connection=false`, `user=...`, password lewat variabel lingkungan
     `PAYROLLPRO_DB_PASSWORD` (`setx PAYROLLPRO_DB_PASSWORD "..."`, lalu buka ulang Qt Creator).
   - Lokasi lain: variabel lingkungan `PAYROLLPRO_CONFIG` menunjuk ke file `.ini`.
3. Buka `CMakeLists.txt` di Qt Creator, pilih kit Desktop Qt 6.x, Build & Run.
4. Pengaturan awal: pada jalankan pertama (akun Admin bawaan belum punya password), aplikasi meminta Anda
   membuat **username, nama lengkap, dan password Admin** sendiri. Dialog ini hanya muncul sekali.
5. Lupa password / akun terkunci: Admin lain membuka Akun Pengguna > Daftar Akun > **Reset PW**. Aplikasi membuat
   password sementara (tampil sekali); pengguna wajib menggantinya saat login berikutnya.
   Bila satu-satunya Admin yang lupa password, kembalikan akun ke mode pengaturan awal lewat SSMS:
   ```sql
   UPDATE dbo.Users SET password_hash = N'SETUP_REQUIRED', must_change_password = 1, failed_login_count = 0, locked_until = NULL
   WHERE user_id = (SELECT TOP 1 u.user_id FROM dbo.Users u JOIN dbo.Roles r ON r.role_id = u.role_id
                    WHERE r.role_code = 'ADMIN' ORDER BY u.user_id);
   ```
6. Backup: Pengaturan > Database > Backup Sekarang (otomatis diverifikasi), atau `database/maintenance/002_Backup_Restore.sql`.
7. Unit test hashing: target `tst_passwordhasher` (tidak butuh database).

## Isi Paket A
Sistem desain Dark Premium (QSS), sidebar collapsible + submenu + tooltip, topbar (breadcrumb, pencarian menu,
jam/tanggal, notifikasi, pengaturan, profil), login/registrasi tanpa OTP, dashboard berbasis data database,
halaman Akun Pengguna (persetujuan, daftar, role, aktivasi), Tentang Aplikasi.
Menu modul lain tampil sesuai hak akses tetapi halamannya baru hadir di Paket B.
Font Inter opsional: lihat resources/fonts/README.txt.

## Modul (v0.4.0)
Karyawan (data, jabatan, departemen, status), Absensi (data, QR, riwayat, rekap, izin, sakit, terlambat, pulang cepat),
Lembur, Tunjangan, Kasbon, Penggajian (hitung, komponen, slip PDF, riwayat, ekspor CSV/PDF), Akun Pengguna,
Audit Log, Pengaturan (profil, aplikasi, database + backup, pengumuman), Staff Service, Tentang.

## Perhitungan penggajian (v0.6.0)
Sumber aturan: PMK 168/2023 (PPh 21 TER), PP 35/2021 (lembur), Permenaker 6/2016 (THR), ketentuan BPJS Kesehatan/Ketenagakerjaan.
Parameter tersimpan di tabel/pengaturan (`Pph21TerRates`, `Pph21Ptkp`, `Pph21Brackets`, Pengaturan > Aplikasi) agar bisa
diperbarui bila aturan berubah (mis. rencana kenaikan PTKP). Hasil adalah alat bantu: verifikasi dengan konsultan pajak.
- PPh 21: Jan-Nov = penghasilan bruto x TER (kategori A/B/C dari status PTKP karyawan). Masa pajak terakhir (Desember atau
  bulan berhenti bekerja) = PPh setahun (Pasal 17) dikurangi yang sudah dipotong; lebih potong dikembalikan.
  Bruto = gaji + tunjangan + THR + lembur - potongan alpa + premi JKK/JKM perusahaan (pengaturan `PPH21_INCLUDE_JKK_JKM`).
  Tanpa NPWP dan tanpa NIK: tarif +20%.
- BPJS (porsi karyawan): Kesehatan 1% (batas upah 12 juta), JHT 2%, JP 1% (batas 10.547.400). Dasar = gaji pokok + tunjangan.
  Porsi perusahaan dicatat di `Payroll.employer_bpjs`. Karyawan berstatus MAGANG dikecualikan.
- Lembur: upah sejam = upah sebulan / 173. Hari kerja 1,5x jam pertama lalu 2x; hari libur 2x/3x/4x sesuai 5 atau 6 hari kerja.
  Jenis hari dideteksi otomatis (Minggu; Sabtu bila 5 hari kerja; tanggal di tabel `PublicHolidays` yang diisi Admin lewat SQL).
  Batas hari kerja 4 jam/hari dan 18 jam/minggu. Lembur boleh melewati tengah malam.
- THR: tombol "Siapkan THR" di Penggajian. >= 12 bulan = 1 bulan upah; 1-11 bulan = masa kerja/12 x 1 bulan upah.
  Masa kerja dihitung sampai akhir periode yang dipilih. Pekerja harian lepas tidak memakai rata-rata upah (belum didukung).

## Batasan yang diketahui
- **Hak akses ditegakkan di aplikasi, bukan di database.** Siapa pun yang punya akses langsung ke SQL Server
  (SSMS) dapat membaca/mengubah semua data. 004_Hardening_Optional.sql membatasi login aplikasi, tetapi tidak
  menggantikan API server/izin per pengguna.
- Pemisahan tugas: pemohon tidak bisa menyetujui lembur/kasbon miliknya sendiri (butuh Admin lain).
- PPh 21: tidak menangani fasilitas PPh 21 DTP (mis. PMK 105/2025 untuk sektor padat karya), penghasilan dari pemberi kerja
  sebelumnya (bukti potong A1), zakat/sumbangan wajib sebagai pengurang, natura, tunjangan pajak, atau pegawai tidak tetap
  (TER harian). PTKP dihitung penuh setahun untuk karyawan yang mulai bekerja di tengah tahun.
  Penggajian Januari-November yang dibuat sebelum migrasi 003 tidak punya data pajak: Desember di tahun itu tidak akurat.
- BPJS: semua karyawan non-magang dianggap peserta; JKK memakai satu tarif (default kelas risiko terendah 0,24%).
- Lembur: hari libur resmi di tengah pekan perlu diisi di tabel PublicHolidays; "hari kerja terpendek" tidak dibedakan.
- QR absensi statis per karyawan (tidak berputar); membaca kode dari scanner mode keyboard / tempel.
- Pengumuman: polling tiap 10 detik, bukan push realtime.
- Restore tidak dijalankan dari aplikasi (menimpa data); gunakan skrip 002.
- Data pribadi (NIK, NPWP, rekening) disimpan tanpa enkripsi kolom.
- Akun `admin` dapat dikunci oleh percobaan login salah dari siapa pun (tidak ada pembatasan per sumber).
- Registrasi terbuka tanpa pembatasan laju; Admin menyetujui/menolak secara manual.
- Cakupan pengujian otomatis masih minim (hanya hashing). `tools/pph21_reference.py` menguji tabel TER terhadap contoh resmi DJP.

## Status
Lihat catatan di balasan: kode BELUM dikompilasi/diuji oleh penulis.

## Changelog 0.6.1 (Tahap 1: persiapan build MinGW)
- CMake: flag compiler MinGW/GCC (-Wall -Wextra, UTF-8), versi disinkronkan 0.6.1.
- Pemeriksaan plugin QODBC saat start dengan pesan panduan deploy.
- Pesan error koneksi database dalam Bahasa Indonesia (driver, login, database, server, sertifikat).
- deploy.bat: paket rilis memakai windeployqt (qsqlodbc.dll dan DLL runtime MinGW ikut tersalin).
- Tahap berikut: tampilan (tema ungu gelap, login kaca), dashboard, perapihan modul.

## Changelog (perbaikan Izin/Sakit dan Muat Ulang)
- Form: pesan error tampil di dalam dialog (tidak lagi dibuka-ulang); kolom bersyarat (jam hanya untuk Hadir/Terlambat/Pulang Cepat).
- Izin/Sakit/Cuti: boleh tanggal mendatang, rentang beberapa hari (Sabtu/Minggu dilewati), Alpa dapat diubah menjadi Izin/Sakit/Cuti.
- Muat ulang: tombol di topbar + F5/Ctrl+R memuat ulang halaman aktif dan notifikasi; halaman tabel mempertahankan nomor halaman;
  label "Diperbarui HH:mm:ss"; halaman yang dibuka kembali dimuat ulang bila datanya >3 detik; pembaruan otomatis senyap tiap 60 detik.
- Database: perbaikan collation dan agregat PPh 21 pada usp_GeneratePayroll (migrasi 004).

## Changelog (toggle tema gelap/terang)
- Tombol matahari/bulan di topbar mengganti tema; pilihan disimpan per komputer (QSettings, kunci `ui/theme`).
- Palet warna kini dapat diganti saat berjalan (`Theme::setMode`); QSS memakai placeholder untuk semua warna yang bergantung tema.
- Halaman login selalu gelap; tema pilihan berlaku setelah masuk dan kembali gelap saat keluar.
- Saat tema diganti, jendela utama dibangun ulang (sesi tetap, halaman terakhir dan ukuran jendela dipertahankan);
  filter/pencarian yang belum disimpan pada halaman tabel kembali ke bawaan.

## Changelog 0.7.0 (QR Absensi via HP)
- CMake: Qt 6.10 + MinGW saja (cabang MSVC dihapus).
- Baru: `api/PayrollPro.Api` (ASP.NET Core 8, EF Core database-first, HTTPS) + halaman scanner kamera HP di `/scan/`. Lihat `api/README.md`.
- Desktop: bagian `[api]` di payrollpro.ini; bila `enabled=true`, absensi QR dikirim ke API (`ApiClient`) dan halaman QR menampilkan pindaian terbaru dari HP (polling 5 detik).
- Kode belum dikompilasi/diuji (lingkungan penulis tanpa Qt dan .NET): build pertama bisa menampilkan error kecil.

## Changelog 0.8.0 (QR harian perusahaan)
- Baru: tabel `dbo.DailyQr` (`database/migrations/006_Daily_QR.sql`, jalankan sekali). Satu token acak per tanggal; isi QR = `PPD:<guid>` (40 byte, muat di encoder QR yang ada).
- Alur: karyawan **mengaktifkan akun sekali** di HP (`/scan/` -> "Aktifkan Akun Saya" -> pindai QR pribadinya), lalu tiap hari cukup memindai **QR harian** yang tampil di layar kantor. Nama, kode, dan status hari ini tampil di HP sebelum scan; hasil (MASUK/PULANG + jam) tampil setelahnya. Data langsung masuk `Attendance` + `AttendanceLogs` (Metode `QR`, source `DAILY_WEB`/`DAILY_DESKTOP`).
- Tampilan QR harian: halaman `/qr/` (kunci admin) dan halaman Absensi QR Code di desktop (admin/HR). Berganti otomatis saat tanggal berubah.
- Desktop: tempel/pindai `PPD:...` dengan karyawan terpilih di halaman Absensi QR Code.
- `Scanner:RequireDailyQr` (bawaan `false`): bila `true`, scan tanpa QR harian ditolak. Alur lama (QR pribadi tanpa QR harian) tetap berjalan selama opsi ini `false`.
- Verifikasi database: `database/maintenance/009_Verifikasi_QR_Harian.sql`.
- Belum dikompilasi/diuji (lingkungan penulis tanpa Qt dan .NET). Sintaks JS halaman sudah dicek dan kapasitas encoder QR untuk payload harian sudah diuji.
- Desktop: karyawan biasa (tanpa `attendance.manage`) wajib memindai QR harian; admin/HR tetap bisa mencatat lewat kartu karyawan (mode kios).
- HP: bila sudah ada karyawan aktif, QR pribadi polos tidak dicatat (gunakan QR harian, atau "Ganti Karyawan" untuk mode kios).
- Keamanan: `Scanner:RequireDailyQr` kini `true` bawaan; API menolak start bila kunci scanner = kunci admin; IP klien dibaca dari X-Forwarded-For (batas laju per pengguna di belakang Funnel); header CSP/X-Frame-Options; batas body 16 KB; pesan error generik. Lihat `SECURITY_CHECKLIST.md` dan `database/maintenance/010_Grant_API_Least_Privilege.sql`.
