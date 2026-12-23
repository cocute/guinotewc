"""Genera app/frases.h con las frases de los rivales sacadas de original/rivals.js.

Las frases quedan como cadenas UTF-8 normales (la app las convierte al dibujar).
Las veinte llevan {palo}, que la app cambia por el palo cantado (y hay una voz por palo).
Uso: python3 herramientas/frases.py
"""
import json, os, re

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
EVENTOS = ["hello", "think", "win", "bigWin", "cut", "lose", "bigLose", "trumped", "zero", "twenty",
           "forty", "youSing", "swap", "arrastre", "last", "lastLost", "vueltas", "endWin", "endLose",
           "hurry", "buenas", "playerBuenas", "streak",
           # 2 contra 2: lo que dice quien va de pareja contigo
           "mateHello", "mateWin", "mateLoad", "mateOops", "mateLose", "mateSing", "mateVictory", "mateDefeat"]


def cadena(s):
    return '"%s"' % s.replace("\\", "\\\\").replace('"', '\\"')


def main():
    js = open(os.path.join(RAIZ, "original", "rivals.js"), encoding="utf-8").read()
    rivales = js[:js.index("const SELF")]
    datos = json.loads(rivales[rivales.index("["): rivales.rindex("]") + 1])
    yo = js[js.index("const SELF"):]
    yo = json.loads(yo[yo.index("{"): yo.rindex("}") + 1])
    h = ["/* Generado por herramientas/frases.py a partir de original/rivals.js. No editar a mano. */", ""]
    h.append("#define NRIVALES %d" % len(datos))
    h.append("#define NEVENTOS %d" % len(EVENTOS))
    h.append("#define MAXFRASES 4")
    h.append("enum { " + ", ".join("EV_%s" % e.upper() for e in EVENTOS) + " };")
    h.append("static const char *EV_NOMBRE[NEVENTOS] = { " + ", ".join('"%s"' % e for e in EVENTOS) + " };")
    h.append("static const char *RIVAL_ID[NRIVALES] = { " + ", ".join('"%s"' % r["id"] for r in datos) + " };")
    h.append("static const char *RIVAL_NOMBRE[NRIVALES] = { " + ", ".join(cadena(r["name"]) for r in datos) + " };")
    h.append("static const char *RIVAL_INICIAL[NRIVALES] = { " + ", ".join(cadena(r["initial"]) for r in datos) + " };")
    h.append("static const char *FRASES[NRIVALES][NEVENTOS][MAXFRASES] = {")
    for r in datos:
        h.append("  { /* %s */" % r["id"])
        for e in EVENTOS:
            l = r["lines"][e]
            assert 1 <= len(l) <= 4, (r["id"], e)
            h.append("    { " + ", ".join(cadena(x) for x in l) + (", NULL" * (4 - len(l))) + " }, /* %s */" % e)
        h.append("  },")
    h.append("};")
    # tu propia voz: solo cuando cantas (las frases llevan {palo} en las veinte)
    h.append("static const char *TU_FRASES[2][2] = {")
    for e in ["twenty", "forty"]:
        l = yo["lines"][e]
        assert len(l) == 2
        h.append("    { " + ", ".join(cadena(x) for x in l) + " }, /* %s */" % e)
    h.append("};")
    open(os.path.join(RAIZ, "app", "frases.h"), "w", encoding="utf-8").write("\n".join(h) + "\n")
    print("app/frases.h")


if __name__ == "__main__":
    main()
