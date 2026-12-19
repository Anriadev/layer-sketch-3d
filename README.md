<p align="center">
  <img src="docs/img/banner.png" width="384" alt="Layer Sketch 3D">
</p>

<h1 align="center">Layer Sketch 3D</h1>

<p align="center">
  <b>Draw in layers in stereoscopic 3D on your Nintendo 3DS and share it on Sketch Plaza.</b><br>
  Homebrew for New 3DS / 3DS / 2DS with Luma3DS · 12 languages · by <b>/anriadev</b>
</p>

<p align="center">
  <a href="README.es.md">Español</a> ·
  <a href="#install">Install</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="#features">Features</a> ·
  <a href="#sketch-plaza">Sketch Plaza</a> ·
  <a href="#building">Building</a>
</p>

<p align="center">
  <img src="docs/img/principal.png" width="360" alt="Main screen">
</p>

> The screenshots show the Spanish interface; the app switches automatically to your console's language.

## What is it?

Layer Sketch 3D is a drawing app made for the 3DS's 3D screen. You draw with the stylus on
the bottom screen and see the result **in real 3D** on the top screen.

Think of a diorama or old-school animation cels: each **layer** is a transparent sheet you
place closer or farther away. Mountains in the back, a house in the middle, flowers up
front… raise the 3D slider and everything pops out at its own distance.

When you're done you can save it, export it as a **3D photo** for Nintendo's Camera app, or
publish it on **Sketch Plaza**, the community gallery, where others can view it in 3D from
their console or a web browser.

## How it works

Each drawing has up to 6 layers. Each layer has a **depth** from −5 (far back) to +5
(popping out of the screen).

<p align="center"><img src="docs/img/capas.png" width="720" alt="Layers separated by depth"></p>

The console shows a different image to each eye, shifting each layer by its depth. Here it
is in motion (the **wiggle mode** used on a 2DS or with the 3D slider off):

<p align="center"><img src="docs/img/balanceo.gif" width="480" alt="Wiggle 3D"></p>

Got red/cyan glasses? This is the anaglyph view, also available on the website:

<p align="center"><img src="docs/img/anaglifo.png" width="480" alt="Red/cyan anaglyph"></p>

## Features

| | |
|---|---|
| <img src="docs/img/capas_panel.png" width="280"> | **Layers** — up to 6, each with its own depth (− / +), show/hide, add/delete, and clear a layer (eraser button, tap twice). The active layer is shown normally and the others dimmed (toggle with SELECT). |
| <img src="docs/img/pincel.png" width="280"> | **Brush** — 6 sizes; freehand, line, rectangle and oval (previewed in 3D while you drag); 25/50/75/100 % opacity without darker overlaps. Eraser, fill bucket, undo/redo (L/R). The **Clear** button on the toolbar (trash can) wipes every layer after a second tap, and one L brings it all back. |
| <img src="docs/img/colores.png" width="280"> | **Color and paper** — 32-color palette and 6 paper colors (white, cream, sky, gray, night, black). Zoom x1/x2/x4 with ZL/ZR; pan with the Circle Pad, C-stick or B + drag. |
| <img src="docs/img/menu.png" width="280"> | **Menu** — Save, Paper, My drawings, Publish, Sketch Plaza, Export photo, Background photo, Wiggle, My code, Help and Clear all. |
| <img src="docs/img/mis_dibujos.png" width="280"> | **My drawings** — all your drawings with thumbnails and a 3D preview: open, new, duplicate, delete. Stored in `/3ds/Dibujo3D/dibujos/`. |
| <img src="docs/img/camara.png" width="280"> | **Background photo** — frame the shot with the two outer cameras (in 3D on the top screen), take the photo and it becomes the back layer. D-pad up/down adjusts brightness. |

- **Export photo** saves a 400×240 **PNG** to `/3ds/Dibujo3D/fotos/` and a 640×480 **3D photo (.MPO)** to `/DCIM/100LSK3D/`.
- **Wiggle mode**: with the 3D slider down or on a 2DS, the layers sway gently so you can still see the depth.
- **Languages**: Spanish, English, Japanese, French, German, Italian, Dutch, Portuguese, Russian, Korean, Simplified and Traditional Chinese — picked from the console settings.

## Sketch Plaza

<img src="docs/img/sketch_plaza.png" width="280" align="right" alt="Sketch Plaza">

The Layer Sketch 3D community: publish your drawings and view everyone's **in 3D**, on the
console or in a browser at
**[dibujo3d.dibujo3d-server.workers.dev](https://dibujo3d.dibujo3d-server.workers.dev)**.

- **Recent**, **Top**, **Challenge** and **Mine** tabs, and **stars** for the ones you like.
- **Weekly challenge**: a new theme every Monday. Pick "To challenge" when publishing.
- **Remix**: copy someone's drawing to edit it; it's published as "remix of …" crediting the original author.
- **Share link**: every drawing has its own URL (`/d/number`) with a preview image for WhatsApp, Discord, etc.
- **Report**: 3 reports from different consoles hide a drawing until it's reviewed.

There are no accounts. The first time you publish, your console gets a **secret code**
(`/3ds/Dibujo3D/token.txt`). **Menu → My code** shows it; enter it on another SD or console
with **Use another code** to get your drawings back.

<br clear="right">

## Controls

| Button | Action |
|---|---|
| Stylus | Draw |
| ↑ ↓ / Circle Pad | Change layer |
| ← → | Move layer closer / farther |
| L / R | Undo / redo |
| X | Pen / eraser |
| Y | Hide layer |
| SELECT | Dim the other layers |
| ZL / ZR | Zoom |
| B + drag | Pan while zoomed |
| START | Menu |

## Install

You need a console running **Luma3DS**.

<img src="docs/img/qr_fbi.png" width="240" align="right" alt="QR code to install with FBI">

**Easiest: scan the QR code.** Open **FBI** (with internet access), go to
**Remote Install → Scan QR Code** and point the camera at this code. It always points to the
**latest version**, so it works for updates too.

<br clear="right">

Or get the files from **[Releases](../../releases)**:

- **`LayerSketch3D.cia`** — install with **FBI**; it shows up on the HOME Menu with its icon, banner and jingle.
- **`LayerSketch3D.3dsx`** — copy to `/3ds/` on the SD card and open it from the **Homebrew Launcher**.

## Building

Requires [devkitPro](https://devkitpro.org/wiki/Getting_Started) (devkitARM) and:

```sh
dkp-pacman -S 3ds-dev 3ds-curl 3ds-mbedtls 3ds-libpng 3ds-libjpeg-turbo 3ds-zlib
make                 # -> LayerSketch3D.3dsx
./build_cia.sh       # -> dist/LayerSketch3D.cia (needs makerom and bannertool)
```

UI strings for all 12 languages live in `tools/strings.py` (run `python tools/gen_lang.py` after editing).

The server is a **Cloudflare Worker** with a **D1** database (`server/`):

```sh
cd server && npm install
npx wrangler d1 create dibujo3d-db        # put the id in wrangler.toml
npx wrangler d1 execute dibujo3d-db --remote --file=schema.sql
npx wrangler secret put ADMIN_KEY         # key for the /admin moderation page
npx wrangler deploy
```

The console's server address is `SERVER_URL` in `source/net.h`.

## Credits

Made by **/anriadev**. Built with libctru, citro2d/citro3d, libcurl, Mbed TLS, libpng,
libjpeg-turbo and zlib (devkitPro packages). `data/cacert.bin` is Mozilla's root certificate bundle (MPL 2.0).

## License

[MIT](LICENSE) © 2026 anriadev
