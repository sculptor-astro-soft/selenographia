# Selenographia

<img src="docs/banner.png" alt="Selenographia: la pantalla con la que arranca" width="600">

*The Moon, mapped and observed*

**Selenographia** es la app de la Luna para el escritorio (GNU/Linux, BSD y Windows): la efeméride lunar calculada en
el programa, un mapa de la Luna tal como se ve en ese momento (con la libración y el terminador) con los nombres de la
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
- **Relieve fino y sombras proyectadas**: el relieve de toda la Luna a 16 px/grado (unos 2 km; viene con el
  programa) y, al acercarse, zonas de 10°×10° a 64 y 128 px/grado (unos 470 y 240 m por píxel) de **SLDEM2015**
  (LOLA + Kaguya, entre ±60°) y **LOLA** (los polos). Cerca del terminador, desde cada punto se recorre el relieve
  hacia el Sol, con la curvatura de la Luna y el Sol como un disco de medio grado: las sombras largas de los bordes
  y los picos, con su penumbra, y los picos que siguen iluminados del lado de la noche. Las zonas se bajan a
  demanda, solo si se lo permitís, o se instalan de un paquete sin dar red al programa (Preferencias → *Relieve
  fino*); en memoria quedan solo las últimas usadas. Se dibuja con todos los núcleos del procesador.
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
- **Comparar una imagen con la Luna calculada** (X): la Luna a la hora de la imagen, con el mismo campo, el relieve
  y las sombras, **encima** (con un deslizador de opacidad) o **lado a lado**, para reconocer cráteres chicos y
  ver hasta dónde llegó el apilado.
- **Una tecla por control** (F1 las lista), **visión nocturna** (V o F12), **pantalla completa** (P o F11).
- Español, inglés, francés y portugués (Preferencias → Idioma, el mismo para todas las apps de la familia).

## Instalar

| Sistema | Cómo |
|---|---|
| **Windows** 7, 8, 8.1, 10 y 11 | [**Bajar el instalador**](https://github.com/sculptor-astro-soft/selenographia/releases/download/windows/selenographia-win7-setup.exe) y abrirlo ([más abajo](#windows-7-8-81-10-y-11)) |
| **GNU/Linux**: Slackware, Debian, Ubuntu, Fedora… | [con la suite](#con-la-suite) (`./install.sh selenographia`) o [compilando](#gnulinux) |
| **BSD**: FreeBSD (y GhostBSD), NetBSD | [con la suite](#con-la-suite) o [compilando con `gmake`](#bsd) |

### Windows 7, 8, 8.1, 10 y 11

Windows 7 en adelante (7, 8, 8.1, 10 y 11). Es un programa de 32 bits: anda también en los Windows de 64.

- **[Instalador](https://github.com/sculptor-astro-soft/selenographia/releases/download/windows/selenographia-win7-setup.exe)**:
  instala en `Archivos de programa\Sculptor Observatorium\Selenographia`, con el acceso en el menú Inicio (carpeta
  «Sculptor Observatorium») y, si se quiere, en el escritorio. El instalador sale en el idioma de Windows (español,
  inglés, francés o portugués).
- **[Zip portable](https://github.com/sculptor-astro-soft/selenographia/releases/download/windows/selenographia-win7-i686.zip)**:
  sin instalar nada; se descomprime en cualquier lugar (también un pendrive) y se abre `bin\selenographia.exe`.

Los dos salen de la [versión «windows»](https://github.com/sculptor-astro-soft/selenographia/releases/tag/windows),
que se arma sola con cada cambio en `main` (la acción [`windows.yml`](.github/workflows/windows.yml)). Como el
programa no está firmado, Windows puede avisar al abrir el instalador: «Más información» → «Ejecutar de todas formas».

**Desinstalar:** desde «Agregar o quitar programas» (o «Aplicaciones» en Windows 10 y 11). Borra solo Selenographia
y después pregunta si se borran también tus archivos (`%LOCALAPPDATA%\selenographia`); por omisión se conservan.
Nunca toca `%LOCALAPPDATA%\sculptor-astro-soft`, el idioma que comparten las apps de la suite. El zip portable se
borra borrando la carpeta.

**Armarlo desde Linux**, con MinGW-w64 y la pila de GTK2 para Windows 7 de
[observatorium/windows](https://github.com/sculptor-astro-soft/observatorium/tree/main/windows) (`apt install nsis`
para el instalador):

```sh
cd observatorium
sh windows/build-deps.sh                                # la pila, una sola vez
sh windows/make-app.sh selenographia ../selenographia   # el zip: windows/build/i686/selenographia-win7-i686.zip
sh ../selenographia/windows/make-installer.sh windows/build/i686/selenographia-win7-i686
```

Para instalar varias apps de una vez, el instalador de toda la suite (se eligen cuáles):
[**SculptorObservatorium-win7-setup.exe**](https://github.com/sculptor-astro-soft/observatorium/releases/download/windows/SculptorObservatorium-win7-setup.exe).

### Con la suite

Selenographia se puede instalar sola o junto con las demás apps con el instalador de
[Sculptor Observatorium](https://github.com/sculptor-astro-soft/observatorium), en Linux y en los BSD (en los BSD
usa `gmake` solo):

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

Hace falta GTK 2.24 (con Cairo y Pango), zlib, gettext (`msgfmt`) y un compilador de C99. Para bajar las zonas
de relieve fino, si se lo permitís, el programa usa `curl`; compilar y las pruebas no usan la red.

`tests/mkmoon DIR` genera tres imágenes lunares sintéticas (FITS) con la ubicación conocida, para probar el
limbo y la ubicación por formaciones; imprime dónde están algunas formaciones en cada una.

`tools/zones.py` arma el relieve: corta SLDEM2015 y LOLA (128 px/grado) en las zonas de 10°×10° a 64 y 128 px/grado
y en `data/moon/relief16.slz` (16 px/grado), en el formato SLZ1 que describe el mismo script. Lo corre la acción
[`relieve.yml`](.github/workflows/relieve.yml), que publica las zonas en la
[versión «relieve»](https://github.com/sculptor-astro-soft/selenographia/releases/tag/relieve).

`tools/gazetteer.py` regenera `data/moon/features.tsv` desde el archivo oficial
`MOON_nomenclature_center_pts.zip` del Gazetteer (https://planetarynames.wr.usgs.gov/GIS_Downloads).

**Si falta algo**, `make` lo avisa antes de compilar y dice qué paquete instalar. Para comprobarlo a mano:

```sh
pkg-config --modversion gtk+-2.0      # tiene que decir 2.24.x
msgfmt --version                      # viene con gettext
```

Las pruebas (`make test`) no necesitan GTK: alcanza con un compilador de C.

#### GNU/Linux

**Slackware 15.0** (también de 32 bits): en una instalación completa está todo.

**Debian y Ubuntu:** GTK 2 sigue en los repositorios (Debian 12 y 13, Ubuntu 22.04 y 24.04).

```sh
sudo apt install build-essential pkg-config libgtk2.0-dev zlib1g-dev gettext git curl
git clone https://github.com/sculptor-astro-soft/selenographia.git
cd selenographia
make
make test
sudo make install          # o ./selenographia sin instalar
```

**Fedora:** `sudo dnf install gcc make pkgconf-pkg-config gtk2-devel zlib-devel gettext git curl`

#### BSD

**FreeBSD** (y GhostBSD), con GNU make:

```sh
pkg install gtk2 pkgconf gettext-tools gmake git curl
git clone https://github.com/sculptor-astro-soft/selenographia.git
cd selenographia
gmake
gmake test
gmake install              # en /usr/local
```

**NetBSD**, con los paquetes de pkgsrc (`pkgin`) y GNU make. GTK y gettext quedan en `/usr/pkg`, y el
Makefile los busca ahí solo:

```sh
pkgin install gtk2+ pkg-config gettext-tools gmake git curl
git clone https://github.com/sculptor-astro-soft/selenographia.git
cd selenographia
gmake
gmake test
gmake install              # en /usr/local, como root (su, sudo o doas)
```

**OpenBSD y DragonFly:** lo mismo, con GTK 2 de sus paquetes (en OpenBSD, `pkg_add gtk+2 gettext-tools gmake git curl`) y
`gmake`.

### Desinstalar

```sh
./uninstall.sh                                   # desde el código fuente
/usr/local/share/selenographia/uninstall.sh  # sin el código: make install deja una copia
```

Borra **solo Selenographia**: el programa, sus datos, las traducciones, la entrada del menú, el ícono y la documentación.
Después **pregunta si se borran también tus archivos de Selenographia** (`~/.local/share/selenographia`, `~/.config/selenographia`,
`~/.cache/selenographia`); por omisión se conservan. Si hace falta, pide `sudo` (o `doas`) solo; los archivos que borra son los del
usuario que lo llamó.

**Nunca toca lo que comparten todas las apps** (`~/.config/sculptor-astro-soft`: el idioma y el perfil del
observador). Eso se ofrece borrar solo al desinstalar la suite entera, con `observatorium/uninstall.sh`.

Busca solo dónde está instalada (si no, en `/usr/local`); para otro lugar, `--prefix`. Sin preguntas: `--purge` borra
también tus archivos y `--keep-data` los conserva; `--dry-run` muestra lo que borraría. `make uninstall` borra solo
lo instalado.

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
| X | comparar la imagen con la Luna calculada: no, encima, lado a lado |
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
  relieve/             las zonas de relieve fino bajadas o instaladas (z064_*.slz, z128_*.slz) y zonas.txt
```

Las zonas también se buscan en `PREFIX/share/selenographia/moon/relieve/` (para instalarlas para todos) y en la
carpeta de `$SELENOGRAPHIA_RELIEVE`, si está.

**Relieve fino sin dar red al programa:** bajá `relieve-064.zip` (unos 150 MB) o `relieve-128.zip` (unos 600 MB)
de la [versión «relieve»](https://github.com/sculptor-astro-soft/selenographia/releases/tag/relieve) e instalalo
desde Preferencias → *Relieve fino* → *Instalar un paquete*, o descomprimilo a mano:

```sh
unzip relieve-064.zip -d ~/.local/share/selenographia/relieve
```

Sin base de datos: la lista de fichas se arma recorriendo las carpetas. Las imágenes no se copian; la ficha guarda
su ruta.

En Windows, todo eso (preferencias, instrumentos, observaciones y relieve) va a `%LOCALAPPDATA%\selenographia`.

El idioma se elige una vez para todas las apps de la suite y se guarda en `~/.config/sculptor-astro-soft/`
(en Windows, `%LOCALAPPDATA%\sculptor-astro-soft`).

## Créditos

- Efeméride: J. Meeus, *Astronomical Algorithms*, 2.ª ed. (Willmann-Bell, 1998); tablas 47.A y 47.B tomadas de
  [soniakeys/meeus](https://github.com/soniakeys/meeus) (MIT) y verificadas con los ejemplos del libro.
- Nomenclatura: Gazetteer of Planetary Nomenclature, IAU Working Group for Planetary System Nomenclature y
  USGS Astrogeology Science Center (dominio público).
- Núcleo FITS y estirado de imagen de Photometria; ajuste del limbo de Heliographia; lector JSON de Uranographia.
- Mapa de la Luna: mosaico LROC WAC y relieve LOLA del CGI Moon Kit de NASA's Scientific Visualization Studio
  (NASA/GSFC/Arizona State University; dominio público). Origen y sumas de control en `data/moon/CREDITS`.
- Relieve fino: **SLDEM2015** (M. K. Barker et al., *A new lunar digital elevation model from the Lunar Orbiter
  Laser Altimeter and SELENE Terrain Camera*, Icarus 273, 346–355, 2016) y **LOLA GDR** (D. E. Smith et al.,
  Geophys. Res. Lett. 37, L18204, 2010), del PDS Geosciences Node (imbrium.mit.edu). Créditos: NASA LOLA Team y
  JAXA SELENE/Kaguya Team.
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
- Relieve fino (`data/moon/relief16.slz` y las zonas de la versión «relieve»): SLDEM2015 (NASA LOLA Team y JAXA
  SELENE/Kaguya Team) y LOLA GDR (NASA LOLA Team), dominio público.
- Tablas 47.A y 47.B de Meeus (`core/meeus47.h`): tomadas de soniakeys/meeus, licencia MIT.
- Fuentes Marcellus SC y EB Garamond (`data/fonts`): SIL Open Font License 1.1.
