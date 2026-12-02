# Selenographia — diseño (1-dic-2026)

App de escritorio de Sculptor Astro Soft sobre la Luna. Quinta de la familia: Uranographia (mapas y SkyView),
Photometria (procesamiento), Astrographia (astrometría), Heliographia (manchas solares) y Selenographia.

## 1. Decisiones

- **Nombre**: Selenographia. Lema de la presentación: **«The Moon, mapped and observed»**.
- **Foco de la 0.1**: atlas + observaciones. Efeméride local, mapa ortográfico con libración, terminador y nombres
  IAU, y observaciones con imágenes ubicadas sobre la Luna. Las mediciones (sombras) y la planificación quedan
  para versiones siguientes, sobre esta base.
- **Dibujos al ocular**: sí, igual que las imágenes. Un dibujo escaneado o fotografiado entra en la ficha como
  `kind: drawing` y se ubica por formaciones (la escala no se conoce; con tres o más se detecta la paridad).
- **Nomenclatura**: toda la Luna, cara oculta incluida (9087 formaciones del Gazetteer IAU/USGS, 430 KB). La
  libración deja ver una franja de la cara oculta, y los cráteres satélite sirven a gran acercamiento. El mapa
  elige qué mostrar según el tamaño en pantalla.
- **Un instrumento por observación** (como en Heliographia). Al importar, la imagen se compara con el instrumento
  (tamaño del sensor; `FOCALLEN` y `XPIXSZ` en FITS). Los dibujos no se controlan.
- **Sello** al cerrar (como en Bitácora, Wolf Counter y Heliographia): después solo se agregan notas fechadas.

## 2. Números del equipo

Refractor 80 mm f/15 (1200 mm) + SVBony SV205 (píxel 1.45 µm) → **0.249″/px**. La Luna mide 29.4′–33.5′ →
radio de **~3550–4050 px** (diámetro 7100–8100 px): el disco no entra; un cuadro (3264×2448) cubre 13.5′×10′.
Las tomas de disco entero vienen del ETX90, de un reductor o del celular al ocular (afocal, escala desconocida).

## 3. Efeméride (core/moon.c)

- Meeus cap. 47 (ELP-2000/82 truncada, 60+60 términos): ~10″ en longitud, ~4″ en latitud. Sol de baja precisión
  (cap. 25, 0.01°), nutación con los términos principales (cap. 22), ΔT de Espenak y Meeus.
- Cap. 53: libración óptica y física, ángulo del eje P. **Lo topocéntrico se hace con vectores**: con la
  orientación geocéntrica del cap. 53 se arma la matriz globo → ecuatoriales, y desde ahí se mira la Luna desde el
  sitio. Salen la libración, el ángulo del eje y el semidiámetro vistos desde el lugar (hasta ~1° y ~1.8 % de
  diferencia con los geocéntricos) y la matriz `rot` (globo → cielo del observador) que usan el mapa y la
  ubicación de imágenes.
- Punto subsolar desde el vector Luna → Sol; colongitud c₀ = 90° − l₀. Altura del Sol en (λ, β) = producto
  escalar. Fase, fracción iluminada y ángulo del limbo brillante (cap. 48). Luna nueva anterior y próxima
  colongitud dada por iteración. Salida, tránsito y puesta por muestreo cada 10 min y bisección (borde superior
  con refracción estándar).
- Pruebas: ejemplos 47.a, 48.a y 53.a de Meeus; luna nueva del 9-nov-2026 07:02 UT; ida y vuelta de coordenadas.

## 4. Coordenadas

- **Disco** (ξ, η): radios lunares, ξ hacia el Oeste del cielo, η hacia el Norte, ζ hacia el observador.
  Longitud selenográfica positiva hacia el Este lunar (Mare Crisium), que en el cielo es el Oeste (IAU 1961).
- **Mapa**: norte arriba sin espejo = Oeste del cielo a la derecha (como a simple vista). Sur arriba = la vista
  del telescopio en el hemisferio sur. Espejo = diagonal.
- **Imagen** (x, y): píxeles, 0-based, y hacia arriba (FITS). Imagen → disco es una **semejanza** con paridad:
  `ξ = a·x' − b·y + tx`, `η = b·x' + a·y + ty`, `x' = ±x` (core/place.c).

## 5. Ubicación de una imagen

1. **Limbo con radio fijo** (de Heliographia): el radio en píxeles sale del semidiámetro de la efeméride y la
   escala del instrumento; se ajusta solo el centro, con RANSAC. En la Luna solo el limbo iluminado da puntos;
   donde el terminador toca el borde aparecen puntos falsos que RANSAC descarta. Con una formación marcada sale
   el giro (promedio pesado de los ángulos desde el centro).
2. **Formaciones**: dos o más formaciones con nombre (clic en la imagen y elegir el nombre; si ya está ubicada,
   el diálogo sugiere las cercanas). Mínimos cuadrados (Umeyama 2D) con la escala del instrumento fija cuando se
   conoce; con tres o más se prueban las dos paridades y queda la de menor residuo. Se muestra el residuo.
3. **Radio libre**: en afocal, si el limbo se ve en un arco ≥ 120°, se ajusta también el radio.

Probado con `tests/mkmoon`: giro recuperado a 0.1° y centro del limbo a 0.3 px.

## 6. Mapa (src/moonmap.c)

Cairo + Pango, sin GTK (lo usan la ventana y `--map`). Sombreado por píxel:

- **Albedo**: mosaico LROC WAC del CGI Moon Kit (NASA SVS) en gris, 4096×2048 (`data/moon/albedo.jpg`, 1.4 MB;
  ~2.7 km por píxel en el ecuador), con interpolación bilineal.
- **Relieve**: elevación LOLA de 8 bits, 1024×512 (`data/moon/relief.jpg`). Al cargar se calculan las pendientes
  hacia el Este y el Norte; la normal se inclina con ellas (×3, porque a 10 km por píxel el relieve está muy
  suavizado) y el Sol en esa normal da volumen y sombras cerca del terminador (las paredes de los cráteres
  grandes del lado opuesto al Sol, los bordes de los mares). Lo que queda en sombra del lado de día conserva un
  poco de luz rebotada.
- **Iluminación**: Lommel-Seeliger en lineal sobre la textura con gamma (t·√LS), terminador suavizado, luz
  cenicienta del lado nocturno. Sin las texturas (o si no se encuentran) vuelve el sombreado esquemático de mares.
- **Velocidad**: el sombreado se guarda; al **arrastrar** (o mover con las flechas) se corre lo ya calculado y se
  recalcula al soltar; con la **rueda** se dibuja primero una vista previa de 4×4 píxeles y la completa a los
  220 ms de quedarse quieto. Medido en una PC actual: completo ~110 ms (900×820), arrastre ~45 ms.

Encima: contornos de cráteres como círculos menores proyectados (muy tenues sobre la textura real), nombres por
prioridad (mares, cráteres por diámetro, satélites con su letra solo a gran acercamiento) sin superponerse;
dorados cerca del terminador, tenues del lado nocturno. Marcellus SC para los mares, como en los atlas clásicos.

## 7. Ventana

```
+------------------------------------------------------------------------------------+
| Archivo  Observación  Imagen  Mapa  Ver  Preferencias  Ayuda                       |
| Nueva Importar | Mapa Imagen | Ahora | Limbo Marcar | Sur arriba Espejo Grilla Noche |
+-----------------+-----------------------------------------+------------------------+
| [Fichas][Imág.] |                                         | Fecha y hora (UT)      |
| ▾ diciembre 2026|         Mapa (1) o Imagen (2)           | Efeméride              |
|  ◐ 20 dic 23:30 |                                         | Buscar formación (/)   |
|    Copernicus   |                                         | Para mirar ahora       |
|    col. 53.1°   |                                         |  (o, en la vista Imagen:|
|                 |                                         |  ubicación, marcas,     |
|                 |                                         |  brillo)               |
+-----------------+-----------------------------------------+------------------------+
| lat +9.62° lon −20.08° · Sol a 17.7° · Copernicus (96 km)                          |
+------------------------------------------------------------------------------------+
```

Teclas (F1): 1/2 vistas · H ahora · [ ] ±1 h · { } ±1 día · S sur arriba · E espejo · G grilla · T terminador ·
K cráteres · B nombres · / buscar · + − 0 zoom · N nueva · I imágenes · D dibujos · Tab imagen siguiente ·
L limbo · M marcar · clic derecho quita una marca · C sellar · A nota · V/F12 noche · P/F11 pantalla completa.

## 8. Hoja de ruta

- **0.1** — efeméride; mapa con libración, terminador y nombres; observaciones con imágenes y dibujos ubicados
  por limbo o formaciones; coordenadas bajo el puntero; fichas; línea de comandos; presentación, i18n y fuentes.
- **0.2** — mosaico de cuadros sobre el disco (reusar Heliographia), lámina PDF de la observación, PNG anotado.
- **0.3** — mediciones: alturas y profundidades por sombras (con incertidumbre), diámetros corregidos por
  escorzo, distancias sobre la superficie.
- **0.4** — planificación: misma colongitud y libración parecida, libraciones favorables para el limbo
  (Orientale, Australe, Humboldtianum…), plantillas de dibujo al ocular (estilo ALPO/BAA).
- **0.5** — imágenes LRO de más resolución bajadas a demanda por zona (el mapa ya usa el mosaico LROC de 4k).
- **0.6** — videos: apilado por zona, destellos de impacto.

## 9. Pendientes

- ¿Hermana Android? (como Wolf Counter lo es de Heliographia).
- Contornos de los mares (LROC Global Mare Boundaries u otra fuente de dominio público).
- Lámina PDF y plantillas de dibujo (0.2 y 0.4).
