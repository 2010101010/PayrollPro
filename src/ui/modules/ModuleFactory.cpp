#include "ModuleFactory.h"

namespace pp {

QWidget* ModuleFactory::create(const QString& route) {
    if (route.startsWith(QLatin1String("karyawan/"))) return createHrModule(route);
    if (route.startsWith(QLatin1String("absensi/")) || route.startsWith(QLatin1String("lembur/")) ||
        route.startsWith(QLatin1String("tunjangan/")) || route.startsWith(QLatin1String("kasbon/")))
        return createOpsModule(route);
    if (route.startsWith(QLatin1String("penggajian/"))) return createPayrollModule(route);
    if (route.startsWith(QLatin1String("audit/")) || route.startsWith(QLatin1String("pengaturan/")) || route.startsWith(QLatin1String("cs/")))
        return createAdminModule(route);
    return nullptr;
}

} // namespace pp
