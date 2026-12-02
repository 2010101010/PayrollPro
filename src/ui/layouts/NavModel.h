#pragma once
#include "security/SessionContext.h"
#include <QList>
#include <QString>
#include <QStringList>

namespace pp {

struct NavChild {
    QString route;
    QString title;
    QString perms;   // daftar permission dipisah koma (salah satu cukup); kosong = ikut grup
};

struct NavGroup {
    QString id;      // grup tanpa anak: id = route
    QString title;
    QString icon;
    QString perms;   // kosong = semua pengguna yang sudah login
    QList<NavChild> children;
};

// Struktur menu sesuai spesifikasi. Visibilitas menu hanyalah kenyamanan UI;
// setiap service tetap memeriksa permission sendiri.
class NavModel {
public:
    static const QList<NavGroup>& groups() {
        static const QList<NavGroup> g = {
            {"dashboard", "Dashboard", "home", "dashboard.view", {}},
            {"karyawan", "Manajemen Karyawan", "users", "employee.view,employee.manage", {
                {"karyawan/data", "Data Karyawan", ""}, {"karyawan/jabatan", "Jabatan", ""},
                {"karyawan/departemen", "Departemen", ""}, {"karyawan/status", "Status Karyawan", ""}}},
            {"absensi", "Absensi", "clock", "attendance.scan,attendance.view_own,attendance.manage", {
                {"absensi/data", "Data Kehadiran", "attendance.manage"},
                {"absensi/qr", "Absensi QR Code", "attendance.scan,attendance.manage"},
                {"absensi/riwayat", "Riwayat Absensi", "attendance.view_own,attendance.manage"},
                {"absensi/rekap", "Rekap Absensi", "attendance.manage"},
                {"absensi/izin", "Izin", "attendance.manage"}, {"absensi/sakit", "Sakit", "attendance.manage"},
                {"absensi/terlambat", "Terlambat", "attendance.manage"},
                {"absensi/pulangcepat", "Pulang Cepat", "attendance.manage"}}},
            {"lembur", "Lembur", "moon", "overtime.request,overtime.approve", {
                {"lembur/pengajuan", "Pengajuan Lembur", ""}, {"lembur/persetujuan", "Persetujuan Lembur", "overtime.approve"},
                {"lembur/riwayat", "Riwayat Lembur", ""}, {"lembur/perhitungan", "Perhitungan Lembur", "overtime.approve"}}},
            {"tunjangan", "Tunjangan", "gift", "allowance.manage", {
                {"tunjangan/jenis", "Jenis Tunjangan", ""}, {"tunjangan/tambah", "Tambah Tunjangan", ""},
                {"tunjangan/nominal", "Pengaturan Nominal", ""}, {"tunjangan/riwayat", "Riwayat Tunjangan", ""}}},
            {"kasbon", "Kasbon", "wallet", "cashadvance.request,cashadvance.approve", {
                {"kasbon/pengajuan", "Pengajuan Kasbon", ""}, {"kasbon/persetujuan", "Persetujuan Kasbon", "cashadvance.approve"},
                {"kasbon/pembayaran", "Pembayaran Kasbon", "cashadvance.approve"}, {"kasbon/riwayat", "Riwayat Kasbon", ""},
                {"kasbon/sisa", "Sisa Cicilan", ""}}},
            {"penggajian", "Penggajian", "cash", "payroll.process,payroll.view_all,payslip.view_own", {
                {"penggajian/hitung", "Perhitungan Gaji", "payroll.process"}, {"penggajian/pokok", "Gaji Pokok", "payroll.process"},
                {"penggajian/tunjangan", "Tunjangan", "payroll.process"}, {"penggajian/potongan", "Potongan", "payroll.process"},
                {"penggajian/lembur", "Lembur", "payroll.process"}, {"penggajian/kasbon", "Kasbon", "payroll.process"},
                {"penggajian/slip", "Slip Gaji", "payslip.view_own,payroll.view_all"},
                {"penggajian/riwayat", "Riwayat Penggajian", "payroll.view_all"},
                {"penggajian/laporan", "Cetak dan Ekspor Laporan", "payroll.process"}}},
            {"akun", "Akun Pengguna", "user", "user.manage,user.approve", {
                {"akun/daftar", "Daftar Akun", "user.manage"}, {"akun/persetujuan", "Persetujuan Akun", "user.approve"},
                {"akun/penolakan", "Penolakan Akun", "user.approve"}, {"akun/role", "Pengaturan Role", "user.manage"},
                {"akun/aktivasi", "Aktivasi dan Penonaktifan", "user.manage"}}},
            {"audit", "Audit Log", "shield", "auditlog.view", {
                {"audit/login", "Riwayat Login", ""}, {"audit/aktivitas", "Aktivitas Pengguna", ""},
                {"audit/perubahan", "Perubahan Data", ""}, {"audit/admin", "Aktivitas Admin", ""}}},
            {"pengaturan", "Pengaturan", "sliders", "settings.manage", {
                {"pengaturan/profil", "Profil Perusahaan", ""}, {"pengaturan/aplikasi", "Pengaturan Aplikasi", ""},
                {"pengaturan/database", "Pengaturan Database", ""}, {"pengaturan/notifikasi", "Pengaturan Notifikasi", "announcement.send"},
                {"pengaturan/keamanan", "Pengaturan Keamanan", ""}}},
            {"cs", "Staff Service", "headset", "cs.send,cs.manage", {
                {"cs/pesan", "Kirim Pesan", "cs.send"}, {"cs/laporan", "Kirim Laporan Masalah", "cs.send"},
                {"cs/saran", "Saran dan Masukan", "cs.send"}, {"cs/riwayat", "Riwayat Pesan", ""}}},
            {"about", "Tentang Aplikasi", "info", "", {}},
        };
        return g;
    }

    static bool anyAllowed(const QString& perms) {
        if (perms.isEmpty()) return true;
        const SessionContext& s = SessionContext::instance();
        for (const QString& p : perms.split(QLatin1Char(','), Qt::SkipEmptyParts))
            if (s.has(p.trimmed())) return true;
        return false;
    }

    static QString effectivePerms(const NavGroup& g, const NavChild& c) {
        return c.perms.isEmpty() ? g.perms : c.perms;
    }

    // Mencari grup/anak untuk sebuah route. Mengembalikan false bila route tidak dikenal.
    static bool find(const QString& route, const NavGroup** group, const NavChild** child) {
        for (const NavGroup& g : groups()) {
            if (g.children.isEmpty()) {
                if (g.id == route) { *group = &g; *child = nullptr; return true; }
                continue;
            }
            for (const NavChild& c : g.children)
                if (c.route == route) { *group = &g; *child = &c; return true; }
        }
        return false;
    }

    static bool routeAllowed(const QString& route) {
        const NavGroup* g = nullptr; const NavChild* c = nullptr;
        if (!find(route, &g, &c)) return false;
        return anyAllowed(c ? effectivePerms(*g, *c) : g->perms);
    }

    // Route yang sudah memiliki halaman nyata pada Paket A.
    static bool implemented(const QString& route) {
        return true;   // semua route kini memiliki halaman
    }
};

} // namespace pp
