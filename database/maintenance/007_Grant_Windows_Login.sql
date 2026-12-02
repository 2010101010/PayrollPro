/* =====================================================================
   PayrollPro - Beri akses akun Windows ke database (Windows Authentication)
   Jalankan di SSMS, tersambung ke instance YANG SAMA dengan yang dipakai aplikasi,
   dengan akun yang berhak (sysadmin). Idempoten.
   GANTI nilai @acct dengan akun yang muncul di pesan error aplikasi,
   contoh: BOUYA\Lenovo  (format KOMPUTER\Pengguna)
   ===================================================================== */
SET NOCOUNT ON;
DECLARE @acct SYSNAME = N'BOUYA\Lenovo';   -- <== GANTI

IF DB_ID(N'PayrollPro') IS NULL
BEGIN
    RAISERROR(N'Database PayrollPro belum ada. Jalankan database/schema/001_PayrollPro_Full.sql dulu.', 16, 1);
    RETURN;
END

DECLARE @sql NVARCHAR(MAX);
IF SUSER_ID(@acct) IS NULL
BEGIN
    SET @sql = N'CREATE LOGIN ' + QUOTENAME(@acct) + N' FROM WINDOWS WITH DEFAULT_DATABASE = [PayrollPro];';
    EXEC (@sql);
END

SET @sql = N'USE PayrollPro; '
         + N'IF USER_ID(' + QUOTENAME(@acct, '''') + N') IS NULL CREATE USER ' + QUOTENAME(@acct) + N' FOR LOGIN ' + QUOTENAME(@acct) + N'; '
         + N'ALTER ROLE db_owner ADD MEMBER ' + QUOTENAME(@acct) + N';';
EXEC (@sql);

PRINT N'Selesai. Akun ' + @acct + N' sekarang punya akses ke PayrollPro (db_owner, cocok untuk pengembangan).';
PRINT N'Untuk produksi, ganti db_owner dengan hak minimal lewat 004_Hardening_Optional.sql.';
