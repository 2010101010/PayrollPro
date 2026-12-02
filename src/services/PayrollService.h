#pragma once
#include "services/HrService.h"

namespace pp {

class PayrollService {
public:
    static Options periodOptions(int months = 12);   // nilai "YYYY-MM"

    static QList<QVariantMap> payroll(const QString& search, const QString& period, const QString& status, Result* st);
    static QList<QVariantMap> components(const QStringList& types, const QString& period, const QString& search, Result* st);

    static Result generate(const QString& period);       // draft (stored procedure transaksional)
    static Result prepareThr(const QString& period);     // hitung THR periode (Permenaker 6/2016), lalu jalankan Hitung Gaji
    static Result finalize(const QString& period);
    static Result markPaid(const QString& period);

    // Slip gaji dalam HTML (untuk tampilan & PDF). Memeriksa kepemilikan/izin.
    static QString slipHtml(qint64 payrollId, Result* st);
    static QString reportHtml(const QString& period, Result* st);   // rekap seluruh karyawan (untuk PDF)
};

} // namespace pp
