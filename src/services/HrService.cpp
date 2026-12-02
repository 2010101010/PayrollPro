#include "HrService.h"

#include "services/Guard.h"

#include <QDate>
#include <QRegularExpression>

namespace pp {

using namespace Guard;

QStringList HrService::ptkpStatuses() {
    return {QStringLiteral("TK/0"), QStringLiteral("TK/1"), QStringLiteral("TK/2"), QStringLiteral("TK/3"),
            QStringLiteral("K/0"), QStringLiteral("K/1"), QStringLiteral("K/2"), QStringLiteral("K/3")};
}

QStringList HrService::statuses() {
    return {QStringLiteral("TETAP"), QStringLiteral("KONTRAK"), QStringLiteral("MAGANG"), QStringLiteral("HARIAN"), QStringLiteral("RESIGN")};
}

QList<QVariantMap> HrService::employees(const QString& search, const QString& status, int active, Result* st) {
    *st = need(QStringLiteral("employee.view"));
    if (!st->ok) return {};
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT e.employee_id, e.employee_code, e.full_name, e.nik, e.gender, e.birth_date, e.phone, e.email, e.address, "
        "       e.department_id, d.department_name, e.position_id, p.position_name, e.employment_status, e.join_date, "
        "       e.end_date, e.basic_salary, e.bank_name, e.bank_account, e.npwp, e.ptkp_status, e.is_active, e.qr_token "
        "FROM dbo.Employees e JOIN dbo.Departments d ON d.department_id = e.department_id "
        "JOIN dbo.Positions p ON p.position_id = e.position_id "
        "WHERE e.is_active = ? AND (? = '' OR e.employment_status = ?) "
        "  AND (? = N'' OR e.full_name LIKE ? OR e.employee_code LIKE ?) ORDER BY e.full_name"),
        {active, Sql::text(status), Sql::text(status), search.trimmed(), lk, lk});
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

Result HrService::saveEmployee(const QVariantMap& v, int id) {
    if (Result g = need(QStringLiteral("employee.manage")); !g.ok) return g;
    const QString code = v.value("employee_code").toString().trimmed();
    const QString name = v.value("full_name").toString().trimmed();
    static const QRegularExpression codeRe(QStringLiteral("^[A-Za-z0-9._-]{2,20}$"));
    static const QRegularExpression emailRe(QStringLiteral("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$"));
    if (!codeRe.match(code).hasMatch()) return invalid(QStringLiteral("Kode karyawan 2-20 karakter (huruf, angka, titik, strip)."));
    if (name.size() < 3) return invalid(QStringLiteral("Nama lengkap minimal 3 karakter."));
    if (v.value("department_id").toInt() <= 0 || v.value("position_id").toInt() <= 0) return invalid(QStringLiteral("Departemen dan jabatan wajib dipilih."));
    if (!statuses().contains(v.value("employment_status").toString())) return invalid(QStringLiteral("Status karyawan tidak valid."));
    if (v.value("basic_salary").toDouble() < 0) return invalid(QStringLiteral("Gaji pokok tidak boleh negatif."));
    const QString ptkp = v.value("ptkp_status").toString().isEmpty() ? QStringLiteral("TK/0") : v.value("ptkp_status").toString();
    if (!ptkpStatuses().contains(ptkp)) return invalid(QStringLiteral("Status PTKP tidak valid."));
    const QString email = v.value("email").toString().trimmed();
    if (!email.isEmpty() && !emailRe.match(email).hasMatch()) return invalid(QStringLiteral("Format email tidak valid."));
    const QString nik = v.value("nik").toString().trimmed();
    if (!nik.isEmpty() && !QRegularExpression(QStringLiteral("^[0-9]{8,20}$")).match(nik).hasMatch()) return invalid(QStringLiteral("NIK harus 8-20 digit angka."));

    const QVariantList common = {
        name, Sql::orNull(nik), v.value("gender").toString(), v.value("birth_date").toDate(),
        Sql::orNull(v.value("phone").toString()), Sql::orNull(email), Sql::orNull(v.value("address").toString()),
        v.value("department_id").toInt(), v.value("position_id").toInt(), v.value("employment_status").toString(),
        v.value("join_date").toDate(), v.value("basic_salary").toDouble(), Sql::orNull(v.value("bank_name").toString()),
        Sql::orNull(v.value("bank_account").toString()), Sql::orNull(v.value("npwp").toString()), ptkp};
    QString msg;
    if (id == 0) {
        QVariantList p{code};
        p += common;
        if (!Sql::exec(QStringLiteral(
                "INSERT INTO dbo.Employees (employee_code, full_name, nik, gender, birth_date, phone, email, address, department_id, "
                "position_id, employment_status, join_date, basic_salary, bank_name, bank_account, npwp, ptkp_status) "
                "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"), p, &msg))
            return dbFail(msg);
        AuditService::log(QStringLiteral("CREATE"), QStringLiteral("Employees"), code, QStringLiteral("Karyawan baru: %1").arg(name));
        return Result::success(QStringLiteral("Karyawan ditambahkan."));
    }
    QVariantList p = common;
    p << code << id;
    if (!Sql::exec(QStringLiteral(
            "UPDATE dbo.Employees SET full_name=?, nik=?, gender=?, birth_date=?, phone=?, email=?, address=?, department_id=?, "
            "position_id=?, employment_status=?, join_date=?, basic_salary=?, bank_name=?, bank_account=?, npwp=?, ptkp_status=?, employee_code=? "
            "WHERE employee_id=?"), p, &msg))
        return dbFail(msg);
    AuditService::log(QStringLiteral("UPDATE"), QStringLiteral("Employees"), QString::number(id), QStringLiteral("Data karyawan diubah: %1").arg(name));
    return Result::success(QStringLiteral("Data karyawan disimpan."));
}

Result HrService::setEmployeeActive(int id, bool active) {
    if (Result g = need(QStringLiteral("employee.manage")); !g.ok) return g;
    QString msg;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.Employees SET is_active = ?, end_date = CASE WHEN ? = 1 THEN NULL ELSE ISNULL(end_date, CAST(SYSDATETIME() AS DATE)) END WHERE employee_id = ?"),
                   {active ? 1 : 0, active ? 1 : 0, id}, &msg))
        return dbFail(msg);
    AuditService::log(active ? QStringLiteral("ACTIVATE") : QStringLiteral("DELETE"), QStringLiteral("Employees"), QString::number(id),
                      active ? QStringLiteral("Karyawan diaktifkan kembali") : QStringLiteral("Karyawan dinonaktifkan (dihapus dari daftar aktif)"));
    return Result::success(active ? QStringLiteral("Karyawan diaktifkan kembali.") : QStringLiteral("Karyawan dihapus dari daftar aktif. Riwayat gaji dan absensinya tetap tersimpan."));
}

Result HrService::setEmploymentStatus(int id, const QString& status) {
    if (Result g = need(QStringLiteral("employee.manage")); !g.ok) return g;
    if (!statuses().contains(status)) return invalid(QStringLiteral("Status tidak valid."));
    QString msg;
    if (!Sql::exec(QStringLiteral("UPDATE dbo.Employees SET employment_status = ?, end_date = CASE WHEN ? = 'RESIGN' THEN ISNULL(end_date, CAST(SYSDATETIME() AS DATE)) ELSE NULL END WHERE employee_id = ?"),
                   {status, status, id}, &msg))
        return dbFail(msg);
    AuditService::log(QStringLiteral("UPDATE"), QStringLiteral("Employees"), QString::number(id), QStringLiteral("Status karyawan -> %1").arg(status));
    return Result::success(QStringLiteral("Status karyawan diperbarui."));
}

// ---------------------------------------------------------------------------------------------
QList<QVariantMap> HrService::departments(const QString& search, Result* st) {
    *st = need(QStringLiteral("employee.view"));
    if (!st->ok) return {};
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT d.department_id, d.department_code, d.department_name, ISNULL(d.description, N'') AS description, d.is_active, "
        "       (SELECT COUNT(*) FROM dbo.Employees e WHERE e.department_id = d.department_id AND e.is_active = 1) AS employee_count "
        "FROM dbo.Departments d WHERE (? = N'' OR d.department_name LIKE ? OR d.department_code LIKE ?) ORDER BY d.department_name"),
        {search.trimmed(), lk, lk});
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

Result HrService::saveDepartment(const QVariantMap& v, int id) {
    if (Result g = need(QStringLiteral("employee.manage")); !g.ok) return g;
    const QString code = v.value("department_code").toString().trimmed(), name = v.value("department_name").toString().trimmed();
    if (code.isEmpty() || name.isEmpty()) return invalid(QStringLiteral("Kode dan nama departemen wajib diisi."));
    QString msg;
    const bool ok = id == 0
        ? Sql::exec(QStringLiteral("INSERT INTO dbo.Departments (department_code, department_name, description) VALUES (?,?,?)"),
                    {code, name, Sql::orNull(v.value("description").toString())}, &msg)
        : Sql::exec(QStringLiteral("UPDATE dbo.Departments SET department_code=?, department_name=?, description=?, is_active=? WHERE department_id=?"),
                    {code, name, Sql::orNull(v.value("description").toString()), v.value("is_active", true).toBool() ? 1 : 0, id}, &msg);
    if (!ok) return dbFail(msg);
    AuditService::log(id == 0 ? QStringLiteral("CREATE") : QStringLiteral("UPDATE"), QStringLiteral("Departments"), code, name);
    return Result::success(QStringLiteral("Departemen disimpan."));
}

Result HrService::deleteDepartment(int id) {
    if (Result g = need(QStringLiteral("employee.manage")); !g.ok) return g;
    const Sql::Rows u = Sql::select(QStringLiteral(
        "SELECT (SELECT COUNT(*) FROM dbo.Employees WHERE department_id = ?) + (SELECT COUNT(*) FROM dbo.Positions WHERE department_id = ?) AS n"), {id, id});
    QString msg;
    const bool used = !u.rows.isEmpty() && u.rows.first().value("n").toInt() > 0;
    const bool ok = used ? Sql::exec(QStringLiteral("UPDATE dbo.Departments SET is_active = 0 WHERE department_id = ?"), {id}, &msg)
                         : Sql::exec(QStringLiteral("DELETE FROM dbo.Departments WHERE department_id = ?"), {id}, &msg);
    if (!ok) return dbFail(msg);
    AuditService::log(QStringLiteral("DELETE"), QStringLiteral("Departments"), QString::number(id), used ? QStringLiteral("Dinonaktifkan (masih dipakai)") : QStringLiteral("Dihapus"));
    return Result::success(used ? QStringLiteral("Departemen masih dipakai, jadi dinonaktifkan (tidak dihapus).") : QStringLiteral("Departemen dihapus."));
}

QList<QVariantMap> HrService::positions(const QString& search, Result* st) {
    *st = need(QStringLiteral("employee.view"));
    if (!st->ok) return {};
    const QString lk = like(search);
    const Sql::Rows r = Sql::select(QStringLiteral(
        "SELECT p.position_id, p.position_code, p.position_name, p.department_id, ISNULL(d.department_name, N'-') AS department_name, "
        "       ISNULL(p.description, N'') AS description, p.is_active, "
        "       (SELECT COUNT(*) FROM dbo.Employees e WHERE e.position_id = p.position_id AND e.is_active = 1) AS employee_count "
        "FROM dbo.Positions p LEFT JOIN dbo.Departments d ON d.department_id = p.department_id "
        "WHERE (? = N'' OR p.position_name LIKE ? OR p.position_code LIKE ?) ORDER BY p.position_name"),
        {search.trimmed(), lk, lk});
    *st = r.ok ? Result::success() : dbFail(r.message);
    return r.rows;
}

Result HrService::savePosition(const QVariantMap& v, int id) {
    if (Result g = need(QStringLiteral("employee.manage")); !g.ok) return g;
    const QString code = v.value("position_code").toString().trimmed(), name = v.value("position_name").toString().trimmed();
    if (code.isEmpty() || name.isEmpty()) return invalid(QStringLiteral("Kode dan nama jabatan wajib diisi."));
    const QVariant dep = v.value("department_id").toInt() > 0 ? v.value("department_id") : Sql::null();
    QString msg;
    const bool ok = id == 0
        ? Sql::exec(QStringLiteral("INSERT INTO dbo.Positions (position_code, position_name, department_id, description) VALUES (?,?,?,?)"),
                    {code, name, dep, Sql::orNull(v.value("description").toString())}, &msg)
        : Sql::exec(QStringLiteral("UPDATE dbo.Positions SET position_code=?, position_name=?, department_id=?, description=?, is_active=? WHERE position_id=?"),
                    {code, name, dep, Sql::orNull(v.value("description").toString()), v.value("is_active", true).toBool() ? 1 : 0, id}, &msg);
    if (!ok) return dbFail(msg);
    AuditService::log(id == 0 ? QStringLiteral("CREATE") : QStringLiteral("UPDATE"), QStringLiteral("Positions"), code, name);
    return Result::success(QStringLiteral("Jabatan disimpan."));
}

Result HrService::deletePosition(int id) {
    if (Result g = need(QStringLiteral("employee.manage")); !g.ok) return g;
    const Sql::Rows u = Sql::select(QStringLiteral("SELECT COUNT(*) AS n FROM dbo.Employees WHERE position_id = ?"), {id});
    const bool used = !u.rows.isEmpty() && u.rows.first().value("n").toInt() > 0;
    QString msg;
    const bool ok = used ? Sql::exec(QStringLiteral("UPDATE dbo.Positions SET is_active = 0 WHERE position_id = ?"), {id}, &msg)
                         : Sql::exec(QStringLiteral("DELETE FROM dbo.Positions WHERE position_id = ?"), {id}, &msg);
    if (!ok) return dbFail(msg);
    AuditService::log(QStringLiteral("DELETE"), QStringLiteral("Positions"), QString::number(id), used ? QStringLiteral("Dinonaktifkan (masih dipakai)") : QStringLiteral("Dihapus"));
    return Result::success(used ? QStringLiteral("Jabatan masih dipakai, jadi dinonaktifkan (tidak dihapus).") : QStringLiteral("Jabatan dihapus."));
}

// ---------------------------------------------------------------------------------------------
Options HrService::departmentOptions() {
    Options o;
    for (const auto& r : Sql::select(QStringLiteral("SELECT department_id, department_name FROM dbo.Departments WHERE is_active = 1 ORDER BY department_name")).rows)
        o.append({r.value("department_name").toString(), r.value("department_id")});
    return o;
}
Options HrService::positionOptions() {
    Options o;
    for (const auto& r : Sql::select(QStringLiteral("SELECT position_id, position_name FROM dbo.Positions WHERE is_active = 1 ORDER BY position_name")).rows)
        o.append({r.value("position_name").toString(), r.value("position_id")});
    return o;
}
Options HrService::employeeOptions() {
    Options o;
    for (const auto& r : Sql::select(QStringLiteral("SELECT employee_id, employee_code, full_name FROM dbo.Employees WHERE is_active = 1 AND employment_status <> 'RESIGN' ORDER BY full_name")).rows)
        o.append({QStringLiteral("%1 — %2").arg(r.value("employee_code").toString(), r.value("full_name").toString()), r.value("employee_id")});
    return o;
}

} // namespace pp
