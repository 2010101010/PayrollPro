#pragma once
#include <QString>

class QWidget;

namespace pp {

// Membuat halaman modul untuk sebuah route menu. Mengembalikan nullptr bila route bukan modul data.
class ModuleFactory {
public:
    static QWidget* create(const QString& route);
};

QWidget* createHrModule(const QString& route);
QWidget* createOpsModule(const QString& route);
QWidget* createPayrollModule(const QString& route);
QWidget* createAdminModule(const QString& route);

} // namespace pp
