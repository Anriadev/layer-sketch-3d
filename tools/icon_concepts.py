"""Propuestas de icono (48x48, menú HOME) y banner (256x128, pantalla superior)."""
import math
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT = os.path.join(os.path.dirname(__file__), "concepts")
os.makedirs(OUT, exist_ok=True)
FONT_B = r"C:\Windows\Fonts\segoeuib.ttf"
FONT_R = r"C:\Windows\Fonts\segoeui.ttf"
LINE = (60, 60, 70, 255)


def grad(size, top, bot, r=0):
    w, h = size
    im = Image.new("RGBA", size)
    d = ImageDraw.Draw(im)
    for y in range(h):
        t = y / max(1, h - 1)
        d.line([(0, y), (w, y)], fill=tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3)) + (255,))
    if r:
        m = Image.new("L", size, 0)
        ImageDraw.Draw(m).rounded_rectangle((0, 0, w - 1, h - 1), r, fill=255)
        im.putalpha(m)
    return im


def gloss(im, box, alpha):
    """Brillo de cristal mezclado (no reemplaza los píxeles)."""
    g = Image.new("RGBA", im.size, (0, 0, 0, 0))
    ImageDraw.Draw(g).ellipse(box, fill=(255, 255, 255, alpha))
    from PIL import ImageChops
    g.putalpha(ImageChops.darker(g.getchannel("A"), im.getchannel("A")))
    im.alpha_composite(g)


def shadow(base, box, r, off=(6, 10), blur=10, alpha=90):
    s = Image.new("RGBA", base.size, (0, 0, 0, 0))
    ImageDraw.Draw(s).rounded_rectangle((box[0] + off[0], box[1] + off[1], box[2] + off[0], box[3] + off[1]), r, fill=(0, 0, 0, alpha))
    base.alpha_composite(s.filter(ImageFilter.GaussianBlur(blur)))


def sheet(base, box, angle, doodle=None, r=22):
    """Hoja de papel girada con un garabato encima."""
    x0, y0, x1, y1 = box
    w, h = x1 - x0, y1 - y0
    pad = 40
    layer = Image.new("RGBA", (w + pad * 2, h + pad * 2), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    sh = Image.new("RGBA", layer.size, (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle((pad + 6, pad + 12, pad + w + 6, pad + h + 12), r, fill=(0, 0, 0, 80))
    layer.alpha_composite(sh.filter(ImageFilter.GaussianBlur(10)))
    d.rounded_rectangle((pad, pad, pad + w, pad + h), r, fill=(255, 255, 255, 255), outline=(190, 196, 208, 255), width=4)
    if doodle:
        doodle(d, pad, pad, w, h)
    layer = layer.rotate(angle, resample=Image.BICUBIC, expand=False)
    base.alpha_composite(layer, (x0 - pad, y0 - pad))


def pencil(d, x, y, s=1.0, ang=-45):
    """Lápiz amarillo en diagonal con su punta en (x, y)."""
    a = math.radians(ang)
    ux, uy = math.cos(a), math.sin(a)          # hacia la goma
    px, py = -uy, ux
    L, W = 230 * s, 34 * s

    def P(t, k):
        return (x + ux * t + px * k, y + uy * t + py * k)
    d.polygon([P(0, 0), P(46 * s, -W / 2), P(46 * s, W / 2)], fill=(250, 220, 170, 255), outline=LINE)
    d.polygon([P(0, 0), P(16 * s, -W / 6), P(16 * s, W / 6)], fill=LINE)
    d.polygon([P(46 * s, -W / 2), P(L - 40 * s, -W / 2), P(L - 40 * s, W / 2), P(46 * s, W / 2)], fill=(255, 196, 40, 255), outline=LINE)
    d.line([P(46 * s, 0), P(L - 40 * s, 0)], fill=(230, 160, 20, 255), width=int(4 * s))
    d.polygon([P(L - 40 * s, -W / 2), P(L - 26 * s, -W / 2), P(L - 26 * s, W / 2), P(L - 40 * s, W / 2)], fill=(200, 205, 215, 255), outline=LINE)
    d.rounded_rectangle([min(P(L - 26 * s, -W / 2)[0], P(L, W / 2)[0]), 0, 0, 0], 0) if False else None
    d.polygon([P(L - 26 * s, -W / 2), P(L, -W / 2), P(L, W / 2), P(L - 26 * s, W / 2)], fill=(244, 143, 177, 255), outline=LINE)


def scribble(color, kind):
    def f(d, x, y, w, h):
        lw = max(6, int(w / 22))
        if kind == "mount":
            pts = [(x + w * 0.1, y + h * 0.8), (x + w * 0.35, y + h * 0.35), (x + w * 0.55, y + h * 0.65), (x + w * 0.75, y + h * 0.3), (x + w * 0.92, y + h * 0.8)]
            d.line(pts, fill=color, width=lw, joint="curve")
        elif kind == "sun":
            cx, cy, r = x + w * 0.5, y + h * 0.5, min(w, h) * 0.24
            d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=color)
            for k in range(8):
                a = k * math.pi / 4
                d.line([(cx + math.cos(a) * r * 1.35, cy + math.sin(a) * r * 1.35), (cx + math.cos(a) * r * 1.75, cy + math.sin(a) * r * 1.75)], fill=color, width=lw)
        elif kind == "wave":
            pts = [(x + w * (0.08 + 0.84 * t / 40), y + h * (0.55 + 0.18 * math.sin(t / 40 * 2 * math.pi * 1.5))) for t in range(41)]
            d.line(pts, fill=color, width=lw, joint="curve")
        elif kind == "star":
            cx, cy = x + w * 0.5, y + h * 0.52
            pts = []
            for k in range(10):
                r = min(w, h) * (0.34 if k % 2 == 0 else 0.15)
                a = -math.pi / 2 + k * math.pi / 5
                pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
            d.polygon(pts, fill=color, outline=LINE)
    return f


def finish_icon(big, name):
    big.save(os.path.join(OUT, name + "_384.png"))
    small = big.resize((48, 48), Image.LANCZOS)
    small.save(os.path.join(OUT, name + "_48.png"))
    return big, small


# ---------------------------------------------------------------- iconos
def icon_a():
    """A · Capas en abanico: tres hojas con garabatos de colores separadas en profundidad."""
    im = grad((384, 384), (128, 210, 250), (30, 140, 220), r=70)
    d = ImageDraw.Draw(im)
    gloss(im, (-80, -260, 464, 150), 40)     # brillo de cristal
    sheet(im, (52, 70, 232, 250), 10, scribble((120, 190, 240, 255), "wave"))
    sheet(im, (100, 100, 280, 280), 4, scribble((67, 160, 71, 255), "mount"))
    sheet(im, (150, 132, 330, 312), -3, scribble((255, 183, 0, 255), "sun"))
    pencil(d, 210, 300, 0.9, -50)
    return finish_icon(im, "icono_A_capas")


def icon_b():
    """B · Pop-up: una estrella sale de la hoja hacia ti."""
    im = grad((384, 384), (255, 196, 90), (245, 124, 32), r=70)
    d = ImageDraw.Draw(im)
    gloss(im, (-80, -260, 464, 150), 45)
    # hoja en perspectiva
    paper = [(96, 246), (288, 246), (336, 330), (48, 330)]
    sh = Image.new("RGBA", im.size, (0, 0, 0, 0))
    ImageDraw.Draw(sh).polygon([(p[0] + 4, p[1] + 10) for p in paper], fill=(0, 0, 0, 80))
    im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(8)))
    d.polygon(paper, fill=(255, 255, 255, 255), outline=(190, 196, 208, 255))
    d.line([(120, 275), (260, 275)], fill=(214, 218, 228, 255), width=5)
    d.line([(112, 300), (272, 300)], fill=(214, 218, 228, 255), width=5)
    # sombra de la estrella sobre la hoja y la estrella flotando
    d.ellipse((140, 270, 250, 300), fill=(225, 200, 170, 255))
    for k, (dx, a) in enumerate(((0, 255),)):
        pass
    star = Image.new("RGBA", im.size, (0, 0, 0, 0))
    scribble((255, 214, 64, 255), "star")(ImageDraw.Draw(star), 90, 30, 210, 210)
    im.alpha_composite(star)
    # líneas de "salir de la pantalla"
    for x0, y0, x1, y1 in ((86, 120, 60, 100), (300, 120, 326, 100), (96, 196, 66, 206), (290, 196, 320, 206)):
        d.line([(x0, y0), (x1, y1)], fill=(255, 255, 255, 230), width=10)
    return finish_icon(im, "icono_B_popup")


def icon_c():
    """C · Cuaderno de bocetos con capas y lápiz, estilo app del sistema (fondo claro)."""
    im = grad((384, 384), (250, 250, 252), (220, 224, 232), r=70)
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((3, 3, 380, 380), 68, outline=(160, 166, 178, 255), width=6)
    # capas de colores apiladas en diagonal (como en 3D)
    cols = [(79, 195, 247), (102, 187, 106), (255, 202, 40)]
    for i, c in enumerate(cols):
        ox, oy = 70 + i * 40, 70 + i * 40
        shadow(im, (ox, oy, ox + 190, oy + 190), 26, off=(6, 8), blur=8, alpha=70)
        d.rounded_rectangle((ox, oy, ox + 190, oy + 190), 26, fill=c + (255,), outline=LINE, width=5)
        d.rounded_rectangle((ox + 14, oy + 12, ox + 176, oy + 50), 16, fill=(255, 255, 255, 70))
    d.text((222, 262), "3D", font=ImageFont.truetype(FONT_B, 92), fill=(255, 255, 255, 255), anchor="mm", stroke_width=7, stroke_fill=LINE)
    pencil(d, 56, 330, 0.85, -40)
    return finish_icon(im, "icono_C_cuaderno")


# ---------------------------------------------------------------- banners (pantalla superior del menú HOME)
def banner_title(im, d, x, y, size=34, sub=True, dark=False):
    f = ImageFont.truetype(FONT_B, size)
    col = (60, 60, 70, 255) if not dark else (255, 255, 255, 255)
    d.text((x, y), "Layer Sketch", font=f, fill=col, anchor="ls")
    w = d.textlength("Layer Sketch ", font=f)
    d.rounded_rectangle((x + w - 2, y - size * 0.78, x + w + size * 1.25, y + 4), 8, fill=(43, 158, 224, 255))
    d.text((x + w + size * 0.62, y - size * 0.36), "3D", font=ImageFont.truetype(FONT_B, int(size * 0.7)), fill=(255, 255, 255, 255), anchor="mm")
    if sub:
        d.text((x + 2, y + 18), "con Sketch Plaza", font=ImageFont.truetype(FONT_R, 15), fill=(110, 114, 126, 255) if not dark else (220, 235, 255, 255), anchor="ls")


def signature(im, text):
    """Firma del autor, pequeña y centrada abajo, sobre una píldora translúcida."""
    f = ImageFont.truetype(FONT_B, 17)
    W, H = im.size
    tw = ImageDraw.Draw(im).textlength(text, font=f)
    layer = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.rounded_rectangle((W / 2 - tw / 2 - 10, H - 30, W / 2 + tw / 2 + 10, H - 7), 11, fill=(255, 255, 255, 120))
    d.text((W / 2, H - 18), text, font=f, fill=(40, 96, 140, 255), anchor="mm")
    im.alpha_composite(layer)


def banner_1():
    """1 · Cielo con hojas flotando a distintas profundidades + logo."""
    W, H = 512, 256          # se dibuja al doble y se reduce a 256x128
    im = grad((W, H), (190, 232, 252), (120, 196, 240))
    d = ImageDraw.Draw(im)
    for cx, cy, r in ((70, 40, 46), (140, 30, 34), (250, 50, 30), (470, 30, 30)):
        gloss(im, (cx - r, cy - r * 0.6, cx + r, cy + r * 0.6), 170)
    sheet(im, (352, 52, 452, 152), 12, scribble((120, 190, 240, 255), "wave"), r=14)
    sheet(im, (378, 86, 478, 186), 4, scribble((67, 160, 71, 255), "mount"), r=14)
    sheet(im, (404, 122, 500, 218), -5, scribble((255, 183, 0, 255), "sun"), r=14)
    pencil(d, 386, 238, 0.5, -55)
    banner_title(im, d, 26, 150, size=44)
    signature(im, "/anriadev")
    small = im.resize((256, 128), Image.LANCZOS)
    small.save(os.path.join(OUT, "banner_1_cielo.png"))
    return im


def banner_2():
    """2 · Mesa de dibujo: lienzo grande con montañas y sol en capas, estilo 'pop-up'."""
    W, H = 512, 256
    im = grad((W, H), (250, 244, 230), (232, 220, 196))
    d = ImageDraw.Draw(im)
    for yy in range(0, H, 18):
        d.line([(0, yy), (W, yy)], fill=(240, 230, 210, 255), width=2)
    shadow(im, (24, 40, 262, 222), 16, off=(8, 10), blur=10, alpha=70)
    d.rounded_rectangle((24, 40, 262, 222), 16, fill=(255, 255, 255, 255), outline=(200, 190, 170, 255), width=3)
    # capas: cielo, montañas atrás, montañas delante, sol (cada una algo desplazada = 3D)
    d.rounded_rectangle((32, 48, 254, 214), 12, fill=(190, 230, 250, 255))
    d.polygon([(32, 200), (100, 110), (150, 170), (196, 96), (254, 180), (254, 214), (32, 214)], fill=(129, 199, 132, 255))
    d.polygon([(32, 214), (100, 150), (150, 200), (206, 140), (254, 190), (254, 214)], fill=(56, 142, 60, 255))
    d.ellipse((190, 58, 240, 108), fill=(255, 202, 40, 255), outline=(240, 160, 0, 255), width=3)
    banner_title(im, d, 280, 118, size=30, sub=False)
    d.text((282, 150), "Dibuja por capas", font=ImageFont.truetype(FONT_R, 20), fill=(110, 100, 86, 255), anchor="ls")
    d.text((282, 176), "y míralo en 3D", font=ImageFont.truetype(FONT_R, 20), fill=(110, 100, 86, 255), anchor="ls")
    star = Image.new("RGBA", im.size, (0, 0, 0, 0))
    scribble((255, 214, 64, 255), "star")(ImageDraw.Draw(star), 410, 170, 80, 80)
    im.alpha_composite(star)
    small = im.resize((256, 128), Image.LANCZOS)
    small.save(os.path.join(OUT, "banner_2_lienzo.png"))
    return im


# ---------------------------------------------------------------- lámina de presentación
def board():
    icons = [icon_a(), icon_b(), icon_c()]
    banners = [banner_1(), banner_2()]
    B = Image.new("RGB", (1200, 860), (236, 238, 242))
    d = ImageDraw.Draw(B)
    fb, fr = ImageFont.truetype(FONT_B, 26), ImageFont.truetype(FONT_R, 18)
    d.text((40, 30), "Icono del menú HOME (pantalla inferior, 48×48)", font=fb, fill=(50, 50, 60))
    names = ["A · Capas en abanico", "B · Estrella pop-up", "C · Capas de color + 3D"]
    for i, (big, small) in enumerate(icons):
        x = 40 + i * 390
        B.paste(big.resize((200, 200), Image.LANCZOS), (x, 80), big.resize((200, 200), Image.LANCZOS))
        # tamaño real y al doble (pixelado, como en la consola)
        B.paste(small, (x + 225, 90), small)
        dbl = small.resize((96, 96), Image.NEAREST)
        B.paste(dbl, (x + 225, 160), dbl)
        d.text((x + 225, 262), "real · x2", font=ImageFont.truetype(FONT_R, 14), fill=(120, 120, 130))
        d.text((x, 292), names[i], font=fr, fill=(50, 50, 60))
    d.text((40, 350), "Banner del menú HOME (pantalla superior, 256×128)", font=fb, fill=(50, 50, 60))
    bn = ["1 · Cielo con hojas flotando", "2 · Lienzo con paisaje en capas"]
    for i, im in enumerate(banners):
        x = 40 + i * 580
        B.paste(im.convert("RGB"), (x, 400))
        d.text((x, 672), bn[i], font=fr, fill=(50, 50, 60))
    d.text((40, 730), "El banner solo aparece si la app se instala como .cia (instalada en el menú HOME).", font=fr, fill=(110, 110, 120))
    d.text((40, 758), "Con el .3dsx del Homebrew Launcher solo se ve el icono de 48×48.", font=fr, fill=(110, 110, 120))
    B.save(os.path.join(OUT, "propuestas.png"))


def export_final():
    """Diseño elegido: icono A (icon.png, 48x48) y banner 1 (banner.png, 256x128)."""
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    _, small = icon_a()
    small.save(os.path.join(root, "icon.png"))
    banner_1().resize((256, 128), Image.LANCZOS).convert("RGB").save(os.path.join(root, "banner.png"))


if __name__ == "__main__":
    board()
    export_final()
    print("OK ->", os.path.join(OUT, "propuestas.png"))
