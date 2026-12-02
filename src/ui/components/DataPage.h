#pragma once
#include <QDateTime>
#include "utils/Result.h"
#include <QList>
#include <QPair>
#include <QVariantMap>
#include <QWidget>
#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QStackedWidget;
class QTableWidget;
class QTimer;
class QHBoxLayout;

namespace pp {

class EmptyState;
class PaginationBar;
class DataPage;

struct Col {
    enum Type { Text, Money, Number, Date, DateTimeLocal, DateTimeUtc, Time, Badge };
    QString key, title;
    Type type = Text;
    int decimals = 0;
    bool stretch = false;
};

struct FilterSpec {
    QList<QPair<QString, QVariant>> options;   // opsi pertama = nilai awal
};

struct RowAction {
    QString title;
    QString variant;   // success | danger | ghost | primary
    std::function<bool(const QVariantMap&)> visible;                 // kosong = selalu tampil
    std::function<void(const QVariantMap&, DataPage*)> handler;
};

struct ToolButton {
    QString title;
    QString variant;
    QString icon;
    std::function<void(DataPage*)> handler;
};

struct DataPageConfig {
    QString emptyTitle = QStringLiteral("Belum ada data");
    QString emptyText = QStringLiteral("Data akan muncul di sini setelah ditambahkan.");
    QString addText;                       // kosong = tanpa tombol tambah
    QString searchPlaceholder;             // kosong = tanpa kotak cari
    QList<Col> columns;
    QList<FilterSpec> filters;
    std::function<QList<QVariantMap>(const QString& search, const QVariantList& filters, Result* st)> load;
    std::function<QString(const QList<QVariantMap>&)> summary;
    std::function<void(DataPage*)> onAdd;
    QList<RowAction> actions;
    QList<ToolButton> toolButtons;
    int pageSize = 12;
};

// Halaman tabel generik: pencarian, filter, pagination, aksi baris, loading/empty/error state.
class DataPage : public QWidget {
    Q_OBJECT
public:
    explicit DataPage(const DataPageConfig& cfg, QWidget* parent = nullptr);
    void reload();                                   // muat ulang dan kembali ke halaman 1
    void refresh();                                  // muat ulang sambil mempertahankan halaman tabel yang sedang dibuka
    void refreshIfStale(int maxAgeMs = 3000);        // dipakai saat halaman dibuka kembali: muat ulang bila datanya sudah lama
    const QList<QVariantMap>& rows() const { return m_rows; }
    QVariant filterValue(int i) const;
    QString searchText() const;
    const DataPageConfig& config() const { return m_cfg; }
    QString cellText(const Col& c, const QVariant& v) const;
    bool exportCsv(const QString& path, QString* error) const;
    void report(const Result& r, const QString& okTitle = QStringLiteral("Berhasil"));   // toast hasil operasi
private:
    void render();
    DataPageConfig m_cfg;
    QList<QVariantMap> m_rows;
    QList<QComboBox*> m_filters;
    QLineEdit* m_search = nullptr;
    QTimer* m_timer;
    QStackedWidget* m_stack;
    QTableWidget* m_table;
    EmptyState* m_empty;
    EmptyState* m_error;
    PaginationBar* m_pager;
    QLabel* m_summary;
    QLabel* m_updated = nullptr;   // "Diperbarui HH:mm:ss"
    QDateTime m_lastLoad;
};

} // namespace pp
