#pragma once
#include <QColor>
#include <QString>

class QApplication;
class QWidget;

namespace pp::Theme {

inline QColor Bg(10, 15, 30);
inline QColor Sidebar(12, 19, 38);
inline QColor Surface(17, 26, 46);
inline QColor Surface2(22, 33, 58);
inline QColor Border(31, 45, 77);
inline QColor Text(230, 236, 255);
inline QColor Muted(138, 152, 189);
inline QColor Neon(61, 169, 255);
inline QColor Cyan(0, 212, 255);
inline QColor Success(46, 211, 163);
inline QColor Warning(255, 181, 71);
inline QColor Danger(255, 92, 122);

enum class Mode { Dark, Light };
Mode mode();
bool isDark();
void setMode(Mode m);                          // ganti palet warna (lalu panggil apply() agar berlaku)
Mode savedMode();                              // pilihan tersimpan (QSettings), bawaan: terang
void saveMode();
QColor overlay(int alpha);                     // putih (tema gelap) / hitam (tema terang) transparan, untuk hover/garis
QColor withAlpha(const QColor& c, int alpha);

void apply(QApplication& app);                 // font, palette, style sheet
QString styleSheet();
QString fontFamily();
void addShadow(QWidget* w, int blur = 32, int alpha = 110, int dy = 10);
void repolish(QWidget* w);                     // terapkan ulang QSS setelah properti dinamis berubah

} // namespace pp::Theme
