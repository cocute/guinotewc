"""Genera app/graficos.bin con las imágenes del juego listas para la radio.

Cartas (las mismas del juego original, original/assets/cards), reverso y retratos
de los rivales, reducidos al tamaño de una pantalla de 800x480 y en formato
RGB565 (16 bits, el de la pantalla de la radio). El color 0xF81F (magenta) es
transparente: así las esquinas redondeadas se pintan sobre el tapete.

Formato: "GUI1", u16 número de imágenes y, por cada una: u8 id, u16 ancho,
u16 alto y ancho*alto píxeles u16 (little endian).
  id 0..39 cartas (palo*10 + índice; palos oros, copas, espadas, bastos;
         índices: as, 2, 3, 4, 5, 6, 7, sota, caballo, rey)
  id 40    reverso
  id 41-43 retratos de Julián, Vera y Darío

Uso: python3 herramientas/graficos.py   (necesita Pillow)
"""
import os, struct
from PIL import Image, ImageDraw

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
ORIG = os.path.join(RAIZ, "original", "assets")
CW, CH = 88, 135          # carta a 800x480
RET = 100                 # retrato
PALOS = ["oros", "copas", "espadas", "bastos"]
RANGOS = [1, 2, 3, 4, 5, 6, 7, 10, 11, 12]
CLAVE = 0xF81F


def a565(r, g, b):
    v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    return 0xF81E if v == CLAVE else v


def mascara(w, h, radio, escala=4):
    m = Image.new("L", (w * escala, h * escala), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w * escala - 1, h * escala - 1], radius=radio * escala, fill=255)
    return m.resize((w, h), Image.LANCZOS)


def empaqueta(ident, im, radio):
    """Imagen RGB -> bytes RGB565 con las esquinas transparentes."""
    w, h = im.size
    m = mascara(w, h, radio)
    px, mk = im.load(), m.load()
    datos = bytearray(struct.pack("<BHH", ident, w, h))
    fondo = (18, 40, 31)  # mezcla del borde con el tapete para suavizar la esquina
    for y in range(h):
        for x in range(w):
            a = mk[x, y]
            if a < 70:
                v = CLAVE
            else:
                r, g, b = px[x, y][:3]
                if a < 250:
                    r = (r * a + fondo[0] * (255 - a)) // 255
                    g = (g * a + fondo[1] * (255 - a)) // 255
                    b = (b * a + fondo[2] * (255 - a)) // 255
                v = a565(r, g, b)
            datos += struct.pack("<H", v)
    return bytes(datos)


def carta(palo, rango):
    im = Image.open(os.path.join(ORIG, "cards", f"{palo}-{rango}.webp")).convert("RGB")
    # el original tiene un margen oscuro en las esquinas: se recorta un poco el borde
    im = im.crop((2, 2, im.width - 2, im.height - 2))
    return im.resize((CW, CH), Image.LANCZOS)


def reverso():
    E = 4
    w, h = CW * E, CH * E
    im = Image.new("RGB", (w, h), (138, 51, 56))
    d = ImageDraw.Draw(im)
    for i in range(-h, w + h, 5 * E):   # rombos finos
        d.line([(i, 0), (i + h, h)], fill=(160, 74, 76), width=E)
        d.line([(i, 0), (i - h, h)], fill=(160, 74, 76), width=E)
    d.rounded_rectangle([3 * E, 3 * E, w - 3 * E - 1, h - 3 * E - 1], radius=5 * E, outline=(237, 206, 161), width=2 * E)
    d.rounded_rectangle([8 * E, 8 * E, w - 8 * E - 1, h - 8 * E - 1], radius=4 * E, outline=(214, 172, 110), width=E)
    cx, cy, r = w // 2, h // 2, 22 * E
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(92, 30, 36), outline=(240, 199, 122), width=2 * E)
    r2 = 15 * E
    d.ellipse([cx - r2, cy - r2, cx + r2, cy + r2], outline=(240, 199, 122), width=E)
    d.polygon([(cx, cy - 11 * E), (cx + 8 * E, cy), (cx, cy + 11 * E), (cx - 8 * E, cy)], fill=(240, 199, 122))
    return im.resize((CW, CH), Image.LANCZOS)


def retrato(nombre):
    im = Image.open(os.path.join(ORIG, "rivals", f"{nombre}.webp")).convert("RGB")
    return im.resize((RET, RET), Image.LANCZOS)


def main():
    piezas = []
    for p, palo in enumerate(PALOS):
        for i, rango in enumerate(RANGOS):
            piezas.append(empaqueta(p * 10 + i, carta(palo, rango), 6))
    piezas.append(empaqueta(40, reverso(), 6))
    for i, n in enumerate(["julian", "vera", "dario"]):
        piezas.append(empaqueta(41 + i, retrato(n), 14))
    salida = os.path.join(RAIZ, "app", "graficos.bin")
    with open(salida, "wb") as f:
        f.write(b"GUI1" + struct.pack("<H", len(piezas)) + b"".join(piezas))
    print(salida, os.path.getsize(salida), "bytes")


if __name__ == "__main__":
    main()
