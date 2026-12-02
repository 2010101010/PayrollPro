#include "FadingStack.h"

#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>

namespace pp {

void FadingStack::fadeTo(QWidget* w, int durationMs) {
    if (!w) return;
    if (indexOf(w) < 0) addWidget(w);
    if (currentWidget() == w) return;
    setCurrentWidget(w);

    auto* eff = new QGraphicsOpacityEffect(w);
    eff->setOpacity(0.0);
    w->setGraphicsEffect(eff);
    auto* a = new QPropertyAnimation(eff, "opacity", eff);
    a->setDuration(durationMs);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    // Efek dilepas setelah selesai agar widget anak (tabel, grafik) dirender normal.
    connect(a, &QPropertyAnimation::finished, w, [w, eff] {
        if (w->graphicsEffect() == eff) w->setGraphicsEffect(nullptr);
    });
    a->start();
}

} // namespace pp
