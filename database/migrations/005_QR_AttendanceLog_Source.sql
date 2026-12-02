/* PayrollPro v0.7.0 - identifikasi sumber scan QR.
   Jalankan sekali pada database PayrollPro yang sudah ada. Aman dijalankan ulang.
   Baris log lama diberi source QR_UNKNOWN; tidak ada data absensi yang dihapus.
*/
USE PayrollPro;
GO

IF COL_LENGTH(N'dbo.AttendanceLogs', N'source') IS NULL
BEGIN
    ALTER TABLE dbo.AttendanceLogs
    ADD source VARCHAR(20) NOT NULL
        CONSTRAINT DF_AttendanceLogs_source DEFAULT ('QR_UNKNOWN') WITH VALUES;
END;
GO

IF NOT EXISTS (
    SELECT 1 FROM sys.check_constraints
    WHERE name = N'CK_AttendanceLogs_source'
      AND parent_object_id = OBJECT_ID(N'dbo.AttendanceLogs')
)
BEGIN
    ALTER TABLE dbo.AttendanceLogs WITH CHECK
    ADD CONSTRAINT CK_AttendanceLogs_source
    CHECK (source IN ('QR_WEB','QR_DESKTOP','QR_UNKNOWN','MANUAL_ADMIN'));
END;
GO

PRINT 'Migration source AttendanceLogs selesai.';
GO
