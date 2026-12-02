/* =====================================================================
   PayrollPro - RESET DATABASE (MENGHAPUS SELURUH DATA PayrollPro!)
   Pakai hanya untuk mulai ulang dari nol saat pengembangan.
   Setelah ini jalankan install/000_Install_Lengkap.sql.
   Cadangkan dulu bila ada data penting (Pengaturan > Database > Backup Sekarang).
   ===================================================================== */
SET NOCOUNT ON;
USE master;
GO
IF DB_ID(N'PayrollPro') IS NOT NULL
BEGIN
    ALTER DATABASE PayrollPro SET SINGLE_USER WITH ROLLBACK IMMEDIATE;
    DROP DATABASE PayrollPro;
    PRINT N'Database PayrollPro dihapus.';
END
ELSE PRINT N'Database PayrollPro tidak ditemukan; tidak ada yang dihapus.';
GO
