# <img src="docs/icono.png" width="48" align="top"> Guiñote de Sobremesa CE

*por Javier Gracia*

**Guiñote a 101** contra rivales con voz (Julián, Vera y Darío) para pantallas de coche con **Windows Embedded Compact 7 (Windows CE)**, en dos modos: **1 contra 1** y **2 contra 2** (tú y tu pareja contra dos rivales). Cantes de 20 y 40, cambio del siete, arrastre, partidas de vueltas, ranking de cada modo y partida guardada. Es la adaptación del juego web/Android *Guiñote de Sobremesa* (en `original/`): mismas reglas, misma inteligencia de los rivales, mismas cartas, frases, voces y sonidos.

**⬇️ [Descargar la última versión](https://github.com/cocute/guinotewc/releases/latest)**
- `Guinote-WinCE.zip`: para la radio. Copiar `Guinote.exe`, `Guinote.ini` y la carpeta `voces` a `\SDMemory\APPS\GUINOTE\` y ejecutar. Es nativa (C/Win32 para ARM): no necesita .NET ni Internet.
- `Guinote-PC.zip`: la misma app para probarla en un PC con Windows (`GuinotePC.exe`).

![Elegir modo](docs/modo.png) ![2 contra 2](docs/parejas.png)
![Partida](docs/juego.png) ![Cantar](docs/cante.png)
![Arrastre](docs/arrastre.png) ![Victoria](docs/victoria.png)
![Reglas](docs/reglas.png) ![Ranking](docs/ranking.png)
![Ajustes](docs/ajustes.png) ![Teclado](docs/teclado.png)

**Idiomas**: español, inglés, francés, alemán, checo, esloveno, danés, turco, italiano, polaco, sueco, griego, ruso, portugués y neerlandés. Sale en el idioma de la radio (`LanguageID.cfg`, `GetLanguageID` de api5020 o el de Windows) o en el que elijas con el engranaje. En Ajustes también se pone tu nombre con un **teclado en pantalla de 13 distribuciones** (el mismo de Podcast CE: globo para cambiar, `#+=` para símbolos, tildes y háček) y el **pitido al tocar** (`Beep` de api5020). Las voces y frases de los rivales son siempre en español.

![Alemán](docs/juego-de.png) ![Ruso](docs/juego-ru.png)

**¿No se oye?** En las radios LG LAN5020 de Hyundai/Kia el sonido de los programas solo sale con la fuente multimedia. Copia `api5020.dll` (librería JKDAPI5020) junto a `Guinote.exe` como `api5020_guinote.dll`. El juego cambia a esa fuente al abrir y vuelve a la anterior al salir (registro en `Guinote-api5020.txt`). Si aun así no suena: La radio tiene varias salidas de sonido. Pon `audio_prueba=1` en `Guinote.ini`: el juego suena por cada salida (la N da N+1 pitidos). Luego pon la que se oyó en `audio_salida=`. Si no se oye ninguna, prueba con la radio en una fuente multimedia (USB/SD/Bluetooth).

## Reglas
- Partida a 101: hasta 50 son malas, desde 51 buenas. Si nadie llega a 101 al acabar la mano, se juega **de vueltas** conservando los tantos y gana el primero que llegue.
- **Cantes**: quien gana una baza puede cantar Rey y Sota del mismo palo (40 en triunfo, 20 en los demás), **también si la pareja se completa con la carta que roba** tras esa baza. Con la baza en contra no se canta.
- **Cambio del siete**: quien gana la baza con mazo y tiene el 7 de triunfo puede cambiarlo por la muestra, antes de robar.
- **Arrastre**: sin mazo hay que asistir y montar; si no se tiene el palo, fallar con triunfo.
- **2 contra 2**: tu pareja se sienta enfrente y sumáis juntos (10 bazas por mano). Si la baza la gana uno de los dos, cualquiera de los dos puede cambiar el siete o cantar (un cante por baza, primero el mayor). En el arrastre, si la baza va para tu pareja basta con asistir.

## Inteligencia de los rivales
- **1 contra 1 con mazo**: imagina 60 repartos de las cartas que no ha visto (nunca mira tu mano), juega el resto de la mano con cada carta y elige la que mejor acaba. Guarda el as y el tres de triunfo salvo que valga la pena.
- **1 contra 1 en el arrastre**: cálculo exacto (minimax con memoria), también la carrera a 101 de vueltas.
- **2 contra 2**: cada uno solo sabe lo que ve (su mano, lo jugado, lo cantado y los palos que se sabe que faltan); imagina 70 repartos y al final (sin mazo y 3 cartas) lo calcula entero.

## Voces y sonidos
Como en la versión Android: cada personaje tiene frases para lo que pasa en la mesa, y en el 2 contra 2 tu pareja tiene las suyas (te saluda, celebra, te riñe si le pisas una baza ganada, canta contigo…). En las veinte se dice el palo («¡Veinte en oros!») y cuando cantas tú se oye tu propia voz. Las cuarenta suenan con un «toc toc» en la mesa y, mientras, nadie habla.

## Cómo está hecho
Todo el juego está en `app/guinote.c` (un solo fichero, mismo sistema que EstacionCE y ResultadosCE): Win32 nativo en C, dibujo con GDI (solo primitivas que existen en CE) sobre un fondo en memoria de 16 bits donde las cartas se pintan a mano, y un mezclador de audio propio con `waveOut` para las voces y los efectos (sintetizados igual que en el juego web).
- `herramientas/graficos.py` → `app/graficos.bin`: cartas, reverso y retratos a tamaño de 800x480 en RGB565. Va dentro del `.exe` como recurso.
- `herramientas/frases.py` → `app/frases.h`: frases de los rivales (y las de pareja) y tu propia voz, sacadas de `original/rivals.js`.
- `herramientas/textos.py` → `app/textos.h`: los textos de la interfaz en 15 idiomas (las traducciones se cambian ahí).
- `herramientas/voces.sh` → carpeta `voces/`: las voces de `original/assets/voices` en WAV IMA ADPCM (la app las decodifica sola).
- `herramientas/icono.py` → `app/guinote.ico` (BMP de 32 bits, Windows CE no lee iconos PNG), enlazado con `app/guinote.rc`.

## Compilar
`.github/workflows/compilar.yml` descarga el compilador **cegcc** (arm-mingw32ce) ya hecho de la release `compilador` de [cocute/resultadosCE](https://github.com/cocute/resultadosCE), compila `Guinote.exe` (radio) y `GuinotePC.exe` (PC), simula 500 partidas para comprobar las reglas, genera capturas con el mismo código de dibujo (cairo, `-DPREVIEW`) y publica una Release.

En local (Linux):
```
python3 herramientas/graficos.py
gcc -DPREVIEW app/guinote.c -o preview $(pkg-config --cflags --libs cairo) -lm
./preview prueba 500                       # simula 500 partidas de cada modo y comprueba las reglas (prueba 500 1: solo 2 contra 2)
./preview 800 480 captura.png cante        # escenas: inicio modo juego cante cambio arrastre vueltas victoria derrota reglas ranking ajustes teclado teclado-idiomas teclado-simbolos
                                           # 2 contra 2: parejas parejas-cante parejas-cambio parejas-arrastre parejas-victoria ranking-parejas
IDIOMA=de ./preview 800 480 de.png juego   # otro idioma (y TECLADO=ru para otro teclado)
```
