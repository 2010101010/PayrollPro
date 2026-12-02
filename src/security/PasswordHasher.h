#pragma once
#include <QString>

namespace pp {

// PBKDF2-HMAC-SHA256 (QPasswordDigestor) dengan salt acak per password.
// Format tersimpan: pbkdf2-sha256$<iterasi>$<salt base64>$<hash base64>
// Catatan: Argon2id lebih disarankan bila Anda bersedia menambah library (libsodium/argon2);
// PBKDF2 dipilih karena tersedia langsung di Qt tanpa dependensi tambahan.
class PasswordHasher {
public:
    static constexpr int kDefaultIterations = 600000;   // rekomendasi OWASP untuk PBKDF2-HMAC-SHA256

    static QString hash(const QString& password, int iterations = kDefaultIterations);
    static bool verify(const QString& password, const QString& stored);
    static bool needsRehash(const QString& stored);

    // Mengembalikan pesan kesalahan (Indonesia) atau string kosong bila password memenuhi kebijakan.
    static QString validateStrength(const QString& password);

    static QByteArray randomBytes(int count);
};

} // namespace pp
