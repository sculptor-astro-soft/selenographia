#!/usr/bin/env python3
"""Un GeoTIFF de relieve lunar (los del USGS Astrogeology) → imagen cruda + etiqueta PDS3 para tools/zones.py.

El USGS publica los mismos relieves que el PDS, como GeoTIFF en planetarymaps.usgs.gov:
  - LolaKaguya_Topo/Lunar_LRO_LOLAKaguya_DEMmerge_60N60S_512ppd.tif   (SLDEM2015, ±60°, 512 px/grado)
  - Lunar_LRO_LOLA_Global_LDEM_118m_Mar2014.tif                       (LOLA, global, 256 px/grado)
Con GDAL se leen directamente del servidor (/vsicurl/) y se reducen al tamaño pedido promediando (si el archivo
tiene vistas reducidas, GDAL usa esas y lee mucho menos).

Uso:
    tools/geotiff2pds.py ENTRADA PPD SALIDA.LBL
ENTRADA: una ruta o una URL (https://…). Deja SALIDA.LBL y SALIDA.IMG: float32 little-endian, alturas en metros
sobre la esfera de 1737,4 km, fila 0 al norte; la etiqueta tiene lo que lee zones.py.

Necesita GDAL con Python (Debian/Ubuntu: apt install gdal-bin python3-gdal).
"""
import math
import os
import sys

from osgeo import gdal

R_M = 1737400.0


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    src, ppd, lbl = sys.argv[1], int(sys.argv[2]), sys.argv[3]
    if src.startswith(('http://', 'https://')):
        src = '/vsicurl/' + src
    gdal.UseExceptions()
    for k, v in (('GDAL_DISABLE_READDIR_ON_OPEN', 'EMPTY_DIR'), ('GDAL_HTTP_MAX_RETRY', '10'),
                 ('GDAL_HTTP_RETRY_DELAY', '5'), ('CPL_VSIL_CURL_CHUNK_SIZE', '8388608'), ('VSI_CACHE', 'TRUE'),
                 ('VSI_CACHE_SIZE', '268435456'), ('GDAL_CACHEMAX', '1024'), ('GDAL_NUM_THREADS', 'ALL_CPUS')):
        gdal.SetConfigOption(k, v)
    ds = gdal.Open(src)
    gdal.SetConfigOption('GDAL_DISABLE_READDIR_ON_OPEN', None)   # solo para abrir: si no, no puede escribir la salida
    b = ds.GetRasterBand(1)
    gt = ds.GetGeoTransform()
    W, H = ds.RasterXSize, ds.RasterYSize
    print('%s: %d×%d, %s, escala %s, offset %s, sin dato %s, %d vistas reducidas, bloque %s'
          % (src, W, H, gdal.GetDataTypeName(b.DataType), b.GetScale(), b.GetOffset(), b.GetNoDataValue(),
             b.GetOverviewCount(), b.GetBlockSize()), file=sys.stderr)
    # Coordenadas: en grados o en metros de una equirectangular sobre la esfera lunar.
    srs = ds.GetSpatialRef()
    unit = 1.0
    if srs is not None and srs.IsProjected():
        a = srs.GetSemiMajor() or R_M
        unit = 180.0 / (math.pi * a) * srs.GetLinearUnits()
    lon_w, lat_n = gt[0] * unit, gt[3] * unit
    dlon, dlat = gt[1] * unit, -gt[5] * unit
    lon_e, lat_s = lon_w + W * dlon, lat_n - H * dlat
    src_ppd = 1.0 / dlon
    print('  lon %.4f..%.4f, lat %.4f..%.4f, %.3f px/grado' % (lon_w, lon_e, lat_s, lat_n, src_ppd), file=sys.stderr)
    ow, oh = int(round((lon_e - lon_w) * ppd)), int(round((lat_n - lat_s) * ppd))
    img = os.path.splitext(lbl)[0] + '.IMG'
    out = gdal.Translate(img, ds, format='ENVI', outputType=gdal.GDT_Float32, unscale=True, width=ow, height=oh,
                         resampleAlg='average', creationOptions=['INTERLEAVE=BSQ'],
                         callback=gdal.TermProgress_nocb)
    out.FlushCache()
    out = None   # recién al cerrarlo GDAL termina de escribir
    if os.path.getsize(img) != ow * oh * 4:
        sys.exit('%s: quedó de %d bytes, se esperaban %d' % (img, os.path.getsize(img), ow * oh * 4))
    # Si los valores son radios (≈1,7 millones de metros), zones.py los pasa a alturas solo.
    with open(lbl, 'w') as f:
        f.write('PDS_VERSION_ID = PDS3\n^IMAGE = "%s"\nOBJECT = IMAGE\n  LINES = %d\n  LINE_SAMPLES = %d\n'
                '  SAMPLE_TYPE = PC_REAL\n  SAMPLE_BITS = 32\n  UNIT = METER\n  SCALING_FACTOR = 1\n  OFFSET = 0\n'
                'END_OBJECT = IMAGE\nOBJECT = IMAGE_MAP_PROJECTION\n  MAXIMUM_LATITUDE = %.6f <DEG>\n'
                '  MINIMUM_LATITUDE = %.6f <DEG>\n  WESTERNMOST_LONGITUDE = %.6f <DEG>\n  MAP_RESOLUTION = %d <PIX/DEG>\n'
                'END_OBJECT = IMAGE_MAP_PROJECTION\nEND\n'
                % (os.path.basename(img), oh, ow, lat_n, lat_s, lon_w % 360.0, ppd))
    print('  → %s: %d×%d a %d px/grado' % (img, ow, oh, ppd), file=sys.stderr)


if __name__ == '__main__':
    main()
