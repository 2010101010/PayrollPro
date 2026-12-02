#include "Theme.h"

#include "ui/components/Icons.h"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QGraphicsDropShadowEffect>
#include <QHash>
#include <QPalette>
#include <QSet>
#include <QSettings>
#include <QStyle>
#include <QTemporaryDir>
#include <QWidget>

namespace pp::Theme {

namespace {
QString g_family = QStringLiteral("Segoe UI");
Mode g_mode = Mode::Dark;

// Warna tambahan untuk QSS (selain palet utama di Theme.h).
struct Extras {
    QString card1, card2, topbar, hover, hover2, zebra, rowline, scroll, scrollHover, pressed, primDisBg, primDisFg, dangerText;
};
const Extras& extras() {
    static const Extras dark{
        QStringLiteral("rgba(24,36,64,235)"), QStringLiteral("rgba(14,22,42,235)"), QStringLiteral("rgba(12,19,38,240)"),
        QStringLiteral("rgba(255,255,255,14)"), QStringLiteral("rgba(255,255,255,16)"), QStringLiteral("rgba(255,255,255,7)"),
        QStringLiteral("rgba(255,255,255,10)"), QStringLiteral("#24355C"), QStringLiteral("#35508F"), QStringLiteral("#1B2A4A"),
        QStringLiteral("#22345E"), QStringLiteral("#7F8FB5"), QStringLiteral("#FF8AA0")};
    static const Extras light{
        QStringLiteral("rgba(255,255,255,255)"), QStringLiteral("rgba(246,249,255,255)"), QStringLiteral("rgba(255,255,255,245)"),
        QStringLiteral("rgba(0,0,0,10)"), QStringLiteral("rgba(0,0,0,14)"), QStringLiteral("rgba(0,0,0,6)"),
        QStringLiteral("rgba(0,0,0,10)"), QStringLiteral("#C5CFE3"), QStringLiteral("#9DAECB"), QStringLiteral("#DCE5F5"),
        QStringLiteral("#C9D4EA"), QStringLiteral("#7A89A8"), QStringLiteral("#B91C1C")};
    return g_mode == Mode::Dark ? dark : light;
}

void loadFonts() {
    const QDir dir(QApplication::applicationDirPath() + QStringLiteral("/resources/fonts"));
    const QStringList files = dir.entryList({QStringLiteral("*.ttf"), QStringLiteral("*.otf")}, QDir::Files);
    for (const QString& f : files) {
        const int id = QFontDatabase::addApplicationFont(dir.filePath(f));
        if (id < 0) continue;
        for (const QString& fam : QFontDatabase::applicationFontFamilies(id))
            if (fam.contains(QStringLiteral("Inter"), Qt::CaseInsensitive)) g_family = fam;
    }
}

// Style sheet hanya menerima gambar berupa file. Panah digambar dari ikon bawaan aplikasi ke folder
// sementara (terhapus otomatis saat aplikasi ditutup), sehingga proyek tidak memerlukan file gambar.
QString arrowDir() {
    static QTemporaryDir dir;
    static QSet<QString> done;
    const QString sub = dir.filePath(g_mode == Mode::Dark ? QStringLiteral("dark") : QStringLiteral("light"));
    if (!done.contains(sub)) {
        done.insert(sub);
        QDir().mkpath(sub);
        for (const char* n : {"chevron-down", "chevron-up", "chevron-left", "chevron-right"}) {
            const QString name = QString::fromLatin1(n);
            Icons::pixmap(name, Text, 24).save(sub + QLatin1Char('/') + name + QStringLiteral(".png"), "PNG");
        }
    }
    return sub;
}
} // namespace

QString fontFamily() { return g_family; }

Mode mode() { return g_mode; }
bool isDark() { return g_mode == Mode::Dark; }

void setMode(Mode m) {
    g_mode = m;
    if (m == Mode::Dark) {
        Bg = QColor(10, 15, 30);     Sidebar = QColor(12, 19, 38);  Surface = QColor(17, 26, 46);  Surface2 = QColor(22, 33, 58);
        Border = QColor(31, 45, 77); Text = QColor(230, 236, 255);  Muted = QColor(138, 152, 189);
        Neon = QColor(61, 169, 255); Cyan = QColor(0, 212, 255);    Success = QColor(46, 211, 163);
        Warning = QColor(255, 181, 71); Danger = QColor(255, 92, 122);
    } else {
        Bg = QColor(238, 244, 253);  Sidebar = QColor(8, 27, 66);     Surface = QColor(255, 255, 255); Surface2 = QColor(240, 245, 253);
        Border = QColor(216, 226, 243); Text = QColor(13, 27, 62);   Muted = QColor(91, 106, 143);
        Neon = QColor(20, 100, 240);  Cyan = QColor(2, 132, 199);    Success = QColor(5, 150, 105);
        Warning = QColor(180, 83, 9); Danger = QColor(220, 38, 38);
    }
}

Mode savedMode() {
    QSettings st;
    return st.value(QStringLiteral("ui/theme"), QStringLiteral("light")).toString() == QLatin1String("dark") ? Mode::Dark : Mode::Light;
}
void saveMode() {
    QSettings st;
    st.setValue(QStringLiteral("ui/theme"), g_mode == Mode::Light ? QStringLiteral("light") : QStringLiteral("dark"));
}

QColor overlay(int alpha) { return g_mode == Mode::Dark ? QColor(255, 255, 255, alpha) : QColor(0, 0, 0, alpha); }
QColor withAlpha(const QColor& c, int alpha) { QColor r = c; r.setAlpha(alpha); return r; }

QString styleSheet() {
    QString s = QStringLiteral(R"QSS(
* { font-family: "@FONT@", "Segoe UI", sans-serif; font-size: 13px; color: @TEXT@; }
QLabel { background: transparent; }
QLabel#H1 { font-size: 24px; font-weight: 700; }
QLabel#H2 { font-size: 16px; font-weight: 600; }
QLabel#H3 { font-size: 14px; font-weight: 600; }
QLabel#Muted { color: @MUTED@; }
QLabel#Caption { color: @MUTED@; font-size: 12px; }
QLabel#Value { font-size: 26px; font-weight: 700; }
QLabel#Error { color: @DANGER@; }
QLabel[badge="success"] { background: rgba(46,211,163,36); color: @SUCCESS@; border-radius: 9px; padding: 3px 10px; font-weight: 600; font-size: 12px; }
QLabel[badge="warning"] { background: rgba(255,181,71,36); color: @WARNING@; border-radius: 9px; padding: 3px 10px; font-weight: 600; font-size: 12px; }
QLabel[badge="danger"]  { background: rgba(255,92,122,36); color: @DANGER@; border-radius: 9px; padding: 3px 10px; font-weight: 600; font-size: 12px; }
QLabel[badge="info"]    { background: rgba(61,169,255,36); color: @NEON@; border-radius: 9px; padding: 3px 10px; font-weight: 600; font-size: 12px; }

#AppRoot { background: @BG@; }
QFrame#Card { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 @CARD1@, stop:1 @CARD2@); border: 1px solid @BORDER@; border-radius: 16px; }
QFrame#Sidebar { background: @SIDEBAR@; border: none; border-right: 1px solid @BORDER@; }
QFrame#Topbar { background: @TOPBAR@; border: none; border-bottom: 1px solid @BORDER@; }
QFrame#Divider { background: @BORDER@; max-height: 1px; min-height: 1px; border: none; }

QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QDateEdit, QTimeEdit, QTextEdit, QPlainTextEdit, QTextBrowser {
    background: @SURFACE2@; border: 1px solid @BORDER@; border-radius: 10px; padding: 9px 12px;
    selection-background-color: @NEON@; selection-color: white; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QDateEdit:focus, QTimeEdit:focus, QTextEdit:focus, QPlainTextEdit:focus { border: 1px solid @NEON@; }
QLineEdit[invalid="true"] { border: 1px solid @DANGER@; }
QLineEdit#Search { border-radius: 18px; padding: 8px 14px; background: @SURFACE@; }
/* Bila subkontrol diberi gaya, gambar panahnya harus ditentukan juga; tanpa itu tombol tampak kosong. */
QComboBox, QDateEdit { padding-right: 32px; }
QComboBox::drop-down, QDateEdit::drop-down { subcontrol-origin: border; subcontrol-position: center right; width: 30px; border: none; background: transparent; }
QComboBox::down-arrow, QDateEdit::down-arrow { image: url("@ARROWS@/chevron-down.png"); width: 12px; height: 12px; }
QSpinBox, QDoubleSpinBox, QTimeEdit { padding-right: 32px; }
QSpinBox::up-button, QDoubleSpinBox::up-button, QTimeEdit::up-button { subcontrol-origin: border; subcontrol-position: top right; width: 28px; border: none; background: transparent; }
QSpinBox::down-button, QDoubleSpinBox::down-button, QTimeEdit::down-button { subcontrol-origin: border; subcontrol-position: bottom right; width: 28px; border: none; background: transparent; }
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow, QTimeEdit::up-arrow { image: url("@ARROWS@/chevron-up.png"); width: 10px; height: 10px; }
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow, QTimeEdit::down-arrow { image: url("@ARROWS@/chevron-down.png"); width: 10px; height: 10px; }
QComboBox QAbstractItemView { background: @SURFACE@; border: 1px solid @BORDER@; selection-background-color: rgba(61,169,255,60); outline: 0; padding: 4px; }
QCompleter QAbstractItemView, QListView { background: @SURFACE@; border: 1px solid @BORDER@; outline: 0; }

QPushButton { background: @SURFACE2@; border: 1px solid @BORDER@; border-radius: 10px; padding: 9px 16px; font-weight: 600; }
QPushButton:hover { border-color: @NEON@; }
QPushButton:pressed { background: @PRESSED@; }
QPushButton:disabled { color: @MUTED@; background: @SURFACE@; border-color: @BORDER@; }
QPushButton[variant="primary"] { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #2D7BFF, stop:1 #00B8F0); border: none; color: white; }
QPushButton[variant="primary"]:hover { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #4A8EFF, stop:1 #2BC9FF); }
QPushButton[variant="primary"]:pressed { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #2368DB, stop:1 #00A3D8); }
QPushButton[variant="primary"]:disabled { background: @PRIMDIS_BG@; color: @PRIMDIS_FG@; }
QPushButton[variant="success"] { background: rgba(46,211,163,30); border: 1px solid @SUCCESS@; color: @SUCCESS@; }
QPushButton[variant="success"]:hover { background: rgba(46,211,163,60); }
QPushButton[variant="danger"] { background: rgba(255,92,122,26); border: 1px solid @DANGER@; color: @DANGERTXT@; }
QPushButton[variant="danger"]:hover { background: rgba(255,92,122,56); }
QPushButton[variant="ghost"] { background: transparent; border: 1px solid transparent; color: @MUTED@; }
QPushButton[variant="ghost"]:hover { background: @HOVER@; color: @TEXT@; }
QPushButton[variant="link"] { background: transparent; border: none; color: @NEON@; padding: 4px 6px; }
QPushButton[variant="link"]:hover { color: @CYAN@; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 10px; padding: 6px; }
QToolButton:hover { background: @HOVER2@; }

QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 18px; height: 18px; border-radius: 5px; border: 1px solid @BORDER@; background: @SURFACE2@; }
QCheckBox::indicator:checked { background: @NEON@; border-color: @NEON@; }

QTableView, QTableWidget { background: transparent; border: none; gridline-color: transparent; alternate-background-color: @ZEBRA@; selection-background-color: rgba(61,169,255,48); outline: 0; }
QTableView::item { padding: 6px 12px; border-bottom: 1px solid @ROWLINE@; }
QHeaderView { background: transparent; }
QHeaderView::section { background: transparent; color: @MUTED@; border: none; border-bottom: 1px solid @BORDER@; padding: 10px 12px; font-weight: 600; text-align: left; }
QTableCornerButton::section { background: transparent; border: none; }

/* Kalender popup memakai QTableView di dalamnya: batalkan padding sel tabel di atas, karena membuat angka tanggal tidak muat. */
QCalendarWidget QTableView { background: @SURFACE@; alternate-background-color: @SURFACE2@; selection-background-color: @NEON@; selection-color: white; }
QCalendarWidget QTableView::item { padding: 0px; border: none; }
QCalendarWidget QWidget#qt_calendar_navigationbar { background: @SURFACE2@; border-bottom: 1px solid @BORDER@; }
QCalendarWidget QToolButton { color: @TEXT@; font-weight: 600; padding: 4px 10px; }
QCalendarWidget QSpinBox { padding: 2px 30px 2px 6px; min-width: 56px; }
QCalendarWidget QToolButton#qt_calendar_prevmonth { qproperty-icon: url("@ARROWS@/chevron-left.png"); }
QCalendarWidget QToolButton#qt_calendar_nextmonth { qproperty-icon: url("@ARROWS@/chevron-right.png"); }
QCalendarWidget QToolButton#qt_calendar_monthbutton { padding-right: 18px; }

QTabWidget::pane { border: none; top: 4px; }
QTabBar { background: transparent; }
QTabBar::tab { background: transparent; color: @MUTED@; padding: 10px 18px; border: none; border-bottom: 2px solid transparent; font-weight: 600; }
QTabBar::tab:hover { color: @TEXT@; }
QTabBar::tab:selected { color: @TEXT@; border-bottom: 2px solid @NEON@; }

QScrollArea { background: transparent; border: none; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: @SCROLL@; border-radius: 4px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: @SCROLLH@; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: @SCROLL@; border-radius: 4px; min-width: 30px; }
QScrollBar::handle:horizontal:hover { background: @SCROLLH@; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }

QToolTip { background: @SURFACE@; color: @TEXT@; border: 1px solid @BORDER@; padding: 6px 10px; border-radius: 6px; }
QMenu { background: @SURFACE@; border: 1px solid @BORDER@; border-radius: 10px; padding: 6px; }
QMenu::item { padding: 8px 20px; border-radius: 6px; }
QMenu::item:selected { background: rgba(61,169,255,44); }
QMenu::item:disabled { color: @MUTED@; }
QMenu::separator { height: 1px; background: @BORDER@; margin: 6px 8px; }
QMessageBox, QInputDialog { background: @BG@; }
)QSS");
    const QHash<QString, QString> t = {
        {QStringLiteral("@FONT@"), g_family},
        {QStringLiteral("@ARROWS@"), arrowDir()},
        {QStringLiteral("@BG@"), Bg.name()},           {QStringLiteral("@SIDEBAR@"), Sidebar.name()},
        {QStringLiteral("@SURFACE2@"), Surface2.name()}, {QStringLiteral("@SURFACE@"), Surface.name()},
        {QStringLiteral("@BORDER@"), Border.name()},   {QStringLiteral("@TEXT@"), Text.name()},
        {QStringLiteral("@MUTED@"), Muted.name()},     {QStringLiteral("@NEON@"), Neon.name()},
        {QStringLiteral("@CYAN@"), Cyan.name()},       {QStringLiteral("@SUCCESS@"), Success.name()},
        {QStringLiteral("@WARNING@"), Warning.name()}, {QStringLiteral("@DANGER@"), Danger.name()},
        {QStringLiteral("@CARD1@"), extras().card1},   {QStringLiteral("@CARD2@"), extras().card2},
        {QStringLiteral("@TOPBAR@"), extras().topbar}, {QStringLiteral("@HOVER@"), extras().hover},
        {QStringLiteral("@HOVER2@"), extras().hover2}, {QStringLiteral("@ZEBRA@"), extras().zebra},
        {QStringLiteral("@ROWLINE@"), extras().rowline}, {QStringLiteral("@SCROLL@"), extras().scroll},
        {QStringLiteral("@SCROLLH@"), extras().scrollHover}, {QStringLiteral("@PRESSED@"), extras().pressed},
        {QStringLiteral("@PRIMDIS_BG@"), extras().primDisBg}, {QStringLiteral("@PRIMDIS_FG@"), extras().primDisFg},
        {QStringLiteral("@DANGERTXT@"), extras().dangerText}};
    for (auto it = t.constBegin(); it != t.constEnd(); ++it) s.replace(it.key(), it.value());
    return s;
}

void apply(QApplication& app) {
    loadFonts();
    app.setStyle(QStringLiteral("Fusion"));
    QFont f(g_family);
    f.setPixelSize(13);
    app.setFont(f);

    QPalette p;
    p.setColor(QPalette::Window, Bg);
    p.setColor(QPalette::WindowText, Text);
    p.setColor(QPalette::Base, Surface2);
    p.setColor(QPalette::AlternateBase, Surface);
    p.setColor(QPalette::Text, Text);
    p.setColor(QPalette::Button, Surface2);
    p.setColor(QPalette::ButtonText, Text);
    p.setColor(QPalette::ToolTipBase, Surface);
    p.setColor(QPalette::ToolTipText, Text);
    p.setColor(QPalette::Highlight, Neon);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, Muted);
    p.setColor(QPalette::Disabled, QPalette::Text, Muted);
    app.setPalette(p);
    app.setStyleSheet(styleSheet());
}

void addShadow(QWidget* w, int blur, int alpha, int dy) {
    auto* e = new QGraphicsDropShadowEffect(w);
    e->setBlurRadius(blur);
    e->setOffset(0, dy);
    e->setColor(QColor(0, 0, 0, g_mode == Mode::Dark ? alpha : alpha / 3));
    w->setGraphicsEffect(e);
}

void repolish(QWidget* w) {
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

} // namespace pp::Theme
