/* =====================================================================
   PayrollPro.Api - hak MINIMAL untuk akun yang menjalankan API (v0.8.0)
   Jalankan di SSMS dengan akun sysadmin. Idempoten.
   007_Grant_Windows_Login.sql memberi db_owner (cocok untuk pengembangan). API ini terbuka ke internet lewat
   Funnel, jadi jangan biarkan akunnya db_owner: bila API dibobol, penyerang dapat seluruh database payroll.
   Disarankan: buat akun Windows/SQL login KHUSUS untuk API (bukan akun yang dipakai aplikasi desktop).
   ===================================================================== */
SET NOCOUNT ON;
DECLARE @acct SYSNAME = N'KOMPUTER\AkunApi';   -- <== GANTI

IF DB_ID(N'PayrollPro') IS NULL BEGIN RAISERROR(N'Database PayrollPro belum ada.', 16, 1); RETURN; END

DECLARE @sql NVARCHAR(MAX);
IF SUSER_ID(@acct) IS NULL
BEGIN
    SET @sql = N'CREATE LOGIN ' + QUOTENAME(@acct) + N' FROM WINDOWS WITH DEFAULT_DATABASE = [PayrollPro];';
    EXEC (@sql);
END

SET @sql = N'USE PayrollPro; '
 + N'IF USER_ID(' + QUOTENAME(@acct, '''') + N') IS NULL CREATE USER ' + QUOTENAME(@acct) + N' FOR LOGIN ' + QUOTENAME(@acct) + N'; '
 + N'GRANT SELECT ON dbo.Employees TO '       + QUOTENAME(@acct) + N'; '
 + N'GRANT SELECT ON dbo.Departments TO '     + QUOTENAME(@acct) + N'; '
 + N'GRANT SELECT ON dbo.Positions TO '       + QUOTENAME(@acct) + N'; '
 + N'GRANT SELECT ON dbo.CompanySettings TO ' + QUOTENAME(@acct) + N'; '
 + N'GRANT SELECT, INSERT, UPDATE ON dbo.Attendance TO ' + QUOTENAME(@acct) + N'; '
 + N'GRANT SELECT, INSERT ON dbo.AttendanceLogs TO '     + QUOTENAME(@acct) + N'; '
 + N'GRANT SELECT, INSERT ON dbo.DailyQr TO '            + QUOTENAME(@acct) + N';';
EXEC (@sql);

PRINT N'Hak minimal diberikan ke ' + @acct + N'.';
PRINT N'Jika akun ini masih anggota db_owner (dari 007), cabut SETELAH API dites jalan:';
PRINT N'  USE PayrollPro; ALTER ROLE db_owner DROP MEMBER [NAMA_AKUN];';
