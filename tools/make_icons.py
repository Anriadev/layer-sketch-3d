"""Genera los iconos de Dibujo3D (gfx/*.png + gfx/icons.t3s) y el icono del menú HOME (icon.png).

Estilo: iconos de colores con contorno oscuro suave, como las apps del sistema de la 3DS.
Se dibujan a 4x y se reducen para que queden suavizados.
Uso: python tools/make_icons.py   (desde la carpeta dibujo3d)
"""
import math
import os
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GFX = os.path.join(ROOT, "gfx")
S = 128          # lienzo de trabajo
OUT = 32         # tamaño final
LINE = (58, 58, 64, 255)
W = 7            # grosor del contorno a 4x


def canvas():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def finish(im, name, size=OUT, shadow=True):
    if shadow:
        # sombra suave debajo, como los iconos del sistema
        a = im.split()[3].point(lambda v: v * 0.35)
        sh = Image.new("RGBA", im.size, (0, 0, 0, 0))
        sh.putalpha(a)
        sh = sh.filter(ImageFilter.GaussianBlur(3))
        base = Image.new("RGBA", im.size, (0, 0, 0, 0))
        base.alpha_composite(sh, (0, 5))
        base.alpha_composite(im)
        im = base
    im = im.resize((size, size), Image.LANCZOS)
    im.save(os.path.join(GFX, name + ".png"))
    return name


def rot(points, ang, cx=S / 2, cy=S / 2):
    c, s = math.cos(ang), math.sin(ang)
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in points]


def poly(d, pts, fill, outline=LINE, width=W):
    d.polygon(pts, fill=fill)
    d.line(pts + [pts[0]], fill=outline, width=width, joint="curve")


# ---------------------------------------------------------------- herramientas
def pencil():
    im, d = canvas()
    a = math.radians(-45)
    body = rot([(26, 52), (90, 52), (90, 76), (26, 76)], a)
    band = rot([(90, 52), (100, 52), (100, 76), (90, 76)], a)
    rubber = rot([(100, 52), (112, 52), (112, 76), (100, 76)], a)
    wood = rot([(26, 52), (26, 76), (6, 64)], a)
    lead = rot([(13, 60), (13, 68), (6, 64)], a)
    poly(d, body, (255, 200, 61, 255))
    d.line(rot([(28, 64), (88, 64)], a), fill=(230, 160, 30, 255), width=4)
    poly(d, band, (190, 196, 206, 255))
    poly(d, rubber, (244, 143, 177, 255))
    poly(d, wood, (244, 211, 161, 255))
    d.polygon(lead, fill=LINE)
    return finish(im, "pencil")


def eraser():
    im, d = canvas()
    a = math.radians(-35)
    pink = rot([(22, 42), (62, 42), (62, 86), (22, 86)], a)
    blue = rot([(62, 42), (106, 42), (106, 86), (62, 86)], a)
    poly(d, pink, (248, 160, 186, 255))
    poly(d, blue, (92, 156, 230, 255))
    d.line(rot([(70, 50), (98, 50)], a), fill=(170, 210, 250, 255), width=5)
    return finish(im, "eraser")


def bucket():
    im, d = canvas()
    # cubo inclinado
    a = math.radians(-20)
    pail = rot([(30, 44), (90, 44), (82, 106), (38, 106)], a, 60, 74)
    poly(d, pail, (150, 200, 235, 255))
    d.line(rot([(36, 60), (86, 60)], a, 60, 74), fill=(110, 160, 205, 255), width=5)
    rim = rot([(26, 36), (94, 36), (94, 48), (26, 48)], a, 60, 74)
    poly(d, rim, (200, 230, 250, 255))
    # asa
    d.arc((30, 4, 92, 60), 200, 330, fill=LINE, width=W)
    # pintura cayendo
    d.ellipse((92, 70, 118, 96), fill=(79, 195, 247, 255), outline=LINE, width=W)
    d.polygon([(105, 52), (96, 76), (114, 76)], fill=(79, 195, 247, 255))
    d.line([(105, 52), (96, 76)], fill=LINE, width=W)
    d.line([(105, 52), (114, 76)], fill=LINE, width=W)
    return finish(im, "bucket")


def palette():
    im, d = canvas()
    d.ellipse((10, 18, 118, 112), fill=(244, 222, 186, 255), outline=LINE, width=W)
    d.ellipse((66, 72, 92, 96), fill=(0, 0, 0, 0), outline=LINE, width=W)
    d.ellipse((69, 75, 89, 93), fill=(0, 0, 0, 0))
    for (x, y), c in zip([(34, 42), (60, 32), (88, 42), (30, 70)],
                         [(229, 57, 53), (255, 202, 40), (67, 160, 71), (30, 136, 229)]):
        d.ellipse((x - 10, y - 10, x + 10, y + 10), fill=c + (255,), outline=LINE, width=4)
    # agujero transparente para el pulgar
    hole = Image.new("L", (S, S), 0)
    ImageDraw.Draw(hole).ellipse((70, 76, 88, 92), fill=255)
    im.putalpha(Image.composite(Image.new("L", (S, S), 0), im.split()[3], hole))
    return finish(im, "palette")


def size():
    im, d = canvas()
    for cx, r in [(22, 8), (54, 14), (96, 22)]:
        d.ellipse((cx - r, 64 - r, cx + r, 64 + r), fill=(70, 70, 78, 255))
    return finish(im, "size")


def layers():
    im, d = canvas()
    cols = [(160, 200, 240, 255), (120, 175, 235, 255), (255, 255, 255, 255)]
    for i, c in enumerate(cols):
        y = 78 - i * 22
        pts = [(64, y - 22), (114, y), (64, y + 22), (14, y)]
        poly(d, pts, c)
    return finish(im, "layers")


def arrow(name, mirror):
    im, d = canvas()
    col = (76, 175, 80, 255)
    d.arc((26, 30, 110, 110), 180, 360, fill=LINE, width=30)
    d.arc((26, 30, 110, 110), 180, 360, fill=col, width=18)
    d.line([(103, 70), (103, 96)], fill=LINE, width=30)
    d.line([(103, 70), (103, 94)], fill=col, width=18)
    head = [(4, 70), (52, 70), (28, 104)]
    poly(d, head, col)
    if mirror:
        im = im.transpose(Image.FLIP_LEFT_RIGHT)
    return finish(im, name)


def menu():
    im, d = canvas()
    d.rounded_rectangle((12, 12, 116, 116), 26, fill=(66, 165, 245, 255), outline=LINE, width=W)
    for y in (40, 64, 88):
        d.rounded_rectangle((34, y - 6, 94, y + 6), 6, fill=(255, 255, 255, 255))
    return finish(im, "menu")


# ---------------------------------------------------------------- capas / acciones
def eye(name, open_):
    im, d = canvas()
    if open_:
        d.chord((8, 30, 120, 110), 180, 360, fill=(255, 255, 255, 255))
        d.chord((8, 18, 120, 98), 0, 180, fill=(255, 255, 255, 255))
        d.arc((8, 30, 120, 110), 200, 340, fill=LINE, width=W)
        d.arc((8, 18, 120, 98), 20, 160, fill=LINE, width=W)
        d.ellipse((44, 44, 84, 84), fill=(66, 165, 245, 255), outline=LINE, width=W)
        d.ellipse((58, 56, 70, 68), fill=LINE)
    else:
        d.arc((8, 18, 120, 98), 20, 160, fill=(150, 150, 158, 255), width=W + 2)
        for x in (34, 64, 94):
            d.line([(x, 92), (x - (64 - x) * 0.15, 108)], fill=(150, 150, 158, 255), width=W)
    return finish(im, name)


def circle_icon(name, col, glyph):
    im, d = canvas()
    d.ellipse((10, 10, 118, 118), fill=col, outline=LINE, width=W)
    wh = (255, 255, 255, 255)
    if glyph == "plus":
        d.rounded_rectangle((56, 32, 72, 96), 6, fill=wh)
        d.rounded_rectangle((32, 56, 96, 72), 6, fill=wh)
    elif glyph == "minus":
        d.rounded_rectangle((32, 56, 96, 72), 6, fill=wh)
    elif glyph == "check":
        d.line([(36, 66), (56, 86), (94, 44)], fill=wh, width=16, joint="curve")
    return finish(im, name)


def trash():
    im, d = canvas()
    gray = (236, 107, 102, 255)
    poly(d, [(30, 40), (98, 40), (90, 116), (38, 116)], gray)
    for x in (50, 64, 78):
        d.line([(x, 54), (x, 102)], fill=(190, 70, 66, 255), width=6)
    d.rounded_rectangle((20, 26, 108, 42), 6, fill=(250, 140, 135, 255), outline=LINE, width=W)
    d.rounded_rectangle((50, 12, 78, 28), 6, fill=(250, 140, 135, 255), outline=LINE, width=W)
    return finish(im, "trash")


def sdcard():
    im, d = canvas()
    poly(d, [(30, 10), (86, 10), (104, 28), (104, 118), (30, 118)], (66, 165, 245, 255))
    for x in (44, 58, 72, 86):
        d.rounded_rectangle((x - 4, 18, x + 4, 38), 2, fill=(255, 214, 64, 255))
    d.rounded_rectangle((42, 60, 92, 104), 8, fill=(255, 255, 255, 255))
    d.line([(52, 74), (82, 74)], fill=(66, 165, 245, 255), width=6)
    d.line([(52, 88), (74, 88)], fill=(66, 165, 245, 255), width=6)
    return finish(im, "save")


def paper():
    im, d = canvas()
    poly(d, [(26, 10), (80, 10), (102, 32), (102, 118), (26, 118)], (255, 252, 240, 255))
    poly(d, [(80, 10), (80, 32), (102, 32)], (225, 220, 205, 255))
    for y in (52, 70, 88):
        d.line([(40, y), (88, y)], fill=(190, 210, 235, 255), width=5)
    return finish(im, "paper")


def newdoc():
    im, d = canvas()
    poly(d, [(18, 18), (72, 18), (94, 40), (94, 118), (18, 118)], (255, 255, 255, 255))
    poly(d, [(72, 18), (72, 40), (94, 40)], (225, 225, 230, 255))
    d.ellipse((66, 60, 122, 116), fill=(76, 175, 80, 255), outline=LINE, width=W)
    d.rounded_rectangle((89, 72, 99, 104), 4, fill=(255, 255, 255, 255))
    d.rounded_rectangle((78, 83, 110, 93), 4, fill=(255, 255, 255, 255))
    return finish(im, "newdoc")


def exit_():
    im, d = canvas()
    poly(d, [(18, 12), (74, 12), (74, 116), (18, 116)], (255, 167, 38, 255))
    d.ellipse((58, 60, 68, 70), fill=LINE)
    col = (66, 165, 245, 255)
    d.line([(64, 64), (104, 64)], fill=LINE, width=24)
    d.line([(64, 64), (102, 64)], fill=col, width=12)
    poly(d, [(96, 40), (124, 64), (96, 88)], col)
    return finish(im, "exit")


def depth():
    im, d = canvas()
    # tres láminas en perspectiva (icono de "profundidad")
    for i, c in enumerate([(200, 225, 250, 255), (140, 190, 245, 255), (66, 165, 245, 255)]):
        o = i * 18
        poly(d, [(10 + o, 30 + o), (70 + o, 18 + o), (70 + o, 72 + o), (10 + o, 84 + o)], c)
    return finish(im, "depth")


# ---------------------------------------------------------------- comunidad
def star_icon(name, filled):
    im, d = canvas()
    pts = []
    for k in range(10):
        r = 56 if k % 2 == 0 else 24
        a = -math.pi / 2 + k * math.pi / 5
        pts.append((64 + r * math.cos(a), 68 + r * math.sin(a)))
    poly(d, pts, (255, 196, 30, 255) if filled else (225, 227, 232, 255))
    if filled:
        d.polygon([pts[9], pts[0], pts[1], (64, 52)], fill=(255, 226, 120, 255))
    return finish(im, name)


def flag():
    im, d = canvas()
    d.line([(30, 14), (30, 118)], fill=LINE, width=12)
    poly(d, [(34, 18), (108, 30), (86, 52), (108, 74), (34, 66)], (240, 90, 90, 255))
    return finish(im, "flag")


def arrow_lr(name, left):
    im, d = canvas()
    d.ellipse((10, 10, 118, 118), fill=(255, 255, 255, 255), outline=LINE, width=W)
    pts = [(78, 34), (46, 64), (78, 94)] if left else [(50, 34), (82, 64), (50, 94)]
    d.line(pts, fill=(43, 158, 224, 255), width=16, joint="curve")
    return finish(im, name)


def globe():
    im, d = canvas()
    d.ellipse((10, 10, 118, 118), fill=(79, 195, 247, 255), outline=LINE, width=W)
    green = (102, 187, 106, 255)
    d.polygon([(30, 40), (58, 28), (66, 52), (48, 70), (28, 62)], fill=green)
    d.polygon([(70, 66), (100, 58), (104, 84), (80, 102), (70, 88)], fill=green)
    d.ellipse((10, 10, 118, 118), outline=LINE, width=W)
    d.arc((40, 10, 88, 118), 0, 360, fill=(255, 255, 255, 150), width=3)
    d.line([(14, 64), (114, 64)], fill=(255, 255, 255, 150), width=3)
    return finish(im, "globe")


def camera_icon():
    im, d = canvas()
    d.rounded_rectangle((40, 22, 88, 44), 8, fill=(120, 130, 150, 255), outline=LINE, width=W)
    d.rounded_rectangle((8, 34, 120, 108), 16, fill=(84, 96, 120, 255), outline=LINE, width=W)
    d.ellipse((36, 44, 92, 100), fill=(230, 236, 245, 255), outline=LINE, width=W)
    d.ellipse((48, 56, 80, 88), fill=(66, 165, 245, 255))
    d.ellipse((54, 60, 66, 72), fill=(255, 255, 255, 220))
    d.ellipse((98, 44, 110, 56), fill=(255, 214, 64, 255))
    return finish(im, "camera")


def key_icon():
    im, d = canvas()
    gold = (255, 193, 7, 255)
    poly(d, [(56, 58), (114, 58), (114, 74), (104, 74), (104, 88), (92, 88), (92, 74), (84, 74), (84, 84), (72, 84), (72, 74), (56, 74)], gold)
    d.ellipse((8, 36, 64, 92), fill=gold, outline=LINE, width=W)
    d.ellipse((22, 54, 40, 72), fill=(255, 255, 255, 255), outline=LINE, width=5)
    return finish(im, "key")


def help_icon():
    im, d = canvas()
    d.ellipse((10, 10, 118, 118), fill=(102, 187, 106, 255), outline=LINE, width=W)
    d.arc((40, 28, 88, 72), 180, 40, fill=(255, 255, 255, 255), width=13)
    d.line([(82, 64), (64, 76), (64, 84)], fill=(255, 255, 255, 255), width=13, joint="curve")
    d.ellipse((56, 92, 72, 108), fill=(255, 255, 255, 255))
    return finish(im, "help")


def upload_icon():
    im, d = canvas()
    d.rounded_rectangle((12, 12, 116, 116), 26, fill=(255, 167, 38, 255), outline=LINE, width=W)
    wh = (255, 255, 255, 255)
    d.polygon([(64, 26), (96, 62), (76, 62), (76, 94), (52, 94), (52, 62), (32, 62)], fill=wh)
    return finish(im, "upload")


def heart_users():
    im, d = canvas()
    # dos personitas (autor)
    for cx, col in ((46, (171, 71, 188, 255)), (82, (66, 165, 245, 255))):
        d.ellipse((cx - 16, 22, cx + 16, 54), fill=col, outline=LINE, width=W)
        d.chord((cx - 30, 60, cx + 30, 130), 180, 360, fill=col, outline=LINE, width=W)
    return finish(im, "people")


# ---------------------------------------------------------------- icono del menú HOME
def home_icon():
    """Icono A (capas en abanico) de tools/icon_concepts.py, a 48x48."""
    import icon_concepts
    icon_concepts.export_final()


if __name__ == "__main__":
    os.makedirs(GFX, exist_ok=True)
    names = [
        pencil(), eraser(), bucket(), palette(), size(), layers(),
        arrow("undo", False), arrow("redo", True), menu(),
        eye("eye", True), eye("eyeoff", False),
        circle_icon("plus", (76, 175, 80, 255), "plus"),
        circle_icon("minus", (120, 144, 156, 255), "minus"),
        circle_icon("check", (66, 165, 245, 255), "check"),
        trash(), sdcard(), paper(), newdoc(), exit_(), depth(),
        star_icon("star", True), star_icon("staroff", False), flag(),
        arrow_lr("left", True), arrow_lr("right", False), globe(), upload_icon(), heart_users(),
        camera_icon(), key_icon(), help_icon(),
    ]
    with open(os.path.join(GFX, "icons.t3s"), "w") as f:
        f.write("--atlas -f rgba8888 -z auto\n")
        for n in names:
            f.write(n + ".png\n")
    home_icon()
    # Hoja de muestra para revisar
    sheet = Image.new("RGBA", (len(names) * 40 + 8, 48), (237, 237, 237, 255))
    for i, n in enumerate(names):
        sheet.alpha_composite(Image.open(os.path.join(GFX, n + ".png")), (8 + i * 40, 8))
    sheet = sheet.resize((sheet.width * 2, sheet.height * 2), Image.NEAREST)
    sheet.save(os.path.join(ROOT, "tools", "icons_preview.png"))
    print("OK:", len(names), "iconos")
