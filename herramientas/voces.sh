#!/bin/sh
# Convierte las voces de los rivales (original/assets/voices/*.m4a) a WAV IMA ADPCM
# mono a 22050 Hz, que la app decodifica sola (4 veces más pequeños que un WAV normal).
# Uso: herramientas/voces.sh CARPETA_SALIDA      (necesita ffmpeg)
set -e
SALIDA="${1:-voces}"
mkdir -p "$SALIDA"
for f in original/assets/voices/*.m4a; do
  n=$(basename "$f" .m4a)
  ffmpeg -loglevel error -y -i "$f" -ac 1 -ar 22050 -af "volume=1.4,alimiter=limit=0.95" -c:a adpcm_ima_wav "$SALIDA/$n.wav"
done
echo "$(ls "$SALIDA" | wc -l) voces en $SALIDA ($(du -sh "$SALIDA" | cut -f1))"
