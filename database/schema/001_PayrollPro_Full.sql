/* =====================================================================
   PayrollPro - Skrip Database Lengkap (Microsoft SQL Server 2016+)
   Isi   : database, tabel, relasi, constraint, index, trigger updated_at,
           stored procedure (lembur, penggajian, pengumuman), data awal.
   Sifat : idempotent (aman dijalankan ulang).
   Catatan:
   - Akun admin awal dibuat dengan password_hash = 'SETUP_REQUIRED'.
     Aplikasi/backend WAJIB menolak login dengan nilai itu dan memaksa
     pengaturan password pertama kali (hash Argon2id/PBKDF2 dibuat di
     aplikasi, bukan di SQL).
   - Semua waktu disimpan UTC (SYSUTCDATETIME()).
   - PPh 21 belum dihitung di prosedur penggajian (lihat catatan di bawah).
   ===================================================================== */

SET NOCOUNT ON;
GO

IF DB_ID(N'PayrollPro') IS NULL
BEGIN
    CREATE DATABASE PayrollPro COLLATE Latin1_General_CI_AS;
END
GO

USE PayrollPro;
GO

/* ---------------------------------------------------------------------
   0. VERSI SKEMA (dasar database migration)
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.SchemaMigrations', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.SchemaMigrations (
        migration_id   INT IDENTITY(1,1) CONSTRAINT PK_SchemaMigrations PRIMARY KEY,
        version        NVARCHAR(20)  NOT NULL CONSTRAINT UQ_SchemaMigrations_version UNIQUE,
        description    NVARCHAR(200) NOT NULL,
        applied_at     DATETIME2(0)  NOT NULL CONSTRAINT DF_SchemaMigrations_applied DEFAULT SYSUTCDATETIME()
    );
END
GO

/* ---------------------------------------------------------------------
   1. ROLE, PERMISSION, ROLEPERMISSION
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.Roles', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Roles (
        role_id     INT IDENTITY(1,1) CONSTRAINT PK_Roles PRIMARY KEY,
        role_code   VARCHAR(30)   NOT NULL CONSTRAINT UQ_Roles_code UNIQUE,
        role_name   NVARCHAR(60)  NOT NULL,
        description NVARCHAR(200) NULL,
        created_at  DATETIME2(0)  NOT NULL CONSTRAINT DF_Roles_created DEFAULT SYSUTCDATETIME(),
        updated_at  DATETIME2(0)  NOT NULL CONSTRAINT DF_Roles_updated DEFAULT SYSUTCDATETIME()
    );
END
GO

IF OBJECT_ID(N'dbo.Permissions', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Permissions (
        permission_id   INT IDENTITY(1,1) CONSTRAINT PK_Permissions PRIMARY KEY,
        permission_code VARCHAR(60)   NOT NULL CONSTRAINT UQ_Permissions_code UNIQUE,
        module          NVARCHAR(40)  NOT NULL,
        description     NVARCHAR(200) NULL,
        created_at      DATETIME2(0)  NOT NULL CONSTRAINT DF_Permissions_created DEFAULT SYSUTCDATETIME(),
        updated_at      DATETIME2(0)  NOT NULL CONSTRAINT DF_Permissions_updated DEFAULT SYSUTCDATETIME()
    );
END
GO

IF OBJECT_ID(N'dbo.RolePermissions', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.RolePermissions (
        role_id       INT NOT NULL,
        permission_id INT NOT NULL,
        created_at    DATETIME2(0) NOT NULL CONSTRAINT DF_RolePermissions_created DEFAULT SYSUTCDATETIME(),
        CONSTRAINT PK_RolePermissions PRIMARY KEY (role_id, permission_id),
        CONSTRAINT FK_RolePermissions_Role FOREIGN KEY (role_id) REFERENCES dbo.Roles(role_id) ON DELETE CASCADE,
        CONSTRAINT FK_RolePermissions_Permission FOREIGN KEY (permission_id) REFERENCES dbo.Permissions(permission_id) ON DELETE CASCADE
    );
END
GO

/* ---------------------------------------------------------------------
   2. DEPARTEMEN, JABATAN, KARYAWAN
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.Departments', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Departments (
        department_id   INT IDENTITY(1,1) CONSTRAINT PK_Departments PRIMARY KEY,
        department_code VARCHAR(20)   NOT NULL CONSTRAINT UQ_Departments_code UNIQUE,
        department_name NVARCHAR(100) NOT NULL CONSTRAINT UQ_Departments_name UNIQUE,
        description     NVARCHAR(250) NULL,
        is_active       BIT NOT NULL CONSTRAINT DF_Departments_active DEFAULT 1,
        created_at      DATETIME2(0) NOT NULL CONSTRAINT DF_Departments_created DEFAULT SYSUTCDATETIME(),
        updated_at      DATETIME2(0) NOT NULL CONSTRAINT DF_Departments_updated DEFAULT SYSUTCDATETIME()
    );
END
GO

IF OBJECT_ID(N'dbo.Positions', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Positions (
        position_id   INT IDENTITY(1,1) CONSTRAINT PK_Positions PRIMARY KEY,
        position_code VARCHAR(20)   NOT NULL CONSTRAINT UQ_Positions_code UNIQUE,
        position_name NVARCHAR(100) NOT NULL,
        department_id INT NULL,
        description   NVARCHAR(250) NULL,
        is_active     BIT NOT NULL CONSTRAINT DF_Positions_active DEFAULT 1,
        created_at    DATETIME2(0) NOT NULL CONSTRAINT DF_Positions_created DEFAULT SYSUTCDATETIME(),
        updated_at    DATETIME2(0) NOT NULL CONSTRAINT DF_Positions_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Positions_Department FOREIGN KEY (department_id) REFERENCES dbo.Departments(department_id),
        INDEX IX_Positions_Department NONCLUSTERED (department_id)
    );
END
GO

IF OBJECT_ID(N'dbo.Employees', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Employees (
        employee_id       INT IDENTITY(1,1) CONSTRAINT PK_Employees PRIMARY KEY,
        employee_code     VARCHAR(20)   NOT NULL CONSTRAINT UQ_Employees_code UNIQUE,
        full_name         NVARCHAR(150) NOT NULL,
        nik               VARCHAR(20)   NULL,
        gender            CHAR(1)       NULL CONSTRAINT CK_Employees_gender CHECK (gender IN ('L','P')),
        birth_date        DATE          NULL,
        phone             VARCHAR(25)   NULL,
        email             NVARCHAR(150) NULL,
        address           NVARCHAR(300) NULL,
        department_id     INT NOT NULL,
        position_id       INT NOT NULL,
        employment_status VARCHAR(15)   NOT NULL CONSTRAINT DF_Employees_status DEFAULT 'TETAP'
            CONSTRAINT CK_Employees_status CHECK (employment_status IN ('TETAP','KONTRAK','MAGANG','HARIAN','RESIGN')),
        join_date         DATE          NOT NULL,
        end_date          DATE          NULL,
        basic_salary      DECIMAL(18,2) NOT NULL CONSTRAINT CK_Employees_salary CHECK (basic_salary >= 0),
        bank_name         NVARCHAR(60)  NULL,
        bank_account      VARCHAR(40)   NULL,
        npwp              VARCHAR(25)   NULL,
        qr_token          UNIQUEIDENTIFIER NOT NULL CONSTRAINT DF_Employees_qr DEFAULT NEWID(),
        is_active         BIT NOT NULL CONSTRAINT DF_Employees_active DEFAULT 1,
        created_at        DATETIME2(0) NOT NULL CONSTRAINT DF_Employees_created DEFAULT SYSUTCDATETIME(),
        updated_at        DATETIME2(0) NOT NULL CONSTRAINT DF_Employees_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Employees_Department FOREIGN KEY (department_id) REFERENCES dbo.Departments(department_id),
        CONSTRAINT FK_Employees_Position   FOREIGN KEY (position_id)   REFERENCES dbo.Positions(position_id),
        CONSTRAINT CK_Employees_dates CHECK (end_date IS NULL OR end_date >= join_date),
        INDEX UX_Employees_qr UNIQUE NONCLUSTERED (qr_token),
        INDEX UX_Employees_nik UNIQUE NONCLUSTERED (nik) WHERE nik IS NOT NULL,
        INDEX IX_Employees_Name NONCLUSTERED (full_name),
        INDEX IX_Employees_Dept_Pos NONCLUSTERED (department_id, position_id),
        INDEX IX_Employees_Active NONCLUSTERED (is_active, employment_status)
    );
END
GO

/* ---------------------------------------------------------------------
   3. PENGGUNA & SESI
   Status akun: PENDING (default registrasi) -> APPROVED / REJECTED.
   PENDING, REJECTED, INACTIVE tidak boleh login (dicek di backend).
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.Users', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Users (
        user_id              INT IDENTITY(1,1) CONSTRAINT PK_Users PRIMARY KEY,
        username             NVARCHAR(50)  NOT NULL CONSTRAINT UQ_Users_username UNIQUE,
        password_hash        NVARCHAR(255) NOT NULL,  -- string terenkode lengkap (algoritma$param$salt$hash)
        full_name            NVARCHAR(150) NOT NULL,
        email                NVARCHAR(150) NULL,
        phone                VARCHAR(25)   NULL,
        role_id              INT NOT NULL,
        employee_id          INT NULL,
        account_status       VARCHAR(10) NOT NULL CONSTRAINT DF_Users_status DEFAULT 'PENDING'
            CONSTRAINT CK_Users_status CHECK (account_status IN ('PENDING','APPROVED','REJECTED','INACTIVE')),
        must_change_password BIT NOT NULL CONSTRAINT DF_Users_mcp DEFAULT 0,
        failed_login_count   INT NOT NULL CONSTRAINT DF_Users_failed DEFAULT 0,
        locked_until         DATETIME2(0) NULL,
        last_login_at        DATETIME2(0) NULL,
        approved_by          INT NULL,
        approved_at          DATETIME2(0) NULL,
        rejection_reason     NVARCHAR(250) NULL,
        created_at           DATETIME2(0) NOT NULL CONSTRAINT DF_Users_created DEFAULT SYSUTCDATETIME(),
        updated_at           DATETIME2(0) NOT NULL CONSTRAINT DF_Users_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Users_Role     FOREIGN KEY (role_id)     REFERENCES dbo.Roles(role_id),
        CONSTRAINT FK_Users_Employee FOREIGN KEY (employee_id) REFERENCES dbo.Employees(employee_id),
        CONSTRAINT FK_Users_ApprovedBy FOREIGN KEY (approved_by) REFERENCES dbo.Users(user_id),
        INDEX UX_Users_Employee UNIQUE NONCLUSTERED (employee_id) WHERE employee_id IS NOT NULL,
        INDEX UX_Users_Email UNIQUE NONCLUSTERED (email) WHERE email IS NOT NULL,
        INDEX IX_Users_Status NONCLUSTERED (account_status, role_id)
    );
END
GO

IF OBJECT_ID(N'dbo.UserSessions', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.UserSessions (
        session_id   BIGINT IDENTITY(1,1) CONSTRAINT PK_UserSessions PRIMARY KEY,
        user_id      INT NOT NULL,
        token_hash   CHAR(64) NOT NULL,   -- SHA-256 dari token sesi; token asli tidak disimpan
        ip_address   VARCHAR(45) NULL,
        device_info  NVARCHAR(200) NULL,
        created_at   DATETIME2(0) NOT NULL CONSTRAINT DF_UserSessions_created DEFAULT SYSUTCDATETIME(),
        expires_at   DATETIME2(0) NOT NULL,
        last_seen_at DATETIME2(0) NULL,
        revoked_at   DATETIME2(0) NULL,
        CONSTRAINT FK_UserSessions_User FOREIGN KEY (user_id) REFERENCES dbo.Users(user_id) ON DELETE CASCADE,
        INDEX UX_UserSessions_Token UNIQUE NONCLUSTERED (token_hash),
        INDEX IX_UserSessions_User NONCLUSTERED (user_id, expires_at)
    );
END
GO

/* ---------------------------------------------------------------------
   4. ABSENSI
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.Attendance', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Attendance (
        attendance_id      BIGINT IDENTITY(1,1) CONSTRAINT PK_Attendance PRIMARY KEY,
        employee_id        INT NOT NULL,
        work_date          DATE NOT NULL,
        check_in           DATETIME2(0) NULL,
        check_out          DATETIME2(0) NULL,
        status             VARCHAR(15) NOT NULL CONSTRAINT DF_Attendance_status DEFAULT 'HADIR'
            CONSTRAINT CK_Attendance_status CHECK (status IN ('HADIR','TERLAMBAT','PULANG_CEPAT','IZIN','SAKIT','CUTI','ALPA')),
        late_minutes       INT NOT NULL CONSTRAINT DF_Attendance_late DEFAULT 0 CONSTRAINT CK_Attendance_late CHECK (late_minutes >= 0),
        early_leave_minutes INT NOT NULL CONSTRAINT DF_Attendance_early DEFAULT 0 CONSTRAINT CK_Attendance_early CHECK (early_leave_minutes >= 0),
        method             VARCHAR(10) NOT NULL CONSTRAINT DF_Attendance_method DEFAULT 'QR'
            CONSTRAINT CK_Attendance_method CHECK (method IN ('QR','MANUAL')),
        notes              NVARCHAR(250) NULL,
        created_by         INT NULL,
        created_at         DATETIME2(0) NOT NULL CONSTRAINT DF_Attendance_created DEFAULT SYSUTCDATETIME(),
        updated_at         DATETIME2(0) NOT NULL CONSTRAINT DF_Attendance_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Attendance_Employee FOREIGN KEY (employee_id) REFERENCES dbo.Employees(employee_id),
        CONSTRAINT FK_Attendance_CreatedBy FOREIGN KEY (created_by) REFERENCES dbo.Users(user_id),
        CONSTRAINT UQ_Attendance_Emp_Date UNIQUE (employee_id, work_date),
        CONSTRAINT CK_Attendance_times CHECK (check_out IS NULL OR check_in IS NULL OR check_out >= check_in),
        INDEX IX_Attendance_Date NONCLUSTERED (work_date, status)
    );
END
GO

IF OBJECT_ID(N'dbo.AttendanceLogs', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.AttendanceLogs (
        log_id        BIGINT IDENTITY(1,1) CONSTRAINT PK_AttendanceLogs PRIMARY KEY,
        attendance_id BIGINT NULL,
        employee_id   INT NOT NULL,
        log_time      DATETIME2(0) NOT NULL CONSTRAINT DF_AttendanceLogs_time DEFAULT SYSUTCDATETIME(),
        log_type      VARCHAR(3) NOT NULL CONSTRAINT CK_AttendanceLogs_type CHECK (log_type IN ('IN','OUT')),
        method        VARCHAR(10) NOT NULL CONSTRAINT CK_AttendanceLogs_method CHECK (method IN ('QR','MANUAL')),
        qr_token      UNIQUEIDENTIFIER NULL,
        device_info   NVARCHAR(200) NULL,
        ip_address    VARCHAR(45) NULL,
        created_at    DATETIME2(0) NOT NULL CONSTRAINT DF_AttendanceLogs_created DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_AttendanceLogs_Attendance FOREIGN KEY (attendance_id) REFERENCES dbo.Attendance(attendance_id),
        CONSTRAINT FK_AttendanceLogs_Employee   FOREIGN KEY (employee_id)   REFERENCES dbo.Employees(employee_id),
        INDEX IX_AttendanceLogs_Emp_Time NONCLUSTERED (employee_id, log_time)
    );
END
GO

/* ---------------------------------------------------------------------
   5. PENGGAJIAN (dibuat sebelum Overtime karena Overtime menunjuk Payroll)
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.Payroll', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Payroll (
        payroll_id      BIGINT IDENTITY(1,1) CONSTRAINT PK_Payroll PRIMARY KEY,
        employee_id     INT NOT NULL,
        period_month    TINYINT  NOT NULL CONSTRAINT CK_Payroll_month CHECK (period_month BETWEEN 1 AND 12),
        period_year     SMALLINT NOT NULL CONSTRAINT CK_Payroll_year  CHECK (period_year BETWEEN 2000 AND 2100),
        basic_salary    DECIMAL(18,2) NOT NULL DEFAULT 0 CONSTRAINT CK_Payroll_basic CHECK (basic_salary >= 0),
        total_allowance DECIMAL(18,2) NOT NULL DEFAULT 0 CONSTRAINT CK_Payroll_allow CHECK (total_allowance >= 0),
        total_overtime  DECIMAL(18,2) NOT NULL DEFAULT 0 CONSTRAINT CK_Payroll_ot    CHECK (total_overtime >= 0),
        total_deduction DECIMAL(18,2) NOT NULL DEFAULT 0 CONSTRAINT CK_Payroll_ded   CHECK (total_deduction >= 0),
        total_cashadvance DECIMAL(18,2) NOT NULL DEFAULT 0 CONSTRAINT CK_Payroll_ca  CHECK (total_cashadvance >= 0),
        gross_salary AS (basic_salary + total_allowance + total_overtime) PERSISTED,
        net_salary   AS (basic_salary + total_allowance + total_overtime - total_deduction - total_cashadvance) PERSISTED,
        status          VARCHAR(10) NOT NULL CONSTRAINT DF_Payroll_status DEFAULT 'DRAFT'
            CONSTRAINT CK_Payroll_status CHECK (status IN ('DRAFT','FINALIZED','PAID')),
        generated_by    INT NULL,
        generated_at    DATETIME2(0) NOT NULL CONSTRAINT DF_Payroll_generated DEFAULT SYSUTCDATETIME(),
        finalized_at    DATETIME2(0) NULL,
        paid_at         DATETIME2(0) NULL,
        notes           NVARCHAR(250) NULL,
        created_at      DATETIME2(0) NOT NULL CONSTRAINT DF_Payroll_created DEFAULT SYSUTCDATETIME(),
        updated_at      DATETIME2(0) NOT NULL CONSTRAINT DF_Payroll_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Payroll_Employee FOREIGN KEY (employee_id) REFERENCES dbo.Employees(employee_id),
        CONSTRAINT FK_Payroll_GeneratedBy FOREIGN KEY (generated_by) REFERENCES dbo.Users(user_id),
        CONSTRAINT UQ_Payroll_Emp_Period UNIQUE (employee_id, period_year, period_month),
        INDEX IX_Payroll_Period NONCLUSTERED (period_year, period_month, status)
    );
END
GO

IF OBJECT_ID(N'dbo.PayrollDetails', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.PayrollDetails (
        detail_id      BIGINT IDENTITY(1,1) CONSTRAINT PK_PayrollDetails PRIMARY KEY,
        payroll_id     BIGINT NOT NULL,
        component_type VARCHAR(15) NOT NULL
            CONSTRAINT CK_PayrollDetails_type CHECK (component_type IN ('GAJI_POKOK','TUNJANGAN','LEMBUR','POTONGAN','KASBON')),
        description    NVARCHAR(200) NOT NULL,
        reference_type VARCHAR(20) NULL,   -- ALLOWANCE | OVERTIME | CASHADVANCE | ATTENDANCE | SETTING
        reference_id   BIGINT NULL,
        amount         DECIMAL(18,2) NOT NULL CONSTRAINT CK_PayrollDetails_amount CHECK (amount >= 0),
        created_at     DATETIME2(0) NOT NULL CONSTRAINT DF_PayrollDetails_created DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_PayrollDetails_Payroll FOREIGN KEY (payroll_id) REFERENCES dbo.Payroll(payroll_id) ON DELETE CASCADE,
        INDEX IX_PayrollDetails_Payroll NONCLUSTERED (payroll_id, component_type)
    );
END
GO

/* ---------------------------------------------------------------------
   6. LEMBUR
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.Overtime', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Overtime (
        overtime_id    BIGINT IDENTITY(1,1) CONSTRAINT PK_Overtime PRIMARY KEY,
        employee_id    INT NOT NULL,
        overtime_date  DATE NOT NULL,
        start_time     TIME(0) NOT NULL,
        end_time       TIME(0) NOT NULL,
        hours AS CAST(DATEDIFF(MINUTE, start_time, end_time) / 60.0 AS DECIMAL(5,2)) PERSISTED,
        reason         NVARCHAR(250) NOT NULL,
        hourly_rate    DECIMAL(18,2) NULL,
        amount         DECIMAL(18,2) NULL CONSTRAINT CK_Overtime_amount CHECK (amount IS NULL OR amount >= 0),
        status         VARCHAR(10) NOT NULL CONSTRAINT DF_Overtime_status DEFAULT 'PENDING'
            CONSTRAINT CK_Overtime_status CHECK (status IN ('PENDING','APPROVED','REJECTED')),
        approved_by    INT NULL,
        approved_at    DATETIME2(0) NULL,
        rejection_reason NVARCHAR(250) NULL,
        payroll_id     BIGINT NULL,   -- terisi saat penggajian difinalisasi (mencegah dibayar dua kali)
        created_at     DATETIME2(0) NOT NULL CONSTRAINT DF_Overtime_created DEFAULT SYSUTCDATETIME(),
        updated_at     DATETIME2(0) NOT NULL CONSTRAINT DF_Overtime_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Overtime_Employee   FOREIGN KEY (employee_id) REFERENCES dbo.Employees(employee_id),
        CONSTRAINT FK_Overtime_ApprovedBy FOREIGN KEY (approved_by) REFERENCES dbo.Users(user_id),
        CONSTRAINT FK_Overtime_Payroll    FOREIGN KEY (payroll_id)  REFERENCES dbo.Payroll(payroll_id),
        CONSTRAINT CK_Overtime_times CHECK (end_time > start_time),
        INDEX IX_Overtime_Emp_Date NONCLUSTERED (employee_id, overtime_date),
        INDEX IX_Overtime_Status NONCLUSTERED (status, overtime_date)
    );
END
GO

/* ---------------------------------------------------------------------
   7. TUNJANGAN
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.AllowanceTypes', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.AllowanceTypes (
        allowance_type_id INT IDENTITY(1,1) CONSTRAINT PK_AllowanceTypes PRIMARY KEY,
        type_name      NVARCHAR(100) NOT NULL CONSTRAINT UQ_AllowanceTypes_name UNIQUE,
        description    NVARCHAR(250) NULL,
        default_amount DECIMAL(18,2) NOT NULL CONSTRAINT DF_AllowanceTypes_amt DEFAULT 0 CONSTRAINT CK_AllowanceTypes_amt CHECK (default_amount >= 0),
        is_active      BIT NOT NULL CONSTRAINT DF_AllowanceTypes_active DEFAULT 1,
        created_at     DATETIME2(0) NOT NULL CONSTRAINT DF_AllowanceTypes_created DEFAULT SYSUTCDATETIME(),
        updated_at     DATETIME2(0) NOT NULL CONSTRAINT DF_AllowanceTypes_updated DEFAULT SYSUTCDATETIME()
    );
END
GO

/* Allowances = tunjangan yang melekat pada karyawan, dengan masa berlaku (riwayat). */
IF OBJECT_ID(N'dbo.Allowances', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Allowances (
        allowance_id      BIGINT IDENTITY(1,1) CONSTRAINT PK_Allowances PRIMARY KEY,
        employee_id       INT NOT NULL,
        allowance_type_id INT NOT NULL,
        amount            DECIMAL(18,2) NOT NULL CONSTRAINT CK_Allowances_amount CHECK (amount >= 0),
        effective_from    DATE NOT NULL,
        effective_to      DATE NULL,
        notes             NVARCHAR(250) NULL,
        created_by        INT NULL,
        created_at        DATETIME2(0) NOT NULL CONSTRAINT DF_Allowances_created DEFAULT SYSUTCDATETIME(),
        updated_at        DATETIME2(0) NOT NULL CONSTRAINT DF_Allowances_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Allowances_Employee FOREIGN KEY (employee_id) REFERENCES dbo.Employees(employee_id),
        CONSTRAINT FK_Allowances_Type     FOREIGN KEY (allowance_type_id) REFERENCES dbo.AllowanceTypes(allowance_type_id),
        CONSTRAINT FK_Allowances_CreatedBy FOREIGN KEY (created_by) REFERENCES dbo.Users(user_id),
        CONSTRAINT CK_Allowances_dates CHECK (effective_to IS NULL OR effective_to >= effective_from),
        INDEX IX_Allowances_Emp NONCLUSTERED (employee_id, effective_from, effective_to)
    );
END
GO

/* ---------------------------------------------------------------------
   8. KASBON
   Status: PENDING -> BERJALAN (disetujui, cicilan aktif) -> LUNAS, atau REJECTED.
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.CashAdvances', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CashAdvances (
        cash_advance_id    BIGINT IDENTITY(1,1) CONSTRAINT PK_CashAdvances PRIMARY KEY,
        employee_id        INT NOT NULL,
        request_date       DATE NOT NULL CONSTRAINT DF_CashAdvances_date DEFAULT CAST(SYSUTCDATETIME() AS DATE),
        amount             DECIMAL(18,2) NOT NULL CONSTRAINT CK_CashAdvances_amount CHECK (amount > 0),
        installment_count  SMALLINT NOT NULL CONSTRAINT CK_CashAdvances_cnt CHECK (installment_count >= 1),
        installment_amount DECIMAL(18,2) NOT NULL CONSTRAINT CK_CashAdvances_inst CHECK (installment_amount > 0),
        remaining_balance  DECIMAL(18,2) NOT NULL CONSTRAINT DF_CashAdvances_rem DEFAULT 0 CONSTRAINT CK_CashAdvances_rem CHECK (remaining_balance >= 0),
        reason             NVARCHAR(250) NULL,
        status             VARCHAR(10) NOT NULL CONSTRAINT DF_CashAdvances_status DEFAULT 'PENDING'
            CONSTRAINT CK_CashAdvances_status CHECK (status IN ('PENDING','BERJALAN','LUNAS','REJECTED')),
        approved_by        INT NULL,
        approved_at        DATETIME2(0) NULL,
        rejection_reason   NVARCHAR(250) NULL,
        created_at         DATETIME2(0) NOT NULL CONSTRAINT DF_CashAdvances_created DEFAULT SYSUTCDATETIME(),
        updated_at         DATETIME2(0) NOT NULL CONSTRAINT DF_CashAdvances_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_CashAdvances_Employee FOREIGN KEY (employee_id) REFERENCES dbo.Employees(employee_id),
        CONSTRAINT FK_CashAdvances_ApprovedBy FOREIGN KEY (approved_by) REFERENCES dbo.Users(user_id),
        INDEX IX_CashAdvances_Emp NONCLUSTERED (employee_id, status),
        INDEX IX_CashAdvances_Status NONCLUSTERED (status, request_date)
    );
END
GO

IF OBJECT_ID(N'dbo.CashAdvancePayments', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CashAdvancePayments (
        payment_id      BIGINT IDENTITY(1,1) CONSTRAINT PK_CashAdvancePayments PRIMARY KEY,
        cash_advance_id BIGINT NOT NULL,
        payroll_id      BIGINT NULL,
        amount          DECIMAL(18,2) NOT NULL CONSTRAINT CK_CAPayments_amount CHECK (amount > 0),
        payment_method  VARCHAR(15) NOT NULL CONSTRAINT DF_CAPayments_method DEFAULT 'POTONG_GAJI'
            CONSTRAINT CK_CAPayments_method CHECK (payment_method IN ('POTONG_GAJI','TUNAI','TRANSFER')),
        paid_at         DATETIME2(0) NOT NULL CONSTRAINT DF_CAPayments_paid DEFAULT SYSUTCDATETIME(),
        created_by      INT NULL,
        created_at      DATETIME2(0) NOT NULL CONSTRAINT DF_CAPayments_created DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_CAPayments_CashAdvance FOREIGN KEY (cash_advance_id) REFERENCES dbo.CashAdvances(cash_advance_id),
        CONSTRAINT FK_CAPayments_Payroll     FOREIGN KEY (payroll_id) REFERENCES dbo.Payroll(payroll_id),
        CONSTRAINT FK_CAPayments_CreatedBy   FOREIGN KEY (created_by) REFERENCES dbo.Users(user_id),
        INDEX IX_CAPayments_CashAdvance NONCLUSTERED (cash_advance_id)
    );
END
GO

/* ---------------------------------------------------------------------
   9. PENGUMUMAN & NOTIFIKASI
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.Announcements', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Announcements (
        announcement_id BIGINT IDENTITY(1,1) CONSTRAINT PK_Announcements PRIMARY KEY,
        title           NVARCHAR(150) NOT NULL,
        message         NVARCHAR(2000) NOT NULL,
        display_seconds SMALLINT NOT NULL CONSTRAINT DF_Announcements_disp DEFAULT 10
            CONSTRAINT CK_Announcements_disp CHECK (display_seconds BETWEEN 3 AND 60),
        created_by      INT NOT NULL,
        sent_at         DATETIME2(0) NOT NULL CONSTRAINT DF_Announcements_sent DEFAULT SYSUTCDATETIME(),
        is_deleted      BIT NOT NULL CONSTRAINT DF_Announcements_del DEFAULT 0,  -- soft delete: jejak tetap ada
        deleted_by      INT NULL,
        deleted_at      DATETIME2(0) NULL,
        created_at      DATETIME2(0) NOT NULL CONSTRAINT DF_Announcements_created DEFAULT SYSUTCDATETIME(),
        updated_at      DATETIME2(0) NOT NULL CONSTRAINT DF_Announcements_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Announcements_CreatedBy FOREIGN KEY (created_by) REFERENCES dbo.Users(user_id),
        CONSTRAINT FK_Announcements_DeletedBy FOREIGN KEY (deleted_by) REFERENCES dbo.Users(user_id),
        INDEX IX_Announcements_Sent NONCLUSTERED (is_deleted, sent_at DESC)
    );
END
GO

IF OBJECT_ID(N'dbo.AnnouncementRecipients', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.AnnouncementRecipients (
        announcement_id BIGINT NOT NULL,
        user_id         INT NOT NULL,
        delivered_at    DATETIME2(0) NULL,   -- diisi saat notifikasi benar-benar ditampilkan di klien
        read_at         DATETIME2(0) NULL,
        created_at      DATETIME2(0) NOT NULL CONSTRAINT DF_AnnRecipients_created DEFAULT SYSUTCDATETIME(),
        CONSTRAINT PK_AnnouncementRecipients PRIMARY KEY (announcement_id, user_id),
        CONSTRAINT FK_AnnRecipients_Announcement FOREIGN KEY (announcement_id) REFERENCES dbo.Announcements(announcement_id) ON DELETE CASCADE,
        CONSTRAINT FK_AnnRecipients_User FOREIGN KEY (user_id) REFERENCES dbo.Users(user_id),
        INDEX IX_AnnRecipients_Undelivered NONCLUSTERED (user_id, delivered_at)
    );
END
GO

IF OBJECT_ID(N'dbo.Notifications', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.Notifications (
        notification_id BIGINT IDENTITY(1,1) CONSTRAINT PK_Notifications PRIMARY KEY,
        user_id         INT NOT NULL,
        notif_type      VARCHAR(30) NOT NULL,   -- REGISTRASI_BARU, LEMBUR_BARU, KASBON_BARU, PENGUMUMAN, dll.
        title           NVARCHAR(150) NOT NULL,
        message         NVARCHAR(500) NULL,
        reference_type  VARCHAR(30) NULL,
        reference_id    BIGINT NULL,
        is_read         BIT NOT NULL CONSTRAINT DF_Notifications_read DEFAULT 0,
        read_at         DATETIME2(0) NULL,
        created_at      DATETIME2(0) NOT NULL CONSTRAINT DF_Notifications_created DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_Notifications_User FOREIGN KEY (user_id) REFERENCES dbo.Users(user_id) ON DELETE CASCADE,
        INDEX IX_Notifications_User NONCLUSTERED (user_id, is_read, created_at DESC)
    );
END
GO

/* ---------------------------------------------------------------------
   10. AUDIT LOG, PENGATURAN, CUSTOMER SERVICE
   --------------------------------------------------------------------- */
IF OBJECT_ID(N'dbo.AuditLogs', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.AuditLogs (
        audit_id    BIGINT IDENTITY(1,1) CONSTRAINT PK_AuditLogs PRIMARY KEY,
        user_id     INT NULL,               -- NULL untuk login gagal dengan username tidak dikenal
        username    NVARCHAR(50) NULL,
        action_type VARCHAR(30) NOT NULL,   -- LOGIN, LOGIN_GAGAL, LOGOUT, CREATE, UPDATE, DELETE, APPROVE, REJECT, PAYROLL_GENERATE, ...
        entity_name VARCHAR(50) NULL,
        entity_id   VARCHAR(40) NULL,
        old_values  NVARCHAR(MAX) NULL,
        new_values  NVARCHAR(MAX) NULL,
        ip_address  VARCHAR(45) NULL,
        description NVARCHAR(300) NULL,
        created_at  DATETIME2(0) NOT NULL CONSTRAINT DF_AuditLogs_created DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_AuditLogs_User FOREIGN KEY (user_id) REFERENCES dbo.Users(user_id),
        INDEX IX_AuditLogs_Time NONCLUSTERED (created_at DESC),
        INDEX IX_AuditLogs_User NONCLUSTERED (user_id, created_at DESC),
        INDEX IX_AuditLogs_Action NONCLUSTERED (action_type, created_at DESC)
    );
END
GO

IF OBJECT_ID(N'dbo.CompanySettings', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CompanySettings (
        setting_id    INT IDENTITY(1,1) CONSTRAINT PK_CompanySettings PRIMARY KEY,
        setting_group VARCHAR(20)   NOT NULL,   -- PROFIL | APLIKASI | PAYROLL | NOTIFIKASI | KEAMANAN
        setting_key   VARCHAR(60)   NOT NULL CONSTRAINT UQ_CompanySettings_key UNIQUE,
        setting_value NVARCHAR(MAX) NULL,
        description   NVARCHAR(200) NULL,
        updated_by    INT NULL,
        created_at    DATETIME2(0) NOT NULL CONSTRAINT DF_CompanySettings_created DEFAULT SYSUTCDATETIME(),
        updated_at    DATETIME2(0) NOT NULL CONSTRAINT DF_CompanySettings_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_CompanySettings_UpdatedBy FOREIGN KEY (updated_by) REFERENCES dbo.Users(user_id)
    );
END
GO

IF OBJECT_ID(N'dbo.CustomerServiceMessages', N'U') IS NULL
BEGIN
    CREATE TABLE dbo.CustomerServiceMessages (
        message_id  BIGINT IDENTITY(1,1) CONSTRAINT PK_CSMessages PRIMARY KEY,
        user_id     INT NOT NULL,
        category    VARCHAR(15) NOT NULL CONSTRAINT CK_CSMessages_cat CHECK (category IN ('PESAN','LAPORAN_MASALAH','SARAN')),
        subject     NVARCHAR(150) NOT NULL,
        body        NVARCHAR(2000) NOT NULL,
        status      VARCHAR(10) NOT NULL CONSTRAINT DF_CSMessages_status DEFAULT 'BARU'
            CONSTRAINT CK_CSMessages_status CHECK (status IN ('BARU','DIBACA','DIBALAS','SELESAI')),
        admin_reply NVARCHAR(2000) NULL,
        replied_by  INT NULL,
        replied_at  DATETIME2(0) NULL,
        created_at  DATETIME2(0) NOT NULL CONSTRAINT DF_CSMessages_created DEFAULT SYSUTCDATETIME(),
        updated_at  DATETIME2(0) NOT NULL CONSTRAINT DF_CSMessages_updated DEFAULT SYSUTCDATETIME(),
        CONSTRAINT FK_CSMessages_User    FOREIGN KEY (user_id)    REFERENCES dbo.Users(user_id),
        CONSTRAINT FK_CSMessages_Replier FOREIGN KEY (replied_by) REFERENCES dbo.Users(user_id),
        INDEX IX_CSMessages_User NONCLUSTERED (user_id, created_at DESC),
        INDEX IX_CSMessages_Status NONCLUSTERED (status, category)
    );
END
GO

/* ---------------------------------------------------------------------
   11. TRIGGER updated_at (otomatis untuk semua tabel yang punya kolom updated_at)
   --------------------------------------------------------------------- */
DECLARE @tbl SYSNAME, @pk SYSNAME, @sql NVARCHAR(MAX);
DECLARE c CURSOR LOCAL FAST_FORWARD FOR
    SELECT t.name, COL_NAME(t.object_id, 1)
    FROM sys.tables t
    WHERE t.schema_id = SCHEMA_ID(N'dbo')
      AND EXISTS (SELECT 1 FROM sys.columns k WHERE k.object_id = t.object_id AND k.name = N'updated_at');
OPEN c;
FETCH NEXT FROM c INTO @tbl, @pk;
WHILE @@FETCH_STATUS = 0
BEGIN
    SET @sql = N'CREATE OR ALTER TRIGGER dbo.trg_' + @tbl + N'_UpdatedAt ON dbo.' + QUOTENAME(@tbl) + N'
AFTER UPDATE AS
BEGIN
    SET NOCOUNT ON;
    UPDATE x SET updated_at = SYSUTCDATETIME()
    FROM dbo.' + QUOTENAME(@tbl) + N' x
    JOIN inserted i ON x.' + QUOTENAME(@pk) + N' = i.' + QUOTENAME(@pk) + N';
END';
    EXEC sys.sp_executesql @sql;
    FETCH NEXT FROM c INTO @tbl, @pk;
END
CLOSE c; DEALLOCATE c;
GO

/* ---------------------------------------------------------------------
   12. STORED PROCEDURE
   --------------------------------------------------------------------- */

/* 12a. Persetujuan lembur: menghitung tarif & nominal.
        Rumus: tarif per jam = gaji pokok / 173 * pengali (default 1.5). */
CREATE OR ALTER PROCEDURE dbo.usp_ReviewOvertime
    @overtime_id BIGINT,
    @approve     BIT,
    @reviewer_id INT,
    @reason      NVARCHAR(250) = NULL
AS
BEGIN
    SET NOCOUNT ON; SET XACT_ABORT ON;
    DECLARE @divisor DECIMAL(9,2) = ISNULL(TRY_CAST((SELECT setting_value FROM dbo.CompanySettings WHERE setting_key='OVERTIME_HOURLY_DIVISOR') AS DECIMAL(9,2)), 173);
    DECLARE @mult    DECIMAL(5,2) = ISNULL(TRY_CAST((SELECT setting_value FROM dbo.CompanySettings WHERE setting_key='OVERTIME_MULTIPLIER') AS DECIMAL(5,2)), 1.5);

    BEGIN TRAN;
    IF NOT EXISTS (SELECT 1 FROM dbo.Overtime WITH (UPDLOCK) WHERE overtime_id=@overtime_id AND status='PENDING')
    BEGIN
        ROLLBACK; THROW 50001, 'Pengajuan lembur tidak ditemukan atau sudah diproses.', 1;
    END

    IF @approve = 1
        UPDATE o SET status='APPROVED', approved_by=@reviewer_id, approved_at=SYSUTCDATETIME(),
                     hourly_rate = ROUND(e.basic_salary / @divisor * @mult, 2),
                     amount      = ROUND(e.basic_salary / @divisor * @mult * o.hours, 2)
        FROM dbo.Overtime o JOIN dbo.Employees e ON e.employee_id = o.employee_id
        WHERE o.overtime_id = @overtime_id;
    ELSE
        UPDATE dbo.Overtime SET status='REJECTED', approved_by=@reviewer_id, approved_at=SYSUTCDATETIME(), rejection_reason=@reason
        WHERE overtime_id=@overtime_id;

    INSERT dbo.AuditLogs (user_id, action_type, entity_name, entity_id, description)
    VALUES (@reviewer_id, CASE WHEN @approve=1 THEN 'APPROVE' ELSE 'REJECT' END, 'Overtime', CAST(@overtime_id AS VARCHAR(40)), N'Review pengajuan lembur');
    COMMIT;
END
GO

/* 12b. Hitung penggajian satu periode (status DRAFT). Satu transaksi.
        Draft lama pada periode yang sama dihitung ulang; yang sudah
        FINALIZED/PAID dilewati.
        Komponen: gaji pokok, tunjangan aktif, lembur APPROVED yang belum dibayar,
        potongan alpa (gaji pokok / hari kerja), potongan BPJS (persentase dari
        CompanySettings), cicilan kasbon (min(cicilan, sisa)).
        BELUM ADA: PPh 21. Hitung terpisah/tambahkan sesuai kebijakan pajak. */
CREATE OR ALTER PROCEDURE dbo.usp_GeneratePayroll
    @period_month TINYINT,
    @period_year  SMALLINT,
    @generated_by INT
AS
BEGIN
    SET NOCOUNT ON; SET XACT_ABORT ON;
    DECLARE @start DATE = DATEFROMPARTS(@period_year, @period_month, 1);
    DECLARE @end   DATE = EOMONTH(@start);
    DECLARE @workdays DECIMAL(5,2) = ISNULL(TRY_CAST((SELECT setting_value FROM dbo.CompanySettings WHERE setting_key='WORKING_DAYS_PER_MONTH') AS DECIMAL(5,2)), 26);
    DECLARE @bpjs_pct DECIMAL(6,3) = ISNULL(TRY_CAST((SELECT setting_value FROM dbo.CompanySettings WHERE setting_key='BPJS_KESEHATAN_EMPLOYEE_PCT') AS DECIMAL(6,3)), 1)
                                   + ISNULL(TRY_CAST((SELECT setting_value FROM dbo.CompanySettings WHERE setting_key='BPJS_JHT_EMPLOYEE_PCT') AS DECIMAL(6,3)), 2);
    IF @workdays <= 0 THROW 50002, 'WORKING_DAYS_PER_MONTH harus lebih dari 0.', 1;

    CREATE TABLE #new (payroll_id BIGINT PRIMARY KEY, employee_id INT NOT NULL, basic DECIMAL(18,2) NOT NULL);

    BEGIN TRAN;

    DELETE FROM dbo.Payroll WHERE status='DRAFT' AND period_month=@period_month AND period_year=@period_year; -- detail ikut terhapus (cascade)

    INSERT dbo.Payroll (employee_id, period_month, period_year, basic_salary, generated_by)
    OUTPUT inserted.payroll_id, inserted.employee_id, inserted.basic_salary INTO #new
    SELECT e.employee_id, @period_month, @period_year, e.basic_salary, @generated_by
    FROM dbo.Employees e
    WHERE e.is_active = 1 AND e.employment_status <> 'RESIGN'
      AND e.join_date <= @end AND (e.end_date IS NULL OR e.end_date >= @start)
      AND NOT EXISTS (SELECT 1 FROM dbo.Payroll p WHERE p.employee_id=e.employee_id AND p.period_month=@period_month AND p.period_year=@period_year);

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

    -- Lembur disetujui, belum dibayar, dalam periode
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, reference_id, amount)
    SELECT n.payroll_id, 'LEMBUR', CONCAT(N'Lembur ', FORMAT(o.overtime_date,'dd/MM/yyyy'), N' (', o.hours, N' jam)'), 'OVERTIME', o.overtime_id, o.amount
    FROM #new n
    JOIN dbo.Overtime o ON o.employee_id = n.employee_id AND o.status='APPROVED' AND o.payroll_id IS NULL
         AND o.overtime_date BETWEEN @start AND @end AND o.amount IS NOT NULL AND o.amount > 0;

    -- Potongan alpa
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
    SELECT n.payroll_id, 'POTONGAN', CONCAT(N'Potongan alpa (', x.alpa_days, N' hari)'), 'ATTENDANCE',
           ROUND(n.basic / @workdays * x.alpa_days, 2)
    FROM #new n
    CROSS APPLY (SELECT COUNT(*) AS alpa_days FROM dbo.Attendance a
                 WHERE a.employee_id = n.employee_id AND a.status='ALPA' AND a.work_date BETWEEN @start AND @end) x
    WHERE x.alpa_days > 0;

    -- Potongan BPJS (porsi karyawan)
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, amount)
    SELECT payroll_id, 'POTONGAN', CONCAT(N'BPJS porsi karyawan (', @bpjs_pct, N'%)'), 'SETTING', ROUND(basic * @bpjs_pct / 100.0, 2)
    FROM #new WHERE @bpjs_pct > 0;

    -- Cicilan kasbon
    INSERT dbo.PayrollDetails (payroll_id, component_type, description, reference_type, reference_id, amount)
    SELECT n.payroll_id, 'KASBON', CONCAT(N'Cicilan kasbon #', c.cash_advance_id), 'CASHADVANCE', c.cash_advance_id,
           CASE WHEN c.installment_amount < c.remaining_balance THEN c.installment_amount ELSE c.remaining_balance END
    FROM #new n
    JOIN dbo.CashAdvances c ON c.employee_id = n.employee_id AND c.status='BERJALAN' AND c.remaining_balance > 0;

    -- Rekap total
    UPDATE p SET
        total_allowance   = ISNULL(s.allow,0),
        total_overtime    = ISNULL(s.ot,0),
        total_deduction   = ISNULL(s.ded,0),
        total_cashadvance = ISNULL(s.ca,0)
    FROM dbo.Payroll p
    JOIN #new n ON n.payroll_id = p.payroll_id
    OUTER APPLY (SELECT
            SUM(CASE WHEN component_type='TUNJANGAN' THEN amount END) AS allow,
            SUM(CASE WHEN component_type='LEMBUR'    THEN amount END) AS ot,
            SUM(CASE WHEN component_type='POTONGAN'  THEN amount END) AS ded,
            SUM(CASE WHEN component_type='KASBON'    THEN amount END) AS ca
        FROM dbo.PayrollDetails d WHERE d.payroll_id = p.payroll_id) s;

    -- Gaji bersih tidak boleh negatif: tandai agar dicek manual
    UPDATE dbo.Payroll SET notes = N'PERIKSA: gaji bersih negatif'
    WHERE payroll_id IN (SELECT payroll_id FROM #new) AND net_salary < 0;

    INSERT dbo.AuditLogs (user_id, action_type, entity_name, entity_id, description)
    VALUES (@generated_by, 'PAYROLL_GENERATE', 'Payroll', CONCAT(@period_year,'-',RIGHT('0'+CAST(@period_month AS VARCHAR(2)),2)),
            CONCAT(N'Hitung gaji periode ', @period_month, N'/', @period_year, N': ', (SELECT COUNT(*) FROM #new), N' karyawan'));

    COMMIT;
    SELECT COUNT(*) AS employees_generated FROM #new;
END
GO

/* 12c. Finalisasi: kunci slip, catat pembayaran kasbon, tandai lembur terbayar. */
CREATE OR ALTER PROCEDURE dbo.usp_FinalizePayroll
    @period_month TINYINT,
    @period_year  SMALLINT,
    @finalized_by INT
AS
BEGIN
    SET NOCOUNT ON; SET XACT_ABORT ON;
    CREATE TABLE #fin (payroll_id BIGINT PRIMARY KEY);

    BEGIN TRAN;
    UPDATE dbo.Payroll SET status='FINALIZED', finalized_at=SYSUTCDATETIME()
    OUTPUT inserted.payroll_id INTO #fin
    WHERE status='DRAFT' AND period_month=@period_month AND period_year=@period_year AND net_salary >= 0;

    IF NOT EXISTS (SELECT 1 FROM #fin)
    BEGIN
        ROLLBACK; THROW 50003, 'Tidak ada draft penggajian yang dapat difinalisasi (kosong atau ada gaji bersih negatif).', 1;
    END

    -- Pembayaran cicilan kasbon
    INSERT dbo.CashAdvancePayments (cash_advance_id, payroll_id, amount, payment_method, created_by)
    SELECT d.reference_id, d.payroll_id, d.amount, 'POTONG_GAJI', @finalized_by
    FROM dbo.PayrollDetails d JOIN #fin f ON f.payroll_id = d.payroll_id
    WHERE d.component_type='KASBON' AND d.reference_type='CASHADVANCE' AND d.amount > 0;

    UPDATE c SET remaining_balance = c.remaining_balance - x.paid,
                 status = CASE WHEN c.remaining_balance - x.paid <= 0 THEN 'LUNAS' ELSE c.status END
    FROM dbo.CashAdvances c
    JOIN (SELECT d.reference_id AS id, SUM(d.amount) AS paid
          FROM dbo.PayrollDetails d JOIN #fin f ON f.payroll_id = d.payroll_id
          WHERE d.component_type='KASBON' AND d.reference_type='CASHADVANCE'
          GROUP BY d.reference_id) x ON x.id = c.cash_advance_id;

    -- Tandai lembur sudah dibayar
    UPDATE o SET payroll_id = d.payroll_id
    FROM dbo.Overtime o
    JOIN dbo.PayrollDetails d ON d.reference_type='OVERTIME' AND d.reference_id = o.overtime_id
    JOIN #fin f ON f.payroll_id = d.payroll_id;

    INSERT dbo.AuditLogs (user_id, action_type, entity_name, entity_id, description)
    VALUES (@finalized_by, 'PAYROLL_FINALIZE', 'Payroll', CONCAT(@period_year,'-',RIGHT('0'+CAST(@period_month AS VARCHAR(2)),2)),
            CONCAT(N'Finalisasi gaji periode ', @period_month, N'/', @period_year, N': ', (SELECT COUNT(*) FROM #fin), N' slip'));
    COMMIT;
END
GO

/* 12d. Kirim pengumuman: simpan + buat daftar penerima (semua akun APPROVED).
        Hanya menyimpan data. Pengiriman realtime ke klien yang online dilakukan
        backend (SignalR/WebSocket) setelah prosedur ini mengembalikan announcement_id.
        Klien offline membaca baris AnnouncementRecipients dengan delivered_at IS NULL saat login. */
CREATE OR ALTER PROCEDURE dbo.usp_SendAnnouncement
    @title NVARCHAR(150),
    @message NVARCHAR(2000),
    @admin_id INT,
    @display_seconds SMALLINT = 10
AS
BEGIN
    SET NOCOUNT ON; SET XACT_ABORT ON;
    IF NOT EXISTS (SELECT 1 FROM dbo.Users u JOIN dbo.Roles r ON r.role_id=u.role_id
                   WHERE u.user_id=@admin_id AND r.role_code='ADMIN' AND u.account_status='APPROVED')
        THROW 50004, 'Hanya Admin aktif yang dapat mengirim pengumuman.', 1;

    DECLARE @id BIGINT;
    BEGIN TRAN;
    INSERT dbo.Announcements (title, message, display_seconds, created_by) VALUES (@title, @message, @display_seconds, @admin_id);
    SET @id = SCOPE_IDENTITY();

    INSERT dbo.AnnouncementRecipients (announcement_id, user_id)
    SELECT @id, user_id FROM dbo.Users WHERE account_status='APPROVED';

    INSERT dbo.AuditLogs (user_id, action_type, entity_name, entity_id, description)
    VALUES (@admin_id, 'ANNOUNCEMENT_SEND', 'Announcements', CAST(@id AS VARCHAR(40)), LEFT(@title, 300));
    COMMIT;
    SELECT @id AS announcement_id;
END
GO

/* ---------------------------------------------------------------------
   13. DATA AWAL (seed)
   --------------------------------------------------------------------- */
-- Role
INSERT dbo.Roles (role_code, role_name, description)
SELECT v.c, v.n, v.d FROM (VALUES
    ('ADMIN', N'Admin', N'Akses penuh ke seluruh sistem'),
    ('STAF',  N'Staf',  N'Akses terbatas: absensi, lembur/kasbon sendiri, slip sendiri, customer service')
) v(c,n,d) WHERE NOT EXISTS (SELECT 1 FROM dbo.Roles r WHERE r.role_code = v.c);
GO

-- Permission
INSERT dbo.Permissions (permission_code, module, description)
SELECT v.c, v.m, v.d FROM (VALUES
    ('dashboard.view',      N'Dashboard',   N'Melihat dashboard'),
    ('employee.view',       N'Karyawan',    N'Melihat data karyawan'),
    ('employee.manage',     N'Karyawan',    N'Tambah/ubah/hapus karyawan, jabatan, departemen'),
    ('attendance.scan',     N'Absensi',     N'Absen dengan QR Code'),
    ('attendance.view_own', N'Absensi',     N'Melihat riwayat absensi sendiri'),
    ('attendance.manage',   N'Absensi',     N'Melihat/mengubah absensi semua karyawan, rekap'),
    ('overtime.request',    N'Lembur',      N'Mengajukan lembur sendiri'),
    ('overtime.approve',    N'Lembur',      N'Menyetujui/menolak lembur'),
    ('allowance.manage',    N'Tunjangan',   N'Kelola jenis & nominal tunjangan'),
    ('cashadvance.request', N'Kasbon',      N'Mengajukan kasbon sendiri'),
    ('cashadvance.approve', N'Kasbon',      N'Menyetujui/menolak kasbon, catat pembayaran'),
    ('payroll.process',     N'Penggajian',  N'Hitung, finalisasi, cetak/ekspor penggajian'),
    ('payroll.view_all',    N'Penggajian',  N'Melihat riwayat penggajian semua karyawan'),
    ('payslip.view_own',    N'Penggajian',  N'Melihat slip gaji sendiri'),
    ('user.manage',         N'Akun',        N'Kelola akun, role, aktivasi'),
    ('user.approve',        N'Akun',        N'Menyetujui/menolak registrasi'),
    ('auditlog.view',       N'Audit Log',   N'Melihat audit log'),
    ('settings.manage',     N'Pengaturan',  N'Mengubah pengaturan sistem'),
    ('announcement.send',   N'Pengumuman',  N'Mengirim/menghapus pengumuman'),
    ('announcement.view',   N'Pengumuman',  N'Melihat pengumuman'),
    ('cs.send',             N'Customer Service', N'Mengirim pesan/laporan/saran'),
    ('cs.manage',           N'Customer Service', N'Membalas & mengelola semua pesan')
) v(c,m,d) WHERE NOT EXISTS (SELECT 1 FROM dbo.Permissions p WHERE p.permission_code = v.c);
GO

-- Admin: semua permission
INSERT dbo.RolePermissions (role_id, permission_id)
SELECT r.role_id, p.permission_id
FROM dbo.Roles r CROSS JOIN dbo.Permissions p
WHERE r.role_code='ADMIN'
  AND NOT EXISTS (SELECT 1 FROM dbo.RolePermissions x WHERE x.role_id=r.role_id AND x.permission_id=p.permission_id);

-- Staf: hanya permission terbatas
INSERT dbo.RolePermissions (role_id, permission_id)
SELECT r.role_id, p.permission_id
FROM dbo.Roles r JOIN dbo.Permissions p ON p.permission_code IN
    ('dashboard.view','attendance.scan','attendance.view_own','overtime.request','cashadvance.request',
     'payslip.view_own','announcement.view','cs.send')
WHERE r.role_code='STAF'
  AND NOT EXISTS (SELECT 1 FROM dbo.RolePermissions x WHERE x.role_id=r.role_id AND x.permission_id=p.permission_id);
GO

-- Akun admin awal: password BELUM diatur. Backend harus menolak 'SETUP_REQUIRED' sebagai password valid
-- dan menjalankan alur "atur password admin pertama kali".
INSERT dbo.Users (username, password_hash, full_name, role_id, account_status, must_change_password, approved_at)
SELECT N'admin', N'SETUP_REQUIRED', N'Administrator', r.role_id, 'APPROVED', 1, SYSUTCDATETIME()
FROM dbo.Roles r
WHERE r.role_code='ADMIN' AND NOT EXISTS (SELECT 1 FROM dbo.Users WHERE username = N'admin');
GO

-- Departemen & jabatan contoh awal (struktur dasar, bukan data karyawan palsu)
INSERT dbo.Departments (department_code, department_name)
SELECT v.c, v.n FROM (VALUES
    ('HRD', N'Human Resources'), ('FIN', N'Keuangan'), ('OPS', N'Operasional'), ('IT', N'Teknologi Informasi')
) v(c,n) WHERE NOT EXISTS (SELECT 1 FROM dbo.Departments d WHERE d.department_code = v.c);

INSERT dbo.Positions (position_code, position_name, department_id)
SELECT v.c, v.n, d.department_id FROM (VALUES
    ('HRD-MGR', N'Manajer HRD', 'HRD'), ('HRD-STF', N'Staf HRD', 'HRD'),
    ('FIN-MGR', N'Manajer Keuangan', 'FIN'), ('FIN-STF', N'Staf Keuangan', 'FIN'),
    ('OPS-SPV', N'Supervisor Operasional', 'OPS'), ('OPS-STF', N'Staf Operasional', 'OPS'),
    ('IT-STF',  N'Staf IT', 'IT')
) v(c,n,dc) JOIN dbo.Departments d ON d.department_code = v.dc
WHERE NOT EXISTS (SELECT 1 FROM dbo.Positions p WHERE p.position_code = v.c);
GO

-- Jenis tunjangan
INSERT dbo.AllowanceTypes (type_name, description, default_amount)
SELECT v.n, v.d, 0 FROM (VALUES
    (N'Tunjangan Jabatan', N'Tunjangan berdasarkan jabatan'),
    (N'Tunjangan Transport', N'Biaya transportasi'),
    (N'Tunjangan Makan', N'Uang makan'),
    (N'Tunjangan Keluarga', N'Tunjangan pasangan/anak')
) v(n,d) WHERE NOT EXISTS (SELECT 1 FROM dbo.AllowanceTypes a WHERE a.type_name = v.n);
GO

-- Pengaturan awal (tidak ada rahasia/kredensial di tabel ini)
INSERT dbo.CompanySettings (setting_group, setting_key, setting_value, description)
SELECT v.g, v.k, v.val, v.d FROM (VALUES
    ('PROFIL',     'COMPANY_NAME',    N'PayrollPro Company', N'Nama perusahaan'),
    ('PROFIL',     'COMPANY_ADDRESS', N'', N'Alamat perusahaan'),
    ('PROFIL',     'COMPANY_PHONE',   N'', N'Telepon perusahaan'),
    ('PROFIL',     'COMPANY_EMAIL',   N'', N'Email perusahaan'),
    ('APLIKASI',   'WORK_START_TIME', N'08:00', N'Jam masuk (batas terlambat)'),
    ('APLIKASI',   'WORK_END_TIME',   N'17:00', N'Jam pulang (batas pulang cepat)'),
    ('APLIKASI',   'LATE_TOLERANCE_MINUTES', N'10', N'Toleransi keterlambatan (menit)'),
    ('PAYROLL',    'WORKING_DAYS_PER_MONTH', N'26', N'Hari kerja per bulan untuk potongan alpa'),
    ('PAYROLL',    'OVERTIME_HOURLY_DIVISOR', N'173', N'Pembagi gaji bulanan menjadi tarif per jam'),
    ('PAYROLL',    'OVERTIME_MULTIPLIER', N'1.5', N'Pengali tarif lembur (sesuaikan kebijakan/regulasi)'),
    ('PAYROLL',    'BPJS_KESEHATAN_EMPLOYEE_PCT', N'1', N'Persen BPJS Kesehatan porsi karyawan'),
    ('PAYROLL',    'BPJS_JHT_EMPLOYEE_PCT', N'2', N'Persen BPJS JHT porsi karyawan'),
    ('NOTIFIKASI', 'ANNOUNCEMENT_DISPLAY_SECONDS', N'10', N'Durasi tampil pengumuman (detik)'),
    ('KEAMANAN',   'MAX_FAILED_LOGINS', N'5', N'Batas login gagal sebelum akun dikunci'),
    ('KEAMANAN',   'LOCKOUT_MINUTES', N'15', N'Lama penguncian akun (menit)'),
    ('KEAMANAN',   'SESSION_TIMEOUT_MINUTES', N'60', N'Masa berlaku sesi tanpa aktivitas')
) v(g,k,val,d) WHERE NOT EXISTS (SELECT 1 FROM dbo.CompanySettings s WHERE s.setting_key = v.k);
GO

IF NOT EXISTS (SELECT 1 FROM dbo.SchemaMigrations WHERE version = N'1.0.0')
    INSERT dbo.SchemaMigrations (version, description) VALUES (N'1.0.0', N'Skema awal PayrollPro');
GO

/* ---------------------------------------------------------------------
   14. VERIFIKASI CEPAT (jalankan manual setelah skrip selesai)
   --------------------------------------------------------------------- */
SELECT COUNT(*) AS jumlah_tabel FROM sys.tables WHERE schema_id = SCHEMA_ID(N'dbo');   -- harapan: 24
SELECT r.role_code, COUNT(*) AS jumlah_permission
FROM dbo.Roles r JOIN dbo.RolePermissions rp ON rp.role_id = r.role_id GROUP BY r.role_code;
SELECT username, account_status, must_change_password FROM dbo.Users;
GO
