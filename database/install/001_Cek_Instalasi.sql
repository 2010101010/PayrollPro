-- Cek cepat setelah instalasi (jalankan di SSMS)
SELECT @@SERVERNAME AS server, SUSER_SNAME() AS akun_windows;
USE PayrollPro;
SELECT COUNT(*) AS jumlah_tabel FROM sys.tables WHERE schema_id = SCHEMA_ID(N'dbo');   -- harapan: 29 (24 skema dasar + 5 migrasi kepatuhan)
SELECT version, description FROM dbo.SchemaMigrations ORDER BY migration_id;
SELECT role_code FROM dbo.Roles;                                                     -- ADMIN, STAF
SELECT username, account_status, must_change_password FROM dbo.Users;               -- admin awal: SETUP
