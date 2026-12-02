#pragma once
#include "utils/Result.h"
#include <QList>
#include <QStringList>
#include <QVector>

namespace pp {

struct DashboardData {
    struct Activity { QString type, title, detail, when; };
    struct Announcement { QString title, message, when; };

    bool hasStats = false;
    int totalEmployees = 0;
    double lastPayrollTotal = 0;
    QString lastPayrollPeriod;        // kosong bila belum ada penggajian final
    int presentToday = 0;             // hadir, terlambat, dan pulang cepat
    int leaveToday = 0;               // izin dan cuti
    int sickToday = 0;
    int absentToday = 0;              // alpa
    double overtimeHoursMonth = 0;
    int pendingRegistrations = 0;
    bool canApprove = false;

    // Maksimal 12 periode terakhir: total gaji bersih dan jumlah karyawan yang digaji.
    QStringList payrollLabels;  QVector<double> payrollValues;  QVector<double> payrollCounts;
    QStringList attendanceLabels; QVector<double> attendanceValues;   // 7 hari terakhir
    QVector<double> overtimeValues;        // jam lembur disetujui per hari, 7 hari terakhir
    QVector<double> registrationValues;    // pendaftaran akun per hari, 7 hari terakhir

    bool hasActivities = false;
    QList<Activity> activities;
    QList<Announcement> announcements;
};

// Semua angka berasal dari database (tidak ada data contoh). Bagian yang dimuat bergantung pada permission.
class DashboardService {
public:
    static DashboardData load(Result* status);
};

} // namespace pp
