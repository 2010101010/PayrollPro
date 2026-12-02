#include "QrEncoder.h"

#include <array>
#include <cstdint>

namespace pp {

namespace {
constexpr int N = 29;            // versi 3
constexpr int DATA_CW = 44;      // codeword data (M, 1 blok)
constexpr int EC_CW = 26;        // codeword koreksi galat

// ---- Aritmetika GF(256), polinom 0x11D ----
struct Gf {
    std::array<uint8_t, 256> exp{}, log{};
    Gf() {
        int x = 1;
        for (int i = 0; i < 255; ++i) {
            exp[i] = uint8_t(x);
            log[x] = uint8_t(i);
            x <<= 1;
            if (x & 0x100) x ^= 0x11D;
        }
        exp[255] = exp[0];
    }
    uint8_t mul(uint8_t a, uint8_t b) const { return (a && b) ? exp[(log[a] + log[b]) % 255] : 0; }
};

std::vector<uint8_t> reedSolomon(const std::vector<uint8_t>& data, int ecLen) {
    static const Gf gf;
    std::vector<uint8_t> gen{1};
    for (int i = 0; i < ecLen; ++i) {              // gen = prod (x - a^i)
        std::vector<uint8_t> next(gen.size() + 1, 0);
        for (size_t j = 0; j < gen.size(); ++j) {
            next[j] ^= gen[j];
            next[j + 1] ^= gf.mul(gen[j], gf.exp[i]);
        }
        gen = next;
    }
    std::vector<uint8_t> rem(ecLen, 0);
    for (uint8_t b : data) {
        const uint8_t f = b ^ rem[0];
        rem.erase(rem.begin());
        rem.push_back(0);
        for (int i = 0; i < ecLen; ++i) rem[i] ^= gf.mul(gen[i + 1], f);
    }
    return rem;
}

using Grid = std::vector<std::vector<bool>>;

struct Matrix {
    Grid m = Grid(N, std::vector<bool>(N, false));
    Grid fn = Grid(N, std::vector<bool>(N, false));   // true = modul fungsi (bukan data)
    void set(int r, int c, bool v) { m[r][c] = v; fn[r][c] = true; }
};

void finder(Matrix& q, int r0, int c0) {
    for (int dr = -1; dr <= 7; ++dr)
        for (int dc = -1; dc <= 7; ++dc) {
            const int r = r0 + dr, c = c0 + dc;
            if (r < 0 || r >= N || c < 0 || c >= N) continue;
            const bool dark = (dr >= 0 && dr <= 6 && (dc == 0 || dc == 6)) || (dc >= 0 && dc <= 6 && (dr == 0 || dr == 6)) ||
                              (dr >= 2 && dr <= 4 && dc >= 2 && dc <= 4);
            q.set(r, c, dark);
        }
}

void alignment(Matrix& q, int cr, int cc) {
    for (int dr = -2; dr <= 2; ++dr)
        for (int dc = -2; dc <= 2; ++dc)
            q.set(cr + dr, cc + dc, std::max(std::abs(dr), std::abs(dc)) != 1);
}

// Bit format: 5 bit (level M = 00, mask 3 bit) + 10 bit BCH, XOR 0x5412
int formatBits(int mask) {
    const int data = (0 << 3) | mask;                 // M = 00
    int rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    return ((data << 10) | rem) ^ 0x5412;
}

void drawFormat(Matrix& q, int mask) {
    const int bits = formatBits(mask);
    auto bit = [&](int i) { return ((bits >> i) & 1) != 0; };
    for (int i = 0; i <= 5; ++i) q.set(i, 8, bit(i));
    q.set(7, 8, bit(6));
    q.set(8, 8, bit(7));
    q.set(8, 7, bit(8));
    for (int i = 9; i < 15; ++i) q.set(8, 14 - i, bit(i));
    for (int i = 0; i < 8; ++i) q.set(8, N - 1 - i, bit(i));
    for (int i = 8; i < 15; ++i) q.set(N - 15 + i, 8, bit(i));
    q.set(N - 8, 8, true);                            // modul gelap tetap
}

bool maskHit(int mask, int r, int c) {
    switch (mask) {
        case 0: return (r + c) % 2 == 0;
        case 1: return r % 2 == 0;
        case 2: return c % 3 == 0;
        case 3: return (r + c) % 3 == 0;
        case 4: return (r / 2 + c / 3) % 2 == 0;
        case 5: return (r * c) % 2 + (r * c) % 3 == 0;
        case 6: return ((r * c) % 2 + (r * c) % 3) % 2 == 0;
        default: return ((r + c) % 2 + (r * c) % 3) % 2 == 0;
    }
}

int penalty(const Grid& g) {
    int score = 0;
    auto run = [&](bool rowMode) {
        for (int a = 0; a < N; ++a) {
            int len = 1;
            for (int b = 1; b <= N; ++b) {
                const bool same = b < N && (rowMode ? g[a][b] == g[a][b - 1] : g[b][a] == g[b - 1][a]);
                if (same) { ++len; continue; }
                if (len >= 5) score += 3 + (len - 5);
                len = 1;
            }
            // pola 1:1:3:1:1 dengan 4 modul terang di sisi
            for (int b = 0; b + 11 <= N; ++b) {
                auto at = [&](int k) { return rowMode ? g[a][b + k] : g[b + k][a]; };
                const bool p1 = at(0) && !at(1) && at(2) && at(3) && at(4) && !at(5) && at(6) && !at(7) && !at(8) && !at(9) && !at(10);
                const bool p2 = !at(0) && !at(1) && !at(2) && !at(3) && at(4) && !at(5) && at(6) && at(7) && at(8) && !at(9) && at(10);
                if (p1) score += 40;
                if (p2) score += 40;
            }
        }
    };
    run(true);
    run(false);
    for (int r = 0; r + 1 < N; ++r)
        for (int c = 0; c + 1 < N; ++c)
            if (g[r][c] == g[r][c + 1] && g[r][c] == g[r + 1][c] && g[r][c] == g[r + 1][c + 1]) score += 3;
    int dark = 0;
    for (const auto& row : g) for (bool v : row) dark += v;
    const int pct = dark * 100 / (N * N);
    const int dev = std::abs(pct - 50);
    score += (dev / 5) * 10;
    return score;
}
} // namespace

std::vector<std::vector<bool>> QrEncoder::encode(const std::string& data) {
    if (data.size() > 42) return {};

    // 1) Aliran bit: mode byte (0100) + panjang 8 bit + data + terminator + padding
    std::vector<bool> bits;
    auto put = [&](unsigned v, int n) { for (int i = n - 1; i >= 0; --i) bits.push_back((v >> i) & 1); };
    put(0x4, 4);
    put(unsigned(data.size()), 8);
    for (unsigned char ch : data) put(ch, 8);
    const size_t cap = size_t(DATA_CW) * 8;
    for (int i = 0; i < 4 && bits.size() < cap; ++i) bits.push_back(false);
    while (bits.size() % 8) bits.push_back(false);
    std::vector<uint8_t> cw;
    for (size_t i = 0; i < bits.size(); i += 8) {
        uint8_t b = 0;
        for (int k = 0; k < 8; ++k) b = uint8_t((b << 1) | (bits[i + k] ? 1 : 0));
        cw.push_back(b);
    }
    for (uint8_t pad = 0xEC; int(cw.size()) < DATA_CW; pad ^= (0xEC ^ 0x11)) cw.push_back(pad);

    const std::vector<uint8_t> ec = reedSolomon(cw, EC_CW);
    cw.insert(cw.end(), ec.begin(), ec.end());

    // 2) Pola fungsi
    Matrix base;
    finder(base, 0, 0);
    finder(base, 0, N - 7);
    finder(base, N - 7, 0);
    alignment(base, 22, 22);
    for (int i = 8; i < N - 8; ++i) { base.set(6, i, i % 2 == 0); base.set(i, 6, i % 2 == 0); }
    drawFormat(base, 0);   // sekadar menandai area format sebagai fungsi

    // 3) Tempatkan data (zig-zag dari kanan-bawah)
    std::vector<std::pair<int, int>> order;
    for (int right = N - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int v = 0; v < N; ++v)
            for (int j = 0; j < 2; ++j) {
                const int c = right - j;
                const bool up = ((right + 1) & 2) == 0;
                const int r = up ? N - 1 - v : v;
                if (!base.fn[r][c]) order.emplace_back(r, c);
            }
    }
    Grid best;
    int bestScore = 1 << 30;
    for (int mask = 0; mask < 8; ++mask) {
        Matrix q = base;
        for (size_t i = 0; i < order.size(); ++i) {
            const bool bit = i < cw.size() * 8 ? ((cw[i / 8] >> (7 - i % 8)) & 1) : false;
            q.m[order[i].first][order[i].second] = bit ^ maskHit(mask, order[i].first, order[i].second);
        }
        drawFormat(q, mask);
        const int s = penalty(q.m);
        if (s < bestScore) { bestScore = s; best = q.m; }
    }
    return best;
}

} // namespace pp
