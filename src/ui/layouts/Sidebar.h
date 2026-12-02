#pragma once
#include "ui/layouts/NavModel.h"
#include <QFrame>
#include <QList>

class QHBoxLayout;
class QLabel;
class QScrollArea;
class QVariantAnimation;
class QPropertyAnimation;
class QVBoxLayout;

namespace pp {

class NavButton;

class Sidebar : public QFrame {
    Q_OBJECT
public:
    explicit Sidebar(QWidget* parent = nullptr);
    void setActiveRoute(const QString& route);
    bool isCollapsed() const { return m_collapsed; }
    void toggleCollapsed();
protected:
    void paintEvent(QPaintEvent*) override;
signals:
    void routeRequested(const QString& route);
    void logoutRequested();
private:
    struct GroupUi {
        const NavGroup* group = nullptr;
        NavButton* head = nullptr;
        QWidget* body = nullptr;
        QList<NavButton*> kids;
        QList<const NavChild*> kidModels;
        bool expanded = false;
    };
    void build();
    void setExpanded(int index, bool expanded, bool animate = true);
    void setCollapsed(bool c);

    QList<GroupUi> m_groups;
    QWidget* m_logo = nullptr;
    QWidget* m_brandText = nullptr;
    QWidget* m_profileText = nullptr;
    QFrame* m_profileCard = nullptr;
    QWidget* m_onlineDot = nullptr;
    NavButton* m_logoutBtn = nullptr;
    QVBoxLayout* m_menuLayout = nullptr;
    QHBoxLayout* m_headerLayout = nullptr;
    QScrollArea* m_scroll = nullptr;
    QVariantAnimation* m_widthAnim = nullptr;
    bool m_collapsed = false;
    QString m_activeRoute;
    static constexpr int kExpandedWidth = 250;
    static constexpr int kCollapsedWidth = 76;
};

} // namespace pp
