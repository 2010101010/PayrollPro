#!/usr/bin/env python3
"""Referensi perhitungan PPh 21 (TER, PMK 168/2023) + pembangkit data SQL tabel TER.
Sumber tabel: Lampiran PMK 168/PMK.03/2023 (DJP, pajak.go.id). Jalankan: python3 tools/pph21_reference.py
  --emit-sql  mencetak INSERT untuk dbo.Pph21TerRates
Tanpa argumen: menjalankan uji terhadap contoh resmi DJP."""
import sys

# (batas_atas_inklusif, tarif%) ; None = lapisan terakhir
TER = {
 'A': [(5400000,0),(5650000,.25),(5950000,.5),(6300000,.75),(6750000,1),(7500000,1.25),(8550000,1.5),(9650000,1.75),
       (10050000,2),(10350000,2.25),(10700000,2.5),(11050000,3),(11600000,3.5),(12500000,4),(13750000,5),(15100000,6),
       (16950000,7),(19750000,8),(24150000,9),(26450000,10),(28000000,11),(30050000,12),(32400000,13),(35400000,14),
       (39100000,15),(43850000,16),(47800000,17),(51400000,18),(56300000,19),(62200000,20),(68600000,21),(77500000,22),
       (89000000,23),(103000000,24),(125000000,25),(157000000,26),(206000000,27),(337000000,28),(454000000,29),
       (550000000,30),(695000000,31),(910000000,32),(1400000000,33),(None,34)],
 'B': [(6200000,0),(6500000,.25),(6850000,.5),(7300000,.75),(9200000,1),(10750000,1.5),(11250000,2),(11600000,2.5),
       (12600000,3),(13600000,4),(14950000,5),(16400000,6),(18450000,7),(21850000,8),(26000000,9),(27700000,10),
       (29350000,11),(31450000,12),(33950000,13),(37100000,14),(41100000,15),(45800000,16),(49500000,17),(53800000,18),
       (58500000,19),(64000000,20),(71000000,21),(80000000,22),(93000000,23),(109000000,24),(129000000,25),
       (163000000,26),(211000000,27),(374000000,28),(459000000,29),(555000000,30),(704000000,31),(957000000,32),
       (1405000000,33),(None,34)],
 'C': [(6600000,0),(6950000,.25),(7350000,.5),(7800000,.75),(8850000,1),(9800000,1.25),(10950000,1.5),(11200000,1.75),
       (12050000,2),(12950000,3),(14150000,4),(15550000,5),(17050000,6),(19500000,7),(22700000,8),(26600000,9),
       (28100000,10),(30100000,11),(32600000,12),(35400000,13),(38900000,14),(43000000,15),(47400000,16),(51200000,17),
       (55800000,18),(60400000,19),(66700000,20),(74500000,21),(83200000,22),(95600000,23),(110000000,24),
       (134000000,25),(169000000,26),(221000000,27),(390000000,28),(463000000,29),(561000000,30),(709000000,31),
       (965000000,32),(1419000000,33),(None,34)],
}
PTKP = {'TK/0':('A',54000000),'TK/1':('A',58500000),'K/0':('A',58500000),
        'TK/2':('B',63000000),'K/1':('B',63000000),'TK/3':('B',67500000),'K/2':('B',67500000),'K/3':('C',72000000)}
# (batas_bawah, batas_atas, tarif%) - Pasal 17 ayat (1) huruf a UU PPh
BRACKETS = [(0,60000000,5),(60000000,250000000,15),(250000000,500000000,25),(500000000,5000000000,30),(5000000000,None,35)]

def ter_rate(cat, gross):
    for upper, rate in TER[cat]:
        if upper is None or gross <= upper:
            return rate

def progressive(pkp):
    tax = 0.0
    for lo, hi, r in BRACKETS:
        if pkp > lo:
            tax += ((pkp if hi is None or pkp < hi else hi) - lo) * r / 100
    return tax

def annual_tax(ytd_gross, months, pension, ptkp_status, no_npwp=False):
    ptkp = PTKP[ptkp_status][1]
    biaya_jabatan = min(0.05 * ytd_gross, 500000 * months)
    pkp = max(0, ytd_gross - biaya_jabatan - pension - ptkp)
    pkp = (int(pkp) // 1000) * 1000
    t = progressive(pkp)
    return round(t * (1.2 if no_npwp else 1.0))

def monthly_ter(ptkp_status, gross, no_npwp=False):
    cat = PTKP[ptkp_status][0]
    return round(gross * ter_rate(cat, gross) / 100 * (1.2 if no_npwp else 1.0))

def emit_sql():
    rows = []
    for cat, layers in TER.items():
        for i, (upper, rate) in enumerate(layers, 1):
            rows.append("('%s',%d,%s,%s)" % (cat, i, 'NULL' if upper is None else '%d.00' % upper, '%.2f' % rate))
    print("INSERT dbo.Pph21TerRates (ter_category, seq, upper_limit, rate_pct) VALUES")
    print(",\n".join(rows) + ";")

def selftest():
    ok = True
    def check(name, got, want):
        nonlocal ok
        good = got == want
        ok &= good
        print(('OK   ' if good else 'GAGAL'), name, got, '' if good else '(seharusnya %s)' % want)
    # Jumlah lapisan sesuai lampiran: A 44, B 40, C 41
    check('lapisan A', len(TER['A']), 44); check('lapisan B', len(TER['B']), 40); check('lapisan C', len(TER['C']), 41)
    # Contoh resmi DJP (PMK 168/2023) - Jan-Nov
    check('Tuan A 30.080.000 (K/0)', monthly_ter('K/0', 30080000), 3910400)
    check('Tuan A 35.080.000', monthly_ter('K/0', 35080000), 4911200)
    check('Tuan A 50.080.000', monthly_ter('K/0', 50080000), 9014400)
    check('Tuan B 15.500.000 (TK/0)', monthly_ter('TK/0', 15500000), 1085000)
    check('Tuan D 17.500.000', monthly_ter('TK/0', 17500000), 1400000)
    check('Tuan D 22.500.000', monthly_ter('TK/0', 22500000), 2025000)
    check('Tuan G 65.605.059', monthly_ter('TK/0', 65605059), 13777062)
    check('Tuan H 6.800.000 (K/2, B)', monthly_ter('K/2', 6800000), 34000)
    # Slide DJP menulis hasil 10.545.000, tetapi 19% x 55.000.000 = 10.450.000 (salah ketik di slide); tarif 19% cocok dengan tabel B.
    check('Tuan I 55.000.000 (K/1, B) tarif 19%', ter_rate('B', 55000000), 19)
    check('Tuan I 55.000.000 (K/1, B)', monthly_ter('K/1', 55000000), 10450000)
    check('Tuan F 30.000.000 (K/3, C)', monthly_ter('K/3', 30000000), 3300000)
    check('Tuan P 60.000.000 (TK/0)', monthly_ter('TK/0', 60000000), 12000000)
    check('Tuan R 10.000.000 (K/0)', monthly_ter('K/0', 10000000), 200000)
    check('PNS 17.090.000 (K/1, B)', monthly_ter('K/1', 17090000), 1196300)
    # Contoh resmi DJP: K/0, gaji 10 jt/bln, iuran pensiun 100 rb/bln -> PPh setahun 2.715.000; TER 2% -> Jan-Nov 200.000/bln; Desember 515.000
    setahun = annual_tax(10000000*12, 12, 100000*12, 'K/0')
    check('PPh setahun 2.715.000', setahun, 2715000)
    check('PPh Desember 515.000', setahun - 11 * monthly_ter('K/0', 10000000), 515000)
    # Contoh resmi: PPh setahun 54.300.000 -> lapis 5% (60 jt) saja; uji lapis kedua: PKP 200 jt = 3 jt + 15% x 140 jt = 24 jt
    check('progresif PKP 200 jt', round(progressive(200000000)), 24000000)
    return ok

if __name__ == '__main__':
    if '--emit-sql' in sys.argv:
        emit_sql()
    else:
        sys.exit(0 if selftest() else 1)
