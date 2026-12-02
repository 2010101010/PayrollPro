/* =====================================================================
   PayrollPro - HOTFIX 004: collation conflict pada dbo.usp_GeneratePayroll (error 468)
   Penyebab: tabel sementara (#new, #tax) memakai collation tempdb, bukan collation database.
   Aman dijalankan ulang (CREATE OR ALTER). Tidak mengubah/menghapus data.
   Jalankan di SSMS pada database PayrollPro.
   ===================================================================== */
USE PayrollPro;
GO
SET ANSI_NULLS ON;
SET QUOTED_IDENTIFIER ON;
GO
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
PRINT N'Hotfix 004 selesai: usp_GeneratePayroll diperbarui.';
GO
