#pragma once
#include "utils/Result.h"
#include <QList>
#include <QPair>
#include <QVariantMap>

namespace pp {

using Options = QList<QPair<QString, QVariant>>;

// Karyawan, departemen, jabatan. Semua operasi memeriksa permission di sini.
class HrService {
public:
    static QList<QVariantMap> employees(const QString& search, const QString& status, int active, Result* st);
    static Result saveEmployee(const QVariantMap& v, int id);          // id 0 = baru
    static Result setEmployeeActive(int id, bool active);              // "hapus" = nonaktifkan (riwayat gaji tetap utuh)
    static Result setEmploymentStatus(int id, const QString& status);

    static QList<QVariantMap> departments(const QString& search, Result* st);
    static Result saveDepartment(const QVariantMap& v, int id);
    static Result deleteDepartment(int id);

    static QList<QVariantMap> positions(const QString& search, Result* st);
    static Result savePosition(const QVariantMap& v, int id);
    static Result deletePosition(int id);

    static Options departmentOptions();
    static Options positionOptions();
    static Options employeeOptions();
    static QStringList statuses();
    static QStringList ptkpStatuses();   // TK/0..TK/3, K/0..K/3 (menentukan kategori TER & PTKP PPh 21)
};

} // namespace pp
