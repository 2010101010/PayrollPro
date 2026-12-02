/* =====================================================================
   PayrollPro - Migrasi 003 (v0.6.0): kepatuhan penggajian
   Jalankan SETELAH 001_PayrollPro_Full.sql, di SSMS, pada database PayrollPro.
   Idempotent (aman dijalankan ulang). Cadangkan database dulu (maintenance/002).

   Isi:
   - PPh 21 metode TER (PMK 168/2023): tabel tarif, PTKP, lapisan Pasal 17; Januari-November memakai TER,
     masa pajak terakhir (Desember / bulan berhenti) memakai penghitungan setahun.
   - BPJS: Kesehatan 1% (batas upah 12 juta), JHT 2%, JP 1% (batas upah 10.547.400) porsi karyawan;
     porsi perusahaan (Kes 4%, JHT 3,7%, JP 2%, JKK, JKM) dicatat sebagai informasi.
   - Lembur bertingkat sesuai PP 35/2021 (hari kerja 1,5x lalu 2x; hari libur 2x/3x/4x), tanpa pengali tunggal,
     serta lembur lintas tengah malam.
   - THR (Permenaker 6/2016): 1 bulan upah bila masa kerja >= 12 bulan, proporsional bila 1-11 bulan.
   Catatan penting:
   - Parameter pajak/BPJS disimpan di tabel/pengaturan agar bisa diperbarui bila aturan berubah.
   - Hasil perhitungan adalah alat bantu; verifikasi dengan konsultan pajak sebelum dipakai resmi.
   - Jalankan di awal tahun pajak. Payroll Januari-November yang dibuat sebelum migrasi ini tidak punya data pajak,
     sehingga penghitungan Desember di tahun yang sama tidak akurat.
   ===================================================================== */

USE PayrollPro;
GO
SET ANSI_NULLS ON;
SET QUOTED_IDENTIFIER ON;
GO
-- Penanda versi dicabut dulu; dipasang lagi di akhir hanya bila seluruh migrasi lengkap.
DELETE FROM dbo.SchemaMigrations WHERE version = N'0.6.0';
GO

/* ---------------------------------------------------------------------
   1. KARYAWAN: status PTKP
   --------------------------------------------------------------------- */
IF COL_LENGTH(N'dbo.Employees', N'ptkp_status') IS NULL
    EXEC(N'ALTER TABLE dbo.Employees ADD ptkp_status VARCHAR(5) NOT NULL CONSTRAINT DF_Employees_ptkp DEFAULT ''TK/0''');
GO
IF NOT EXISTS (SELECT 1 FROM sys.check_constraints WHERE name = N'CK_Employees_ptkp')
    EXEC(N'ALTER TABLE dbo.Employees ADD CONSTRAINT CK_Employees_ptkp CHECK (ptkp_status IN (''TK/0'',''TK/1'',''TK/2'',''TK/3'',''K/0'',''K/1'',''K/2'',''K/3''))');
GO

/* ---------------------------------------------------------------------
   2. LEMBUR: jenis hari + lintas tengah malam
   --------------------------------------------------------------------- */
IF COL_LENGTH(N'dbo.Overtime', N'day_type') IS NULL
    EXEC(N'ALTER TABLE dbo.Overtime ADD day_type VARCHAR(10) NOT NULL CONSTRAINT DF_Overtime_daytype DEFAULT ''HARI_KERJA''');
GO
IF NOT EXISTS (SELECT 1 FROM sys.check_constraints WHERE name = N'CK_Overtime_daytype')
    EXEC(N'ALTER TABLE dbo.Overtime ADD CONSTRAINT CK_Overtime_daytype CHECK (day_type IN (''HARI_KERJA'',''LIBUR''))');
GO
IF EXISTS (SELECT 1 FROM sys.check_constraints WHERE name = N'CK_Overtime_times')
    EXEC(N'ALTER TABLE dbo.Overtime DROP CONSTRAINT CK_Overtime_times');
GO
-- Kolom hitung tidak boleh memakai kolom hitung lain, jadi `hours` ditulis dengan rumus lengkap.
-- Tiga langkah di bawah aman dijalankan ulang, juga bila migrasi sebelumnya berhenti di tengah.
IF COL_LENGTH(N'dbo.Overtime', N'minutes_total') IS NULL AND COL_LENGTH(N'dbo.Overtime', N'hours') IS NOT NULL
    EXEC(N'ALTER TABLE dbo.Overtime DROP COLUMN hours');
GO
IF COL_LENGTH(N'dbo.Overtime', N'minutes_total') IS NULL
    EXEC(N'ALTER TABLE dbo.Overtime ADD minutes_total AS (CASE WHEN end_time > start_time THEN DATEDIFF(MINUTE, start_time, end_time) ELSE DATEDIFF(MINUTE, start_time, end_time) + 1440 END) PERSISTED');
GO
IF COL_LENGTH(N'dbo.Overtime', N'hours') IS NULL
    EXEC(N'ALTER TABLE dbo.Overtime ADD hours AS CAST((CASE WHEN end_time > start_time THEN DATEDIFF(MINUTE, start_time, end_time) ELSE DATEDIFF(MINUTE, start_time, end_time) + 1440 END) / 60.0 AS DECIMAL(5,2)) PERSISTED');
GO
IF NOT EXISTS (SELECT 1 FROM sys.check_constraints WHERE name = N'CK_Overtime_times2')
    EXEC(N'ALTER TABLE dbo.Overtime ADD CONSTRAINT CK_Overtime_times2 CHECK (end_time <> start_time)');
GO

/* ---------------------------------------------------------------------
   3. PENGGAJIAN: kolom pajak & BPJS
   --------------------------------------------------------------------- */
IF COL_LENGTH(N'dbo.Payroll', N'taxable_gross') IS NULL
    EXEC(N'ALTER TABLE dbo.Payroll ADD taxable_gross DECIMAL(18,2) NOT NULL CONSTRAINT DF_Payroll_taxgross DEFAULT 0');
IF COL_LENGTH(N'dbo.Payroll', N'pph21') IS NULL
    EXEC(N'ALTER TABLE dbo.Payroll ADD pph21 DECIMAL(18,2) NOT NULL CONSTRAINT DF_Payroll_pph21 DEFAULT 0');   -- boleh negatif (kelebihan potong di masa pajak terakhir)
IF COL_LENGTH(N'dbo.Payroll', N'employee_pension_contrib') IS NULL
    EXEC(N'ALTER TABLE dbo.Payroll ADD employee_pension_contrib DECIMAL(18,2) NOT NULL CONSTRAINT DF_Payroll_pension DEFAULT 0');
IF COL_LENGTH(N'dbo.Payroll', N'employer_bpjs') IS NULL
    EXEC(N'ALTER TABLE dbo.Payroll ADD employer_bpjs DECIMAL(18,2) NOT NULL CONSTRAINT DF_Payroll_erbpjs DEFAULT 0');
GO

/* ---------------------------------------------------------------------
   4. TABEL REFERENSI
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.Pph21Ptkp', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Pph21Ptkp (
        ptkp_status   VARCHAR(5)    NOT NULL CONSTRAINT PK_Pph21Ptkp PRIMARY KEY,
        ter_category  CHAR(1)       NOT NULL CONSTRAINT CK_Pph21Ptkp_cat CHECK (ter_category IN ('A','B','C')),
        annual_amount DECIMAL(18,2) NOT NULL
    );
END
GO
IF OBJECT_ID(N'dbo.Pph21TerRates', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Pph21TerRates (
        ter_category CHAR(1)       NOT NULL,
        seq          INT           NOT NULL,
        upper_limit  DECIMAL(18,2) NULL,         -- batas atas penghasilan bruto bulanan (inklusif); NULL = lapisan terakhir
        rate_pct     DECIMAL(6,2)  NOT NULL,
        CONSTRAINT PK_Pph21TerRates PRIMARY KEY (ter_category, seq)
    );
END
GO
IF OBJECT_ID(N'dbo.Pph21Brackets', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Pph21Brackets (
        seq         INT           NOT NULL CONSTRAINT PK_Pph21Brackets PRIMARY KEY,
        lower_limit DECIMAL(18,2) NOT NULL,
        upper_limit DECIMAL(18,2) NULL,
        rate_pct    DECIMAL(5,2)  NOT NULL
    );
END
GO
IF OBJECT_ID(N'dbo.PublicHolidays', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.PublicHolidays (
        holiday_date DATE NOT NULL CONSTRAINT PK_PublicHolidays PRIMARY KEY,
        description  NVARCHAR(100) NOT NULL
    );
END
GO
IF OBJECT_ID(N'dbo.ThrPayments', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.ThrPayments (
        thr_id         BIGINT IDENTITY(1,1) CONSTRAINT PK_ThrPayments PRIMARY KEY,
        employee_id    INT NOT NULL,
        period_year    SMALLINT NOT NULL,
        period_month   TINYINT NOT NULL,
        service_months INT NOT NULL,
        amount         DECIMAL(18,2) NOT NULL CONSTRAINT CK_ThrPayments_amount CHECK (amount >= 0),
        created_by     INT NULL,
        created_at     DATETIME2(0) NOT NULL CONSTRAINT DF_ThrPayments_created DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_ThrPayments_Employee FOREIGN KEY (employee_id) REFERENCES dbo.Employees(employee_id),
        CONSTRAINT FK_ThrPayments_CreatedBy FOREIGN KEY (created_by) REFERENCES dbo.Users(user_id),
        CONSTRAINT UQ_ThrPayments_Emp_Period UNIQUE (employee_id, period_year, period_month)
    );
END
GO

/* Data awal. PTKP: UU HPP / PMK 101/2016 (tidak berubah hingga 2026). TER: Lampiran PMK 168/PMK.03/2023.
   Lapis tarif: Pasal 17 ayat (1) huruf a UU PPh. */
IF NOT EXISTS (SELECT 1 FROM dbo.Pph21Ptkp)
    INSERT dbo.Pph21Ptkp (ptkp_status, ter_category, annual_amount) VALUES
        ('TK/0','A',54000000), ('TK/1','A',58500000), ('K/0','A',58500000),
        ('TK/2','B',63000000), ('K/1','B',63000000),
        ('TK/3','B',67500000), ('K/2','B',67500000),
        ('K/3','C',72000000);
GO
IF NOT EXISTS (SELECT 1 FROM dbo.Pph21Brackets)
    INSERT dbo.Pph21Brackets (seq, lower_limit, upper_limit, rate_pct) VALUES
        (1, 0, 60000000, 5), (2, 60000000, 250000000, 15), (3, 250000000, 500000000, 25),
        (4, 500000000, 5000000000, 30), (5, 5000000000, NULL, 35);
GO
IF NOT EXISTS (SELECT 1 FROM dbo.Pph21TerRates)
BEGIN
INSERT dbo.Pph21TerRates (ter_category, seq, upper_limit, rate_pct) VALUES
('A',1,5400000.00,0.00),
('A',2,5650000.00,0.25),
('A',3,5950000.00,0.50),
('A',4,6300000.00,0.75),
('A',5,6750000.00,1.00),
('A',6,7500000.00,1.25),
('A',7,8550000.00,1.50),
('A',8,9650000.00,1.75),
('A',9,10050000.00,2.00),
('A',10,10350000.00,2.25),
('A',11,10700000.00,2.50),
('A',12,11050000.00,3.00),
('A',13,11600000.00,3.50),
('A',14,12500000.00,4.00),
('A',15,13750000.00,5.00),
('A',16,15100000.00,6.00),
('A',17,16950000.00,7.00),
('A',18,19750000.00,8.00),
('A',19,24150000.00,9.00),
('A',20,26450000.00,10.00),
('A',21,28000000.00,11.00),
('A',22,30050000.00,12.00),
('A',23,32400000.00,13.00),
('A',24,35400000.00,14.00),
('A',25,39100000.00,15.00),
('A',26,43850000.00,16.00),
('A',27,47800000.00,17.00),
('A',28,51400000.00,18.00),
('A',29,56300000.00,19.00),
('A',30,62200000.00,20.00),
('A',31,68600000.00,21.00),
('A',32,77500000.00,22.00),
('A',33,89000000.00,23.00),
('A',34,103000000.00,24.00),
('A',35,125000000.00,25.00),
('A',36,157000000.00,26.00),
('A',37,206000000.00,27.00),
('A',38,337000000.00,28.00),
('A',39,454000000.00,29.00),
('A',40,550000000.00,30.00),
('A',41,695000000.00,31.00),
('A',42,910000000.00,32.00),
('A',43,1400000000.00,33.00),
('A',44,NULL,34.00),
('B',1,6200000.00,0.00),
('B',2,6500000.00,0.25),
('B',3,6850000.00,0.50),
('B',4,7300000.00,0.75),
('B',5,9200000.00,1.00),
('B',6,10750000.00,1.50),
('B',7,11250000.00,2.00),
('B',8,11600000.00,2.50),
('B',9,12600000.00,3.00),
('B',10,13600000.00,4.00),
('B',11,14950000.00,5.00),
('B',12,16400000.00,6.00),
('B',13,18450000.00,7.00),
('B',14,21850000.00,8.00),
('B',15,26000000.00,9.00),
('B',16,27700000.00,10.00),
('B',17,29350000.00,11.00),
('B',18,31450000.00,12.00),
('B',19,33950000.00,13.00),
('B',20,37100000.00,14.00),
('B',21,41100000.00,15.00),
('B',22,45800000.00,16.00),
('B',23,49500000.00,17.00),
('B',24,53800000.00,18.00),
('B',25,58500000.00,19.00),
('B',26,64000000.00,20.00),
('B',27,71000000.00,21.00),
('B',28,80000000.00,22.00),
('B',29,93000000.00,23.00),
('B',30,109000000.00,24.00),
('B',31,129000000.00,25.00),
('B',32,163000000.00,26.00),
('B',33,211000000.00,27.00),
('B',34,374000000.00,28.00),
('B',35,459000000.00,29.00),
('B',36,555000000.00,30.00),
('B',37,704000000.00,31.00),
('B',38,957000000.00,32.00),
('B',39,1405000000.00,33.00),
('B',40,NULL,34.00),
('C',1,6600000.00,0.00),
('C',2,6950000.00,0.25),
('C',3,7350000.00,0.50),
('C',4,7800000.00,0.75),
('C',5,8850000.00,1.00),
('C',6,9800000.00,1.25),
('C',7,10950000.00,1.50),
('C',8,11200000.00,1.75),
('C',9,12050000.00,2.00),
('C',10,12950000.00,3.00),
('C',11,14150000.00,4.00),
('C',12,15550000.00,5.00),
('C',13,17050000.00,6.00),
('C',14,19500000.00,7.00),
('C',15,22700000.00,8.00),
('C',16,26600000.00,9.00),
('C',17,28100000.00,10.00),
('C',18,30100000.00,11.00),
('C',19,32600000.00,12.00),
('C',20,35400000.00,13.00),
('C',21,38900000.00,14.00),
('C',22,43000000.00,15.00),
('C',23,47400000.00,16.00),
('C',24,51200000.00,17.00),
('C',25,55800000.00,18.00),
('C',26,60400000.00,19.00),
('C',27,66700000.00,20.00),
('C',28,74500000.00,21.00),
('C',29,83200000.00,22.00),
('C',30,95600000.00,23.00),
('C',31,110000000.00,24.00),
('C',32,134000000.00,25.00),
('C',33,169000000.00,26.00),
('C',34,221000000.00,27.00),
('C',35,390000000.00,28.00),
('C',36,463000000.00,29.00),
('C',37,561000000.00,30.00),
('C',38,709000000.00,31.00),
('C',39,965000000.00,32.00),
('C',40,1419000000.00,33.00),
('C',41,NULL,34.00);
END
GO

/* ---------------------------------------------------------------------
   5. PENGATURAN BARU (grup PAYROLL; dapat diubah di Pengaturan > Aplikasi)
   --------------------------------------------------------------------- */
INSERT dbo.CompanySettings (setting_group, setting_key, setting_value, description)
SELECT v.g, v.k, v.val, v.d FROM (VALUES
    ('PAYROLL', 'WORK_DAYS_PER_WEEK',        N'6',        N'Hari kerja per minggu (5 atau 6) untuk tarif lembur hari libur'),
    ('PAYROLL', 'BPJS_ENABLED',              N'1',        N'Hitung BPJS (1 = ya, 0 = tidak); karyawan magang dikecualikan'),
    ('PAYROLL', 'BPJS_JP_EMPLOYEE_PCT',      N'1',        N'Persen JP porsi karyawan'),
    ('PAYROLL', 'BPJS_KESEHATAN_WAGE_CAP',   N'12000000', N'Batas atas upah iuran BPJS Kesehatan'),
    ('PAYROLL', 'BPJS_JP_WAGE_CAP',          N'10547400', N'Batas atas upah iuran JP (diperbarui BPJS tiap Maret)'),
    ('PAYROLL', 'BPJS_KESEHATAN_EMPLOYER_PCT', N'4',      N'Persen BPJS Kesehatan porsi perusahaan (informasi)'),
    ('PAYROLL', 'BPJS_JHT_EMPLOYER_PCT',     N'3.7',      N'Persen JHT porsi perusahaan (informasi)'),
    ('PAYROLL', 'BPJS_JP_EMPLOYER_PCT',      N'2',        N'Persen JP porsi perusahaan (informasi)'),
    ('PAYROLL', 'BPJS_JKK_EMPLOYER_PCT',     N'0.24',     N'Persen JKK (0,24% - 1,74% sesuai kelas risiko)'),
    ('PAYROLL', 'BPJS_JKM_EMPLOYER_PCT',     N'0.3',      N'Persen JKM porsi perusahaan'),
    ('PAYROLL', 'PPH21_ENABLED',             N'1',        N'Hitung PPh 21 (1 = ya, 0 = tidak)'),
    ('PAYROLL', 'PPH21_INCLUDE_JKK_JKM',     N'1',        N'Premi JKK+JKM dibayar perusahaan masuk penghasilan bruto PPh 21 (1/0)'),
    ('PAYROLL', 'PPH21_INCLUDE_KES_EMPLOYER',N'0',        N'BPJS Kesehatan porsi perusahaan masuk penghasilan bruto PPh 21 (1/0); verifikasi dengan konsultan pajak'),
    ('PAYROLL', 'PPH21_BIAYA_JABATAN_MAX',   N'500000',   N'Batas biaya jabatan per bulan (5% dari bruto)'),
    ('PAYROLL', 'PPH21_NO_NPWP_SURCHARGE_PCT', N'20',     N'Tambahan tarif bila karyawan tanpa NPWP dan tanpa NIK')
) v(g,k,val,d) WHERE NOT EXISTS (SELECT 1 FROM dbo.CompanySettings s WHERE s.setting_key = v.k);
GO

/* ---------------------------------------------------------------------
   6. FUNGSI
   --------------------------------------------------------------------- */
CREATE OR ALTER FUNCTION dbo.fn_SettingDec (@key VARCHAR(60), @default DECIMAL(18,4))
RETURNS DECIMAL(18,4)
AS
BEGIN
    RETURN ISNULL(TRY_CAST((SELECT setting_value FROM dbo.CompanySettings WHERE setting_key = @key) AS DECIMAL(18,4)), @default);
END
GO

/* Upah sebulan = gaji pokok + tunjangan aktif pada tanggal tertentu (dasar lembur, BPJS, THR). */
CREATE OR ALTER FUNCTION dbo.fn_MonthlyWage (@employee_id INT, @on_date DATE)
RETURNS DECIMAL(18,2)
AS
BEGIN
    RETURN (SELECT e.basic_salary + ISNULL((
                SELECT SUM(a.amount)
                FROM dbo.Allowances a
                JOIN dbo.AllowanceTypes t ON t.allowance_type_id = a.allowance_type_id AND t.is_active = 1
                WHERE a.employee_id = e.employee_id AND a.effective_from <= @on_date
                  AND (a.effective_to IS NULL OR a.effective_to >= @on_date)), 0)
            FROM dbo.Employees e WHERE e.employee_id = @employee_id);
END
GO

/* Jam lembur berbobot (jumlah jam x pengali) menurut PP 35/2021 Pasal 31.
   HARI_KERJA : jam pertama 1,5x; jam berikutnya 2x.
   LIBUR (istirahat mingguan / libur resmi):
     6 hari kerja: jam 1-7 = 2x, jam ke-8 = 3x, jam 9 dst = 4x
     5 hari kerja: jam 1-8 = 2x, jam ke-9 = 3x, jam 10 dst = 4x */
CREATE OR ALTER FUNCTION dbo.fn_OvertimeWeightedHours (@day_type VARCHAR(10), @work_days TINYINT, @minutes INT)
RETURNS DECIMAL(10,4)
AS
BEGIN
    DECLARE @m DECIMAL(10,4) = CASE WHEN @minutes < 0 THEN 0 ELSE @minutes END;
    DECLARE @r DECIMAL(12,4) = 0;
    IF @day_type = 'HARI_KERJA'
        SET @r = (CASE WHEN @m < 60 THEN @m ELSE 60 END) * 1.5
               + (CASE WHEN @m > 60 THEN @m - 60 ELSE 0 END) * 2.0;
    ELSE
    BEGIN
        DECLARE @t1 INT = CASE WHEN @work_days = 5 THEN 480 ELSE 420 END;
        SET @r = (CASE WHEN @m < @t1 THEN @m ELSE @t1 END) * 2.0
               + (CASE WHEN @m <= @t1 THEN 0 WHEN @m < @t1 + 60 THEN @m - @t1 ELSE 60 END) * 3.0
               + (CASE WHEN @m > @t1 + 60 THEN @m - @t1 - 60 ELSE 0 END) * 4.0;
    END
    RETURN ROUND(@r / 60.0, 4);
END
GO

/* ---------------------------------------------------------------------
   7. PROSEDUR
   --------------------------------------------------------------------- */

/* 7a. Persetujuan lembur. hourly_rate kini = upah sejam (1/173 upah sebulan, tanpa pengali).
       Bila ada lembur disetujui lain pada tanggal & jenis hari yang sama, pengali bertingkat dihitung kumulatif
       (jam pertama hari itu 1,5x walau diajukan dalam beberapa pengajuan). */
CREATE OR ALTER PROCEDURE dbo.usp_ReviewOvertime
    @overtime_id BIGINT,
    @approve     BIT,
    @reviewer_id INT,
    @reason      NVARCHAR(250) = NULL
AS
BEGIN
    SET NOCOUNT ON; SET XACT_ABORT ON;
    DECLARE @divisor DECIMAL(9,2) = dbo.fn_SettingDec('OVERTIME_HOURLY_DIVISOR', 173);
    DECLARE @wd TINYINT = CASE WHEN dbo.fn_SettingDec('WORK_DAYS_PER_WEEK', 6) = 5 THEN 5 ELSE 6 END;

    BEGIN TRAN;
    IF NOT EXISTS (SELECT 1 FROM dbo.Overtime WITH (UPDLOCK) WHERE overtime_id = @overtime_id AND status = 'PENDING')
    BEGIN
        ROLLBACK; THROW 50001, 'Pengajuan lembur tidak ditemukan atau sudah diproses.', 1;
    END

    IF @approve = 1
    BEGIN
        DECLARE @emp INT, @date DATE, @day VARCHAR(10), @min INT;
        SELECT @emp = employee_id, @date = overtime_date, @day = day_type, @min = minutes_total
        FROM dbo.Overtime WHERE overtime_id = @overtime_id;

        DECLARE @prior INT = ISNULL((SELECT SUM(minutes_total) FROM dbo.Overtime
                                     WHERE employee_id = @emp AND overtime_date = @date AND day_type = @day
                                       AND status = 'APPROVED' AND overtime_id <> @overtime_id), 0);
        DECLARE @w DECIMAL(10,4) = dbo.fn_OvertimeWeightedHours(@day, @wd, @prior + @min)
                                 - dbo.fn_OvertimeWeightedHours(@day, @wd, @prior);
        DECLARE @wage DECIMAL(18,2) = dbo.fn_MonthlyWage(@emp, @date);

        UPDATE dbo.Overtime
        SET status = 'APPROVED', approved_by = @reviewer_id, approved_at = SYSUTCDATETIME(),
            hourly_rate = ROUND(@wage / @divisor, 2),
            amount      = ROUND(@wage / @divisor * @w, 2)
        WHERE overtime_id = @overtime_id;
    END
    ELSE
        UPDATE dbo.Overtime SET status = 'REJECTED', approved_by = @reviewer_id, approved_at = SYSUTCDATETIME(), rejection_reason = @reason
        WHERE overtime_id = @overtime_id;

    INSERT dbo.AuditLogs (user_id, action_type, entity_name, entity_id, description)
    VALUES (@reviewer_id, CASE WHEN @approve = 1 THEN 'APPROVE' ELSE 'REJECT' END, 'Overtime', CAST(@overtime_id AS VARCHAR(40)), N'Review pengajuan lembur');
    COMMIT;
END
GO

/* 7b. Siapkan THR untuk satu periode (dibaca oleh usp_GeneratePayroll). Menghitung ulang baris periode itu
       yang belum difinalisasi. Masa kerja dihitung sampai akhir periode. */
CREATE OR ALTER PROCEDURE dbo.usp_PrepareThr
    @period_month TINYINT,
    @period_year  SMALLINT,
    @created_by   INT
AS
BEGIN
    SET NOCOUNT ON; SET XACT_ABORT ON;
    DECLARE @start DATE = DATEFROMPARTS(@period_year, @period_month, 1);
    DECLARE @end   DATE = EOMONTH(@start);
    DECLARE @n INT;

    BEGIN TRAN;
    DELETE t FROM dbo.ThrPayments t
    WHERE t.period_year = @period_year AND t.period_month = @period_month
      AND NOT EXISTS (SELECT 1 FROM dbo.Payroll p WHERE p.employee_id = t.employee_id
                      AND p.period_year = @period_year AND p.period_month = @period_month AND p.status IN ('FINALIZED','PAID'));

    INSERT dbo.ThrPayments (employee_id, period_year, period_month, service_months, amount, created_by)
    SELECT e.employee_id, @period_year, @period_month, m.months,
           ROUND(CASE WHEN m.months >= 12 THEN w.v ELSE w.v * m.months / 12.0 END, 0), @created_by
    FROM dbo.Employees e
    CROSS APPLY (SELECT DATEDIFF(MONTH, e.join_date, @end) - CASE WHEN DAY(e.join_date) > DAY(@end) THEN 1 ELSE 0 END AS months) m
    CROSS APPLY (SELECT dbo.fn_MonthlyWage(e.employee_id, @end) AS v) w
    WHERE e.is_active = 1 AND e.employment_status NOT IN ('RESIGN','MAGANG') AND e.join_date <= @end AND m.months >= 1
      AND NOT EXISTS (SELECT 1 FROM dbo.ThrPayments x WHERE x.employee_id = e.employee_id
                      AND x.period_year = @period_year AND x.period_month = @period_month);
    SET @n = @@ROWCOUNT;

    INSERT dbo.AuditLogs (user_id, action_type, entity_name, entity_id, description)
    VALUES (@created_by, 'THR_PREPARE', 'ThrPayments', CONCAT(@period_year, '-', RIGHT('0' + CAST(@period_month AS VARCHAR(2)), 2)),
            CONCAT(N'Siapkan THR periode ', @period_month, N'/', @period_year, N': ', @n, N' karyawan'));
    COMMIT;
    SELECT @n AS thr_prepared;
END
GO

/* 7c. Hitung penggajian satu periode (DRAFT). Satu transaksi.
       Komponen: gaji pokok, tunjangan aktif, THR (bila disiapkan), lembur disetujui yang belum dibayar,
       potongan alpa, BPJS porsi karyawan (Kes, JHT, JP), PPh 21, cicilan kasbon.
       PPh 21: Jan-Nov = penghasilan bruto x TER; masa pajak terakhir (Desember atau bulan berhenti bekerja) =
       PPh setahun (Pasal 17) dikurangi PPh yang sudah dipotong; bila lebih potong, selisihnya dikembalikan
       sebagai penghasilan. Draft lama periode yang sama dihitung ulang; FINALIZED/PAID dilewati. */
CREATE OR ALTER PROCEDURE dbo.usp_GeneratePayroll
    @period_month TINYINT,
    @period_year  SMALLINT,
    @generated_by INT
AS
BEGIN
    SET NOCOUNT ON; SET XACT_ABORT ON;
    DECLARE @start DATE = DATEFROMPARTS(@period_year, @period_month, 1);
    DECLARE @end   DATE = EOMONTH(@start);
    DECLARE @workdays DECIMAL(5,2) = dbo.fn_SettingDec('WORKING_DAYS_PER_MONTH', 26);
    IF @workdays <= 0 THROW 50002, 'WORKING_DAYS_PER_MONTH harus lebih dari 0.', 1;

    DECLARE @bpjs_on   BIT           = CASE WHEN dbo.fn_SettingDec('BPJS_ENABLED', 1) = 1 THEN 1 ELSE 0 END;
    DECLARE @kes_emp   DECIMAL(9,4)  = dbo.fn_SettingDec('BPJS_KESEHATAN_EMPLOYEE_PCT', 1);
    DECLARE @jht_emp   DECIMAL(9,4)  = dbo.fn_SettingDec('BPJS_JHT_EMPLOYEE_PCT', 2);
    DECLARE @jp_emp    DECIMAL(9,4)  = dbo.fn_SettingDec('BPJS_JP_EMPLOYEE_PCT', 1);
    DECLARE @kes_cap   DECIMAL(18,2) = dbo.fn_SettingDec('BPJS_KESEHATAN_WAGE_CAP', 12000000);
    DECLARE @jp_cap    DECIMAL(18,2) = dbo.fn_SettingDec('BPJS_JP_WAGE_CAP', 10547400);
    DECLARE @kes_er    DECIMAL(9,4)  = dbo.fn_SettingDec('BPJS_KESEHATAN_EMPLOYER_PCT', 4);
    DECLARE @jht_er    DECIMAL(9,4)  = dbo.fn_SettingDec('BPJS_JHT_EMPLOYER_PCT', 3.7);
    DECLARE @jp_er     DECIMAL(9,4)  = dbo.fn_SettingDec('BPJS_JP_EMPLOYER_PCT', 2);
    DECLARE @jkk_er    DECIMAL(9,4)  = dbo.fn_SettingDec('BPJS_JKK_EMPLOYER_PCT', 0.24);
    DECLARE @jkm_er    DECIMAL(9,4)  = dbo.fn_SettingDec('BPJS_JKM_EMPLOYER_PCT', 0.3);
    DECLARE @pph_on    BIT           = CASE WHEN dbo.fn_SettingDec('PPH21_ENABLED', 1) = 1 THEN 1 ELSE 0 END;
    DECLARE @inc_jkkjkm DECIMAL(3,0) = CASE WHEN dbo.fn_SettingDec('PPH21_INCLUDE_JKK_JKM', 1) = 1 THEN 1 ELSE 0 END;
    DECLARE @inc_kes   DECIMAL(3,0)  = CASE WHEN dbo.fn_SettingDec('PPH21_INCLUDE_KES_EMPLOYER', 0) = 1 THEN 1 ELSE 0 END;
    DECLARE @bj_max    DECIMAL(18,2) = dbo.fn_SettingDec('PPH21_BIAYA_JABATAN_MAX', 500000);
    DECLARE @surcharge DECIMAL(9,4)  = dbo.fn_SettingDec('PPH21_NO_NPWP_SURCHARGE_PCT', 20);

    CREATE TABLE #new (
        payroll_id BIGINT PRIMARY KEY, employee_id INT NOT NULL, basic DECIMAL(18,2) NOT NULL,
        wage DECIMAL(18,2) NOT NULL DEFAULT 0, emp_status VARCHAR(15) COLLATE DATABASE_DEFAULT NOT NULL DEFAULT 'TETAP',
        ptkp_status VARCHAR(5) COLLATE DATABASE_DEFAULT NOT NULL DEFAULT 'TK/0', is_last BIT NOT NULL DEFAULT 0, no_npwp BIT NOT NULL DEFAULT 0);

    CREATE TABLE #tax (
        payroll_id BIGINT PRIMARY KEY, employee_id INT NOT NULL,
        taxable_gross DECIMAL(18,2) NOT NULL DEFAULT 0, pension DECIMAL(18,2) NOT NULL DEFAULT 0,
        employer_bpjs DECIMAL(18,2) NOT NULL DEFAULT 0, is_last BIT NOT NULL,
        ter_cat CHAR(1) COLLATE DATABASE_DEFAULT NOT NULL, ptkp DECIMAL(18,2) NOT NULL, factor DECIMAL(9,4) NOT NULL,
        ytd_gross DECIMAL(18,2) NOT NULL DEFAULT 0, ytd_pension DECIMAL(18,2) NOT NULL DEFAULT 0,
        ytd_pph DECIMAL(18,2) NOT NULL DEFAULT 0, months INT NOT NULL DEFAULT 1,
        pkp DECIMAL(18,2) NOT NULL DEFAULT 0, annual_tax DECIMAL(18,2) NOT NULL DEFAULT 0,
        ter_rate DECIMAL(6,2) NOT NULL DEFAULT 0, pph DECIMAL(18,2) NOT NULL DEFAULT 0);

    BEGIN TRAN;

    DELETE FROM dbo.Payroll WHERE status = 'DRAFT' AND period_month = @period_month AND period_year = @period_year; -- detail ikut terhapus (cascade)

    INSERT dbo.Payroll (employee_id, period_month, period_year, basic_salary, generated_by)
    OUTPUT inserted.payroll_id, inserted.employee_id, inserted.basic_salary INTO #new (payroll_id, employee_id, basic)
    SELECT e.employee_id, @period_month, @period_year, e.basic_salary, @generated_by
    FROM dbo.Employees e
    WHERE e.is_active = 1 AND e.employment_status <> 'RESIGN'
      AND e.join_date <= @end AND (e.end_date IS NULL OR e.end_date >= @start)
      AND NOT EXISTS (SELECT 1 FROM dbo.Payroll p WHERE p.employee_id = e.employee_id AND p.period_month = @period_month AND p.period_year = @period_year);

    UPDATE n SET
        wage = dbo.fn_MonthlyWage(n.employee_id, @end),
        emp_status = e.employment_status,
        ptkp_status = e.ptkp_status,
        is_last = CASE WHEN @period_month = 12 OR (e.end_date IS NOT NULL AND e.end_date BETWEEN @start AND @end) THEN 1 ELSE 0 END,
        no_npwp = CASE WHEN ISNULL(e.npwp, '') = '' AND ISNULL(e.nik, '') = '' THEN 1 ELSE 0 END
    FROM #new n JOIN dbo.Employees e ON e.employee_id = n.employee_id;

    -- Gaji pokok
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
    SELECT payroll_id, 'GAJI_POKOK', N'Gaji pokok', NULL, basic FROM #new;

    -- Tunjangan aktif pada periode
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, reference_id, amount)
    SELECT n.payroll_id, 'TUNJANGAN', t.type_name, 'ALLOWANCE', a.allowance_id, a.amount
    FROM #new n
    JOIN dbo.Allowances a ON a.employee_id = n.employee_id
         AND a.effective_from <= @end AND (a.effective_to IS NULL OR a.effective_to >= @start)
    JOIN dbo.AllowanceTypes t ON t.allowance_type_id = a.allowance_type_id AND t.is_active = 1;

    -- THR yang disiapkan untuk periode ini (usp_PrepareThr)
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, reference_id, amount)
    SELECT n.payroll_id, 'TUNJANGAN', CONCAT(N'THR (masa kerja ', h.service_months, N' bulan)'), 'THR', h.thr_id, h.amount
    FROM #new n
    JOIN dbo.ThrPayments h ON h.employee_id = n.employee_id AND h.period_year = @period_year AND h.period_month = @period_month AND h.amount > 0;

    -- Lembur disetujui, belum dibayar, dalam periode
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, reference_id, amount)
    SELECT n.payroll_id, 'LEMBUR', CONCAT(N'Lembur ', FORMAT(o.overtime_date, 'dd/MM/yyyy'), N' (', o.hours, N' jam)'), 'OVERTIME', o.overtime_id, o.amount
    FROM #new n
    JOIN dbo.Overtime o ON o.employee_id = n.employee_id AND o.status = 'APPROVED' AND o.payroll_id IS NULL
         AND o.overtime_date BETWEEN @start AND @end AND o.amount IS NOT NULL AND o.amount > 0;

    -- Potongan alpa
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
    SELECT n.payroll_id, 'POTONGAN', CONCAT(N'Potongan alpa (', x.alpa_days, N' hari)'), 'ATTENDANCE',
           ROUND(n.basic / @workdays * x.alpa_days, 2)
    FROM #new n
    CROSS APPLY (SELECT COUNT(*) AS alpa_days FROM dbo.Attendance a
                 WHERE a.employee_id = n.employee_id AND a.status = 'ALPA' AND a.work_date BETWEEN @start AND @end) x
    WHERE x.alpa_days > 0;

    -- BPJS porsi karyawan (karyawan magang dikecualikan)
    IF @bpjs_on = 1
    BEGIN
        INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
        SELECT payroll_id, 'POTONGAN', CONCAT(N'BPJS Kesehatan (', CAST(@kes_emp AS DECIMAL(9,2)), N'%)'), 'BPJS_KES',
               ROUND((CASE WHEN wage > @kes_cap THEN @kes_cap ELSE wage END) * @kes_emp / 100.0, 0)
        FROM #new WHERE emp_status <> 'MAGANG' AND @kes_emp > 0;

        INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
        SELECT payroll_id, 'POTONGAN', CONCAT(N'BPJS JHT (', CAST(@jht_emp AS DECIMAL(9,2)), N'%)'), 'BPJS_JHT',
               ROUND(wage * @jht_emp / 100.0, 0)
        FROM #new WHERE emp_status <> 'MAGANG' AND @jht_emp > 0;

        INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
        SELECT payroll_id, 'POTONGAN', CONCAT(N'BPJS JP (', CAST(@jp_emp AS DECIMAL(9,2)), N'%)'), 'BPJS_JP',
               ROUND((CASE WHEN wage > @jp_cap THEN @jp_cap ELSE wage END) * @jp_emp / 100.0, 0)
        FROM #new WHERE emp_status <> 'MAGANG' AND @jp_emp > 0;
    END

    -- Cicilan kasbon
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, reference_id, amount)
    SELECT n.payroll_id, 'KASBON', CONCAT(N'Cicilan kasbon #', c.cash_advance_id), 'CASHADVANCE', c.cash_advance_id,
           CASE WHEN c.installment_amount < c.remaining_balance THEN c.installment_amount ELSE c.remaining_balance END
    FROM #new n
    JOIN dbo.CashAdvances c ON c.employee_id = n.employee_id AND c.status = 'BERJALAN' AND c.remaining_balance > 0;

    -- ===================== PPh 21 =====================
    INSERT #tax (payroll_id, employee_id, is_last, ter_cat, ptkp, factor)
    SELECT n.payroll_id, n.employee_id, n.is_last, p.ter_category, p.annual_amount,
           CASE WHEN n.no_npwp = 1 THEN 1 + @surcharge / 100.0 ELSE 1 END
    FROM #new n JOIN dbo.Pph21Ptkp p ON p.ptkp_status = n.ptkp_status;

    -- Penghasilan bruto kena pajak = gaji + tunjangan + THR + lembur - potongan alpa + premi JKK/JKM (dan Kes) yang dibayar perusahaan
    UPDATE t SET
        taxable_gross = ISNULL(d.earn, 0) - ISNULL(d.alpa, 0) + prem.v,
        pension       = ISNULL(d.pension, 0),
        employer_bpjs = er.total
    FROM #tax t
    JOIN #new n ON n.payroll_id = t.payroll_id
    OUTER APPLY (SELECT SUM(CASE WHEN x.component_type IN ('GAJI_POKOK','TUNJANGAN','LEMBUR') THEN x.amount END) AS earn,
                        SUM(CASE WHEN x.component_type = 'POTONGAN' AND x.reference_type = 'ATTENDANCE' THEN x.amount END) AS alpa,
                        SUM(CASE WHEN x.reference_type IN ('BPJS_JHT','BPJS_JP') THEN x.amount END) AS pension
                 FROM dbo.PayrollDetails x WHERE x.payroll_id = t.payroll_id) d
    CROSS APPLY (SELECT CASE WHEN @bpjs_on = 1 AND n.emp_status <> 'MAGANG' THEN 1 ELSE 0 END AS flag) f
    CROSS APPLY (SELECT f.flag * (ROUND(n.wage * (@jkk_er + @jkm_er) / 100.0, 0) * @inc_jkkjkm
                                  + ROUND((CASE WHEN n.wage > @kes_cap THEN @kes_cap ELSE n.wage END) * @kes_er / 100.0, 0) * @inc_kes) AS v) prem
    CROSS APPLY (SELECT f.flag * (ROUND((CASE WHEN n.wage > @kes_cap THEN @kes_cap ELSE n.wage END) * @kes_er / 100.0, 0)
                                  + ROUND(n.wage * @jht_er / 100.0, 0)
                                  + ROUND((CASE WHEN n.wage > @jp_cap THEN @jp_cap ELSE n.wage END) * @jp_er / 100.0, 0)
                                  + ROUND(n.wage * (@jkk_er + @jkm_er) / 100.0, 0)) AS total) er;

    -- Masa pajak terakhir: akumulasi setahun dari penggajian bulan lain pada tahun yang sama
    UPDATE t SET
        ytd_gross    = t.taxable_gross + ISNULL(h.g, 0),
        ytd_pension  = t.pension + ISNULL(h.pe, 0),
        ytd_pph      = ISNULL(h.pp, 0),
        months       = 1 + ISNULL(h.c, 0)
    FROM #tax t
    OUTER APPLY (SELECT SUM(p.taxable_gross) AS g, SUM(p.employee_pension_contrib) AS pe, SUM(p.pph21) AS pp, COUNT(*) AS c
                 FROM dbo.Payroll p
                 WHERE p.employee_id = t.employee_id AND p.period_year = @period_year AND p.period_month <> @period_month) h
    WHERE t.is_last = 1;

    -- PKP setahun = bruto - biaya jabatan (5%, maks per bulan) - iuran pensiun/JHT - PTKP; dibulatkan ke bawah ribuan
    UPDATE t SET pkp = CASE WHEN x.v > 0 THEN FLOOR(x.v / 1000.0) * 1000 ELSE 0 END
    FROM #tax t
    CROSS APPLY (SELECT t.ytd_gross
                        - (CASE WHEN 0.05 * t.ytd_gross < @bj_max * t.months THEN 0.05 * t.ytd_gross ELSE @bj_max * t.months END)
                        - t.ytd_pension - t.ptkp AS v) x
    WHERE t.is_last = 1;

    UPDATE t SET annual_tax = ISNULL(b.tax, 0)
    FROM #tax t
    OUTER APPLY (SELECT SUM(s.slice * s.rate_pct / 100.0) AS tax
                 FROM (SELECT br.rate_pct,
                              CASE WHEN t.pkp > br.lower_limit
                                   THEN (CASE WHEN br.upper_limit IS NULL OR t.pkp < br.upper_limit THEN t.pkp ELSE br.upper_limit END) - br.lower_limit
                                   ELSE 0 END AS slice
                       FROM dbo.Pph21Brackets br) s) b
    WHERE t.is_last = 1;

    UPDATE t SET
        ter_rate = ISNULL(r.rate_pct, 0),
        pph = CASE WHEN t.is_last = 1 THEN ROUND(t.annual_tax * t.factor, 0) - t.ytd_pph
                   ELSE ROUND(t.taxable_gross * ISNULL(r.rate_pct, 0) / 100.0 * t.factor, 0) END
    FROM #tax t
    OUTER APPLY (SELECT TOP 1 tr.rate_pct FROM dbo.Pph21TerRates tr
                 WHERE tr.ter_category = t.ter_cat AND (tr.upper_limit IS NULL OR t.taxable_gross <= tr.upper_limit)
                 ORDER BY tr.seq) r;

    IF @pph_on = 0 UPDATE #tax SET pph = 0;

    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
    SELECT payroll_id, 'POTONGAN',
           CASE WHEN is_last = 1 THEN N'PPh 21 (penghitungan setahun, masa pajak terakhir)'
                ELSE CONCAT(N'PPh 21 (TER ', CAST(ter_rate AS NVARCHAR(10)), N'%)') END,
           'PPH21', pph
    FROM #tax WHERE pph > 0;

    -- Lebih potong pada masa pajak terakhir: dikembalikan kepada karyawan
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
    SELECT payroll_id, 'TUNJANGAN', N'Kelebihan potong PPh 21 (dikembalikan)', 'PPH21', -pph
    FROM #tax WHERE pph < 0;

    UPDATE p SET taxable_gross = t.taxable_gross, pph21 = t.pph,
                 employee_pension_contrib = t.pension, employer_bpjs = t.employer_bpjs
    FROM dbo.Payroll p JOIN #tax t ON t.payroll_id = p.payroll_id;

    -- Rekap total
    UPDATE p SET
        total_allowance   = ISNULL(s.allow, 0),
        total_overtime    = ISNULL(s.ot, 0),
        total_deduction   = ISNULL(s.ded, 0),
        total_cashadvance = ISNULL(s.ca, 0)
    FROM dbo.Payroll p
    JOIN #new n ON n.payroll_id = p.payroll_id
    OUTER APPLY (SELECT
            SUM(CASE WHEN component_type = 'TUNJANGAN' THEN amount END) AS allow,
            SUM(CASE WHEN component_type = 'LEMBUR'    THEN amount END) AS ot,
            SUM(CASE WHEN component_type = 'POTONGAN'  THEN amount END) AS ded,
            SUM(CASE WHEN component_type = 'KASBON'    THEN amount END) AS ca
        FROM dbo.PayrollDetails d WHERE d.payroll_id = p.payroll_id) s;

    -- Gaji bersih tidak boleh negatif: tandai agar dicek manual
    UPDATE dbo.Payroll SET notes = N'PERIKSA: gaji bersih negatif'
    WHERE payroll_id IN (SELECT payroll_id FROM #new) AND net_salary < 0;

    INSERT dbo.AuditLogs (user_id, action_type, entity_name, entity_id, description)
    VALUES (@generated_by, 'PAYROLL_GENERATE', 'Payroll', CONCAT(@period_year, '-', RIGHT('0' + CAST(@period_month AS VARCHAR(2)), 2)),
            CONCAT(N'Hitung gaji periode ', @period_month, N'/', @period_year, N': ', (SELECT COUNT(*) FROM #new), N' karyawan'));

    COMMIT;
    SELECT COUNT(*) AS employees_generated FROM #new;
END
GO

/* ---------------------------------------------------------------------
   8. VERSI SKEMA
   --------------------------------------------------------------------- */
IF COL_LENGTH(N'dbo.Employees', N'ptkp_status') IS NOT NULL
   AND COL_LENGTH(N'dbo.Overtime', N'day_type') IS NOT NULL
   AND COL_LENGTH(N'dbo.Overtime', N'minutes_total') IS NOT NULL
   AND COL_LENGTH(N'dbo.Overtime', N'hours') IS NOT NULL
   AND COL_LENGTH(N'dbo.Payroll', N'pph21') IS NOT NULL
   AND OBJECT_ID(N'dbo.ThrPayments', N'U') IS NOT NULL
   AND OBJECT_ID(N'dbo.Pph21TerRates', N'U') IS NOT NULL
   AND OBJECT_ID(N'dbo.PublicHolidays', N'U') IS NOT NULL
   AND OBJECT_ID(N'dbo.usp_GeneratePayroll', N'P') IS NOT NULL
   AND OBJECT_ID(N'dbo.usp_PrepareThr', N'P') IS NOT NULL
   AND OBJECT_ID(N'dbo.usp_ReviewOvertime', N'P') IS NOT NULL
BEGIN
    INSERT dbo.SchemaMigrations (version, description) VALUES (N'0.6.0', N'Kepatuhan: PPh 21 TER, BPJS, lembur bertingkat, THR, status PTKP');
    PRINT N'MIGRASI 0.6.0 SELESAI DAN LENGKAP.';
END
ELSE
    RAISERROR (N'Migrasi 0.6.0 BELUM lengkap. Baca pesan error merah di atas, perbaiki, lalu jalankan skrip ini lagi.', 16, 1);
GO

/* Verifikasi cepat (jalankan manual) */
SELECT version, description, applied_at FROM dbo.SchemaMigrations ORDER BY migration_id;
SELECT ter_category, COUNT(*) AS lapisan FROM dbo.Pph21TerRates GROUP BY ter_category ORDER BY ter_category;   -- harapan: A 44, B 40, C 41
GO
