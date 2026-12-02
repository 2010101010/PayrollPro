/* PayrollPro v0.7.1 - verifikasi hasil pindaian QR (hanya SELECT, aman dijalankan kapan saja).
   Ganti @code dengan kode karyawan yang diuji, mis. EMP-QR-TEST-001. */
USE PayrollPro;
GO
DECLARE @code VARCHAR(20) = 'EMP-QR-TEST-001';

-- 1) Token QR yang dipakai untuk gambar QR (harus sama dengan isi QR di layar)
SELECT employee_id, employee_code, full_name, CAST(qr_token AS VARCHAR(36)) AS qr_token, is_active, employment_status
FROM dbo.Employees WHERE employee_code = @code;

-- 2) Ringkasan absensi hari ini (satu baris per karyawan per hari: UQ_Attendance_Emp_Date)
SELECT a.attendance_id, e.employee_code, e.full_name, a.work_date, a.check_in, a.check_out,
       a.status, a.late_minutes, a.early_leave_minutes, a.method
FROM dbo.Attendance a JOIN dbo.Employees e ON e.employee_id = a.employee_id
WHERE e.employee_code = @code AND a.work_date = CAST(GETDATE() AS DATE);

-- 3) Jejak pindaian (IN lalu OUT) beserta asal perangkat
SELECT l.log_id, l.attendance_id, e.full_name, l.log_type, l.log_time, l.method, l.source,
       CAST(l.qr_token AS VARCHAR(36)) AS qr_token, l.device_info, l.ip_address
FROM dbo.AttendanceLogs l JOIN dbo.Employees e ON e.employee_id = l.employee_id
WHERE e.employee_code = @code AND l.log_time >= CAST(GETDATE() AS DATE)
ORDER BY l.log_time;

-- 4) Konsistensi: setiap log harus menunjuk Attendance yang ada, dan tidak ada baris ganda per hari
SELECT 'LOG_TANPA_ATTENDANCE' AS cek, COUNT(*) AS jumlah FROM dbo.AttendanceLogs WHERE attendance_id IS NULL AND method = 'QR'
UNION ALL
SELECT 'ATTENDANCE_GANDA', COUNT(*) FROM (SELECT employee_id, work_date FROM dbo.Attendance GROUP BY employee_id, work_date HAVING COUNT(*) > 1) x;
GO
