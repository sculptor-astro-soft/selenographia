# selenographia
Lunar charts, ephemeris and observation cards for amateurs and students. C + GTK2, GPL v3

## Presentación al iniciar (lista para usar)

Lo común a las apps de escritorio de Sculptor Astro Soft ya está en el repositorio, igual que en
Uranographia, Photometria, Astrographia y Heliographia:

- `art/splash/selenographia.svg` — el medallón (la Luna creciente en el aro de astrolabio de la
  familia), con sus PNG de 168 y 336 px. Se genera con `tools/splash_art.py` de Uranographia.
- `src/splash.c`, `src/splash.h` — la ventana de presentación; `src/splash_img.h` es el medallón
  compilado dentro del programa (`python3 tools/png2c.py art/splash/selenographia-168.png src/splash_img.h`).
- `data/fonts/` — Marcellus SC y EB Garamond itálica (SIL OFL, con sus licencias); `splash.c` las
  registra solo para el programa, así se ven igual aunque no estén instaladas. Se instalan en `DATADIR/fonts`.
- `src/i18n.c`, `src/i18n.h`, `core/gettext.h` — los idiomas: el texto se escribe en español y se marca
  con `_()`; inglés, francés y portugués van en `po/<idioma>.po`. Ver el `po/README` de cualquiera de las otras apps.
- `src/app_icon.c`, `src/app_icon.h` — el ícono de la ventana y de la barra de tareas: la constelación de
  Sculptor, igual en las cinco apps. `src/app_icon_img.h` lo trae compilado en varios tamaños; `art/icon/`
  tiene los PNG (16 a 256 px) y el SVG, que `make install` pone en el tema hicolor como `sculptor-astro-soft`
  (el `.desktop` usa `Icon=sculptor-astro-soft`). Se rehace con `python3 tools/app_icon.py art/icon`.

En `main()`:

```c
#include "i18n.h"
#include "splash.h"
#include "splash_img.h"
#include "app_icon.h"

i18n_init(LOCALEDIR);            /* antes de gtk_init */
gtk_init(&argc, &argv);
app_icon_init();                 /* antes de la primera ventana */
const SplashText st = { "Selenographia", "The Moon, mapped and observed",   /* lema provisorio */
    N_("…una línea sobre la app…"), VERSION };
splash_show(splash_png, sizeof splash_png, &st);
splash_step(0.3, _("Leyendo…"));
/* … armar la ventana … */
splash_close();
```

Compilar con `-DGETTEXT_PACKAGE='"selenographia"' -DDATADIR=… -DLOCALEDIR=…` y GTK 2.
