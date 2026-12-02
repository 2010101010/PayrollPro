namespace PayrollPro.Api.Data;

// Pemetaan database-first ke tabel PayrollPro yang sudah ada (tidak ada migrasi EF; skema tidak diubah).

public class Employee
{
    public int EmployeeId { get; set; }
    public string EmployeeCode { get; set; } = "";
    public string FullName { get; set; } = "";
    public int DepartmentId { get; set; }
    public int PositionId { get; set; }
    public string EmploymentStatus { get; set; } = "";
    public Guid QrToken { get; set; }
    public bool IsActive { get; set; }
}

public class Attendance
{
    public long AttendanceId { get; set; }
    public int EmployeeId { get; set; }
    public DateOnly WorkDate { get; set; }
    public DateTime? CheckIn { get; set; }
    public DateTime? CheckOut { get; set; }
    public string Status { get; set; } = "HADIR";
    public int LateMinutes { get; set; }
    public int EarlyLeaveMinutes { get; set; }
    public string Method { get; set; } = "QR";
}

public class AttendanceLog
{
    public long LogId { get; set; }
    public long? AttendanceId { get; set; }
    public int EmployeeId { get; set; }
    public DateTime LogTime { get; set; }
    public string LogType { get; set; } = "IN";   // IN | OUT
    public string Method { get; set; } = "QR";
    public string Source { get; set; } = "QR_UNKNOWN";
    public Guid? QrToken { get; set; }
    public string? DeviceInfo { get; set; }
    public string? IpAddress { get; set; }
}

public class CompanySetting
{
    public int SettingId { get; set; }
    public string SettingKey { get; set; } = "";
    public string? SettingValue { get; set; }
}

public class Department
{
    public int DepartmentId { get; set; }
    public string DepartmentName { get; set; } = "";
}

public class Position
{
    public int PositionId { get; set; }
    public string PositionName { get; set; } = "";
}

public class DailyQr
{
    public DateOnly QrDate { get; set; }
    public Guid Token { get; set; }
    public DateTime CreatedAt { get; set; }
}
