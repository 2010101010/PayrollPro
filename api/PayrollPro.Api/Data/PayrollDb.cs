using Microsoft.EntityFrameworkCore;

namespace PayrollPro.Api.Data;

public class PayrollDb(DbContextOptions<PayrollDb> options) : DbContext(options)
{
    public DbSet<Employee> Employees => Set<Employee>();
    public DbSet<Attendance> Attendance => Set<Attendance>();
    public DbSet<AttendanceLog> AttendanceLogs => Set<AttendanceLog>();
    public DbSet<CompanySetting> CompanySettings => Set<CompanySetting>();
    public DbSet<Department> Departments => Set<Department>();
    public DbSet<Position> Positions => Set<Position>();
    public DbSet<DailyQr> DailyQrs => Set<DailyQr>();

    protected override void OnModelCreating(ModelBuilder b)
    {
        b.Entity<Employee>(e =>
        {
            e.ToTable("Employees");
            e.HasKey(x => x.EmployeeId);
            e.Property(x => x.EmployeeId).HasColumnName("employee_id");
            e.Property(x => x.EmployeeCode).HasColumnName("employee_code");
            e.Property(x => x.FullName).HasColumnName("full_name");
            e.Property(x => x.DepartmentId).HasColumnName("department_id");
            e.Property(x => x.PositionId).HasColumnName("position_id");
            e.Property(x => x.EmploymentStatus).HasColumnName("employment_status");
            e.Property(x => x.QrToken).HasColumnName("qr_token");
            e.Property(x => x.IsActive).HasColumnName("is_active");
        });

        b.Entity<Attendance>(e =>
        {
            // Tabel punya trigger updated_at: wajib dideklarasikan agar EF tidak memakai klausa OUTPUT.
            e.ToTable("Attendance", t => t.HasTrigger("trg_Attendance_UpdatedAt"));
            e.HasKey(x => x.AttendanceId);
            e.Property(x => x.AttendanceId).HasColumnName("attendance_id");
            e.Property(x => x.EmployeeId).HasColumnName("employee_id");
            e.Property(x => x.WorkDate).HasColumnName("work_date").HasColumnType("date");
            e.Property(x => x.CheckIn).HasColumnName("check_in").HasColumnType("datetime2(0)");
            e.Property(x => x.CheckOut).HasColumnName("check_out").HasColumnType("datetime2(0)");
            e.Property(x => x.Status).HasColumnName("status");
            e.Property(x => x.LateMinutes).HasColumnName("late_minutes");
            e.Property(x => x.EarlyLeaveMinutes).HasColumnName("early_leave_minutes");
            e.Property(x => x.Method).HasColumnName("method");
        });

        b.Entity<AttendanceLog>(e =>
        {
            e.ToTable("AttendanceLogs");
            e.HasKey(x => x.LogId);
            e.Property(x => x.LogId).HasColumnName("log_id");
            e.Property(x => x.AttendanceId).HasColumnName("attendance_id");
            e.Property(x => x.EmployeeId).HasColumnName("employee_id");
            e.Property(x => x.LogTime).HasColumnName("log_time").HasColumnType("datetime2(0)");
            e.Property(x => x.LogType).HasColumnName("log_type");
            e.Property(x => x.Method).HasColumnName("method");
            e.Property(x => x.Source).HasColumnName("source").HasMaxLength(20).IsUnicode(false);
            e.Property(x => x.QrToken).HasColumnName("qr_token");
            e.Property(x => x.DeviceInfo).HasColumnName("device_info");
            e.Property(x => x.IpAddress).HasColumnName("ip_address");
        });

        b.Entity<DailyQr>(e =>
        {
            e.ToTable("DailyQr");
            e.HasKey(x => x.QrDate);
            e.Property(x => x.QrDate).HasColumnName("qr_date").HasColumnType("date");
            e.Property(x => x.Token).HasColumnName("token");
            e.Property(x => x.CreatedAt).HasColumnName("created_at").HasColumnType("datetime2(0)").ValueGeneratedOnAdd();
        });

        b.Entity<Department>(e =>
        {
            e.ToTable("Departments");
            e.HasKey(x => x.DepartmentId);
            e.Property(x => x.DepartmentId).HasColumnName("department_id");
            e.Property(x => x.DepartmentName).HasColumnName("department_name");
        });

        b.Entity<Position>(e =>
        {
            e.ToTable("Positions");
            e.HasKey(x => x.PositionId);
            e.Property(x => x.PositionId).HasColumnName("position_id");
            e.Property(x => x.PositionName).HasColumnName("position_name");
        });

        b.Entity<CompanySetting>(e =>
        {
            e.ToTable("CompanySettings");
            e.HasKey(x => x.SettingId);
            e.Property(x => x.SettingId).HasColumnName("setting_id");
            e.Property(x => x.SettingKey).HasColumnName("setting_key");
            e.Property(x => x.SettingValue).HasColumnName("setting_value");
        });
    }
}
