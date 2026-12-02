#include "ChartWidget.h"

#include "ui/Theme.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QVariantAnimation>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <utility>

namespace pp {

ChartWidget::ChartWidget(Kind kind, QWidget* parent) : QWidget(parent), m_kind(kind) {
    setMouseTracking(true);
    m_fmt = [](double v) { return QString::number(v, 'f', 0); };
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(650);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_progress = v.toReal();
        update();
    });
}

void ChartWidget::setData(const QStringList& labels, const QVector<double>& values,
                          std::function<QString(double)> formatter) {
    m_labels = labels;
    m_values = values;
    if (formatter) m_fmt = std::move(formatter);
    m_hover = -1;
    m_anim->stop();
    m_anim->start();
}

void ChartWidget::setSecondary(const QVector<double>& values, const QString& primaryName, const QString& secondaryName) {
    m_second = values;
    m_name1 = primaryName;
    m_name2 = secondaryName;
    update();
}

QRectF ChartWidget::plotRect() const {
    const int legend = m_name2.isEmpty() ? 0 : 24;
    return QRectF(52, 14, width() - 52 - 14, height() - 14 - 30 - legend);
}

int ChartWidget::indexAt(const QPointF& pos) const {
    if (m_values.isEmpty()) return -1;
    const QRectF r = plotRect();
    if (!r.adjusted(0, -10, 0, 30).contains(pos)) return -1;
    const double slot = r.width() / m_values.size();
    return qBound(0, int((pos.x() - r.left()) / slot), int(m_values.size()) - 1);
}

void ChartWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = plotRect();

    const bool hasData = std::any_of(m_values.begin(), m_values.end(), [](double v) { return v > 0; });
    if (!hasData) {
        p.setPen(Theme::Muted);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("Belum ada data untuk ditampilkan"));
        return;
    }

    double maxV = *std::max_element(m_values.begin(), m_values.end());
    // pembulatan sumbu ke angka "enak" (1, 2, 5 x 10^n)
    const double mag = qPow(10, qFloor(std::log10(maxV)));
    const double norm = maxV / mag;
    const double nice = norm <= 1 ? 1 : norm <= 2 ? 2 : norm <= 5 ? 5 : 10;
    maxV = nice * mag;

    QFont small = font();
    small.setPixelSize(11);
    p.setFont(small);

    const int gridLines = 4;
    for (int i = 0; i <= gridLines; ++i) {
        const double y = r.bottom() - r.height() * i / gridLines;
        p.setPen(QPen(Theme::overlay(i == 0 ? 40 : 16), 1));
        p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        p.setPen(Theme::Muted);
        p.drawText(QRectF(0, y - 8, r.left() - 8, 16), Qt::AlignRight | Qt::AlignVCenter, m_fmt(maxV * i / gridLines));
    }

    const int n = m_values.size();
    const double slot = r.width() / n;
    auto yFor = [&](double v) { return r.bottom() - r.height() * (v / maxV) * m_progress; };

    for (int i = 0; i < n; ++i) {
        p.setPen(i == m_hover ? Theme::Text : Theme::Muted);
        p.drawText(QRectF(r.left() + slot * i, r.bottom() + 6, slot, 18), Qt::AlignCenter, m_labels.value(i));
    }

    if (m_kind == Bar) {
        const double bw = qMin(38.0, slot * 0.55);
        for (int i = 0; i < n; ++i) {
            const double x = r.left() + slot * i + (slot - bw) / 2;
            const double y = yFor(m_values[i]);
            QRectF bar(x, y, bw, r.bottom() - y);
            QLinearGradient g(bar.topLeft(), bar.bottomLeft());
            g.setColorAt(0, i == m_hover ? Theme::Cyan : Theme::Neon);
            g.setColorAt(1, QColor(45, 123, 255, 90));
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            QPainterPath path;
            path.addRoundedRect(bar.adjusted(0, 0, 0, 8), 6, 6);   // sudut bawah tertutup oleh garis dasar
            p.save();
            p.setClipRect(QRectF(bar.left() - 1, bar.top() - 1, bar.width() + 2, bar.height() + 1));
            p.drawPath(path);
            p.restore();
        }
        if (m_second.size() == n) {
            const double top = qMax(1.0, *std::max_element(m_second.begin(), m_second.end())) * 1.12;
            auto pt = [&](int i) {
                return QPointF(r.left() + slot * i + slot / 2, r.bottom() - r.height() * (m_second[i] / top) * m_progress);
            };
            p.setPen(QPen(QColor(90, 190, 255), 2.2));
            for (int i = 1; i < n; ++i) p.drawLine(pt(i - 1), pt(i));
            p.setBrush(Theme::Surface);
            for (int i = 0; i < n; ++i) p.drawEllipse(pt(i), 4.0, 4.0);
        }
        if (!m_name2.isEmpty()) {
            const QFontMetrics fm(small);
            const int w1 = fm.horizontalAdvance(m_name1) + 16, w2 = fm.horizontalAdvance(m_name2) + 16;
            double x = (width() - w1 - w2 - 18) / 2.0;
            const double y = height() - 12;
            const std::pair<QString, QColor> items[] = {{m_name1, Theme::Neon}, {m_name2, QColor(90, 190, 255)}};
            for (const auto& item : items) {
                p.setPen(Qt::NoPen);
                p.setBrush(item.second);
                p.drawEllipse(QPointF(x + 5, y), 5.0, 5.0);
                p.setPen(Theme::Text);
                p.drawText(QRectF(x + 16, y - 9, fm.horizontalAdvance(item.first) + 2, 18), Qt::AlignVCenter, item.first);
                x += fm.horizontalAdvance(item.first) + 34;
            }
        }
    } else {
        QPainterPath line, area;
        for (int i = 0; i < n; ++i) {
            const QPointF pt(r.left() + slot * i + slot / 2, yFor(m_values[i]));
            if (i == 0) { line.moveTo(pt); area.moveTo(pt.x(), r.bottom()); area.lineTo(pt); }
            else { line.lineTo(pt); area.lineTo(pt); }
        }
        area.lineTo(r.left() + slot * (n - 1) + slot / 2, r.bottom());
        area.closeSubpath();
        QLinearGradient g(0, r.top(), 0, r.bottom());
        g.setColorAt(0, Theme::withAlpha(Theme::Neon, 90));
        g.setColorAt(1, Theme::withAlpha(Theme::Neon, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawPath(area);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Theme::Neon, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(line);
        for (int i = 0; i < n; ++i) {
            const QPointF pt(r.left() + slot * i + slot / 2, yFor(m_values[i]));
            p.setPen(QPen(Theme::Neon, 2));
            p.setBrush(i == m_hover ? Theme::Cyan : Theme::Bg);
            p.drawEllipse(pt, i == m_hover ? 5.0 : 3.5, i == m_hover ? 5.0 : 3.5);
        }
    }
}

void ChartWidget::mouseMoveEvent(QMouseEvent* e) {
    const int i = indexAt(e->position());
    if (i != m_hover) { m_hover = i; update(); }
    if (i >= 0) {
        QString tip = QStringLiteral("%1: %2").arg(m_labels.value(i), m_fmt(m_values[i]));
        if (i < m_second.size()) tip += QStringLiteral("\n%1: %2").arg(m_name2).arg(qRound(m_second[i]));
        QToolTip::showText(e->globalPosition().toPoint(), tip, this);
    } else
        QToolTip::hideText();
}

void ChartWidget::leaveEvent(QEvent*) { m_hover = -1; update(); }

} // namespace pp
