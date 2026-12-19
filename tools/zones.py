#!/usr/bin/env python3
"""Relieve fino de la Luna en zonas de 10°×10° (Selenographia y Lunar Observer).

Fuentes (dominio público, PDS / USGS):
  - SLDEM2015 (LOLA + Kaguya TC; Barker et al. 2016, Icarus 273, 346-355), entre ±60°, 128 px/grado:
        https://imbrium.mit.edu/DATA/SLDEM2015/GLOBAL/FLOAT_IMG/SLDEM2015_128_60S_60N_000_360_FLOAT.{IMG,LBL}
  - LOLA GDR (Smith et al. 2010), toda la Luna, 128 px/grado, para fuera de ±60°:
        https://imbrium.mit.edu/DATA/LOLA_GDR/CYLINDRICAL/IMG/LDEM_128.{IMG,LBL}
  Créditos: NASA LOLA Team y JAXA SELENE/Kaguya Team.
  Los mismos datos están como GeoTIFF en el USGS (planetarymaps.usgs.gov); tools/geotiff2pds.py los pasa a este
  formato (lo usa la acción, porque imbrium.mit.edu no acepta conexiones desde GitHub).

Uso (se corre una sola vez, lo hace la acción .github/workflows/relieve.yml):
    tools/zones.py SLDEM.LBL LDEM.LBL SALIDA/

Deja en SALIDA/:
    z128_N10_340.slz …   zonas de 128 px/grado (1280×1280), cara visible y libración
    z064_N10_340.slz …   las mismas a 64 px/grado (640×640), promedio de 2×2
    global016.slz        la Luna entera a 16 px/grado (5760×2880), promedio de 8×8
    zonas.txt            nombre, tamaño y SHA-256 de cada archivo

Las zonas cubren las 18 franjas de latitud (−90° a +90°) y las longitudes de 260° a 100° Este
(la cara visible ±100°: alcanza para la libración máxima, ±8°, y un margen para el limbo).
Nombre: z<ppd>_<N|S><latitud del borde sur>_<longitud Este del borde oeste>; z128_S20_340 va de
20°S a 10°S y de 340° a 350° Este.

Formato SLZ1 (todo little-endian; lo leen core/slz.c y el MoonMap.kt de Lunar Observer):
    0   4s  "SLZ1"
    4   u16 ppd                    píxeles por grado
    6   i16 lat_min                borde sur, grados
    8   i16 lon_min                borde oeste, grados Este 0..359
    10  u16 w                      muestras por fila (w/ppd grados de ancho)
    12  u16 h                      filas (h/ppd grados de alto)
    14  i16 hmin                   mínimo, metros
    16  i16 hmax                   máximo, metros
    18  u16 fuente                 1 SLDEM2015, 2 LOLA GDR, 3 las dos
    20  u32 zlen                   bytes comprimidos que siguen a la cabecera
    24  u32 0, 28 u32 0            reservado
    32  zlib(w·h u16)              los residuos, fila por fila, la fila 0 es la del norte
La muestra (i, j) es la altura en metros sobre la esfera de 1737,4 km, en el centro del píxel:
    longitud = lon_min + (i + 0.5)/ppd,  latitud = lat_min + h/ppd − (j + 0.5)/ppd.
Residuo = (v − (O + N − NO)) mod 65536, con O la muestra de la izquierda, N la de arriba y NO la de
arriba a la izquierda (0 fuera de la zona). Para leer: v = (r + O + N − NO) mod 65536, como int16.
Este predictor deja los residuos chicos y zlib los comprime a la mitad o menos.

Necesita Python 3.9 o posterior y numpy.
"""
import hashlib
import os
import re
import struct
import sys
import zlib

import numpy as np

R_M = 1737400.0
ZONE = 10
LON_COLS = list(range(260, 360, ZONE)) + list(range(0, 100, ZONE))   # 20 columnas
LAT_ROWS = list(range(-90, 90, ZONE))                                 # 18 franjas


def read_lbl(path):
    """Lo necesario de una etiqueta PDS3 separada (.LBL): tamaño, tipo, escala y cobertura."""
    txt = open(path, encoding='latin-1').read()

    def num(key, default=None):
        m = re.search(r'^\s*' + key + r'\s*=\s*"?([-+0-9.Ee]+)', txt, re.M)
        return float(m.group(1)) if m else default

    def word(key, default=''):
        m = re.search(r'^\s*' + key + r'\s*=\s*"?([A-Za-z_]+)', txt, re.M)
        return m.group(1).upper() if m else default

    stype, bits = word('SAMPLE_TYPE'), int(num('SAMPLE_BITS'))
    if 'REAL' in stype and bits == 32:
        dtype = '<f4' if stype.startswith('PC') else '>f4'
    elif 'INTEGER' in stype and bits == 16:
        dtype = '<i2' if stype.startswith(('LSB', 'PC')) else '>i2'
    else:
        sys.exit('%s: tipo de muestra no previsto: %s %d' % (path, stype, bits))
    m = re.search(r'\^IMAGE\s*=\s*"?([^"\s]+)"?', txt)
    img = m.group(1) if m else os.path.splitext(os.path.basename(path))[0] + '.IMG'
    img = os.path.join(os.path.dirname(path), img)
    if not os.path.exists(img):   # en el servidor está en mayúsculas o minúsculas, según el caso
        for cand in (img.upper(), img.lower(), os.path.splitext(path)[0] + '.IMG'):
            if os.path.exists(cand):
                img = cand
                break
    return {
        'img': img, 'dtype': dtype,
        'lines': int(num('LINES')), 'samples': int(num('LINE_SAMPLES')),
        'scale': num('SCALING_FACTOR', 1.0), 'offset': num('OFFSET', 0.0),
        'unit': word('UNIT', 'METER'),
        'lat_max': num('MAXIMUM_LATITUDE'), 'lat_min': num('MINIMUM_LATITUDE'),
        'lon_w': num('WESTERNMOST_LONGITUDE', 0.0), 'ppd': num('MAP_RESOLUTION'),
        'missing': num('MISSING_CONSTANT'),
    }


class Source:
    """Una grilla cilíndrica (fila 0 al norte, columna 0 en lon_w) leída por franjas, en metros sobre R."""

    def __init__(self, lbl_path):
        L = read_lbl(lbl_path)
        self.L = L
        self.ppd = int(round(L['ppd']))
        self.a = np.memmap(L['img'], dtype=L['dtype'], mode='r', shape=(L['lines'], L['samples']))
        self.to_m = 1000.0 if L['unit'].startswith('K') else 1.0
        # ¿Radio o altura? Se mira una fila del medio.
        probe = self._raw_m(self.a[L['lines'] // 2, ::97])
        self.sub = R_M if np.nanmedian(probe) > 1e5 else 0.0
        print('%s: %d×%d, %d px/°, %s, escala %g, offset %g %s, lat %g..%g, lon_w %g%s'
              % (os.path.basename(L['img']), L['samples'], L['lines'], self.ppd, L['dtype'], L['scale'],
                 L['offset'], L['unit'], L['lat_min'], L['lat_max'], L['lon_w'],
                 ', radio → altura' if self.sub else ''), file=sys.stderr)

    def _raw_m(self, raw):
        v = raw.astype(np.float64) * self.L['scale'] + self.L['offset']
        if self.L['missing'] is not None:
            v[raw == self.L['missing']] = np.nan
        return v * self.to_m

    def band(self, lat_top, lat_bottom):
        """Las filas entre lat_top y lat_bottom (grados), en metros sobre la esfera de 1737,4 km."""
        r0 = int(round((self.L['lat_max'] - lat_top) * self.ppd))
        r1 = int(round((self.L['lat_max'] - lat_bottom) * self.ppd))
        if r0 < 0 or r1 > self.L['lines']:
            raise ValueError('franja %g..%g fuera de %s' % (lat_bottom, lat_top, self.L['img']))
        v = self._raw_m(np.asarray(self.a[r0:r1])) - self.sub
        bad = ~np.isfinite(v) | (np.abs(v) > 12000)   # la Luna va de −9,1 a +10,8 km: lo demás es «sin dato»
        if bad.any():
            print('  %d muestras sin dato entre %g° y %g°: se rellenan con la media de la fila'
                  % (int(bad.sum()), lat_bottom, lat_top), file=sys.stderr)
            v[bad] = np.nan
            mean = np.nanmean(v, axis=1, keepdims=True)
            v = np.where(bad, np.nan_to_num(mean), v)
        shift = int(round(-self.L['lon_w'] * self.ppd)) % v.shape[1]   # columna 0 en lon 0°
        return np.roll(v, shift, axis=1) if shift else v


def block_mean(v, k):
    h, w = v.shape
    return v[:h - h % k, :w - w % k].reshape(h // k, k, w // k, k).mean(axis=(1, 3))


def encode(heights, ppd, lat_min, lon_min, source):
    v = np.clip(np.rint(heights), -32767, 32767).astype(np.int32)
    h, w = v.shape
    W = np.zeros_like(v); W[:, 1:] = v[:, :-1]
    N = np.zeros_like(v); N[1:, :] = v[:-1, :]
    NW = np.zeros_like(v); NW[1:, 1:] = v[:-1, :-1]
    res = ((v - (W + N - NW)) & 0xFFFF).astype('<u2')
    z = zlib.compress(res.tobytes(), 9)
    assert (decode_res(res, w, h) == v).all()
    head = struct.pack('<4sHhhHHhhHIII', b'SLZ1', ppd, lat_min, lon_min, w, h,
                       int(v.min()), int(v.max()), source, len(z), 0, 0)
    assert len(head) == 32
    return head + z


def decode_res(res, w, h):
    """Inverso del predictor (para comprobar): fila por fila, v = cumsum(r + N − N desplazada)."""
    res = res.astype(np.int64).reshape(h, w)
    out = np.zeros((h, w), dtype=np.int64)
    prev = np.zeros(w, dtype=np.int64)
    for j in range(h):
        d = res[j] + prev - np.concatenate(([0], prev[:-1]))
        row = np.cumsum(d) & 0xFFFF
        row = np.where(row >= 32768, row - 65536, row)
        out[j] = row
        prev = row
    return out


def read_slz(path):
    """Lee un .slz entero (para comprobar y para las pruebas): (cabecera, alturas int16 h×w)."""
    b = open(path, 'rb').read()
    magic, ppd, lat_min, lon_min, w, h, hmin, hmax, src, zlen, _, _ = struct.unpack('<4sHhhHHhhHIII', b[:32])
    assert magic == b'SLZ1'
    res = np.frombuffer(zlib.decompress(b[32:32 + zlen]), dtype='<u2')
    return dict(ppd=ppd, lat_min=lat_min, lon_min=lon_min, w=w, h=h, hmin=hmin, hmax=hmax, src=src), \
        decode_res(res, w, h).astype(np.int16)


def name(ppd, lat_min, lon_min):
    return 'z%03d_%s%02d_%03d.slz' % (ppd, 'N' if lat_min >= 0 else 'S', abs(lat_min), lon_min)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == '--check':
        hd, v = read_slz(sys.argv[2])
        print(hd, v.min(), v.max(), v.mean())
        return
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    sl, ld, out = Source(sys.argv[1]), Source(sys.argv[2]), sys.argv[3]
    os.makedirs(out, exist_ok=True)
    ppd = sl.ppd
    if ld.ppd != ppd or ppd % 8:
        sys.exit('SLDEM y LDEM tienen que ser de la misma resolución, múltiplo de 8 (son %d y %d)' % (sl.ppd, ld.ppd))
    sl_top, sl_bot = sl.L['lat_max'], sl.L['lat_min']
    g16 = np.zeros((180 * ppd // 8, 360 * ppd // 8))
    for lat_min in reversed(LAT_ROWS):          # de norte a sur
        top = lat_min + ZONE
        use_sl = lat_min >= sl_bot and top <= sl_top
        src, code = (sl, 1) if use_sl else (ld, 2)
        band = src.band(top, lat_min)            # ZONE·ppd filas × 360·ppd columnas
        r0 = (90 - top) * ppd // 8
        g16[r0:r0 + band.shape[0] // 8] = block_mean(band, 8)
        for lon_min in LON_COLS:
            z = band[:, lon_min * ppd:(lon_min + ZONE) * ppd]
            for p, zz in ((ppd, z), (ppd // 2, block_mean(z, 2))):
                with open(os.path.join(out, name(p, lat_min, lon_min)), 'wb') as f:
                    f.write(encode(zz, p, lat_min, lon_min, code))
        print('%+03d..%+03d listo (%s)' % (lat_min, top, 'SLDEM2015' if use_sl else 'LOLA GDR'), file=sys.stderr)
        del band
    with open(os.path.join(out, 'global016.slz'), 'wb') as f:
        f.write(encode(g16, ppd // 8, -90, 0, 3))
    with open(os.path.join(out, 'zonas.txt'), 'w') as f:
        for n in sorted(os.listdir(out)):
            if n.endswith('.slz'):
                p = os.path.join(out, n)
                f.write('%s %d %s\n' % (n, os.path.getsize(p), hashlib.sha256(open(p, 'rb').read()).hexdigest()))


if __name__ == '__main__':
    main()
