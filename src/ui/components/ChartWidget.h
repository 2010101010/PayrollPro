#pragma once
#include <QStringList>
#include <QVector>
#include <QWidget>
#include <functional>

class QVariantAnimation;

namespace pp {

// Grafik batang/garis sederhana digambar dengan QPainter (tanpa dependensi QtCharts).
class ChartWidget : public QWidget {
    Q_OBJECT
public:
    enum Kind { Bar, Line };
    explicit ChartWidget(Kind kind, QWidget* parent = nullptr);
    void setData(const QStringList& labels, const QVector<double>& values,
                 std::function<QString(double)> formatter = {});
    // Seri garis tambahan (skala sendiri) dan legenda. Dipanggil sesudah setData().
    void setSecondary(const QVector<double>& values, const QString& primaryName, const QString& secondaryName);
    QSize sizeHint() const override { return {400, 240}; }
    QSize minimumSizeHint() const override { return {260, 180}; }
protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;
private:
    QRectF plotRect() const;
    int indexAt(const QPointF& pos) const;
    Kind m_kind;
    QStringList m_labels;
    QVector<double> m_values;
    std::function<QString(double)> m_fmt;
    QVariantAnimation* m_anim;
    qreal m_progress = 1.0;
    int m_hover = -1;
    QVector<double> m_second;
    QString m_name1, m_name2;
};

} // namespace pp
