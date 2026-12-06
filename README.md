# Selenographia

*The Moon, mapped and observed*

**Selenographia** es la app de la Luna para el escritorio (Linux y otros Unix): la efeméride lunar calculada en el
programa, un mapa de la Luna tal como se ve en ese momento (con la libración y el terminador) con los nombres de la
IAU, y las fichas de cada observación, con sus imágenes y dibujos ubicados sobre la Luna para leer coordenadas
selenográficas y ver los nombres sobre la propia imagen.

Es parte de la suite [Sculptor Observatorium](https://github.com/sculptor-astro-soft/observatorium) de Sculptor Astro
Soft, que reúne los programas de escritorio. Está pensada para aficionados y para estudiantes de liceo y de los
primeros años de facultad. Está escrita en C con GTK2 y Cairo, sin otras dependencias.

**Página oficial:** [sculptor-astro.net/escritorio/selenographia.html](https://sculptor-astro.net/escritorio/selenographia.html)

![Selenographia 0.1: la Luna del 20 de diciembre de 2026 desde Montevideo, sur arriba](docs/captura.png)

## Qué hace (versión 0.1, en desarrollo)

- **Efeméride lunar local**, sin internet (J. Meeus, *Astronomical Algorithms*, caps. 47, 48 y 53): posición,
  distancia y semidiámetro, fase, fracción iluminada y edad, **colongitud** y latitud del Sol, **libraciones**
  óptica y física, ángulo del eje, altura del Sol sobre cualquier punto de la Luna, salida, tránsito y puesta.
  Desde el **sitio** del observador (Preferencias): la libración y el semidiámetro topocéntricos difieren de los
  geocéntricos hasta ~1° y ~1.8 %. Verificada contra los ejemplos 47.a, 48.a y 53.a del libro.
- **Mapa de la Luna del momento**, con la libración y la iluminación: el mosaico real de la **LROC** (NASA, 4096×2048)
  con el relieve del **LOLA** que da volumen y sombras cerca del terminador, la luz cenicienta del lado nocturno,
  terminador, contornos de cráteres, grilla selenográfica, y los **nombres IAU** según el acercamiento. Los que
  están cerca del terminador (sombras largas) salen en dorado. Norte o sur arriba (hemisferio sur), espejo de la
  diagonal, una flecha en el limbo que la libración deja asomar y un cartucho con los datos. Con Mapa →
  *Luna realista (LRO)* (tecla R) se elige entre el mosaico real y una Luna esquemática, con los mares como
  manchas, más liviana y más clara para imprimir. Hora con
  «Ahora», ± 1 h y ± 1 día. Al arrastrar se corre lo ya dibujado y al acercar con la rueda hay una vista previa
  rápida, para que ande bien en máquinas viejas.
- **Para mirar ahora**: la lista de formaciones con el Sol entre 0° y 8° de altura, de mayor a menor.
- **Buscar** una formación por nombre (también los nombres en inglés de los mares: *Sea of Crises*); al elegirla se
  centra el mapa y abajo salen su tipo, diámetro, coordenadas, la altura del Sol y las fechas de su próximo
  amanecer y atardecer (por colongitud).
- **Nomenclatura completa**: las 9087 formaciones del Gazetteer of Planetary Nomenclature (IAU/USGS, dominio
  público), cara oculta incluida (la libración deja ver una franja) y los cráteres satélite (*Copernicus A*).
- **Observaciones con fichas**: fecha y hora UT, un instrumento por observación, sitio, seeing (Antoniadi I–V),
  transparencia, zona, notas; sus **imágenes** (FITS, PNG, JPG, TIFF, BMP) y **dibujos al ocular**. Fichas con
  miniatura, agrupables por fecha, instrumento o colongitud. **Sello** (C): después solo se agregan notas fechadas.
- **Ubicar cada imagen sobre la Luna**:
  - **por el limbo** con el radio fijo (semidiámetro de la efeméride ÷ escala del instrumento), con RANSAC para
    descartar el terminador: el centro sale a una fracción de píxel; una formación marcada da el giro;
  - **por formaciones**: dos formaciones con nombre marcadas en la imagen (clic y elegir el nombre); con tres o
    más se detecta también si la imagen está espejada. En afocal o en dibujos, donde la escala no se conoce,
    la escala sale de las formaciones (o del limbo con radio libre si se ve casi entero).
  Con eso, **coordenadas selenográficas y altura del Sol bajo el puntero** y los **nombres sobre la propia
  imagen**, con los contornos de los cráteres en perspectiva.
- **Una tecla por control** (F1 las lista), **visión nocturna** (V o F12), **pantalla completa** (P o F11).
- Español, inglés, francés y portugués (Preferencias → Idioma, el mismo para todas las apps de la familia).

## Instalar

### Con la suite

Selenographia se puede instalar sola o junto con las demás apps con el instalador de
[Sculptor Observatorium](https://github.com/sculptor-astro-soft/observatorium):

```sh
git clone https://github.com/sculptor-astro-soft/observatorium.git
cd observatorium
./install.sh selenographia          # solo Selenographia; sin nombres, todas las apps
```

### Compilar desde el código

```sh
make            # el programa
make test       # las pruebas del núcleo, sin GTK (efeméride contra Meeus, ubicación, limbo, fichas)
make asan       # las mismas con AddressSanitizer y UBSan
make install    # en /usr/local; PREFIX=/usr para /usr, DESTDIR para armar paquetes
```

Hace falta GTK 2.24 (con Cairo y Pango), gettext (`msgfmt`) y un compilador de C99.
No usa la red.

`tests/mkmoon DIR` genera tres imágenes lunares sintéticas (FITS) con la ubicación conocida, para probar el
limbo y la ubicación por formaciones; imprime dónde están algunas formaciones en cada una.

`tools/gazetteer.py` regenera `data/moon/features.tsv` desde el archivo oficial
`MOON_nomenclature_center_pts.zip` del Gazetteer (https://planetarynames.wr.usgs.gov/GIS_Downloads).

**Slackware 15.0** (también de 32 bits): en una instalación completa está todo.

**Debian y Ubuntu:** GTK 2 sigue en los repositorios (Debian 12 y 13, Ubuntu 22.04 y 24.04).

```sh
sudo apt install build-essential pkg-config libgtk2.0-dev gettext git
git clone https://github.com/sculptor-astro-soft/selenographia.git
cd selenographia
make
make test
sudo make install          # o ./selenographia sin instalar
```

**Fedora:** `sudo dnf install gcc make pkgconf-pkg-config gtk2-devel gettext git`

**Otros Unix:** NetBSD, FreeBSD y OpenBSD, con GTK 2 de pkgsrc o de ports y GNU make (`gmake`, porque el
Makefile usa `$(shell …)`).

**Si falta algo**, `make` lo avisa antes de compilar y dice qué paquete instalar. Para comprobarlo a mano:

```sh
pkg-config --modversion gtk+-2.0      # tiene que decir 2.24.x
msgfmt --version                      # viene con gettext
```

Las pruebas (`make test`) no necesitan GTK: alcanza con un compilador de C.

### Desinstalar

`uninstall.sh` borra todo lo que puso `make install`: el programa, sus datos (mapas, nomenclatura, fuentes,
temas), las traducciones, la entrada del menú, los íconos y la documentación. Muestra la lista y pregunta antes de
borrar. Después pregunta aparte, con «no» como respuesta por defecto, si borrar también **tus datos**: las
observaciones, los instrumentos y las preferencias (ver [Datos y archivos](#datos-y-archivos)).

```sh
sh /usr/local/share/selenographia/uninstall.sh      # el instalado: anda aunque ya no esté la carpeta del código
sudo sh /usr/local/share/selenographia/uninstall.sh # si se instaló con sudo (los datos son los de tu usuario)
sh uninstall.sh --prefix /usr                       # desde la carpeta del código, otro PREFIX
sh uninstall.sh --dry-run                           # solo muestra lo que borraría
sh uninstall.sh --yes                               # sin preguntar; conserva tus datos
sh uninstall.sh --yes --purge                       # sin preguntar; borra también tus datos
```

Las imágenes y dibujos originales nunca se borran: las fichas guardan solo su ruta. Tampoco se borra
`~/.config/sculptor-astro-soft/` (el idioma y el perfil del observador), que es de toda la suite.
`make uninstall` (con el mismo `PREFIX` de la instalación) borra lo instalado sin preguntar y sin tocar tus datos.

## Uso

### Línea de comandos

Todo lo que se hace en lote también funciona sin ventana (y sin DISPLAY):

```
selenographia --ephem "2026-12-20 23:30" --site -34.90,-56.17
selenographia --map luna.png "2026-12-20 23:30" --south --size 1600
selenographia --map plato.png --zoom 4 --center Plato --grid
selenographia --map esquema.png --schematic --print  # Luna esquemática, en papel
selenographia --tonight                          # formaciones cerca del terminador ahora
selenographia --feature Copernicus               # datos, Sol, próximo amanecer y atardecer
selenographia --search "sea of"                  # buscar por nombre
selenographia --colong 20.1 --count 6            # próximas fechas con esa iluminación
selenographia --new-instrument "Refractor 80 f/15 + SV205" --focal 1200 --pixel 1.45 --sensor 3264x2448 --mirror
selenographia --new --instrument refractor-80-f-15-sv205 --date "2026-12-20 23:30" --target Copernicus \
              --import sesion/*.fits --drawing dibujo.jpg
selenographia --mark 2026-12-20_2330_refractor-80-f-15-sv205 2 Copernicus 802 600
selenographia --list
selenographia --show 2026-12-20_2330_refractor-80-f-15-sv205
selenographia --seal 2026-12-20_2330_refractor-80-f-15-sv205
selenographia --open 2026-12-20_2330_refractor-80-f-15-sv205 --image 2   # abre la ventana ahí
```

Fechas en UT; `--site LAT,LON[,ALT]` (longitud Este positiva) o el sitio de Preferencias; `--geocentric` sin sitio;
`--data DIR` usa otra carpeta de datos.

### Teclas

F1 las muestra todas. Las de una letra no actúan mientras se escribe en un campo.

| Tecla | Qué hace |
|---|---|
| 1 / 2 | vista Mapa / Imagen |
| H | el mapa ahora (hora actual) |
| [ / ] · { / } | una hora antes / después · un día antes / después |
| S · E | norte o sur arriba · espejo Este-Oeste (diagonal) |
| G · T · K · B | grilla selenográfica · terminador · contornos de cráteres · nombres |
| R | Luna realista (LRO) o esquemática |
| / | buscar una formación |
| + / − / 0 · flechas | acercar / alejar / todo (la rueda también acerca) · mover |
| N · I / D | observación nueva · importar imágenes / dibujos |
| Tab / Mayús+Tab | imagen siguiente / anterior |
| L | buscar el limbo (radio fijo de la efeméride) |
| M · clic derecho | marcar una formación en la imagen · quitar la marca más cercana |
| C · A | sellar (cerrar) la observación · agregar una nota |
| V o F12 · P o F11 | visión nocturna · pantalla completa |
| Esc · Ctrl+Q | salir del modo marcar o de la pantalla completa · salir |

## Datos y archivos

```
~/.config/selenographia/desktop.ini        preferencias (orientación, observador, sitio, capas del mapa)
~/.local/share/selenographia/
  instruments.json
  observations/2026-12-20_2330_refractor-80-f-15-sv205/
    observation.json   la ficha: datos, efeméride del momento, imágenes con su ubicación y formaciones marcadas
    thumb.png          miniatura de la ficha
    cache/             miniaturas de las imágenes
```

Sin base de datos: la lista de fichas se arma recorriendo las carpetas. Las imágenes no se copian; la ficha guarda
su ruta.

El idioma se elige una vez para todas las apps de la suite y se guarda en `~/.config/sculptor-astro-soft/`.

## Créditos

- Efeméride: J. Meeus, *Astronomical Algorithms*, 2.ª ed. (Willmann-Bell, 1998); tablas 47.A y 47.B tomadas de
  [soniakeys/meeus](https://github.com/soniakeys/meeus) (MIT) y verificadas con los ejemplos del libro.
- Nomenclatura: Gazetteer of Planetary Nomenclature, IAU Working Group for Planetary System Nomenclature y
  USGS Astrogeology Science Center (dominio público).
- Núcleo FITS y estirado de imagen de Photometria; ajuste del limbo de Heliographia; lector JSON de Uranographia.
- Mapa de la Luna: mosaico LROC WAC y relieve LOLA del CGI Moon Kit de NASA's Scientific Visualization Studio
  (NASA/GSFC/Arizona State University; dominio público). Origen y sumas de control en `data/moon/CREDITS`.
- Fuentes de la presentación: Marcellus SC y EB Garamond (SIL Open Font License, ver `data/fonts`).
- Módulos comunes de la familia (iguales en todas las apps): `src/splash.*` y `src/splash_img.h` (el medallón de
  `art/splash/`, compilado con `tools/png2c.py`), `src/i18n.*` y `core/gettext.h`; `src/app_icon.*` y
  `src/app_icon_img.h`, el ícono de la ventana (el dibujo del medallón sin el anillo, `art/icon/`, se rehace con
  `make icon`), que `make install` pone en el tema hicolor como `selenographia`.; `src/sculptor_icons.*`, la barra de
  herramientas con el criterio común (los dibujos propios de Selenographia están en `src/sl_icons.c`).

## Autor

**MSc. Santiago Roland**, astrónomo, [Sculptor Astro Soft](https://sculptor-astro.net).

Para el desarrollo de esta aplicación se utilizó la asistencia de herramientas de inteligencia artificial.

## Licencia

GNU General Public License, versión 3 o posterior (ver [`LICENSE`](LICENSE)). © 2026 Santiago Roland, Sculptor Astro Soft.

Datos de terceros:

- Nomenclatura lunar (`data/moon/features.tsv`): Gazetteer of Planetary Nomenclature, IAU/USGS, dominio público.
- Mosaico LROC y relieve LOLA (`data/moon/albedo.jpg`, `data/moon/relief.jpg`): NASA, dominio público.
- Tablas 47.A y 47.B de Meeus (`core/meeus47.h`): tomadas de soniakeys/meeus, licencia MIT.
- Fuentes Marcellus SC y EB Garamond (`data/fonts`): SIL Open Font License 1.1.
