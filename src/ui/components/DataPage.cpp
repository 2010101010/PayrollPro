#include "DataPage.h"

#include "ui/Theme.h"
#include "ui/components/Basics.h"
#include "ui/components/Icons.h"
#include "ui/components/TableFit.h"
#include "ui/components/Toast.h"
#include "utils/Format.h"

#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QStringConverter>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

namespace pp {

namespace {
struct BadgeInfo { QString label, kind; };
BadgeInfo badgeFor(const QString& v) {
    static const QHash<QString, BadgeInfo> m = {
        {"APPROVED", {"Disetujui", "success"}}, {"PENDING", {"Menunggu", "warning"}}, {"REJECTED", {"Ditolak", "danger"}},
        {"INACTIVE", {"Nonaktif", "danger"}}, {"HADIR", {"Hadir", "success"}}, {"TERLAMBAT", {"Terlambat", "warning"}},
        {"PULANG_CEPAT", {"Pulang Cepat", "warning"}}, {"IZIN", {"Izin", "info"}}, {"SAKIT", {"Sakit", "info"}},
        {"CUTI", {"Cuti", "info"}}, {"ALPA", {"Alpa", "danger"}}, {"BERJALAN", {"Berjalan", "warning"}},
        {"LUNAS", {"Lunas", "success"}}, {"DRAFT", {"Draft", "warning"}}, {"FINALIZED", {"Final", "info"}},
        {"PAID", {"Dibayar", "success"}}, {"BARU", {"Baru", "warning"}}, {"DIBACA", {"Dibaca", "info"}},
        {"DIBALAS", {"Dibalas", "success"}}, {"SELESAI", {"Selesai", "success"}}, {"TETAP", {"Tetap", "success"}},
        {"KONTRAK", {"Kontrak", "info"}}, {"MAGANG", {"Magang", "info"}}, {"HARIAN", {"Harian", "info"}},
        {"RESIGN", {"Resign", "danger"}}, {"PESAN", {"Pesan", "info"}}, {"LAPORAN_MASALAH", {"Laporan Masalah", "danger"}},
        {"SARAN", {"Saran", "success"}}, {"1", {"Aktif", "success"}}, {"0", {"Nonaktif", "danger"}},
        {"true", {"Aktif", "success"}}, {"false", {"Nonaktif", "danger"}}};
    return m.value(v, BadgeInfo{v.isEmpty() ? QStringLiteral("-") : v, QStringLiteral("info")});
}
} // namespace

DataPage::DataPage(const DataPageConfig& cfg, QWidget* parent) : QWidget(parent), m_cfg(cfg) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);

    auto* bar = new QHBoxLayout;
    bar->setSpacing(10);
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(300);
    connect(m_timer, &QTimer::timeout, this, &DataPage::reload);

    if (!cfg.searchPlaceholder.isEmpty()) {
        m_search = new QLineEdit;
        m_search->setPlaceholderText(cfg.searchPlaceholder);
        m_search->setFixedWidth(300);
        m_search->addAction(Icons::icon(QStringLiteral("search"), Theme::Muted, 16), QLineEdit::LeadingPosition);
        connect(m_search, &QLineEdit::textChanged, m_timer, qOverload<>(&QTimer::start));
        bar->addWidget(m_search);
    }
    for (const FilterSpec& f : cfg.filters) {
        auto* c = new QComboBox;
        for (const auto& o : f.options) c->addItem(o.first, o.second);
        connect(c, qOverload<int>(&QComboBox::currentIndexChanged), this, &DataPage::reload);
        m_filters.append(c);
        bar->addWidget(c);
    }
    bar->addStretch();
    for (const ToolButton& tb : cfg.toolButtons) {
        auto* b = new QPushButton(tb.title);
        if (!tb.variant.isEmpty()) b->setProperty("variant", tb.variant);
        if (!tb.icon.isEmpty()) b->setIcon(Icons::icon(tb.icon, tb.variant == QLatin1String("primary") ? QColor(Qt::white) : Theme::Text, 16));
        b->setCursor(Qt::PointingHandCursor);
        const auto handler = tb.handler;
        connect(b, &QPushButton::clicked, this, [this, handler] { if (handler) handler(this); });
        bar->addWidget(b);
    }
    auto* refresh = new QPushButton;
    refresh->setIcon(Icons::icon(QStringLiteral("refresh"), Theme::Text, 16));
    refresh->setToolTip(QStringLiteral("Muat ulang"));
    refresh->setCursor(Qt::PointingHandCursor);
    connect(refresh, &QPushButton::clicked, this, [this] {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        this->refresh();
        QGuiApplication::restoreOverrideCursor();
    });
    bar->addWidget(refresh);
    if (!cfg.addText.isEmpty()) {
        auto* add = new QPushButton(cfg.addText);
        add->setProperty("variant", QStringLiteral("primary"));
        add->setIcon(Icons::icon(QStringLiteral("plus"), Qt::white, 16));
        add->setCursor(Qt::PointingHandCursor);
        connect(add, &QPushButton::clicked, this, [this] { if (m_cfg.onAdd) m_cfg.onAdd(this); });
        bar->addWidget(add);
    }
    root->addLayout(bar);

    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(8, 8, 8, 8);
    m_stack = new QStackedWidget;
    const int ncols = cfg.columns.size() + (cfg.actions.isEmpty() ? 0 : 1);
    m_table = new QTableWidget(0, ncols);
    QStringList heads;
    for (const Col& c : cfg.columns) heads << c.title;
    if (!cfg.actions.isEmpty()) heads << QStringLiteral("Aksi");
    m_table->setHorizontalHeaderLabels(heads);
    for (int i = 0; i < cfg.columns.size(); ++i) {
        const Col::Type t = cfg.columns[i].type;
        if (t == Col::Money || t == Col::Number)
            if (auto* h = m_table->horizontalHeaderItem(i)) h->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    }
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(52);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->horizontalHeader()->setHighlightSections(false);
    int stretchCol = -1;
    for (int i = 0; i < cfg.columns.size(); ++i) if (cfg.columns[i].stretch) { stretchCol = i; break; }
    if (stretchCol < 0) stretchCol = cfg.columns.size() > 1 ? 1 : 0;
    TableFit::install(m_table, stretchCol);

    m_empty = new EmptyState(EmptyState::Empty, QStringLiteral("inbox"), cfg.emptyTitle, cfg.emptyText);
    m_error = new EmptyState(EmptyState::Error, QStringLiteral("alert"), QStringLiteral("Gagal memuat data"),
                             QStringLiteral("Terjadi kesalahan saat mengambil data."), QStringLiteral("Coba lagi"));
    connect(m_error, &EmptyState::actionClicked, this, &DataPage::reload);
    m_stack->addWidget(m_table);
    m_stack->addWidget(m_empty);
    m_stack->addWidget(m_error);
    cl->addWidget(m_stack, 1);

    auto* foot = new QHBoxLayout;
    m_summary = new QLabel;
    m_summary->setObjectName(QStringLiteral("H3"));
    foot->addWidget(m_summary);
    m_updated = new QLabel;
    m_updated->setObjectName(QStringLiteral("Caption"));
    foot->addSpacing(14);
    foot->addWidget(m_updated);
    foot->addStretch();
    m_pager = new PaginationBar;
    connect(m_pager, &PaginationBar::pageChanged, this, &DataPage::render);
    foot->addWidget(m_pager);
    cl->addLayout(foot);
    root->addWidget(card, 1);

    reload();
}

QVariant DataPage::filterValue(int i) const { return i >= 0 && i < m_filters.size() ? m_filters[i]->currentData() : QVariant(); }
QString DataPage::searchText() const { return m_search ? m_search->text().trimmed() : QString(); }

void DataPage::report(const Result& r, const QString& okTitle) {
    Toast::notify(this, r.ok ? Toast::Success : Toast::Error, r.ok ? okTitle : QStringLiteral("Tidak dapat diproses"), r.message);
}

void DataPage::reload() {
    QVariantList fv;
    for (QComboBox* c : m_filters) fv << c->currentData();
    Result st = Result::success();
    m_rows = m_cfg.load ? m_cfg.load(searchText(), fv, &st) : QList<QVariantMap>();
    if (!st.ok) {
        m_error->setContent(QStringLiteral("Gagal memuat data"), st.message.isEmpty() ? QStringLiteral("Terjadi kesalahan saat mengambil data.") : st.message);
        m_stack->setCurrentWidget(m_error);
        m_summary->clear();
        if (m_updated) m_updated->setText(QStringLiteral("Gagal memperbarui"));
        return;
    }
    m_pager->setTotal(m_rows.size(), m_cfg.pageSize);
    m_pager->setPage(0);
    m_summary->setText(m_cfg.summary ? m_cfg.summary(m_rows) : QString());
    render();
    m_lastLoad = QDateTime::currentDateTime();
    if (m_updated) m_updated->setText(QStringLiteral("Diperbarui %1").arg(m_lastLoad.toString(QStringLiteral("HH:mm:ss"))));
}

void DataPage::refresh() {
    const int keep = m_pager->page();
    reload();
    if (!m_rows.isEmpty()) m_pager->setPage(keep);   // setPage membatasi ke halaman terakhir yang masih ada, lalu menggambar ulang
}

void DataPage::refreshIfStale(int maxAgeMs) {
    if (!m_lastLoad.isValid() || m_lastLoad.msecsTo(QDateTime::currentDateTime()) > maxAgeMs) refresh();
}

QString DataPage::cellText(const Col& c, const QVariant& v) const {
    if (v.isNull() || !v.isValid()) return QStringLiteral("-");
    switch (c.type) {
    case Col::Money: return Fmt::rupiah(v.toDouble());
    case Col::Number: return Fmt::idLocale().toString(v.toDouble(), 'f', c.decimals);
    case Col::Date: { const QDate d = v.toDate(); return d.isValid() ? Fmt::idLocale().toString(d, QStringLiteral("dd MMM yyyy")) : QStringLiteral("-"); }
    case Col::DateTimeLocal: { const QDateTime d = v.toDateTime(); return d.isValid() ? Fmt::idLocale().toString(d, QStringLiteral("dd MMM yyyy HH:mm")) : QStringLiteral("-"); }
    case Col::DateTimeUtc: return Fmt::utcToLocal(v);
    case Col::Time: { const QTime t = v.toTime(); return t.isValid() ? t.toString(QStringLiteral("HH:mm")) : QStringLiteral("-"); }
    case Col::Badge: return badgeFor(v.toString()).label;
    case Col::Text: break;
    }
    const QString s = v.toString();
    return s.isEmpty() ? QStringLiteral("-") : s;
}

void DataPage::render() {
    m_table->setRowCount(0);
    if (m_rows.isEmpty()) { m_stack->setCurrentWidget(m_empty); return; }
    const int from = m_pager->page() * m_cfg.pageSize;
    const int to = qMin(from + m_cfg.pageSize, int(m_rows.size()));
    m_table->setRowCount(to - from);
    for (int r = from; r < to; ++r) {
        const QVariantMap& row = m_rows[r];
        const int tr = r - from;
        for (int c = 0; c < m_cfg.columns.size(); ++c) {
            const Col& col = m_cfg.columns[c];
            const QVariant v = row.value(col.key);
            if (col.type == Col::Badge) {
                auto* w = new QWidget;
                auto* l = new QHBoxLayout(w);
                l->setContentsMargins(12, 0, 8, 0);
                const BadgeInfo bi = badgeFor(v.toString());
                auto* b = new QLabel(bi.label);
                b->setProperty("badge", bi.kind);
                b->ensurePolished();                              // terapkan gaya dulu agar ukurannya benar
                b->setMinimumWidth(b->sizeHint().width());        // teks badge tidak boleh terpotong
                l->addWidget(b, 0, Qt::AlignLeft | Qt::AlignVCenter);
                l->addStretch();
                m_table->setCellWidget(tr, c, w);
            } else {
                auto* it = new QTableWidgetItem(cellText(col, v));
                it->setToolTip(it->text());
                if (col.type == Col::Money || col.type == Col::Number) it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
                m_table->setItem(tr, c, it);
            }
        }
        if (!m_cfg.actions.isEmpty()) {
            auto* w = new QWidget;
            auto* l = new QHBoxLayout(w);
            l->setContentsMargins(12, 0, 8, 0);
            l->setSpacing(8);
            for (const RowAction& a : m_cfg.actions) {
                if (a.visible && !a.visible(row)) continue;
                auto* b = new QPushButton(a.title);
                b->setProperty("variant", a.variant.isEmpty() ? QStringLiteral("ghost") : a.variant);
                b->setCursor(Qt::PointingHandCursor);
                b->setStyleSheet(QStringLiteral("padding: 6px 12px;"));
                const auto handler = a.handler;
                connect(b, &QPushButton::clicked, this, [this, handler, row] { if (handler) handler(row, this); });
                l->addWidget(b);
            }
            l->addStretch();
            m_table->setCellWidget(tr, m_cfg.columns.size(), w);
        }
    }
    m_stack->setCurrentWidget(m_table);
    TableFit::apply(m_table);
}

bool DataPage::exportCsv(const QString& path, QString* error) const {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) { if (error) *error = f.errorString(); return false; }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out.setGenerateByteOrderMark(true);   // agar Excel membaca UTF-8 dengan benar
    auto esc = [](QString s) { s.replace(QLatin1Char('"'), QStringLiteral("\"\"")); return QLatin1Char('"') + s + QLatin1Char('"'); };
    QStringList head;
    for (const Col& c : m_cfg.columns) head << esc(c.title);
    out << head.join(QLatin1Char(',')) << "\r\n";
    for (const QVariantMap& r : m_rows) {
        QStringList cells;
        for (const Col& c : m_cfg.columns) cells << esc(cellText(c, r.value(c.key)));
        out << cells.join(QLatin1Char(',')) << "\r\n";
    }
    return true;
}

} // namespace pp
