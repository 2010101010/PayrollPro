/* PayrollPro v0.8.0 - verifikasi QR harian. Hanya SELECT, tidak mengubah data. */
USE PayrollPro;
GO
PRINT '1) QR harian hari ini (isi QR = PPD:<token>)';
SELECT qr_date, CONCAT('PPD:', LOWER(CAST(token AS VARCHAR(36)))) AS isi_qr, created_at
FROM dbo.DailyQr WHERE qr_date = CAST(GETDATE() AS DATE);

PRINT '2) Absensi hari ini';
SELECT e.employee_code, e.full_name, a.work_date, a.check_in, a.check_out, a.status, a.late_minutes, a.early_leave_minutes, a.method
FROM dbo.Attendance a JOIN dbo.Employees e ON e.employee_id = a.employee_id
WHERE a.work_date = CAST(GETDATE() AS DATE) ORDER BY a.check_in DESC;

PRINT '3) Log scan hari ini (source DAILY_* = lewat QR harian)';
SELECT TOP 50 l.log_id, e.employee_code, e.full_name, l.log_time, l.log_type, l.method, l.source, l.device_info, l.ip_address
FROM dbo.AttendanceLogs l JOIN dbo.Employees e ON e.employee_id = l.employee_id
WHERE l.log_time >= CAST(GETDATE() AS DATE) ORDER BY l.log_time DESC;
GO
