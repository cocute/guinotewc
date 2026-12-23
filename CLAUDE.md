# Guiñote CE — contexto del proyecto

**Responde siempre en español** (explicaciones, resúmenes, todo). El usuario no es programador profesional: explica claro y sin jerga.

## Qué es
Guiñote a 101 contra rivales con voz, nativo Win32 en C (`app/guinote.c`, un solo fichero) para la radio del coche del usuario: **Hyundai Tucson 2015, Windows Embedded Compact 7**, Freescale i.MX (ARM), pantalla de unos 800x480.
- **Sin .NET**: solo C nativo compilado con cegcc (arm-mingw32ce), igual que `cocute/estacion-ce` y `cocute/resultadosCE`.
- Se copia en `\SDMemory\APPS\GUINOTE\` (`Guinote.exe` + `Guinote.ini` + carpeta `voces\`). Escribe `Guinote.dat` (ranking, preferencias, partida a medias).
- No usa Internet.
- Es la adaptación del juego web/Android de `original/` (game.js, parejas.js, rivals.js, audio.js): reglas, los dos modos (1 contra 1 y 2 contra 2), IA (`weighStockCard` Montecarlo con mazo, minimax `chooseDragCard` en el arrastre, `choosePairCard` en parejas), frases, voces y sonidos son los mismos. Si cambias reglas, cámbialas en los dos sitios o avisa.
- Asientos: YO=0, DER=EL=1, PAR=2, IZQ=3 (se juega hacia la derecha). `NS` es 2 o 4; los tantos van por bando (`LADO(w)`, 0 el tuyo). `E.cast[asiento]` es el rival que se sienta ahí.

## Reglas que pidió el usuario (distintas del juego web)
- El cante se hace **después de robar**: si ganas la baza y la carta robada completa Rey+Sota, puedes cantar. Con la baza en contra no se canta. Orden: ganar baza → cambiar el 7 (antes de robar) → robar → cantar → siguiente baza. Una vez por baza ganada.

## Código
- Capa de dibujo GDI (solo primitivas de CE) + cairo (`-DPREVIEW`). El fondo es un DIB de 16 bits (RGB565) y las imágenes se pintan a mano (`d_img`, `d_velo`); clave transparente 0xF81F.
- Textos UTF-8 en el código; se convierten a UTF-16 al dibujar. Nada de `swprintf`/`sprintf` (se usan `cat`/`catInt`).
- Audio: mezclador propio con `waveOut` (22050 Hz mono), se abre solo mientras suena algo. Voces WAV IMA ADPCM decodificadas por la app.
- Canal de audio de la radio (LG LAN5020, Hyundai/Kia): el sonido de los programas solo sale con la fuente multimedia. `apiArranca()` carga `api5020.dll` (JKDAPI5020, sin la clase MFC: LoadLibrary + GetProcAddress, nombres leídos de la tabla de exportaciones). Llama a API_Register, Audio_ChangeSource(ASRC_MEDIA=3), Audio_SetMute(0) y Media_Pause, y lo apunta en Guinote-api5020.txt. `apiCierra()` restaura la fuente al salir. La salida waveOut se puede elegir con audio_salida/audio_prueba. La clave de API_Register es privada: está en los secretos del repositorio API5020_CLAVE y API5020_INDICE. `herramientas/clave.py` la mete camuflada (XOR) en `app/clave.h`, que está en .gitignore. No la escribas nunca en el código, el ini ni los registros. La clave va SIEMPRE solo dentro del exe: el ini no la lee.
- Idiomas: `herramientas/textos.py` genera `app/textos.h` (15 idiomas, `TX(ID)`, plantillas con {1}{2}{3} que rellena `txf`). Ningún texto visible va escrito a pelo en guinote.c: añade el id en textos.py con las 15 traducciones. El idioma automático sale de `detectaIdioma()` (LanguageID.cfg → GetLanguageID de api5020 → LCID de Windows). Las frases y voces de los rivales (frases.h) siguen en español.
- Ajustes (OV_AJUSTES, botón engranaje): idioma, nombre (teclado en pantalla de Podcast CE, 13 distribuciones, en W16/UTF-16 y guardado en UTF-8), pitido al tocar (`Beep` de api5020 en WM_LBUTTONDOWN). Se guardan en Guinote.ini con `iniPon()`.
- `./preview prueba N` simula N partidas de cada modo y comprueba que las cartas cuadran y que cada mano suma 130 + cantes.
- Voces: `voces\<rival>-<evento>-<n>.wav`; las veinte llevan el palo (`julian-twenty-oros-0.wav`) y tu voz es `tu-forty-0.wav`/`tu-twenty-<palo>-0.wav`. Tras el efecto de las cuarenta hay 700 ms sin voces (`g_hushHasta`).

## Compilación (GitHub Actions)
- `compilar.yml`: reutiliza el compilador de la release `compilador` de cocute/resultadosCE, genera gráficos/voces/icono, prueba, compila `Guinote.exe` y `GuinotePC.exe`, capturas, y publica una release `v1.0.N`.
- Desde la sesión de Claude no se pueden crear releases a mano: se publican desde el workflow.
