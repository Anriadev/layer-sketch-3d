"""Prueba la API de la comunidad imitando a la 3DS. Borra lo que publica al terminar.
Uso: python tools/test_api.py [--keep]
"""
import json
import math
import secrets
import struct
import sys
import urllib.parse
import urllib.request
import zlib

BASE = "https://dibujo3d.dibujo3d-server.workers.dev"
CW, CH = 400, 240
TOKEN = secrets.token_hex(16)


def req(method, path, body=None, headers=None):
    h = {"X-Token": TOKEN, "User-Agent": "Dibujo3D-test"}
    h.update(headers or {})
    r = urllib.request.Request(BASE + path, data=body, method=method, headers=h)
    try:
        with urllib.request.urlopen(r, timeout=30) as resp:
            return resp.status, resp.read()
    except urllib.error.HTTPError as e:
        return e.code, e.read()


def layer(fn):
    """Capa en el formato del archivo: u32 0xRRGGBBAA en little-endian."""
    out = bytearray(CW * CH * 4)
    for y in range(CH):
        for x in range(CW):
            c = fn(x, y)
            if c:
                r, g, b = c
                out[(y * CW + x) * 4:(y * CW + x) * 4 + 4] = struct.pack("<I", (r << 24) | (g << 16) | (b << 8) | 255)
    return bytes(out)


def make_drawing():
    sky = layer(lambda x, y: (120, 190, 240) if y < 150 else None)
    hills = layer(lambda x, y: (67, 160, 71) if y > 150 + 30 * math.sin(x / 40) else None)
    sun = layer(lambda x, y: (255, 200, 40) if (x - 300) ** 2 + (y - 60) ** 2 < 900 else None)
    layers = [(-4, sky), (0, hills), (4, sun)]
    data = b"D3D1" + bytes([len(layers), 0, 0, 0])
    for d, px in layers:
        data += struct.pack("<bBBB", d, 1, 0, 0) + px
    # miniatura 100x60 RGBA (bytes r,g,b,a)
    thumb = bytearray()
    for ty in range(60):
        for tx in range(100):
            x, y = tx * 4, ty * 4
            col = (255, 255, 255)
            for d, px in layers:
                v = struct.unpack_from("<I", px, (y * CW + x) * 4)[0]
                if v & 0xFF:
                    col = (v >> 24, (v >> 16) & 0xFF, (v >> 8) & 0xFF)
            thumb += bytes(col) + b"\xff"
    return data, bytes(thumb)


def main():
    keep = "--keep" in sys.argv
    data, thumb = make_drawing()
    tz, dz = zlib.compress(thumb, 9), zlib.compress(data, 6)
    body = b"D3DU" + struct.pack("<I", len(tz)) + tz + dz
    print(f"Dibujo: {len(data)} bytes -> {len(dz)} comprimido; miniatura {len(tz)}")

    st, r = req("POST", "/api/upload", body, {
        "X-Name": urllib.parse.quote("Prueba"),
        "X-Title": urllib.parse.quote("Colinas al atardecer ☀"),
        "Content-Type": "application/octet-stream",
    })
    print("upload:", st, r.decode().strip())
    assert st == 200 and r.startswith(b"OK")
    did = int(r.decode().split("\t")[1])

    st, r = req("GET", "/api/list?sort=new&page=0")
    print("list:", st, r.decode().splitlines()[:3])
    assert str(did) in r.decode()

    st, r = req("POST", f"/api/d/{did}/star")
    print("star:", st, r.decode().strip())
    st, r = req("GET", "/api/list?sort=top&page=0")
    line = [l for l in r.decode().splitlines() if l.startswith(f"{did}\t")][0]
    print("top:", line)
    assert line.split("\t")[1] == "1" and line.split("\t")[2] == "1"

    st, r = req("GET", f"/api/d/{did}/thumb")
    assert zlib.decompress(r) == thumb
    st, r = req("GET", f"/api/d/{did}/data")
    assert zlib.decompress(r) == data
    print("thumb y data: idénticos")

    st, r = req("POST", f"/api/d/{did}/report")
    print("report:", st, r.decode().strip())

    st, r = req("POST", "/api/upload", b"basura", {"X-Name": "x"})
    print("upload inválido:", st, r.decode().strip())
    assert st == 400

    st, r = req("GET", "/api/list?sort=new&fmt=json")
    print("web json:", st, json.loads(r)["items"][0]["title"])
    st, r = req("GET", "/")
    print("galería web:", st, len(r), "bytes")
    st, r = req("GET", "/api/admin/list", headers={"X-Admin-Key": "incorrecta-1234567890"})
    print("admin sin clave:", st)
    assert st == 401

    # ---- v2: reto, remix, vista previa PNG y página para compartir
    st, r = req("GET", "/api/challenge?lang=es")
    print("reto:", st, r.decode().strip())
    key = r.decode().split("\t")[1]
    png = minimal_png()
    body2 = b"D3DV" + struct.pack("<I", len(tz)) + tz + struct.pack("<I", len(png)) + png + dz
    st, r = req("POST", "/api/upload", body2, {
        "X-Name": urllib.parse.quote("Prueba 2"), "X-Title": urllib.parse.quote("Remix de prueba"),
        "Content-Type": "application/octet-stream", "X-Challenge": key, "X-Remix": str(did),
    })
    print("upload D3DV:", st, r.decode().strip())
    assert st == 200
    did2 = int(r.decode().split("\t")[1])
    st, r = req("GET", "/api/list?sort=challenge&page=0")
    line = [l for l in r.decode().splitlines() if l.startswith(f"{did2}\t")][0]
    print("lista reto:", line)
    assert line.split("\t")[7] == "Prueba"
    st, r = req("GET", f"/api/d/{did2}/info")
    print("info:", st, r.decode())
    st, r = req("GET", f"/api/d/{did2}/preview.png")
    assert st == 200 and r == png
    st, r = req("GET", f"/api/d/{did}/preview.png")
    assert st == 200 and r[:8] == b"\x89PNG\r\n\x1a\n"
    print("preview.png: propia idéntica; antigua generada", len(r), "bytes")
    st, r = req("GET", f"/d/{did2}")
    assert st == 200 and b'og:image' in r and f"window.OPEN_ID={did2}".encode() in r
    print("página compartir: con og:image y apertura directa")

    if not keep:
        for x in (did2, did):
            st, r = req("POST", f"/api/d/{x}/delete")
            print("delete:", x, st, r.decode().strip())
    print("TODO OK")


def minimal_png():
    """PNG RGB 4x2 válido."""
    raw = b"".join(b"\x00" + bytes([200, 100, 50] * 4) for _ in range(2))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4, 2, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    main()
