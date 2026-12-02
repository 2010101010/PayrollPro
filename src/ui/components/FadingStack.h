#pragma once
#include <QStackedWidget>

namespace pp {

// QStackedWidget dengan transisi fade-in saat berpindah halaman.
class FadingStack : public QStackedWidget {
    Q_OBJECT
public:
    using QStackedWidget::QStackedWidget;
    void fadeTo(QWidget* w, int durationMs = 220);
};

} // namespace pp
