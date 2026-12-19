"""Imágenes del README.

  python tools/make_readme_media.py demo <carpeta_sd_dibujos> <id>
      Crea un dibujo de ejemplo por capas (NNNN.d3d + NNNN.thm) para hacer capturas.
  python tools/make_readme_media.py gif <archivo.d3d> <salida_dir>
      A partir de un dibujo: GIF con el balanceo 3D, anaglifo y una vista de capas separadas.
"""
import math
import struct
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

W, H = 400, 240
S = 4  # se dibuja a 4x y se reduce, para bordes suaves
PAPERS = [(255, 255, 255), (246, 238, 220), (191, 227, 245), (138, 143, 156), (26, 29, 43), (0, 0, 0)]
INK = (40, 36, 48, 255)


def layer():
    return Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))


def P(pts):
    return [(x * S, y * S) for x, y in pts]


def outline_poly(d, pts, fill, w=2.4):
    d.polygon(P(pts), fill=fill)
    d.line(P(pts + [pts[0]]), fill=INK, width=int(w * S), joint="curve")


def outline_ellipse(d, box, fill, w=2.4):
    x0, y0, x1, y1 = box
    d.ellipse([x0 * S, y0 * S, x1 * S, y1 * S], fill=fill, outline=INK, width=int(w * S))


def demo_layers():
    """(profundidad, imagen) de atrás hacia delante."""
    out = []

    # -5: sol y nubes
    im = layer(); d = ImageDraw.Draw(im)
    for k in range(12):
        a = k * math.pi / 6
        d.line(P([(330 + 36 * math.cos(a), 52 + 36 * math.sin(a)), (330 + 48 * math.cos(a), 52 + 48 * math.sin(a))]),
               fill=(255, 179, 0, 255), width=3 * S)
    outline_ellipse(d, (304, 26, 356, 78), (255, 213, 79, 255))
    for cx, cy, r in [(70, 40, 1.0), (190, 28, 0.8)]:
        for dx, dy, rr in [(-18, 4, 14), (0, -4, 18), (20, 4, 13)]:
            d.ellipse(P([(cx + (dx - rr) * r, cy + (dy - rr) * r), (cx + (dx + rr) * r, cy + (dy + rr) * r)]), fill=(255, 255, 255, 235))
    out.append((-5, im))

    # -3: montañas lejanas
    im = layer(); d = ImageDraw.Draw(im)
    outline_poly(d, [(-10, 170), (70, 80), (150, 170)], (126, 108, 182, 255))
    outline_poly(d, [(90, 170), (200, 60), (310, 170)], (149, 117, 205, 255))
    outline_poly(d, [(250, 170), (330, 95), (420, 170)], (126, 108, 182, 255))
    outline_poly(d, [(176, 84), (200, 60), (224, 84), (212, 92), (200, 82), (188, 92)], (255, 255, 255, 255), 1.6)
    outline_poly(d, [(56, 93), (70, 80), (84, 93), (70, 99)], (255, 255, 255, 255), 1.6)
    out.append((-3, im))

    # 0: colinas, camino y árboles
    im = layer(); d = ImageDraw.Draw(im)
    hill = [(-10, 250)] + [(x, 165 + 14 * math.sin(x / 55.0)) for x in range(-10, 421, 10)] + [(420, 250)]
    outline_poly(d, hill, (102, 187, 106, 255))
    outline_poly(d, [(170, 250), (196, 172), (210, 172), (250, 250)], (215, 180, 120, 255), 2)
    for tx, ty in [(40, 150), (85, 160), (330, 155)]:
        d.rectangle(P([(tx - 3, ty), (tx + 3, ty + 22)]), fill=(121, 85, 72, 255), outline=INK, width=int(1.6 * S))
        outline_ellipse(d, (tx - 16, ty - 30, tx + 16, ty + 6), (46, 125, 50, 255))
    out.append((0, im))

    # 2: casa
    im = layer(); d = ImageDraw.Draw(im)
    outline_poly(d, [(236, 150), (300, 150), (300, 200), (236, 200)], (239, 83, 80, 255))
    outline_poly(d, [(228, 152), (268, 118), (308, 152)], (121, 85, 72, 255))
    outline_poly(d, [(260, 174), (276, 174), (276, 200), (260, 200)], (255, 202, 40, 255), 1.8)
    outline_poly(d, [(242, 160), (256, 160), (256, 174), (242, 174)], (179, 229, 252, 255), 1.8)
    outline_poly(d, [(282, 160), (296, 160), (296, 174), (282, 174)], (179, 229, 252, 255), 1.8)
    out.append((2, im))

    # 5: primer plano, flores y mariposa
    im = layer(); d = ImageDraw.Draw(im)
    for fx, fy, col in [
        (30, 222, (236, 64, 122, 255)), (70, 230, (255, 238, 88, 255)), (120, 218, (171, 71, 188, 255)),
        (345, 224, (255, 112, 67, 255)), (385, 214, (236, 64, 122, 255))]:
        d.line(P([(fx, fy), (fx, 240)]), fill=(56, 142, 60, 255), width=int(2.4 * S))
        for k in range(5):
            a = k * 2 * math.pi / 5
            outline_ellipse(d, (fx + 7 * math.cos(a) - 5, fy + 7 * math.sin(a) - 5, fx + 7 * math.cos(a) + 5, fy + 7 * math.sin(a) + 5), col, 1.4)
        outline_ellipse(d, (fx - 4, fy - 4, fx + 4, fy + 4), (255, 213, 79, 255), 1.4)
    bx, by = 140, 110
    outline_ellipse(d, (bx - 26, by - 20, bx - 2, by + 2), (66, 165, 245, 255), 1.8)
    outline_ellipse(d, (bx + 2, by - 20, bx + 26, by + 2), (66, 165, 245, 255), 1.8)
    outline_ellipse(d, (bx - 20, by, bx - 2, by + 16), (41, 182, 246, 255), 1.8)
    outline_ellipse(d, (bx + 2, by, bx + 20, by + 16), (41, 182, 246, 255), 1.8)
    d.line(P([(bx, by - 14), (bx, by + 16)]), fill=INK, width=int(3 * S))
    d.line(P([(bx, by - 14), (bx - 8, by - 26)]), fill=INK, width=int(1.4 * S))
    d.line(P([(bx, by - 14), (bx + 8, by - 26)]), fill=INK, width=int(1.4 * S))
    out.append((5, im))

    return [(dep, im.resize((W, H), Image.LANCZOS)) for dep, im in out]


def write_d3d(path, layers, paper=2, active=0):
    with open(path, "wb") as f:
        f.write(b"D3D1" + bytes([len(layers), paper, active, 0]))
        for depth, im, vis in layers:
            f.write(struct.pack("bBBB", depth, 1 if vis else 0, 0, 0))
            px = im.tobytes()  # RGBA -> en memoria u32 0xRRGGBBAA little endian = A,B,G,R
            buf = bytearray(len(px))
            buf[0::4], buf[1::4], buf[2::4], buf[3::4] = px[3::4], px[2::4], px[1::4], px[0::4]
            f.write(buf)


def read_d3d(path):
    raw = Path(path).read_bytes()
    n, paper = raw[4], raw[5]
    o, layers = 8, []
    for _ in range(n):
        depth = struct.unpack("b", raw[o:o + 1])[0]; vis = raw[o + 1]; o += 4
        b = raw[o:o + W * H * 4]; o += W * H * 4
        px = bytearray(len(b))
        px[0::4], px[1::4], px[2::4], px[3::4] = b[3::4], b[2::4], b[1::4], b[0::4]
        layers.append((depth, Image.frombytes("RGBA", (W, H), bytes(px)), vis))
    layers.sort(key=lambda l: l[0])
    return PAPERS[paper] if paper < len(PAPERS) else PAPERS[0], layers


def compose(paper, layers, shift):
    out = Image.new("RGBA", (W, H), paper + (255,))
    for depth, im, vis in layers:
        if vis:
            out.alpha_composite(im, (round(depth * shift), 0))
    return out.convert("RGB")


def thumb(paper, layers):
    return compose(paper, layers, 0).resize((100, 60), Image.BOX).convert("RGBA")


def cmd_demo(sd_dir, ident):
    layers = [(d, im, True) for d, im in demo_layers()]
    sd = Path(sd_dir); sd.mkdir(parents=True, exist_ok=True)
    write_d3d(sd / f"{ident:04d}.d3d", layers, paper=2, active=len(layers) - 1)
    (sd / f"{ident:04d}.thm").write_bytes(thumb(PAPERS[2], layers).tobytes())
    print("demo ->", sd / f"{ident:04d}.d3d")


def cmd_gif(d3d, out_dir):
    out = Path(out_dir); out.mkdir(parents=True, exist_ok=True)
    paper, layers = read_d3d(d3d)
    big = (W * 2, H * 2)
    # Balanceo 3D (lo que se ve en una 2DS o con el 3D apagado)
    frames = [compose(paper, layers, 2.0 * math.sin(i * 2 * math.pi / 24)).resize(big, Image.LANCZOS) for i in range(24)]
    frames[0].save(out / "balanceo.gif", save_all=True, append_images=frames[1:], duration=70, loop=0, optimize=True)
    # Anaglifo rojo/cian
    L, R = compose(paper, layers, 2.2), compose(paper, layers, -2.2)
    r, _, _ = L.split(); _, g, b = R.split()
    Image.merge("RGB", (r, g, b)).resize(big, Image.LANCZOS).save(out / "anaglifo.png")
    # Capas separadas en perspectiva: la de atrás con el papel, las demás como acetatos
    cw, ch = 300, 180
    canvas = Image.new("RGBA", (960, 430), (244, 245, 247, 255))
    d = ImageDraw.Draw(canvas)
    try:
        font = ImageFont.truetype("segoeui.ttf", 19)
    except OSError:
        font = ImageFont.load_default()
    for i, (depth, im, vis) in enumerate(layers):
        x, y = 30 + i * 140, 210 - i * 44
        card = Image.new("RGBA", (W, H), paper + (255,) if i == 0 else (255, 255, 255, 70))
        card.alpha_composite(im)
        card = card.resize((cw, ch), Image.LANCZOS)
        canvas.alpha_composite(card, (x, y))
        d.rectangle([x - 1, y - 1, x + cw, y + ch], outline=(120, 124, 136, 255), width=2)
    for i, (depth, im, vis) in enumerate(layers):
        x, y = 30 + i * 140, 210 - i * 44
        label = f"capa {i + 1} · {depth:+d}"
        tw = d.textlength(label, font=font)
        d.rounded_rectangle([x + 4, y + ch + 4, x + 16 + tw, y + ch + 32], 10, fill=(60, 64, 76, 255))
        d.text((x + 10, y + ch + 6), label, fill=(255, 255, 255, 255), font=font)
    canvas.convert("RGB").save(out / "capas.png")
    print("gif/anaglifo/capas ->", out)


if __name__ == "__main__":
    if sys.argv[1] == "demo":
        cmd_demo(sys.argv[2], int(sys.argv[3]))
    else:
        cmd_gif(sys.argv[2], sys.argv[3])
