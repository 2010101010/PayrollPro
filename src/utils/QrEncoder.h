#pragma once
// Encoder QR Code mandiri (tanpa library pihak ketiga), khusus kode karyawan (GUID 36 karakter).
// Versi 3, koreksi galat level M, mode byte: kapasitas 42 byte, ukuran 29x29 modul.
#include <string>
#include <vector>

namespace pp {

class QrEncoder {
public:
    // Mengembalikan matriks 29x29 (true = modul gelap), atau kosong bila data > 42 byte.
    static std::vector<std::vector<bool>> encode(const std::string& data);
};

} // namespace pp
