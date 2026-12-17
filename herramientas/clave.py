#!/usr/bin/env python3
"""Genera app/clave.h con la clave de api5020.dll camuflada (XOR).

La clave e índice salen de los secretos de GitHub API5020_CLAVE y
API5020_INDICE (variables de entorno). No se escriben en el repositorio ni
salen en el registro: app/clave.h está en .gitignore. Sin secretos, el
archivo queda vacío y el juego usa la clave de Guinote.ini.
"""
import os, secrets

def mascara(semilla, i):
    # mismo cálculo que claveMascara() en app/guinote.c
    x = (semilla ^ ((i + 1) * 2654435761)) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 2246822519) & 0xFFFFFFFF
    x ^= x >> 13
    return x & 0xFF

clave = os.environ.get("API5020_CLAVE", "").strip()
indice = os.environ.get("API5020_INDICE", "").strip()
destino = os.path.join(os.path.dirname(__file__), "..", "app", "clave.h")
with open(destino, "w") as f:
    f.write("/* generado por herramientas/clave.py: no subir al repositorio */\n")
    if not clave or not indice.lstrip("-").isdigit():
        f.write("#define CLAVE_N 0\n")
        print("clave.h: sin clave (se usará la de Guinote.ini)")
    else:
        semilla = secrets.randbits(32)
        datos = clave.encode("utf-8")
        x = [b ^ mascara(semilla, i) for i, b in enumerate(datos)]
        mi = (mascara(semilla, 1000) | mascara(semilla, 1001) << 8 | mascara(semilla, 1002) << 16 | mascara(semilla, 1003) << 24)
        f.write("#define CLAVE_N %d\n" % len(x))
        f.write("#define CLAVE_SEMILLA 0x%08Xu\n" % semilla)
        f.write("#define CLAVE_IDX 0x%08Xu\n" % ((int(indice) ^ mi) & 0xFFFFFFFF))
        f.write("static const unsigned char CLAVE_X[] = { %s };\n" % ", ".join(str(b) for b in x))
        print("clave.h: clave camuflada de %d caracteres" % len(x))
