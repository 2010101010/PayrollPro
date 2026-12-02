/* =====================================================================
   PayrollPro - Backup & Restore (SQL Server, termasuk Express)
   - Tanpa opsi COMPRESSION (tidak didukung SQL Server Express).
   - Jalankan per bagian di SSMS, bukan sekaligus.
   - Folder tujuan harus dapat ditulis oleh akun layanan SQL Server.
   ===================================================================== */

/* ---------- A. BACKUP PENUH + VERIFIKASI ---------- */
USE master;
GO

DECLARE @path NVARCHAR(260) = CAST(SERVERPROPERTY('InstanceDefaultBackupPath') AS NVARCHAR(260));
IF @path IS NULL
    THROW 50010, 'Folder backup bawaan tidak terdeteksi. Isi @path manual dengan folder yang sudah ada.', 1;
IF RIGHT(@path, 1) <> N'\' SET @path += N'\';

DECLARE @file NVARCHAR(400) = @path + N'PayrollPro_FULL_' + FORMAT(SYSDATETIME(), 'yyyyMMdd_HHmmss') + N'.bak';

BACKUP DATABASE PayrollPro
TO DISK = @file
WITH CHECKSUM, INIT, STATS = 10, NAME = N'PayrollPro Full Backup';

RESTORE VERIFYONLY FROM DISK = @file WITH CHECKSUM;

SELECT @file AS lokasi_backup;
GO

/* ---------- B. BACKUP LOG TRANSAKSI (hanya jika recovery model FULL) ----------
   ALTER DATABASE PayrollPro SET RECOVERY FULL;   -- aktifkan sekali, lalu jadwalkan backup log
   BACKUP LOG PayrollPro TO DISK = N'C:\Backup\PayrollPro_LOG.trn' WITH CHECKSUM;
*/

/* ---------- C. RESTORE (MENIMPA database yang ada!) ----------
   Pastikan tidak ada koneksi aktif (tutup aplikasi PayrollPro). Ganti nama berkas sesuai backup Anda.

USE master;
ALTER DATABASE PayrollPro SET SINGLE_USER WITH ROLLBACK IMMEDIATE;

RESTORE DATABASE PayrollPro
FROM DISK = N'C:\Backup\PayrollPro_FULL_YYYYMMDD_HHMMSS.bak'
WITH REPLACE, CHECKSUM, STATS = 10;
-- Jika lokasi data berbeda di server tujuan, tambahkan WITH MOVE:
--   MOVE N'PayrollPro'     TO N'D:\SQLData\PayrollPro.mdf',
--   MOVE N'PayrollPro_log' TO N'D:\SQLData\PayrollPro_log.ldf'
-- (cek nama logis: RESTORE FILELISTONLY FROM DISK = N'...bak';)

ALTER DATABASE PayrollPro SET MULTI_USER;
*/

/* ---------- D. JADWAL OTOMATIS ----------
   SQL Server Express tidak punya SQL Agent. Gunakan Windows Task Scheduler
   yang menjalankan: sqlcmd -S localhost\SQLEXPRESS -E -i 002_Backup_Restore.sql
   Simpan backup di disk/mesin berbeda dari server database.
*/
