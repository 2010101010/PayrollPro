#pragma once
#include <QColor>
#include <QPixmap>
#include <QString>
#include <QWidget>

class QLabel;
class QPushButton;
class QVariantAnimation;

namespace pp {

QPixmap avatarPixmap(const QString& fullName, int size);   // lingkaran gradien + inisial

class LogoMark : public QWidget {
    Q_OBJECT
public:
    explicit LogoMark(int size = 44, QWidget* parent = nullptr);
protected:
    void paintEvent(QPaintEvent*) override;
};

class Spinner : public QWidget {
    Q_OBJECT
public:
    explicit Spinner(int size = 18, const QColor& color = QColor(255, 255, 255), QWidget* parent = nullptr);
    void start();
    void stop();
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QVariantAnimation* m_anim;
    qreal m_angle = 0;
    QColor m_color;
};

// Placeholder animasi (shimmer) selama data dimuat.
class Skeleton : public QWidget {
    Q_OBJECT
public:
    explicit Skeleton(int height = 16, QWidget* parent = nullptr);
protected:
    void paintEvent(QPaintEvent*) override;
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
private:
    QVariantAnimation* m_anim;
    qreal m_pos = 0;
};

class EmptyState : public QWidget {
    Q_OBJECT
public:
    enum Kind { Empty, Error, Success, Info };
    EmptyState(Kind kind, const QString& icon, const QString& title, const QString& text,
               const QString& actionText = QString(), QWidget* parent = nullptr);
    void setContent(const QString& title, const QString& text);
signals:
    void actionClicked();
private:
    QLabel* m_title;
    QLabel* m_text;
};

class PaginationBar : public QWidget {
    Q_OBJECT
public:
    explicit PaginationBar(QWidget* parent = nullptr);
    void setTotal(int totalItems, int pageSize);
    int page() const { return m_page; }
    void setPage(int page);
signals:
    void pageChanged(int page);
private:
    void refresh();
    QPushButton* m_prev;
    QPushButton* m_next;
    QLabel* m_label;
    int m_total = 0, m_size = 15, m_page = 0;
};

} // namespace pp
