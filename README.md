<p align="center">
  <img src="docs/img/banner.png" width="384" alt="Layer Sketch 3D">
</p>

<h1 align="center">Layer Sketch 3D</h1>

<p align="center">
  <b>Dibuja por capas en 3D estereoscópico en tu Nintendo 3DS y compártelo en Sketch Plaza.</b><br>
  Homebrew para New 3DS / 3DS / 2DS con Luma3DS · 12 idiomas · por <b>/anriadev</b>
</p>

<p align="center">
  <a href="README.en.md">English</a> ·
  <a href="#instalar">Instalar</a> ·
  <a href="#cómo-funciona">Cómo funciona</a> ·
  <a href="#funciones">Funciones</a> ·
  <a href="#sketch-plaza">Sketch Plaza</a> ·
  <a href="#compilar">Compilar</a>
</p>

<p align="center">
  <img src="docs/img/principal.png" width="360" alt="Pantalla principal">
</p>

---

## ¿Qué es?

Layer Sketch 3D es una app de dibujo pensada para la pantalla 3D de la 3DS. Dibujas con el
lápiz táctil en la pantalla de abajo y ves el resultado **en 3D de verdad** en la de arriba.

La idea es la de los dioramas o los dibujos animados antiguos: cada **capa** es una hoja
transparente que colocas más cerca o más lejos de ti. Las montañas al fondo, la casa en
medio, las flores delante… y al subir el regulador 3D cada cosa aparece a su distancia.

Cuando terminas puedes guardarlo, exportarlo como **foto 3D** para la app Cámara de Nintendo
o publicarlo en **Sketch Plaza**, la galería de la comunidad, donde otros lo ven en 3D desde
su consola o desde el navegador.

## Cómo funciona

Cada dibujo tiene hasta 6 capas. Cada capa tiene una **profundidad** de −5 (muy al fondo)
a +5 (saliendo de la pantalla).

<p align="center">
  <img src="docs/img/capas.png" width="720" alt="Las capas del dibujo separadas por profundidad">
</p>

La consola muestra una imagen distinta a cada ojo, desplazando cada capa según su
profundidad. Así se ve en movimiento (el **modo balanceo**, el que usan la 2DS o la 3DS con
el 3D apagado):

<p align="center">
  <img src="docs/img/balanceo.gif" width="480" alt="El dibujo con el balanceo 3D">
</p>

¿Tienes gafas rojo/cian? Así se ve en anaglifo, el mismo modo que tiene la web:

<p align="center">
  <img src="docs/img/anaglifo.png" width="480" alt="El dibujo en anaglifo rojo/cian">
</p>

## Funciones

### Capas

<img src="docs/img/capas_panel.png" width="300" align="right" alt="Panel de capas">

- Hasta **6 capas**, cada una con su profundidad (− / +).
- Mostrar u ocultar una capa con el ojo.
- Añadir y borrar capas.
- Mientras dibujas, la capa activa se ve normal y las demás atenuadas (SELECT cambia esto).
- Con el Circle Pad o la cruceta arriba/abajo cambias de capa sin abrir el panel.

<br clear="right">

### Pincel, formas y opacidad

<img src="docs/img/pincel.png" width="300" align="right" alt="Panel del pincel">

- **6 grosores**, del trazo fino al rotulador gordo.
- **Formas**: trazo libre, línea, rectángulo y óvalo. Mientras arrastras ves la forma en 3D
  arriba, y al soltar se dibuja.
- **Opacidad** 25 / 50 / 75 / 100 %. Los trazos semitransparentes no se oscurecen donde
  se cruzan consigo mismos.
- Goma, cubo de relleno, deshacer y rehacer (L / R).

<br clear="right">

### Color y papel

<img src="docs/img/colores.png" width="300" align="right" alt="Paleta de colores">

- Paleta de **32 colores**.
- 6 tipos de **papel** de fondo: blanco, crema, cielo, gris, noche y negro (Menú → Papel).

<br clear="right">

### Zoom

- **x1 / x2 / x4** con el botón del lienzo o con ZL / ZR.
- Con zoom te mueves con el Circle Pad, el C-stick o **B + arrastrar** con el lápiz.

### Menú

<img src="docs/img/menu.png" width="300" align="right" alt="Menú">

| | |
|---|---|
| **Guardar** | Guarda el dibujo (también se guarda solo al salir) |
| **Papel** | Cambia el color de fondo |
| **Mis dibujos** | Todos tus dibujos |
| **Publicar** | Sube el dibujo a Sketch Plaza |
| **Sketch Plaza** | La galería de la comunidad |
| **Exportar foto** | PNG + foto 3D (.MPO) |
| **Foto de fondo** | Usa las cámaras de la consola |
| **Balanceo** | 3D en movimiento sin regulador 3D |
| **Mi código** | Copia de seguridad de tu identidad |
| **Ayuda** | Controles |

<br clear="right">

### Mis dibujos

<img src="docs/img/mis_dibujos.png" width="300" align="right" alt="Mis dibujos">

Todos tus dibujos con miniatura. Arriba ves en 3D el que tienes seleccionado.
Puedes **abrir**, crear uno **nuevo**, **duplicar** y **borrar** (pide confirmación).

Se guardan en la SD, en `/3ds/Dibujo3D/dibujos/`.

<br clear="right">

### Foto de fondo con la cámara 3D

<img src="docs/img/camara.png" width="300" align="right" alt="Cámara">

Encuadra con las dos cámaras de fuera (lo ves en 3D en la pantalla de arriba) y pulsa
**Hacer foto** o A: la foto pasa a ser la capa del fondo (profundidad −5) para dibujar
encima. Con la cruceta arriba/abajo subes o bajas el brillo.

> La foto entra como una imagen plana (de la cámara izquierda). El 3D lo ponen tus capas
> delante de ella.

<br clear="right">

### Exportar foto

**Menú → Exportar foto** guarda dos archivos en la SD:

- un **PNG** de 400×240 en `/3ds/Dibujo3D/fotos/`;
- una **foto 3D (.MPO)** de 640×480 en `/DCIM/100LSK3D/`, el formato de las fotos 3D de la
  consola. También se abre en visores 3D del PC o del móvil.

### Modo balanceo (2DS y 3D apagado)

Si el regulador 3D está abajo o tu consola es una 2DS, las capas se mecen suavemente de
lado a lado para que se note la profundidad (como el GIF de arriba). Se activa y desactiva
en el menú.

### Idiomas

La app usa automáticamente el idioma de tu consola: español, inglés, japonés, francés,
alemán, italiano, neerlandés, portugués, ruso, coreano, chino simplificado y chino
tradicional.

## Sketch Plaza

<img src="docs/img/sketch_plaza.png" width="300" align="right" alt="Sketch Plaza">

La comunidad de Layer Sketch 3D: publica tus dibujos y mira los de los demás **en 3D**,
desde la consola o desde el navegador en
**[dibujo3d.dibujo3d-server.workers.dev](https://dibujo3d.dibujo3d-server.workers.dev)**.

- Pestañas **Recientes**, **Más votados**, **Reto** y **Míos**.
- Da **estrellas** a los dibujos que te gusten.
- **Reto semanal**: cada lunes hay un tema nuevo (en los 12 idiomas). Al publicar, elige
  «Al reto» para que aparezca en su pestaña.
- **Remix**: copia el dibujo de otra persona a Mis dibujos para editarlo. Al publicarlo sale
  «remix de …» con el nombre del autor original.
- **Enlace para compartir**: cada dibujo tiene su dirección (`/d/número`). Al pegarla en
  WhatsApp, Discord, etc. se ve la imagen.
- **Reportar**: si algo no es apropiado. Con 3 reportes de consolas distintas se oculta solo
  hasta que se revise.

<br clear="right">

### Tu identidad

No hay cuentas ni contraseñas. La primera vez que publicas, la consola recibe un **código
secreto** (se guarda en `/3ds/Dibujo3D/token.txt`) que dice qué dibujos son tuyos.

En **Menú → Mi código** puedes verlo y apuntarlo. Si cambias de SD o de consola, escríbelo
con **Usar otro código** y recuperas tus publicaciones. No lo compartas.

## Controles

<img src="docs/img/ayuda.png" width="300" align="right" alt="Ayuda">

| Botón | Acción |
|---|---|
| Lápiz táctil | Dibujar |
| ↑ ↓ / Circle Pad | Cambiar de capa |
| ← → | Acercar / alejar la capa |
| L / R | Deshacer / rehacer |
| X | Lápiz / goma |
| Y | Ocultar la capa |
| SELECT | Atenuar las demás capas |
| ZL / ZR | Zoom |
| B + arrastrar | Moverse con zoom |
| START | Menú |
| Regulador 3D | Ver en 3D |

<br clear="right">

## Instalar

Necesitas una consola con **Luma3DS** (cualquier New 3DS, 3DS, 2DS o New 2DS).

### Con un código QR (lo más fácil)

<img src="docs/img/qr_fbi.png" width="260" align="right" alt="QR para instalar con FBI">

1. Abre **FBI** en la consola (necesita conexión a internet).
2. Entra en **Remote Install → Scan QR Code**.
3. Apunta la cámara al código y acepta la instalación.

El código lleva siempre a la **última versión**, así que también sirve para actualizar.

<br clear="right">

### Descargando los archivos

Descarga la última versión desde **[Releases](../../releases)**:

- **`LayerSketch3D.cia`**: instálalo con **FBI**. Aparece en el menú HOME con su icono,
  su banner y su música.
- **`LayerSketch3D.3dsx`**: cópialo a `/3ds/` en la SD y ábrelo desde el **Homebrew Launcher**.

Para actualizar, instala el `.cia` nuevo encima. Tus dibujos se conservan.

## Compilar

Necesitas [devkitPro](https://devkitpro.org/wiki/Getting_Started) con devkitARM y estos paquetes:

```sh
dkp-pacman -S 3ds-dev 3ds-curl 3ds-mbedtls 3ds-libpng 3ds-libjpeg-turbo 3ds-zlib
```

Luego:

```sh
make                 # -> LayerSketch3D.3dsx
./build_cia.sh       # -> dist/LayerSketch3D.cia (necesita makerom y bannertool)
```

Los textos de los 12 idiomas están en `tools/strings.py`; tras cambiarlos ejecuta
`python tools/gen_lang.py`. Los iconos se generan con `python tools/make_icons.py`.

### Servidor (Sketch Plaza)

El servidor es un **Cloudflare Worker** con una base de datos **D1** (`server/`).

```sh
cd server
npm install
npx wrangler d1 create dibujo3d-db        # pon el id en wrangler.toml
npx wrangler d1 execute dibujo3d-db --remote --file=schema.sql
npx wrangler secret put ADMIN_KEY         # clave del panel /admin
npx wrangler deploy
```

La dirección del servidor que usa la consola está en `source/net.h` (`SERVER_URL`).

## Estructura

```
source/      código de la app (C, citro2d)
  main.c       dibujo, capas, interfaz
  gallery.inc  Sketch Plaza en la consola
  mine.inc     Mis dibujos
  camera.inc   foto de fondo
  export.inc   PNG y foto 3D (.MPO)
  net.c        conexión con el servidor
gfx/         iconos de la interfaz
cia/         icono, banner y música del menú HOME
server/      Cloudflare Worker + D1 (API, web y panel de moderación)
tools/       textos, iconos e imágenes del README
```

## Créditos

Hecho por **/anriadev**.

Usa [libctru](https://github.com/devkitPro/libctru), [citro2d](https://github.com/devkitPro/citro2d) /
[citro3d](https://github.com/devkitPro/citro3d), libcurl, Mbed TLS, libpng, libjpeg-turbo y zlib
(paquetes de devkitPro). `data/cacert.bin` son los certificados raíz de Mozilla (MPL 2.0).

## Licencia

[MIT](LICENSE) © 2026 anriadev
