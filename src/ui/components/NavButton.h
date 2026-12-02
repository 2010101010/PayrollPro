#pragma once
#include <QAbstractButton>

class QVariantAnimation;

namespace pp {

// Tombol navigasi sidebar yang digambar manual: animasi hover, indikator aktif, chevron submenu.
class NavButton : public QAbstractButton {
    Q_OBJECT
public:
    NavButton(const QString& title, const QString& icon, int level, bool expandable, QWidget* parent = nullptr);
    void setActive(bool a);
    void setExpanded(bool e);
    void setCollapsedMode(bool c);
    bool isActive() const { return m_active; }
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;
private:
    QString m_title, m_icon;
    int m_level;
    bool m_expandable;
    bool m_active = false, m_expanded = false, m_collapsed = false;
    qreal m_hover = 0.0;
    QVariantAnimation* m_anim;
};

} // namespace pp
