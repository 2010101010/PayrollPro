#pragma once
#include <QDateTime>
#include <QLocale>
#include <QString>
#include <QTimeZone>
#include <QVariant>

namespace pp::Fmt {

inline QLocale idLocale() { return QLocale(QLocale::Indonesian, QLocale::Indonesia); }

inline QString rupiah(double v) { return QStringLiteral("Rp ") + idLocale().toString(qRound64(v)); }

inline QString rupiahShort(double v) {
    const double a = qAbs(v);
    if (a >= 1e9) return idLocale().toString(v / 1e9, 'f', 1) + QStringLiteral(" M");
    if (a >= 1e6) return idLocale().toString(v / 1e6, 'f', 1) + QStringLiteral(" jt");
    if (a >= 1e3) return idLocale().toString(v / 1e3, 'f', 0) + QStringLiteral(" rb");
    return idLocale().toString(qRound64(v));
}

// Nilai DATETIME2 di database disimpan UTC; tampilkan dalam waktu lokal.
inline QString utcToLocal(const QVariant& v, const QString& fmt = QStringLiteral("dd MMM yyyy HH:mm")) {
    QDateTime dt = v.toDateTime();
    if (!dt.isValid()) return QStringLiteral("-");
    dt.setTimeZone(QTimeZone::utc());
    return idLocale().toString(dt.toLocalTime(), fmt);
}

} // namespace pp::Fmt
