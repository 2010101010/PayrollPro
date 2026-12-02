#include "TableFit.h"

#include <QEvent>
#include <QHeaderView>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QTimer>

namespace pp::TableFit {

namespace {
constexpr int kMaxTextColumn = 340;    // kolom teks sangat panjang dibatasi (teks lengkap ada di tooltip)
constexpr int kMinStretch = 150;

class FullCellDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const override {
        editor->setGeometry(option.rect);
    }
};

class Fitter : public QObject {
public:
    Fitter(QTableWidget* table, int stretch) : QObject(table), m_table(table), m_stretch(stretch) {
        setObjectName(QStringLiteral("TableFitter"));
    }
    void fit() {
        if (m_busy || m_table->columnCount() == 0) return;
        m_busy = true;
        for (QWidget* w : m_table->viewport()->findChildren<QWidget*>()) w->ensurePolished();
        m_table->resizeColumnsToContents();
        int total = 0;
        for (int c = 0; c < m_table->columnCount(); ++c) {
            bool hasWidget = false;
            for (int r = 0; r < m_table->rowCount() && !hasWidget; ++r) hasWidget = m_table->cellWidget(r, c) != nullptr;
            int w = m_table->columnWidth(c) + 4;
            if (!hasWidget) w = qMin(w, kMaxTextColumn);
            if (c == m_stretch) w = qMax(w, kMinStretch);
            m_table->setColumnWidth(c, w);
            total += w;
        }
        const int spare = m_table->viewport()->width() - total;
        if (spare > 0 && m_stretch >= 0 && m_stretch < m_table->columnCount())
            m_table->setColumnWidth(m_stretch, m_table->columnWidth(m_stretch) + spare);
        m_busy = false;
    }
protected:
    bool eventFilter(QObject* obj, QEvent* e) override {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Show) QTimer::singleShot(0, this, [this] { fit(); });
        return QObject::eventFilter(obj, e);
    }
private:
    QTableWidget* m_table;
    int m_stretch;
    bool m_busy = false;
};
} // namespace

void install(QTableWidget* table, int stretchColumn) {
    table->setItemDelegate(new FullCellDelegate(table));
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    // Bawaan Qt: judul kolom di tengah, dan 'text-align' di QSS tidak berlaku untuk QHeaderView::section.
    // Rata kiri agar sejajar dengan isi sel (kolom angka/uang diatur rata kanan di DataPage).
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    auto* fitter = new Fitter(table, stretchColumn);
    table->viewport()->installEventFilter(fitter);
}

void apply(QTableWidget* table) {
    for (QObject* child : table->children())
        if (child->objectName() == QLatin1String("TableFitter")) {
            auto* fitter = static_cast<Fitter*>(child);
            fitter->fit();
            QTimer::singleShot(0, fitter, [fitter] { fitter->fit(); });   // sekali lagi setelah tata letak selesai
        }
}

} // namespace pp::TableFit
