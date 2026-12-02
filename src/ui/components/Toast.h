#pragma once
#include <QFrame>
#include <QHash>
#include <QList>

class QTimer;

namespace pp {

// Notifikasi non-blokir di pojok kanan bawah jendela. Klik untuk menutup.
class Toast : public QFrame {
    Q_OBJECT
public:
    enum Type { Info, Success, Warning, Error };
    static void notify(QWidget* anchor, Type type, const QString& title, const QString& message = QString(),
                       int durationMs = 4000);
protected:
    void mousePressEvent(QMouseEvent*) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;
private:
    Toast(QWidget* window, Type type, const QString& title, const QString& message, int durationMs);
    void dismiss();
    static void relayout(QWidget* window);
    static QHash<QWidget*, QList<Toast*>>& registry();
    QWidget* m_window;
    bool m_closing = false;
};

} // namespace pp
