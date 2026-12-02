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

En `main()`:

```c
#include "i18n.h"
#include "splash.h"
#include "splash_img.h"

i18n_init(LOCALEDIR);            /* antes de gtk_init */
gtk_init(&argc, &argv);
const SplashText st = { "Selenographia", "The Moon, mapped and observed",   /* lema provisorio */
    N_("…una línea sobre la app…"), VERSION };
splash_show(splash_png, sizeof splash_png, &st);
splash_step(0.3, _("Leyendo…"));
/* … armar la ventana … */
splash_close();
```

Compilar con `-DGETTEXT_PACKAGE='"selenographia"' -DDATADIR=… -DLOCALEDIR=…` y GTK 2.
