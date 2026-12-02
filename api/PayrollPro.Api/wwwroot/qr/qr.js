// Encoder QR Code mandiri (versi 3, level M, mode byte, maks 42 byte). Tanpa dependensi.
const PPQr = (() => {
  'use strict';
  const N = 29, DATA_CW = 44, EC_CW = 26;
  const EXP = new Array(256), LOG = new Array(256);
  (() => { let x = 1; for (let i = 0; i < 255; i++) { EXP[i] = x; LOG[x] = i; x <<= 1; if (x & 0x100) x ^= 0x11D; } EXP[255] = EXP[0]; })();
  const mul = (a, b) => (a && b) ? EXP[(LOG[a] + LOG[b]) % 255] : 0;

  function reedSolomon(data, ecLen) {
    let gen = [1];
    for (let i = 0; i < ecLen; i++) {
      const next = new Array(gen.length + 1).fill(0);
      for (let j = 0; j < gen.length; j++) { next[j] ^= gen[j]; next[j + 1] ^= mul(gen[j], EXP[i]); }
      gen = next;
    }
    const rem = new Array(ecLen).fill(0);
    for (const b of data) {
      const f = b ^ rem.shift(); rem.push(0);
      for (let i = 0; i < ecLen; i++) rem[i] ^= mul(gen[i + 1], f);
    }
    return rem;
  }

  const grid = () => Array.from({ length: N }, () => new Array(N).fill(false));
  function newMatrix() { return { m: grid(), fn: grid() }; }
  const setF = (q, r, c, v) => { q.m[r][c] = v; q.fn[r][c] = true; };

  function finder(q, r0, c0) {
    for (let dr = -1; dr <= 7; dr++) for (let dc = -1; dc <= 7; dc++) {
      const r = r0 + dr, c = c0 + dc; if (r < 0 || r >= N || c < 0 || c >= N) continue;
      const dark = (dr >= 0 && dr <= 6 && (dc === 0 || dc === 6)) || (dc >= 0 && dc <= 6 && (dr === 0 || dr === 6)) ||
                   (dr >= 2 && dr <= 4 && dc >= 2 && dc <= 4);
      setF(q, r, c, dark);
    }
  }
  function alignment(q, cr, cc) {
    for (let dr = -2; dr <= 2; dr++) for (let dc = -2; dc <= 2; dc++) setF(q, cr + dr, cc + dc, Math.max(Math.abs(dr), Math.abs(dc)) !== 1);
  }
  function formatBits(mask) {
    const data = mask; let rem = data;
    for (let i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    return ((data << 10) | rem) ^ 0x5412;
  }
  function drawFormat(q, mask) {
    const bits = formatBits(mask), bit = i => ((bits >> i) & 1) !== 0;
    for (let i = 0; i <= 5; i++) setF(q, i, 8, bit(i));
    setF(q, 7, 8, bit(6)); setF(q, 8, 8, bit(7)); setF(q, 8, 7, bit(8));
    for (let i = 9; i < 15; i++) setF(q, 8, 14 - i, bit(i));
    for (let i = 0; i < 8; i++) setF(q, 8, N - 1 - i, bit(i));
    for (let i = 8; i < 15; i++) setF(q, N - 15 + i, 8, bit(i));
    setF(q, N - 8, 8, true);
  }
  function maskHit(mask, r, c) {
    switch (mask) {
      case 0: return (r + c) % 2 === 0;
      case 1: return r % 2 === 0;
      case 2: return c % 3 === 0;
      case 3: return (r + c) % 3 === 0;
      case 4: return (Math.floor(r / 2) + Math.floor(c / 3)) % 2 === 0;
      case 5: return (r * c) % 2 + (r * c) % 3 === 0;
      case 6: return ((r * c) % 2 + (r * c) % 3) % 2 === 0;
      default: return ((r + c) % 2 + (r * c) % 3) % 2 === 0;
    }
  }
  function penalty(g) {
    let score = 0;
    for (const rowMode of [true, false]) for (let a = 0; a < N; a++) {
      const at = (b) => rowMode ? g[a][b] : g[b][a];
      let len = 1;
      for (let b = 1; b <= N; b++) {
        if (b < N && at(b) === at(b - 1)) { len++; continue; }
        if (len >= 5) score += 3 + (len - 5);
        len = 1;
      }
      for (let b = 0; b + 11 <= N; b++) {
        const t = k => at(b + k);
        const p1 = t(0) && !t(1) && t(2) && t(3) && t(4) && !t(5) && t(6) && !t(7) && !t(8) && !t(9) && !t(10);
        const p2 = !t(0) && !t(1) && !t(2) && !t(3) && t(4) && !t(5) && t(6) && t(7) && t(8) && !t(9) && t(10);
        if (p1) score += 40; if (p2) score += 40;
      }
    }
    for (let r = 0; r + 1 < N; r++) for (let c = 0; c + 1 < N; c++)
      if (g[r][c] === g[r][c + 1] && g[r][c] === g[r + 1][c] && g[r][c] === g[r + 1][c + 1]) score += 3;
    let dark = 0; for (const row of g) for (const v of row) if (v) dark++;
    const dev = Math.abs(Math.floor(dark * 100 / (N * N)) - 50);
    return score + Math.floor(dev / 5) * 10;
  }

  // Mengembalikan matriks 29x29 (true = gelap) atau null bila data > 42 byte.
  function encode(text) {
    const bytes = Array.from(new TextEncoder().encode(text));
    if (bytes.length > 42) return null;
    const bits = []; const put = (v, n) => { for (let i = n - 1; i >= 0; i--) bits.push((v >> i) & 1); };
    put(4, 4); put(bytes.length, 8); bytes.forEach(b => put(b, 8));
    for (let i = 0; i < 4 && bits.length < DATA_CW * 8; i++) bits.push(0);
    while (bits.length % 8) bits.push(0);
    const cw = []; for (let i = 0; i < bits.length; i += 8) { let b = 0; for (let k = 0; k < 8; k++) b = (b << 1) | bits[i + k]; cw.push(b); }
    for (let pad = 0xEC; cw.length < DATA_CW; pad ^= (0xEC ^ 0x11)) cw.push(pad);
    cw.push(...reedSolomon(cw, EC_CW));

    const base = newMatrix();
    finder(base, 0, 0); finder(base, 0, N - 7); finder(base, N - 7, 0); alignment(base, 22, 22);
    for (let i = 8; i < N - 8; i++) { setF(base, 6, i, i % 2 === 0); setF(base, i, 6, i % 2 === 0); }
    drawFormat(base, 0);

    const order = [];
    for (let right = N - 1; right >= 1; right -= 2) {
      if (right === 6) right = 5;
      for (let v = 0; v < N; v++) for (let j = 0; j < 2; j++) {
        const c = right - j, up = ((right + 1) & 2) === 0, r = up ? N - 1 - v : v;
        if (!base.fn[r][c]) order.push([r, c]);
      }
    }
    let best = null, bestScore = Infinity;
    for (let mask = 0; mask < 8; mask++) {
      const q = { m: base.m.map(r => r.slice()), fn: base.fn };
      order.forEach(([r, c], i) => {
        const bit = i < cw.length * 8 ? ((cw[i >> 3] >> (7 - (i & 7))) & 1) === 1 : false;
        q.m[r][c] = bit !== maskHit(mask, r, c);
      });
      drawFormat(q, mask);
      const s = penalty(q.m);
      if (s < bestScore) { bestScore = s; best = q.m; }
    }
    return best;
  }

  // SVG siap pakai (zona tenang 4 modul).
  function toSvg(text, px = 240) {
    const g = encode(text); if (!g) return '';
    const q = 4, size = N + 2 * q; let d = '';
    g.forEach((row, r) => row.forEach((v, c) => { if (v) d += `M${c + q} ${r + q}h1v1h-1z`; }));
    return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${size} ${size}" width="${px}" height="${px}" shape-rendering="crispEdges" role="img" aria-label="Kode QR"><rect width="${size}" height="${size}" fill="#fff"/><path d="${d}" fill="#000"/></svg>`;
  }
  return { encode, toSvg };
})();
if (typeof module !== 'undefined') module.exports = PPQr;
