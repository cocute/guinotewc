"""Genera app/guinote.ico: abanico de cartas españolas sobre el tapete verde, con borde dorado.
En tamaños pequeños, la "G" dorada del icono del juego web (se lee mejor).
Iconos en formato BMP de 32 bits (Windows CE no entiende iconos PNG).
Uso: python3 herramientas/icono.py   (necesita Pillow)"""
import os, struct
from PIL import Image, ImageDraw, ImageFont

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
CARTAS = os.path.join(RAIZ, "original", "assets", "cards")
G = 1024
VERDE1, VERDE2, ORO = (40, 72, 58), (16, 34, 28), (232, 190, 110)


def fuente(tam, serif=True):
    for n in (["DejaVuSerif-Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf"] if serif else []) + \
             ["DejaVuSans-Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"]:
        try:
            return ImageFont.truetype(n, tam)
        except OSError:
            pass
    return ImageFont.load_default()


def tapete():
    im = Image.new("RGBA", (G, G), (0, 0, 0, 0))
    fondo = Image.new("RGBA", (G, G))
    d = ImageDraw.Draw(fondo)
    for y in range(G):  # degradado de arriba abajo
        t = y / G
        d.line([(0, y), (G, y)], fill=tuple(int(VERDE1[i] + (VERDE2[i] - VERDE1[i]) * t) for i in range(3)))
    m = Image.new("L", (G, G), 0)
    ImageDraw.Draw(m).rounded_rectangle([24, 24, G - 24, G - 24], radius=190, fill=255)
    im.paste(fondo, (0, 0), m)
    ImageDraw.Draw(im).rounded_rectangle([24, 24, G - 24, G - 24], radius=190, outline=ORO, width=26)
    return im


def carta(nombre, ancho):
    c = Image.open(os.path.join(CARTAS, nombre + ".webp")).convert("RGBA")
    c = c.crop((3, 3, c.width - 3, c.height - 3))
    c = c.resize((ancho, int(ancho * c.height / c.width)), Image.LANCZOS)
    m = Image.new("L", c.size, 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, c.width - 1, c.height - 1], radius=ancho // 11, fill=255)
    c.putalpha(m)
    marco = Image.new("RGBA", (c.width + 16, c.height + 16), (0, 0, 0, 0))
    ImageDraw.Draw(marco).rounded_rectangle([0, 0, marco.width - 1, marco.height - 1], radius=ancho // 9, fill=(250, 240, 215, 255))
    marco.alpha_composite(c, (8, 8))
    return marco


def grande():
    im = tapete()
    sombra = Image.new("RGBA", (G, G), (0, 0, 0, 0))
    for nombre, ang, dx in [("oros-1", 20, -175), ("copas-12", 0, 0), ("bastos-3", -20, 175)]:
        c = carta(nombre, 380).rotate(ang, resample=Image.BICUBIC, expand=True)
        x, y = G // 2 - c.width // 2 + dx, G // 2 - c.height // 2 + 25 + abs(dx) // 5
        s = Image.new("RGBA", c.size, (0, 0, 0, 0))
        s.putalpha(c.getchannel("A").point(lambda a: a * 90 // 255))
        sombra.alpha_composite(s, (x + 14, y + 22))
        im.alpha_composite(sombra)
        sombra = Image.new("RGBA", (G, G), (0, 0, 0, 0))
        im.alpha_composite(c, (x, y))
    return im


def pequeno():
    im = tapete()
    d = ImageDraw.Draw(im)
    d.ellipse([200, 200, G - 200, G - 200], outline=ORO, width=40)
    f = fuente(520)
    bb = d.textbbox((0, 0), "G", font=f)
    d.text(((G - (bb[2] - bb[0])) / 2 - bb[0], (G - (bb[3] - bb[1])) / 2 - bb[1]), "G", font=f, fill=ORO)
    return im


def bmp_entry(im):
    s = im.size[0]
    px = im.load()
    xor = bytearray()
    for y in range(s - 1, -1, -1):
        for x in range(s):
            r, g, b, a = px[x, y]
            xor += bytes((b, g, r, a))
    fila = ((s + 31) // 32) * 4
    andm = bytearray()
    for y in range(s - 1, -1, -1):
        bits = bytearray(fila)
        for x in range(s):
            if px[x, y][3] < 128:
                bits[x // 8] |= 0x80 >> (x % 8)
        andm += bits
    cab = struct.pack("<IiiHHIIiiII", 40, s, s * 2, 1, 32, 0, len(xor) + len(andm), 0, 0, 0, 0)
    return cab + bytes(xor) + bytes(andm)


def main():
    gr, pq = grande(), pequeno()
    tam = [16, 24, 32, 48, 64, 128]
    datos = [bmp_entry((gr if s >= 48 else pq).resize((s, s), Image.LANCZOS)) for s in tam]
    out = struct.pack("<HHH", 0, 1, len(tam))
    off = 6 + 16 * len(tam)
    for s, b in zip(tam, datos):
        out += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(b), off)
        off += len(b)
    out += b"".join(datos)
    open(os.path.join(RAIZ, "app", "guinote.ico"), "wb").write(out)
    os.makedirs(os.path.join(RAIZ, "docs"), exist_ok=True)
    gr.resize((256, 256), Image.LANCZOS).save(os.path.join(RAIZ, "docs", "icono.png"))
    pq.resize((64, 64), Image.LANCZOS).save(os.path.join(RAIZ, "docs", "icono-pequeno.png"))
    print("app/guinote.ico", len(out), "bytes")


if __name__ == "__main__":
    main()
