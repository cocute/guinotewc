#!/bin/sh
# Genera las capturas de pantalla con el programa "preview" (mismo código de dibujo que la radio).
#   pruebas/capturas.sh RUTA_PREVIEW CARPETA_SALIDA
set -e
P="$1"; OUT="${2:-capturas}"
mkdir -p "$OUT"
n=1
for e in inicio juego cante cambio arrastre vueltas victoria derrota reglas ranking abandonar; do
  "$P" 800 480 "$OUT/$n-$e.png" "$e" 7
  echo "captura $n-$e"
  n=$((n + 1))
done
