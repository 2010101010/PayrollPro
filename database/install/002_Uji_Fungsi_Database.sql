/* =====================================================================
   PayrollPro - UJI FUNGSI DATABASE (aman: semua uji di-ROLLBACK, tidak ada data tersimpan)
   Meniru persis cara aplikasi menyimpan Izin/Sakit dan menghitung gaji.
   Jalankan di SSMS (F5), lalu kirim isi tab Messages ke pengembang.
   ===================================================================== */
USE PayrollPro;
SET NOCOUNT ON;

DECLARE @emp INT   = (SELECT TOP (1) employee_id FROM dbo.Employees WHERE is_active = 1 ORDER BY employee_id);
DECLARE @usr INT   = (SELECT TOP (1) user_id FROM dbo.Users ORDER BY user_id);
DECLARE @today DATE = CAST(GETDATE() AS DATE);
DECLARE @tdate DATE = '2000-01-03';   -- tanggal uji tanpa data nyata (hindari bentrok UNIQUE karyawan+tanggal)
DECLARE @nset INT = (SELECT COUNT(*) FROM dbo.CompanySettings);
DECLARE @nslip INT;

PRINT N'== Data dasar ==';
PRINT N'Karyawan uji (employee_id): ' + ISNULL(CAST(@emp AS NVARCHAR(20)), N'(TIDAK ADA - tambah karyawan dulu)');
PRINT N'Pengguna uji (user_id)    : ' + ISNULL(CAST(@usr AS NVARCHAR(20)), N'(TIDAK ADA)');
PRINT N'Fungsi dbo.fn_SettingDec  : ' + CASE WHEN OBJECT_ID(N'dbo.fn_SettingDec') IS NULL THEN N'TIDAK ADA' ELSE N'ada' END;
PRINT N'Prosedur usp_GeneratePayroll: ' + CASE WHEN OBJECT_ID(N'dbo.usp_GeneratePayroll', N'P') IS NULL THEN N'TIDAK ADA' ELSE N'ada' END;
PRINT N'Jumlah pengaturan (CompanySettings): ' + CAST(@nset AS NVARCHAR(20));

PRINT N'';
PRINT N'== Uji simpan absensi (parameter bertipe NVARCHAR NULL, seperti ODBC/Qt) ==';
DECLARE @i INT = 1, @st NVARCHAR(15);
WHILE @i <= 2
BEGIN
    SET @st = CASE @i WHEN 1 THEN N'IZIN' ELSE N'SAKIT' END;
    BEGIN TRY
        BEGIN TRAN;
        EXEC sp_executesql
            N'INSERT INTO dbo.Attendance (employee_id, work_date, check_in, check_out, status, late_minutes, early_leave_minutes, method, notes, created_by)
              VALUES (@e,@d,@ci,@co,@s,@l,@el,''MANUAL'',@n,@u)',
            N'@e INT,@d DATE,@ci NVARCHAR(30),@co NVARCHAR(30),@s NVARCHAR(15),@l INT,@el INT,@n NVARCHAR(250),@u INT',
            @e = @emp, @d = @tdate, @ci = NULL, @co = NULL, @s = @st, @l = 0, @el = 0, @n = NULL, @u = @usr;
        PRINT N'[LULUS ] Simpan ' + @st;
        ROLLBACK TRAN;
    END TRY
    BEGIN CATCH
        IF @@TRANCOUNT > 0 ROLLBACK TRAN;
        PRINT N'[GAGAL ] Simpan ' + @st + N' -> kode ' + CAST(ERROR_NUMBER() AS NVARCHAR(20)) + N': ' + ERROR_MESSAGE();
    END CATCH
    SET @i += 1;
END

PRINT N'';
PRINT N'== Uji hitung gaji (periode bulan berjalan) ==';
DECLARE @m TINYINT = MONTH(@today), @y SMALLINT = YEAR(@today);
BEGIN TRY
    BEGIN TRAN;
    EXEC dbo.usp_GeneratePayroll @period_month = @m, @period_year = @y, @generated_by = @usr;
    SELECT @nslip = COUNT(*) FROM dbo.Payroll WHERE period_month = @m AND period_year = @y;
    PRINT N'[LULUS ] usp_GeneratePayroll ' + CAST(@m AS NVARCHAR(5)) + N'/' + CAST(@y AS NVARCHAR(5))
        + N' -> slip draft: ' + CAST(@nslip AS NVARCHAR(20));
    ROLLBACK TRAN;
END TRY
BEGIN CATCH
    IF @@TRANCOUNT > 0 ROLLBACK TRAN;
    PRINT N'[GAGAL ] usp_GeneratePayroll -> kode ' + CAST(ERROR_NUMBER() AS NVARCHAR(20))
        + N', prosedur ' + ISNULL(ERROR_PROCEDURE(), N'-') + N', baris ' + CAST(ERROR_LINE() AS NVARCHAR(20))
        + N': ' + ERROR_MESSAGE();
END CATCH

PRINT N'';
PRINT N'== Uji Siapkan THR dan Finalisasi (di-rollback) ==';
BEGIN TRY
    BEGIN TRAN;
    EXEC dbo.usp_PrepareThr @period_month = @m, @period_year = @y, @created_by = @usr;
    PRINT N'[LULUS ] usp_PrepareThr';
    ROLLBACK TRAN;
END TRY
BEGIN CATCH
    IF @@TRANCOUNT > 0 ROLLBACK TRAN;
    PRINT N'[GAGAL ] usp_PrepareThr -> kode ' + CAST(ERROR_NUMBER() AS NVARCHAR(20))
        + N', baris ' + CAST(ERROR_LINE() AS NVARCHAR(20)) + N': ' + ERROR_MESSAGE()
        + CASE WHEN ERROR_NUMBER() BETWEEN 50001 AND 50004 THEN N'  (pesan aturan bisnis, bukan bug SQL)' ELSE N'' END;
END CATCH

BEGIN TRY
    BEGIN TRAN;
    EXEC dbo.usp_GeneratePayroll @period_month = @m, @period_year = @y, @generated_by = @usr;
    EXEC dbo.usp_FinalizePayroll @period_month = @m, @period_year = @y, @finalized_by = @usr;
    PRINT N'[LULUS ] usp_GeneratePayroll + usp_FinalizePayroll';
    ROLLBACK TRAN;
END TRY
BEGIN CATCH
    IF @@TRANCOUNT > 0 ROLLBACK TRAN;
    PRINT N'[GAGAL ] Finalisasi -> kode ' + CAST(ERROR_NUMBER() AS NVARCHAR(20))
        + N', prosedur ' + ISNULL(ERROR_PROCEDURE(), N'-') + N', baris ' + CAST(ERROR_LINE() AS NVARCHAR(20))
        + N': ' + ERROR_MESSAGE()
        + CASE WHEN ERROR_NUMBER() BETWEEN 50001 AND 50004 THEN N'  (pesan aturan bisnis, bukan bug SQL)' ELSE N'' END;
END CATCH

PRINT N'';
PRINT N'Selesai. Semua perubahan uji sudah di-rollback.';
