/* =====================================================================
   PayrollPro - Hardening database (OPSIONAL, v0.5)
   Membuat login SQL khusus aplikasi dengan izin terbatas, sehingga aplikasi tidak perlu berjalan sebagai
   sysadmin / akun Windows pemilik. Efek nyata:
   - Audit log hanya dapat DITAMBAH oleh aplikasi (tidak bisa diubah/dihapus lewat login aplikasi).
   - Tabel tarif pajak (TER, PTKP, lapis Pasal 17) hanya-baca bagi aplikasi.
   - Aplikasi tidak bisa mengubah skema (CREATE/ALTER/DROP).
   BATAS: ini TIDAK menjadikan pemeriksaan hak akses (Admin/Staf) berlaku di database. Siapa pun yang memegang
   password login ini atau akun sysadmin tetap bisa membaca/mengubah data gaji lewat SSMS. Simpan password
   dengan aman dan batasi siapa yang punya akses ke server.

   Prasyarat: SQL Server mode autentikasi "SQL Server and Windows" (Server Properties > Security), lalu restart service.
   Jalankan sebagai sysadmin. Isi @pw di bawah (min. 12 karakter) sebelum menjalankan.
   ===================================================================== */
USE master;
GO
DECLARE @pw NVARCHAR(128) = N'';          -- <-- isi password kuat di antara tanda kutip, lalu jalankan
IF LEN(@pw) < 12
    THROW 50020, 'Isi variabel @pw dengan password minimal 12 karakter, lalu jalankan skrip ini lagi.', 1;

IF SUSER_ID(N'payrollpro_app') IS NULL
BEGIN
    DECLARE @sql NVARCHAR(MAX) = N'CREATE LOGIN payrollpro_app WITH PASSWORD = N''' + REPLACE(@pw, N'''', N'''''') + N''', CHECK_POLICY = ON, DEFAULT_DATABASE = PayrollPro;';
    EXEC (@sql);
END
GO

USE PayrollPro;
GO
IF USER_ID(N'payrollpro_app') IS NULL
    CREATE USER payrollpro_app FOR LOGIN payrollpro_app;
GO
IF DATABASE_PRINCIPAL_ID(N'pp_app') IS NULL
    CREATE ROLE pp_app;
GO
ALTER ROLE pp_app ADD MEMBER payrollpro_app;
GO
GRANT SELECT, INSERT, UPDATE, DELETE, EXECUTE ON SCHEMA::dbo TO pp_app;
GO
-- Audit log: hanya tambah & baca
DENY UPDATE, DELETE ON dbo.AuditLogs TO pp_app;
-- Parameter pajak & versi skema: hanya baca bagi aplikasi (ubah lewat skrip migrasi oleh DBA)
DENY INSERT, UPDATE, DELETE ON dbo.Pph21TerRates TO pp_app;
DENY INSERT, UPDATE, DELETE ON dbo.Pph21Ptkp TO pp_app;
DENY INSERT, UPDATE, DELETE ON dbo.Pph21Brackets TO pp_app;
DENY INSERT, UPDATE, DELETE ON dbo.SchemaMigrations TO pp_app;
GO

/* Cara memakai di aplikasi (config\payrollpro.ini):
     trusted_connection=false
     user=payrollpro_app
   dan atur password lewat variabel lingkungan (jangan ditulis di file):
     setx PAYROLLPRO_DB_PASSWORD "password-yang-tadi"
   Tutup lalu buka ulang Qt Creator agar variabel terbaca. */
