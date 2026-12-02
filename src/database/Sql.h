#pragma once
#include <QList>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace pp::Sql {

struct Rows {
    QList<QVariantMap> rows;
    bool ok = true;
    QString message;   // pesan aman untuk pengguna bila ok=false
};

// Semua query memakai parameter (?). Nilai dari pengguna TIDAK PERNAH digabung ke string SQL.
Rows select(const QString& sql, const QVariantList& params = {});
bool exec(const QString& sql, const QVariantList& params = {}, QString* message = nullptr, int* affected = nullptr);

QVariant null();                          // NULL bertipe string
QVariant orNull(const QString& s);        // string kosong -> NULL
// Untuk filter opsional "(? = '' OR kolom = ?)": QString null diikat Qt 6 sebagai NULL, sehingga
// tidak ada baris yang cocok. Fungsi ini memastikan yang terkirim adalah string kosong.
QString text(const QString& s);
bool begin();
bool commit();
void rollback();

} // namespace pp::Sql
