# Checklist keamanan sebelum presentasi (PayrollPro v0.8.0)

API ini terbuka ke internet lewat Tailscale Funnel. Siapa pun yang tahu alamatnya bisa membuka halaman `/scan/` dan `/qr/`; yang menjaga data hanya **kunci** dan **hak database**.

## 1. Kunci (wajib)
Buat dua kunci acak berbeda (PowerShell):
```powershell
-join ((48..57)+(65..90)+(97..122) | Get-Random -Count 40 | % {[char]$_})
```
```bat
setx Scanner__Key "KUNCI_SCANNER_40_KARAKTER"
setx PAYROLLPRO_SCANNER_KEY "KUNCI_SCANNER_YANG_SAMA"
setx Scanner__AdminKey "KUNCI_ADMIN_BEDA_40_KARAKTER"
```
- Kunci scanner dibagikan ke karyawan (tersimpan di HP). Kunci admin **hanya** untuk HR/admin, jangan dibagikan.
- API menolak start bila kedua kunci sama.
- Jangan tampilkan kunci di slide/layar saat presentasi. Jangan commit ke Git atau kirim di chat.

## 2. QR harian wajib
`appsettings.json` -> `Scanner:RequireDailyQr` = `true` (bawaan v0.8.0). Scan tanpa QR harian hari ini ditolak.

## 3. Database
- Jalankan `migrations/006_Daily_QR.sql`.
- Jalankan `maintenance/010_Grant_API_Least_Privilege.sql` untuk akun API (ganti nama akun), tes API jalan, lalu cabut `db_owner` dari akun itu.
- Backup dulu sebelum demo (`maintenance/002_Backup_Restore.sql`).

## 4. Funnel
- Funnel hanya perlu mengarah ke `http://127.0.0.1:5080`. Jangan buka port 1433 (SQL Server) ke luar.
- Matikan Funnel setelah demo: `tailscale funnel reset`.

## 5. Tes cepat (5 menit)
1. API start tanpa error. Di log tidak ada peringatan kunci.
2. `/qr/` tanpa kunci admin: QR tidak muncul. Dengan kunci admin: QR harian muncul.
3. HP: aktivasi akun, scan QR harian -> MASUK tercatat. Scan lagi setelah 60 detik -> PULANG.
4. Scan QR pribadi polos (tanpa QR harian) -> ditolak "Scan QR harian di kantor dulu".
5. Kunci scanner salah -> ditolak 401.

## Batas yang masih ada
- Foto QR harian bisa dikirim ke teman yang sudah aktivasi, lalu dipakai di hari yang sama dari luar kantor. Perbaikan lanjutan: QR berganti tiap beberapa menit, atau batasi jam/lokasi scan.
- Token pribadi karyawan berfungsi seperti password dan terlihat oleh HR/admin.
