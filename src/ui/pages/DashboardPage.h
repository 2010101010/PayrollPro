#pragma once
#include "services/DashboardService.h"
#include <QWidget>

class QLabel;
class QStackedWidget;

namespace pp {

class EmptyState;

class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(QWidget* parent = nullptr);
    void reload();
signals:
    void navigateRequested(const QString& route);
private:
    void load();
    QWidget* buildContent(const DashboardData& d);
    QWidget* buildSkeleton();

    QStackedWidget* m_stack;
    QWidget* m_skeleton = nullptr;
    QWidget* m_content = nullptr;
    EmptyState* m_error;
    int m_months = 6;     // rentang grafik penggajian
};

} // namespace pp
