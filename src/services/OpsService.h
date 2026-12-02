#pragma once
#include "services/HrService.h"
#include <QDate>

namespace pp {

struct DateRange { QDate from, to; };

// Absensi, lembur, tunjangan, kasbon.
class OpsService {
public:
    static DateRange rangeFor(const QString& key);          // 30d | thismonth | lastmonth | year
    static Options rangeOptions();

    // Absensi
    static QList<QVariantMap> attendance(const QString& search, const QString& range, const QString& status, Result* st);
    static Result saveAttendance(const QVariantMap& v);
    // 'daily' (opsional) = isi QR harian perusahaan ("PPD:<guid>"); token tetap QR pribadi karyawan.
    static Result scan(const QString& token, QString* message, const QString& daily = QString());
    // Isi QR harian hari ini ("PPD:<guid>"), dibuat otomatis bila belum ada. Hanya admin/HR (attendance.manage).
    static QString dailyQr(Result* st);
    static QString myQrToken();
    // Data kartu QR satu karyawan (employee_code, full_name, department_name, position_name, token).
    // Admin/HR (attendance.manage) boleh semua karyawan aktif; selain itu hanya milik sendiri.
    static QVariantMap qrCard(int employeeId, Result* st);
    static QList<QVariantMap> attendanceRecap(const QString& monthKey, const QString& search, Result* st);

    // Lembur
    static QList<QVariantMap> overtime(const QString& search, const QString& status, const QString& range, Result* st);
    static Result submitOvertime(const QVariantMap& v);
    static Result reviewOvertime(qint64 id, bool approve, const QString& reason);

    // Tunjangan
    static QList<QVariantMap> allowanceTypes(const QString& search, Result* st);
    static Result saveAllowanceType(const QVariantMap& v, int id);
    static Options allowanceTypeOptions();
    static QList<QVariantMap> allowances(const QString& search, bool activeOnly, Result* st);
    static Result addAllowance(const QVariantMap& v);
    static Result changeAllowanceAmount(qint64 id, double amount);

    // Kasbon
    static QList<QVariantMap> cashAdvances(const QString& search, const QString& status, Result* st);
    static Result submitCashAdvance(const QVariantMap& v);
    static Result reviewCashAdvance(qint64 id, bool approve, const QString& reason);
    static Result payCashAdvance(qint64 id, double amount);
};

} // namespace pp
