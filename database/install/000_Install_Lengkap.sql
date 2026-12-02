/* =====================================================================
   PayrollPro - INSTALASI DATABASE DARI NOL (SQL Server Express 2016+)
   File ini = skema (001) + kepatuhan penggajian (003) + akses akun Windows.
   Cara pakai:
     1. Buka SSMS, sambung ke  localhost\SQLEXPRESS  dengan Windows Authentication.
     2. Buka file ini, tekan Execute (F5) SEKALI. Aman dijalankan ulang (idempoten).
     3. Lihat tab Messages: harus berakhir dengan "INSTALASI SELESAI".
   Hasil:
     - Database PayrollPro, 2 role (ADMIN, STAF), permission, data awal.
     - Akun Admin awal tanpa password: aplikasi meminta Anda membuatnya saat pertama dijalankan.
     - Akun Windows yang menjalankan skrip ini otomatis diberi akses (bila belum).
   Mulai ulang dari kosong: jalankan 000_Reset_Database.sql dulu (MENGHAPUS SEMUA DATA).
   ===================================================================== */
SET NOCOUNT ON;
SET ANSI_NULLS ON;
SET QUOTED_IDENTIFIER ON;
SET XACT_ABORT ON;
GO
PRINT N'== [1/3] Skema dasar (tabel, relasi, prosedur, data awal) ==';
GO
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

GO
PRINT N'== [2/3] Kepatuhan: PPh 21 TER, BPJS, lembur bertingkat, THR ==';
GO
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

GO
PRINT N'== [3/3] Akses akun Windows ke database ==';
GO
USE PayrollPro;
GO
DECLARE @acct SYSNAME = SUSER_SNAME();
DECLARE @sql NVARCHAR(MAX);
IF @acct IS NULL OR IS_SRVROLEMEMBER(N'sysadmin') = 1 OR IS_MEMBER(N'db_owner') = 1
    PRINT N'Akun ' + ISNULL(@acct, N'?') + N' sudah punya akses penuh (sysadmin/pemilik). Tidak ada yang perlu ditambahkan.';
ELSE IF USER_ID(@acct) IS NULL
BEGIN
    BEGIN TRY
        SET @sql = N'CREATE USER ' + QUOTENAME(@acct) + N' FOR LOGIN ' + QUOTENAME(@acct)
                 + N'; ALTER ROLE db_owner ADD MEMBER ' + QUOTENAME(@acct) + N';';
        EXEC (@sql);
        PRINT N'Akun ' + @acct + N' diberi akses (db_owner, untuk pengembangan).';
    END TRY
    BEGIN CATCH
        PRINT N'Peringatan: gagal memberi akses otomatis: ' + ERROR_MESSAGE();
        PRINT N'Jalankan maintenance/007_Grant_Windows_Login.sql secara manual.';
    END CATCH
END
GO
PRINT N'';
PRINT N'INSTALASI SELESAI. Verifikasi:';
SELECT COUNT(*) AS jumlah_tabel FROM sys.tables WHERE schema_id = SCHEMA_ID(N'dbo');
SELECT version, description, applied_at FROM dbo.SchemaMigrations ORDER BY migration_id;
SELECT r.role_code, COUNT(*) AS jumlah_permission FROM dbo.Roles r JOIN dbo.RolePermissions rp ON rp.role_id = r.role_id GROUP BY r.role_code;
SELECT username, account_status, must_change_password FROM dbo.Users;
GO
