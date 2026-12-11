# Fase 0: guía de pruebas en FL Studio

Estas pruebas dicen qué caminos funcionan de verdad en tu FL antes de construir Rhythm AI 2.0. Duran unos 30-40 minutos y no tocan tu Rhythm AI ni tu bridge de ahora.

> **Usa siempre una COPIA de un proyecto.** Algunas pruebas escriben notas y pasos en el pattern que elijas, aunque todas se deshacen con Ctrl+Z.

## Qué hay en el zip

| Archivo | Para qué |
| --- | --- |
| `RAI Fase 0.vst3` | Plugin de prueba (instrumento, va en el Channel Rack). Tiene un botón por prueba y apunta todo en un registro |
| `RAI Fase 0 Oido.vst3` | Lo mismo como efecto, para un slot del mixer (prueba P-08) |
| `device_ClaudeBridge2.py` | Bridge v2: versión nueva de tu script "Claude Bridge". Entiende lo mismo que el de ahora (flbridge.ps1 y la skill siguen funcionando) y además el protocolo v2 de Rhythm AI |
| `GUIA.md` | Esta guía |

## 1. Antes de empezar (5 min)

1. FL Studio **26.1.7 o más nuevo** (Help > About). Las anteriores se congelan con SysEx.
2. loopMIDI abierto con `FLStudioMCP RX` y `FLStudioMCP TX`, como ahora.
3. Abre la **copia** del proyecto.

## 2. Instalar (5 min)

1. **Bridge v2.** Busca la carpeta donde está tu bridge actual, `...\Image-Line\FL Studio\Settings\Hardware\ClaudeBridge\`. Al lado, crea la carpeta `ClaudeBridge2` y copia dentro `device_ClaudeBridge2.py`. Tu bridge de ahora no se toca.
   - Si tienes las 3 copias de Settings, usa la que lee tu FL: la misma en la que está el `ClaudeBridge` que funciona.
2. **Plugins.** Copia `RAI Fase 0.vst3` y `RAI Fase 0 Oido.vst3` a `C:\Program Files\Common Files\VST3\`. En FL: Options > Manage plugins > Find installed plugins.
3. **Elegir el bridge v2.** Options > MIDI settings > Input. Selecciona `FLStudioMCP RX`, y en "Controller type" elige **Claude Bridge v2**. La salida `FLStudioMCP TX` se queda como está, con el mismo número de puerto.
4. **Salida RX en otro puerto.** En Options > MIDI settings > **Output**, `FLStudioMCP RX` tiene que estar en un número de puerto **distinto** del de la entrada RX y la salida TX (por ejemplo **11** si esas están en 10). Si está en el mismo número, las respuestas del bridge vuelven a entrar en FL y se cuelga.
   - FL guarda esta configuración al cerrarse, así que si la cambias con FL abierto puede volver a ponerla al reiniciar. Lo que funcionó en tu sesión del 9 dic: con **FL cerrado**, en el registro de Windows `HKCU:\Software\Image-Line\FL Studio 26\Devices\MIDI output\FLStudioMCP RX`, poner su puerto en **11**.
   - No hace falta desactivarla. Como FL tiene abierta la salida RX, el plugin (que vive dentro de FL) no puede abrirla: Windows no deja abrir dos veces el mismo puerto desde un mismo programa. Por eso el plugin arranca solo un programa pequeño, `RAIPuenteMidi.exe` (va dentro de cada `.vst3`), que abre los puertos desde fuera de FL, igual que `flbridge.ps1`. El registro dice "Abiertos por el puente MIDI". Se cierra solo al quitar el plugin.
   - Si el antivirus lo bloquea, permítelo. Si falta, el registro dice dónde lo buscó.
5. **El token.** No hay que hacer nada: al pulsar P-01, el plugin manda su token al bridge con la orden `hola` (en FL 26.1.3 los scripts no pueden leer ni escribir archivos, así que no va por archivo). Si FL reinicia el script, el plugin repite `hola` solo.
   - Opcional: **Fijar token en el bridge** lo deja escrito dentro de `device_ClaudeBridge2.py` (hay que reiniciar FL una vez). Si no funciona nada de esto, copia el token de View > Script output al campo Token.
6. Carga **RAI Fase 0** en el Channel Rack (como cualquier instrumento).

**Para volver atrás** en cualquier momento, elige otra vez "Claude Bridge" en el puerto. Todo sigue como antes.

## 3. Las pruebas

Arriba, en el plugin, pones el **canal** (el número del Channel Rack, empezando por 0) y el **pattern**. Cada botón escribe lo que pasa en la parte derecha y en `%APPDATA%\RhythmAI\fase0\registro.txt`.

Rellena la columna "Resultado" con sí, no o lo que veas.

| # | Qué haces | Qué miras | Resultado |
| --- | --- | --- | --- |
| **P-01** | Pulsa **P-01**. | El registro acaba en "P-01: BIEN". Después, con el plugin abierto, ejecuta `.\flbridge.ps1 ping` en PowerShell: ¿responde "pong"? Vuelve a pulsar P-01: ¿sigue bien? | |
| **P-02** | Ya está respondida en FL 26.1.3: **NO** (ni leer ni escribir archivos). El bridge ya no lo intenta, porque tras esos intentos FL se colgaba. El botón solo lo recuerda. | — | NO (10 dic) |
| **P-03** | 1) Pulsa **P-03 1)**. 2) En FL, abre el piano roll de un canal con algunas notas. 3) En el menú del piano roll: Scripts > **RAI P03 archivos**. Si sale una ventana, acepta. 4) Pulsa **P-03 2)**. | Sale un mensaje de FL con líneas "leer relativo: si/NO", "escribir relativo: si/NO"... Haz una foto o copia el mensaje. El registro muestra lo que se escribió. | |
| **P-04** | 1) Pulsa **P-04 1)**. 2) Abre el piano roll de un canal **vacío** y ejecuta una vez Scripts > **RAI P04 notas** (salen 2 notas y el marcador "RAI vuelta 1"). 3) Pulsa **P-04 2)** varias veces. 4) Pulsa **P-04 3)** y, en los 5 segundos de espera, haz clic en otra ventana (el Explorador, por ejemplo). | En cada clic deberían cambiar las notas (una más cada vez) y el marcador ("RAI vuelta 2", "3"...). ¿Cambian con FL delante? ¿Y cuando estabas en otra ventana? | |
| **P-05** | Pon un canal y un pattern que existan. Pulsa **P-05**. | ¿Se abre el piano roll de **ese** canal en **ese** pattern? El registro muestra el título de la ventana. | |
| **P-06** | Pon un canal con sampler (un kick, por ejemplo) y un pattern **distinto** del que tienes abierto. 1) Pulsa **P-06 1)** y ve a ese pattern. 2) Pulsa **P-06 2)**. 3) Pulsa Ctrl+Z en FL. | 1) ¿Aparecen pasos en 1, 5, 9 y 13 sin haber ido antes al pattern? Abre el editor de gráficos del canal: ¿qué velocity y qué pitch tienen? (se escribieron velocity 25, 64, 100, 127 y pitch 48, 60, 72, 84). 2) ¿Aparecen también en 3, 7, 11 y 15? 3) ¿Ctrl+Z los quita? | |
| **P-08** | 1) En el Channel Rack, abre los ajustes del wrapper de **RAI Fase 0** (la rueda dentada) > pestaña de procesado, y busca las entradas de audio. Manda ahí una pista del mixer que esté sonando. 2) Pon **RAI Fase 0 Oido** en un slot de una pista del mixer que suene. Dale al play. | 1) ¿Se mueve el medidor "Sidechain" del instrumento? 2) ¿Se mueve "Entrada principal" del efecto? Si desde otra pista haces "Sidechain to this track" hacia esa pista, ¿se mueve su "Sidechain"? | |
| **P-11** | Pulsa **P-11** y, en los 8 segundos siguientes, abre un diálogo de FL (File > Save as...). No lo cierres hasta que el registro diga "P-11 terminado"; luego Cancelar. | ¿FL se queda colgado? ¿Qué pone el registro (safeToEdit)? | |
| **P-12** | Pulsa **P-12** (desde el kit 0.1.11 las órdenes van de una en una: con el 0.1.10, 20 a la vez colgaron FL 26.1.3). Si quieres, abre FL dos veces el plugin (dos instancias) y pulsa P-12 en las dos a la vez. | El registro da cuántos pings salen bien y el tiempo medio. ¿Alguno mal? | |

## Si FL se queda colgado ("No responde")

- **Versión de FL.** Antes de la 26.1.7, FL tiene cuelgues conocidos con SysEx y con scripts que llaman a funciones de FL (los arreglos están en las notas de 26.1.3, 26.1.4 y 26.1.7). Con la 26.1.3 se han visto cuelgues con un `ping` mientras el proyecto cargaba y, dos veces, unos segundos después de escribir pasos con P-06 (las escrituras dan OK y se ven, y luego FL deja de responder), y con 20 pings mandados a la vez (P-12 del kit 0.1.10). Desde el 0.1.11 el plugin manda una orden y espera su respuesta antes de la siguiente. Lo primero es actualizar FL (Help > Check for updates).
- **Espera a que el proyecto termine de cargar** antes de pulsar cualquier prueba. Si al abrir sale el diálogo de "sample perdido" (pasa con medipronew126), el bridge no responde hasta que lo cierres: no es un cuelgue.
- El bridge 2.0-fase0.5 no toca archivos en ningún momento: hace en `version` exactamente lo mismo que el del kit 0.1.1, que aguantó 30 minutos. Si aun así FL se cuelga en P-01, vuelve al bridge del kit 0.1.1 y dímelo.
- Si un cuelgue pasa justo después de una prueba que respondió "OK", apunta cuál fue: también es un resultado.

## Seguridad: lo que todavía no protege el token

Mientras el bridge v1 siga activo (lo usan `flbridge.ps1` y la skill), su orden `eval` puede ejecutar cualquier cosa en FL, incluido leer el token del v2 o el archivo `token.txt`. El token solo cierra el protocolo v2. En la fase 4, cuando la skill use v2, se pondrá `V1_ACTIVO = False` al principio de `device_ClaudeBridge2.py` y el hueco se cierra. Mientras tanto, el riesgo es el mismo que con tu bridge de ahora.

## 4. Enviarme los resultados

1. Pulsa **Abrir el registro** y guarda el archivo, o cógelo de `%APPDATA%\RhythmAI\fase0\registro.txt`.
2. Súbelo aquí con la tabla rellena (o dime los resultados prueba a prueba) y la foto o el texto del mensaje de P-03.

Con eso actualizo la tabla de capacidades (issue #19) y decido el camino de cada envío para la fase 1.

## 5. Quitarlo todo

1. Options > MIDI settings: vuelve a elegir **Claude Bridge** en `FLStudioMCP RX`.
2. Borra la carpeta `Hardware\ClaudeBridge2`.
3. Borra `RAI Fase 0.vst3` y `RAI Fase 0 Oido.vst3` de `C:\Program Files\Common Files\VST3\`.
4. Borra de la carpeta "Piano roll scripts" los archivos `RAI P03 archivos.pyscript`, `RAI P04 notas.pyscript`, `rai_entrada.json`, `rai_salida.json` y `rai_salida_abs.json`.
5. Si quieres, borra `%APPDATA%\RhythmAI\fase0` y `%APPDATA%\RhythmAI\fl`.

## Qué decide cada prueba

| Prueba | Si sale bien | Si sale mal |
| --- | --- | --- |
| P-01 | Rhythm AI habla con FL directamente, sin programas extra | Hará falta un pequeño programa ayudante |
| P-02 | Las respuestas grandes del bridge van por archivo (más rápido) | Se siguen troceando por MIDI |
| P-03 | Traer melodías desde el piano roll con un clic | Traerlas exportando un .mid (Shift+Ctrl+M) |
| P-04 | Enviar melodías al piano roll sin clics (tras el primero de la sesión) | Un clic en FL por envío |
| P-05 | Rhythm AI elige el canal y el pattern solo | Tendrás que abrir tú el piano roll del canal |
| P-06 | La batería va a cualquier pattern por pasos, sin piano roll | La batería se escribe solo en el pattern activo |
| P-08 | El plugin oye el mixer desde el Channel Rack | Se usa el efecto "Oído" en el mixer |
| P-11 | Los diálogos de FL no cuelgan nada | Rhythm AI esperará a que cierres los diálogos |
| P-12 | Varias instancias y flbridge.ps1 a la vez sin líos | Una sola instancia habla con FL |
