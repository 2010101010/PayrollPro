#pragma once
#include "services/DashboardService.h"
#include <QAbstractButton>
#include <QColor>
#include <QFrame>
#include <QList>
#include <QVector>
#include <QWidget>

class QPushButton;

namespace pp {

// Latar isi dashboard: foto gedung di bagian atas yang memudar ke warna latar.
class BannerBody : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent*) override;
};

// Kartu ringkasan: kotak ikon berwarna, nilai, keterangan, dan grafik mini.
class StatTile : public QAbstractButton {
    Q_OBJECT
public:
    StatTile(const QString& title, const QString& icon, const QColor& accent, QWidget* parent = nullptr);
    void setValue(const QString& value, const QString& shortValue = QString());
    void setHint(const QString& hint, const QColor& color = QColor());
    void setSeries(const QVector<double>& series);
    QSize sizeHint() const override { return {210, 118}; }
    QSize minimumSizeHint() const override { return {150, 118}; }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QString m_title, m_icon, m_value, m_short, m_hint;
    QColor m_accent, m_hintColor;
    QVector<double> m_series;
};

// Cincin status kehadiran hari ini.
class DonutChart : public QWidget {
    Q_OBJECT
public:
    struct Slice { QString label; int value; QColor color; };
    explicit DonutChart(QWidget* parent = nullptr);
    // total = jumlah karyawan aktif; sisa yang belum tercatat digambar abu-abu.
    void setData(const QList<Slice>& slices, int total);
    QSize sizeHint() const override { return {280, 230}; }
    QSize minimumSizeHint() const override { return {190, 230}; }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QList<Slice> m_slices;
    int m_total = 0;
};

class ActivityTimeline : public QWidget {
    Q_OBJECT
public:
    explicit ActivityTimeline(const QList<DashboardData::Activity>& items, QWidget* parent = nullptr);
    QSize sizeHint() const override { return {260, static_cast<int>(m_items.size()) * 54}; }
    QSize minimumSizeHint() const override { return {200, static_cast<int>(m_items.size()) * 54}; }
protected:
    void paintEvent(QPaintEvent*) override;
    bool event(QEvent* e) override;   // tooltip teks lengkap
private:
    QList<DashboardData::Activity> m_items;
};

class ActionTile : public QAbstractButton {
    Q_OBJECT
public:
    ActionTile(const QString& title, const QString& icon, const QColor& accent, QWidget* parent = nullptr);
    QSize sizeHint() const override { return {92, 108}; }
    QSize minimumSizeHint() const override { return {62, 108}; }
protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
private:
    QString m_title, m_icon;
    QColor m_accent;
};

// Kartu biru tua "Tentang Aplikasi".
class PromoCard : public QFrame {
    Q_OBJECT
public:
    explicit PromoCard(QWidget* parent = nullptr);
signals:
    void aboutClicked();
protected:
    void paintEvent(QPaintEvent*) override;
};

} // namespace pp
