#pragma once

class QTableWidget;

namespace pp::TableFit {

// Pasang pada tabel yang memakai widget di dalam sel (badge, tombol aksi):
//  - widget memakai seluruh luas sel (padding style sheet tidak memotongnya),
//  - lebar kolom mengikuti isi, sisa ruang diberikan ke stretchColumn,
//  - bila isi lebih lebar daripada tabel, muncul gulir horizontal (tidak ada yang dipotong).
void install(QTableWidget* table, int stretchColumn);
void apply(QTableWidget* table);   // panggil setelah baris diisi

} // namespace pp::TableFit
