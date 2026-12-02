/* PayrollPro v0.8.0 - QR harian perusahaan.
   Satu token acak per tanggal. Jalankan sekali; aman dijalankan ulang. Tidak ada data yang dihapus. */
USE PayrollPro;
GO

IF OBJECT_ID(N'dbo.DailyQr', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.DailyQr (
        qr_date    DATE             NOT NULL CONSTRAINT PK_DailyQr PRIMARY KEY,
        token      UNIQUEIDENTIFIER NOT NULL CONSTRAINT DF_DailyQr_token DEFAULT (NEWID()),
        created_at DATETIME2(0)     NOT NULL CONSTRAINT DF_DailyQr_created DEFAULT (SYSDATETIME()),
        CONSTRAINT UQ_DailyQr_token UNIQUE (token)
    );
END;
GO

/* Kolom source (dari migration 005) - dibuat bila belum ada, supaya 006 bisa berdiri sendiri. */
IF COL_LENGTH(N'dbo.AttendanceLogs', N'source') IS NULL
    ALTER TABLE dbo.AttendanceLogs ADD source VARCHAR(20) NOT NULL
        CONSTRAINT DF_AttendanceLogs_source DEFAULT ('QR_UNKNOWN') WITH VALUES;
GO

/* Penanda sumber baru: scan lewat QR harian. */
IF EXISTS (SELECT 1 FROM sys.check_constraints WHERE name = N'CK_AttendanceLogs_source' AND parent_object_id = OBJECT_ID(N'dbo.AttendanceLogs'))
    ALTER TABLE dbo.AttendanceLogs DROP CONSTRAINT CK_AttendanceLogs_source;
GO
ALTER TABLE dbo.AttendanceLogs WITH CHECK
ADD CONSTRAINT CK_AttendanceLogs_source
CHECK (source IN ('QR_WEB','QR_DESKTOP','QR_UNKNOWN','MANUAL_ADMIN','DAILY_WEB','DAILY_DESKTOP'));
GO

PRINT 'Migration QR harian selesai.';
GO
