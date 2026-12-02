#include "ModuleFactory.h"
#include "ModuleUtil.h"

#include <QMessageBox>

namespace pp {

using namespace mod;

namespace {

QList<FormField> employeeFields() {
    QList<FormField> f;
    f << field("employee_code", "Kode Karyawan", FormField::Text, true, 20);
    f << field("full_name", "Nama Lengkap", FormField::Text, true, 150);
    f << field("nik", "NIK (opsional)", FormField::Text, false, 20);
    FormField g = field("gender", "Jenis Kelamin", FormField::Combo, true);
    g.options = {{QStringLiteral("Laki-laki"), QStringLiteral("L")}, {QStringLiteral("Perempuan"), QStringLiteral("P")}};
    f << g;
    FormField bd = field("birth_date", "Tanggal Lahir", FormField::Date);
    bd.def = QDate(1990, 1, 1);
    f << bd;
    f << field("phone", "Telepon", FormField::Text, false, 25);
    f << field("email", "Email", FormField::Text, false, 150);
    f << field("address", "Alamat", FormField::Text, false, 300);
    FormField dep = field("department_id", "Departemen", FormField::Combo, true);
    dep.options = HrService::departmentOptions();
    f << dep;
    FormField pos = field("position_id", "Jabatan", FormField::Combo, true);
    pos.options = HrService::positionOptions();
    f << pos;
    FormField st = field("employment_status", "Status Karyawan", FormField::Combo, true);
    for (const QString& s : HrService::statuses()) st.options.append({s, s});
    st.def = QStringLiteral("TETAP");
    f << st;
    FormField jd = field("join_date", "Tanggal Masuk", FormField::Date, true);
    jd.def = QDate::currentDate();
    f << jd;
    f << field("basic_salary", "Gaji Pokok", FormField::Money, true);
    f << field("bank_name", "Bank", FormField::Text, false, 60);
    f << field("bank_account", "No. Rekening", FormField::Text, false, 40);
    f << field("npwp", "NPWP", FormField::Text, false, 25);
    FormField pt = field("ptkp_status", "Status PTKP (pajak)", FormField::Combo, true);
    for (const QString& s : HrService::ptkpStatuses()) pt.options.append({s, s});
    pt.def = QStringLiteral("TK/0");
    pt.hint = QStringLiteral("TK = tidak kawin, K = kawin; angka = jumlah tanggungan (maks. 3). Menentukan tarif PPh 21.");
    f << pt;
    return f;
}

QWidget* employeesPage() {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.addText = QStringLiteral("Tambah Karyawan");
    c.emptyTitle = QStringLiteral("Belum ada karyawan");
    c.emptyText = QStringLiteral("Klik “Tambah Karyawan” untuk memasukkan data karyawan pertama.");
    c.columns = {{"employee_code", "Kode"}, {"full_name", "Nama", Col::Text, 0, true}, {"department_name", "Departemen"},
                 {"position_name", "Jabatan"}, {"employment_status", "Status", Col::Badge}, {"join_date", "Tgl Masuk", Col::Date},
                 {"basic_salary", "Gaji Pokok", Col::Money}};
    Options st = withFirst(QStringLiteral("Semua status"), {});
    for (const QString& s : HrService::statuses()) st.append({s, s});
    c.filters = {filter(st), filter({{QStringLiteral("Aktif"), 1}, {QStringLiteral("Nonaktif"), 0}})};
    c.load = [](const QString& s, const QVariantList& f, Result* r) { return HrService::employees(s, f.value(0).toString(), f.value(1).toInt(), r); };
    c.onAdd = [](DataPage* p) {
        QVariantMap init;
        runForm(p, QStringLiteral("Tambah Karyawan"), employeeFields(), init, [](const QVariantMap& v) { return HrService::saveEmployee(v, 0); });
    };
    c.actions = {
        {"Detail", "ghost", {}, [](const QVariantMap& r, DataPage* p) {
             const QStringList lines = {
                 QStringLiteral("<b>%1</b> (%2)").arg(r.value("full_name").toString().toHtmlEscaped(), r.value("employee_code").toString().toHtmlEscaped()),
                 QStringLiteral("%1 / %2").arg(r.value("department_name").toString().toHtmlEscaped(), r.value("position_name").toString().toHtmlEscaped()),
                 QStringLiteral("Status: %1").arg(r.value("employment_status").toString()),
                 QStringLiteral("Tanggal masuk: %1").arg(r.value("join_date").toDate().toString(Qt::ISODate)),
                 QStringLiteral("Gaji pokok: Rp %1").arg(QString::number(r.value("basic_salary").toDouble(), 'f', 0)),
                 QStringLiteral("Telepon: %1").arg(r.value("phone").toString().toHtmlEscaped()),
                 QStringLiteral("Email: %1").arg(r.value("email").toString().toHtmlEscaped()),
                 QStringLiteral("Bank: %1 %2").arg(r.value("bank_name").toString().toHtmlEscaped(), r.value("bank_account").toString().toHtmlEscaped()),
                 QStringLiteral("NPWP: %1").arg(r.value("npwp").toString().toHtmlEscaped()),
                 QStringLiteral("<br>Kode QR absensi:<br>%1").arg(r.value("qr_token").toString())};
             QMessageBox::information(p, QStringLiteral("Detail Karyawan"), lines.join(QStringLiteral("<br>")));
         }},
        {"Edit", "ghost", [](const QVariantMap& r) { return r.value("is_active").toBool(); }, [](const QVariantMap& r, DataPage* p) {
             const int id = r.value("employee_id").toInt();
             runForm(p, QStringLiteral("Edit Karyawan"), employeeFields(), r, [id](const QVariantMap& v) { return HrService::saveEmployee(v, id); });
         }},
        {"Hapus", "danger", [](const QVariantMap& r) { return r.value("is_active").toBool(); }, [](const QVariantMap& r, DataPage* p) {
             if (ConfirmDialog::ask(p, QStringLiteral("Hapus karyawan"), QStringLiteral("Hapus %1 dari daftar aktif? Riwayat gaji dan absensinya tetap tersimpan.").arg(r.value("full_name").toString()), QStringLiteral("Hapus"), true))
                 done(p, HrService::setEmployeeActive(r.value("employee_id").toInt(), false));
         }},
        {"Aktifkan", "success", [](const QVariantMap& r) { return !r.value("is_active").toBool(); }, [](const QVariantMap& r, DataPage* p) {
             done(p, HrService::setEmployeeActive(r.value("employee_id").toInt(), true));
         }}};
    return new DataPage(c);
}

QWidget* departmentsPage() {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari departemen…");
    c.addText = QStringLiteral("Tambah Departemen");
    c.columns = {{"department_code", "Kode"}, {"department_name", "Nama Departemen", Col::Text, 0, true}, {"description", "Keterangan"},
                 {"employee_count", "Karyawan", Col::Number}, {"is_active", "Status", Col::Badge}};
    c.load = [](const QString& s, const QVariantList&, Result* r) { return HrService::departments(s, r); };
    auto fields = [](bool edit) {
        QList<FormField> f{field("department_code", "Kode", FormField::Text, true, 20), field("department_name", "Nama Departemen", FormField::Text, true, 100),
                           field("description", "Keterangan", FormField::Text, false, 250)};
        if (edit) f << field("is_active", "Departemen aktif", FormField::Check);
        return f;
    };
    c.onAdd = [fields](DataPage* p) { runForm(p, QStringLiteral("Tambah Departemen"), fields(false), {}, [](const QVariantMap& v) { return HrService::saveDepartment(v, 0); }); };
    c.actions = {
        {"Edit", "ghost", {}, [fields](const QVariantMap& r, DataPage* p) {
             const int id = r.value("department_id").toInt();
             runForm(p, QStringLiteral("Edit Departemen"), fields(true), r, [id](const QVariantMap& v) { return HrService::saveDepartment(v, id); });
         }},
        {"Hapus", "danger", {}, [](const QVariantMap& r, DataPage* p) {
             if (ConfirmDialog::ask(p, QStringLiteral("Hapus departemen"), QStringLiteral("Hapus departemen %1? Bila masih dipakai, departemen hanya dinonaktifkan.").arg(r.value("department_name").toString()), QStringLiteral("Hapus"), true))
                 done(p, HrService::deleteDepartment(r.value("department_id").toInt()));
         }}};
    return new DataPage(c);
}

QWidget* positionsPage() {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari jabatan…");
    c.addText = QStringLiteral("Tambah Jabatan");
    c.columns = {{"position_code", "Kode"}, {"position_name", "Nama Jabatan", Col::Text, 0, true}, {"department_name", "Departemen"},
                 {"employee_count", "Karyawan", Col::Number}, {"is_active", "Status", Col::Badge}};
    c.load = [](const QString& s, const QVariantList&, Result* r) { return HrService::positions(s, r); };
    auto fields = [](bool edit) {
        QList<FormField> f{field("position_code", "Kode", FormField::Text, true, 20), field("position_name", "Nama Jabatan", FormField::Text, true, 100)};
        FormField d = field("department_id", "Departemen", FormField::Combo);
        d.options = withFirst(QStringLiteral("(Semua departemen)"), HrService::departmentOptions());
        f << d << field("description", "Keterangan", FormField::Text, false, 250);
        if (edit) f << field("is_active", "Jabatan aktif", FormField::Check);
        return f;
    };
    c.onAdd = [fields](DataPage* p) { runForm(p, QStringLiteral("Tambah Jabatan"), fields(false), {}, [](const QVariantMap& v) { return HrService::savePosition(v, 0); }); };
    c.actions = {
        {"Edit", "ghost", {}, [fields](const QVariantMap& r, DataPage* p) {
             const int id = r.value("position_id").toInt();
             runForm(p, QStringLiteral("Edit Jabatan"), fields(true), r, [id](const QVariantMap& v) { return HrService::savePosition(v, id); });
         }},
        {"Hapus", "danger", {}, [](const QVariantMap& r, DataPage* p) {
             if (ConfirmDialog::ask(p, QStringLiteral("Hapus jabatan"), QStringLiteral("Hapus jabatan %1? Bila masih dipakai, jabatan hanya dinonaktifkan.").arg(r.value("position_name").toString()), QStringLiteral("Hapus"), true))
                 done(p, HrService::deletePosition(r.value("position_id").toInt()));
         }}};
    return new DataPage(c);
}

QWidget* statusPage() {
    DataPageConfig c;
    c.searchPlaceholder = QStringLiteral("Cari nama atau kode karyawan…");
    c.columns = {{"employee_code", "Kode"}, {"full_name", "Nama", Col::Text, 0, true}, {"department_name", "Departemen"},
                 {"employment_status", "Status Saat Ini", Col::Badge}, {"end_date", "Tgl Berakhir", Col::Date}};
    Options st = withFirst(QStringLiteral("Semua status"), {});
    for (const QString& s : HrService::statuses()) st.append({s, s});
    c.filters = {filter(st)};
    c.load = [](const QString& s, const QVariantList& f, Result* r) { return HrService::employees(s, f.value(0).toString(), 1, r); };
    c.actions = {{"Ubah Status", "ghost", {}, [](const QVariantMap& r, DataPage* p) {
        bool ok = false;
        const QStringList items = HrService::statuses();
        const QString choice = ConfirmDialog::askChoice(p, QStringLiteral("Ubah status karyawan"), QStringLiteral("Status baru untuk %1:").arg(r.value("full_name").toString()),
                                                        items, int(items.indexOf(r.value("employment_status").toString())), &ok);
        if (ok) done(p, HrService::setEmploymentStatus(r.value("employee_id").toInt(), choice));
    }}};
    return new DataPage(c);
}

} // namespace

QWidget* createHrModule(const QString& route) {
    if (route == QLatin1String("karyawan/data")) return employeesPage();
    if (route == QLatin1String("karyawan/departemen")) return departmentsPage();
    if (route == QLatin1String("karyawan/jabatan")) return positionsPage();
    if (route == QLatin1String("karyawan/status")) return statusPage();
    return nullptr;
}

} // namespace pp
