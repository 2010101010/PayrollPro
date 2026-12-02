#include "Toast.h"

#include "ui/Theme.h"
#include "ui/components/Icons.h"

#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPropertyAnimation>
#include <QTimer>
#include <QVBoxLayout>

namespace pp {

QHash<QWidget*, QList<Toast*>>& Toast::registry() {
    static QHash<QWidget*, QList<Toast*>> r;
    return r;
}

void Toast::notify(QWidget* anchor, Type type, const QString& title, const QString& message, int durationMs) {
    if (!anchor) return;
    QWidget* win = anchor->window();
    auto* t = new Toast(win, type, title, message, durationMs);
    registry()[win].append(t);
    t->show();
    t->raise();
    relayout(win);
}

Toast::Toast(QWidget* window, Type type, const QString& title, const QString& message, int durationMs)
    : QFrame(window), m_window(window) {
    setObjectName(QStringLiteral("Toast"));
    QColor accent = Theme::Neon;
    QString icon = QStringLiteral("info");
    if (type == Success) { accent = Theme::Success; icon = QStringLiteral("check-circle"); }
    else if (type == Warning) { accent = Theme::Warning; icon = QStringLiteral("alert"); }
    else if (type == Error) { accent = Theme::Danger; icon = QStringLiteral("alert"); }

    setStyleSheet(QStringLiteral(
        "QFrame#Toast { background: %2; border: 1px solid %3; border-left: 4px solid %1; border-radius: 12px; }")
                      .arg(accent.name(), Theme::Surface.name(), Theme::Border.name()));
    setFixedWidth(344);
    setCursor(Qt::PointingHandCursor);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(14, 12, 14, 12);
    row->setSpacing(12);
    auto* ic = new QLabel;
    ic->setPixmap(Icons::pixmap(icon, accent, 22));
    ic->setFixedSize(24, 24);
    row->addWidget(ic, 0, Qt::AlignTop);

    auto* col = new QVBoxLayout;
    col->setSpacing(2);
    auto* t = new QLabel(title);
    t->setObjectName(QStringLiteral("H3"));
    t->setWordWrap(true);
    col->addWidget(t);
    if (!message.isEmpty()) {
        auto* m = new QLabel(message);
        m->setObjectName(QStringLiteral("Muted"));
        m->setWordWrap(true);
        col->addWidget(m);
    }
    row->addLayout(col, 1);

    auto* eff = new QGraphicsOpacityEffect(this);
    eff->setOpacity(0.0);
    setGraphicsEffect(eff);
    auto* in = new QPropertyAnimation(eff, "opacity", this);
    in->setDuration(200);
    in->setStartValue(0.0);
    in->setEndValue(1.0);
    in->start(QAbstractAnimation::DeleteWhenStopped);

    window->installEventFilter(this);
    QTimer::singleShot(durationMs, this, &Toast::dismiss);
}

void Toast::mousePressEvent(QMouseEvent*) { dismiss(); }

bool Toast::eventFilter(QObject* obj, QEvent* ev) {
    if (obj == m_window && ev->type() == QEvent::Resize) relayout(m_window);
    return QFrame::eventFilter(obj, ev);
}

void Toast::dismiss() {
    if (m_closing) return;
    m_closing = true;
    auto* eff = qobject_cast<QGraphicsOpacityEffect*>(graphicsEffect());
    if (!eff) { deleteLater(); return; }
    auto* out = new QPropertyAnimation(eff, "opacity", this);
    out->setDuration(220);
    out->setStartValue(eff->opacity());
    out->setEndValue(0.0);
    connect(out, &QPropertyAnimation::finished, this, [this] {
        auto& list = registry()[m_window];
        list.removeAll(this);
        const QPointer<QWidget> w = m_window;
        deleteLater();
        if (w) QTimer::singleShot(0, w, [w] { if (w) relayout(w); });
    });
    out->start(QAbstractAnimation::DeleteWhenStopped);
}

void Toast::relayout(QWidget* window) {
    const auto list = registry().value(window);
    int y = window->height() - 20;
    for (int i = list.size() - 1; i >= 0; --i) {
        Toast* t = list[i];
        t->adjustSize();
        y -= t->height();
        t->move(window->width() - t->width() - 20, y);
        t->raise();
        y -= 10;
    }
}

} // namespace pp
