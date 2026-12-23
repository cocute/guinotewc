#!/bin/sh
# Genera las capturas de pantalla con el programa "preview" (mismo código de dibujo que la radio).
#   pruebas/capturas.sh RUTA_PREVIEW CARPETA_SALIDA
set -e
P="$1"; OUT="${2:-capturas}"
mkdir -p "$OUT"
n=1
for e in inicio modo juego cante cambio arrastre vueltas victoria derrota parejas parejas-cante parejas-arrastre parejas-victoria reglas ranking ranking-parejas ajustes teclado teclado-idiomas; do
  "$P" 800 480 "$OUT/$n-$e.png" "$e" 7
  echo "captura $n-$e"
  n=$((n + 1))
done
# la misma partida en otros idiomas
for l in en de ru; do
  IDIOMA=$l "$P" 800 480 "$OUT/$n-juego-$l.png" juego 7
  echo "captura $n-juego-$l"
  n=$((n + 1))
  IDIOMA=$l "$P" 800 480 "$OUT/$n-parejas-$l.png" parejas 7
  echo "captura $n-parejas-$l"
  n=$((n + 1))
done
