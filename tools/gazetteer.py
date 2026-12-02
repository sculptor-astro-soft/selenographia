#!/usr/bin/env python3
"""Nomenclatura lunar de la IAU -> data/moon/features.tsv (Selenographia).

Fuente: Gazetteer of Planetary Nomenclature (IAU WGPSN / USGS Astrogeology), dominio público.
El archivo oficial es MOON_nomenclature_center_pts.zip, en
    https://planetarynames.wr.usgs.gov/GIS_Downloads
y dentro trae un .dbf con un punto por formación (nombre, tipo, centro, diámetro).

Uso:
    tools/gazetteer.py MOON_nomenclature_center_pts.zip  > data/moon/features.tsv
    tools/gazetteer.py MOON_nomenclature_center_pts.dbf  > data/moon/features.tsv
    tools/gazetteer.py gazetteer.json                    > data/moon/features.tsv

El .json es el mismo contenido ya convertido (campos n, t, lat, lon, d, a), como el que
publica lunar-landing-site-navigator; sirve cuando no se llega a USGS.

Salida: una línea por formación, separada por tabuladores:
    nombre  tipo  latitud  longitud  diámetro_km  nombre_en_inglés
latitud planetocéntrica, longitud Este positiva en (-180, 180], diámetro 0 si no se sabe.
Solo usa la biblioteca estándar de Python 3 (sirve el 3.9 de Slackware 15.0).
"""
import io
import json
import struct
import sys
import zipfile


def read_dbf(data):
    """Lector mínimo de dBase III: devuelve una lista de dicts (claves en minúscula)."""
    nrec, hlen, rlen = struct.unpack('<IHH', data[4:12])
    fields, off = [], 32
    while data[off] != 0x0D:
        name = data[off:off + 11].split(b'\0')[0].decode('ascii').lower()
        ftype, flen = chr(data[off + 11]), data[off + 16]
        fields.append((name, ftype, flen))
        off += 32
    out = []
    for i in range(nrec):
        rec = data[hlen + i * rlen: hlen + (i + 1) * rlen]
        if rec[:1] == b'*':
            continue
        pos, row = 1, {}
        for name, ftype, flen in fields:
            raw = rec[pos:pos + flen]
            pos += flen
            try:
                txt = raw.decode('utf-8')
            except UnicodeDecodeError:
                txt = raw.decode('latin-1')
            row[name] = txt.strip()
        out.append(row)
    return out


def pick(row, *names):
    for n in names:
        if n in row and row[n] != '':
            return row[n]
    return ''


def num(s, default=0.0):
    try:
        return float(s)
    except (TypeError, ValueError):
        return default


def from_dbf(rows):
    feats = []
    for r in rows:
        name = pick(r, 'clean_name', 'name')
        if not name:
            continue
        lat = num(pick(r, 'center_lat', 'lat'))
        lon = num(pick(r, 'center_lon', 'lon'))
        feats.append((name, pick(r, 'type'), lat, lon, num(pick(r, 'diameter'), 0.0), ''))
    return feats


def from_json(d):
    keys = d.get('fields', ['n', 't', 'lat', 'lon', 'd', 'a'])
    feats = []
    for f in d['features']:
        r = dict(zip(keys, f))
        feats.append((r['n'], r['t'], r['lat'], r['lon'], r.get('d') or 0.0, r.get('a') or ''))
    return feats


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    path = sys.argv[1]
    if path.endswith('.json'):
        feats = from_json(json.load(open(path, encoding='utf-8')))
    else:
        data = open(path, 'rb').read()
        if path.endswith('.zip'):
            z = zipfile.ZipFile(io.BytesIO(data))
            dbf = [n for n in z.namelist() if n.lower().endswith('.dbf')]
            if not dbf:
                sys.exit('el zip no trae un .dbf')
            data = z.read(dbf[0])
        feats = from_dbf(read_dbf(data))
    out = sys.stdout
    out.write('# Selenographia: nomenclatura lunar de la IAU (Gazetteer of Planetary Nomenclature,\n')
    out.write('# IAU WGPSN / USGS Astrogeology; dominio público). Generado por tools/gazetteer.py.\n')
    out.write('# nombre\ttipo\tlatitud\tlongitud (Este +)\tdiámetro km\tnombre en inglés\n')
    for name, typ, lat, lon, diam, alias in sorted(feats, key=lambda f: f[0]):
        lon = ((lon + 180.0) % 360.0) - 180.0
        if lon == -180.0:
            lon = 180.0
        out.write('%s\t%s\t%.4f\t%.4f\t%g\t%s\n' % (name, typ, lat, lon, diam, alias))
    sys.stderr.write('%d formaciones\n' % len(feats))


if __name__ == '__main__':
    main()
