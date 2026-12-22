# Soporte Vulkan / SwiftShader para LAC en Windows

> **Regla de entorno:** **para TODOS los comandos usar WSL** (Ubuntu 24.04,
> bash), no PowerShell/CMD de Windows. Las rutas de Windows se acceden como
> `/mnt/c/...`; los `.cmd`/`.exe` (p. ej. `build_launcher.cmd`, `LAC.exe`) se
> invocan desde WSL con `cmd.exe /c ...` o su ruta `/mnt/c/...`. Ver
> `docs/AGENT_HANDOFF.md` §3 y `docs/PATCHES.md` §38.

Objetivo: que `LAC.exe` arranque también en equipos sin GPU con Vulkan
hardware utilizable, sin cambiar el backend en equipos que sí la tienen.

## Piezas

- `launcher.c`, `launcher_ui.c` y `launcher_config.c`: lanzador Win32 que
  arranca con un menú gráfico sencillo (T23: API gráfica, modo Vulkan,
  resolución/pantalla completa, FPS, volumen, sensibilidad y controles de
  teclado/ratón, guardando `PCSettings.json` al pulsar «Jugar»). También exporta
  `VK_ADD_DRIVER_FILES` hacia `vk_swiftshader_icd.json` junto al ejecutable (si
  el usuario no define ya la variable) y arranca `LACGame.exe` con el mismo
  directorio de trabajo y argumentos. Compilar con `build_launcher.cmd` (MSYS2
  UCRT64, icono `LAC.ico`); ver «Menú gráfico» más abajo.
  Con `-console` muestra los logs del juego y del port en tiempo real (ver más abajo).
  Desde T21 añade a la línea de comandos del hijo los flags Vulkan
  `-vulkan-disable-secondary-commandbuffers` y
  `-disable-vulkan-command-buffer-recycling` cuando la API elegida es `vulkan`/`auto`
  (ver más abajo); se pueden ampliar con `"gameArgs"` en `PCSettings.json` o la
  variable `LAC_GAME_ARGS`. Desde T22 el lanzador elige el renderizador con
  `graphicsApi` (`gles`, `vulkan`, `d3d11`, `d3d12`, `glcore`, `auto`). Desde
  T24 `"gles"` usa `-force-gles30` + **Mesa 26.3.2 sobre D3D12**
  (`opengl32.dll` + `GALLIUM_DRIVER=d3d12`) y `D3D12\D3D12Core.dll` (Agility SDK
  1.618.5). **Desde T27 GLES 3.0 (Mesa/D3D12) es la API recomendada y por
  defecto** (`dist/LosAngelesCrimes-PC/PCSettings.json` trae `"graphicsApi":
  "gles"`); el resto de APIs se muestran en el menú como inestables/
  experimentales con crasheos. T26 añadió prioridad High al hijo
  (`LAC_NO_HIGH_PRIORITY=1` lo evita), `VK_LOADER_LAYERS_DISABLE=~all~` y los
  flags T21 para Vulkan/Auto.
  El `renderer`/ICD Vulkan solo se aplica con API
  efectiva Vulkan/Auto o `-force-vulkan` en argv, y por defecto se define
  `VK_LOADER_LAYERS_DISABLE=~all~` (salvo variable propia o
  `LAC_KEEP_VK_LAYERS=1`) para no cargar capas implícitas de terceros.
- `LAC.ico`: icono extraído del `LAC.exe` original con `make_ico_from_exe.py`.
- `patch_unityplayer.py`: cambia la tabla de preferencia de tipos de
  dispositivo Vulkan de `UnityPlayer.dll` (Unity 6000.3.18f1, offset
  `0x1f6be20`: `{2,1,3,0}` → `{2,1,3,4}`) y el timeout de
  `vkWaitForFences` en `WaitForPresentationImpl` (offset `0x8db52f`, RVA
  `0x8dc12f`: `-1`/infinito → 2000 ms = `2000000000` ns, `0x77359400`), que
  convierte el cuelgue eterno del hilo principal en un corte acotado cuando
  el driver Intel no señaliza la fence de presentación. **No usar timeouts
  cortos**: con 100 ms el parpadeo/corrupción de texturas aparecía porque la
  fence puede tardar más que eso bajo carga (compilación de shaders/hitches)
  y Unity reutiliza recursos del frame aún en vuelo; 2 s es el mayor valor
  positivo que cabe en el inmediato con signo de la instrucción y solo debe
  saltar ante un cuelgue real. Así Unity sigue prefiriendo
  discrete/integrated/virtual antes que CPU, pero acepta SwiftShader
  (tipo 4) cuando no hay GPU. `--check` informa del estado de ambos parches
  sin modificar (y marca como obsoleto el timeout de 100 ms).
- `AVISOS-TERCEROS-cabecera.txt`: cabecera de `LICENCIAS-TERCEROS.txt` (se
  concatena con `UnityRecomp/licenses/Apache-2.0.txt`).

## Menú gráfico al iniciar (T23)

Al abrir `LAC.exe` sin argumentos (doble clic) aparece una ventana Win32 sencilla,
«Los Angeles Crimes - Configuración», antes de lanzar el juego:

- **Idioma** (T27): selector arriba a la izquierda con `Español`, `English` y
  `Português`; cambia toda la UI en caliente (etiquetas, grupos, botones,
  checkboxes, combos de API/ICD/resolución/FPS, 21 acciones, nombres de
  teclas/ratón, estados, avisos y validaciones) sin cerrar el menú. Se guarda
  en `PCSettings.json` como `"language": "es"|"en"|"pt"` (por defecto `es`).
- **Gráficos**: API gráfica, con **GLES 3.0 (Mesa/D3D12) — recomendada**
  primera y por defecto, y el resto marcadas como inestables/experimentales:
  `Vulkan (GPU) — inestable, experimental`, `Direct3D 11/12 — inestable,
  experimental (sin shaders)`, `OpenGL Core — inestable, experimental (sin
  shaders)`, `Auto (boot.config) — inestable`; aviso: «GLES 3.0
  (Mesa/D3D12): recomendada (estable). Las demás APIs son
  inestables/experimentales y tienen muchos crasheos.». Modo Vulkan
  (`Automático`, `Solo GPU`, `Solo CPU SwiftShader`, deshabilitado si la API no
  es Vulkan/Auto y se guarda `auto`), resolución (preajustes o ancho x alto
  personalizado, 640–7680 × 360–4320), pantalla completa al iniciar, límite de
  FPS y volumen (0.0–1.0).
- **Controles**: lista de las 21 acciones con su tecla asignada; «Cambiar tecla...»
  (o doble clic en la acción) captura la siguiente tecla o botón del ratón (Esc
  cancela), «Restablecer este control» y «Restablecer todos»; sensibilidad del
  ratón (0.05–10) e invertir eje Y.
- **Jugar** valida los valores, guarda `PCSettings.json` de forma atómica
  (`profile: "lac"` + `actions`, para que el port use los controles
  personalizados) y sigue el arranque normal. **Salir** cierra sin lanzar nada.
- El menú se omite (lanzamiento directo, como antes) con `-console`, `-no-menu`,
  `-direct`, `-force-gfx-without-build` o si se pasa una API por argv
  (`-force-vulkan`, `-force-gles*`, `-force-d3d11/12`, `-force-glcore`); así los
  scripts y accesos directos de prueba existentes no cambian.
- La ventana resume el estado T27: GLES 3.0 (Mesa/D3D12) recomendada y estable;
  las demás APIs inestables/experimentales con crasheos (D3D11/D3D12/GL Core
  sin shaders). Si falta `PCSettings.json`, el menú y el lanzador usan GLES
  por defecto; la `PCSettings.json` de `dist` trae `"graphicsApi": "gles"`
  (cambio hecho por el usuario desde el menú T26; sin `"language"` hasta que
  se pulse «Jugar» con el `LAC.exe` T27).
- **Aviso**: Vulkan y el resto de APIs siguen siendo inestables/experimentales
  y pueden crashear (el crash de Vulkan de T22 en `igvk64` no tiene
  diagnóstico definitivo; T24 desactiva capas implícitas y T21 evita command
  buffers secundarios/reciclado). El usuario confirmó el 2026-12-21 que GLES
  3.0 (Mesa/D3D12) funciona perfecto; usar esa opción recomendada. Si alguna
  API falla, enviar `Player.log`, `unityrecomp_recomp.log`,
  `unityrecomp_stderr.log` y `Crash_*`.
- Archivos: `launcher_ui.c/h` (interfaz Win32) y `launcher_config.c/h`
  (lectura/escritura JSON de `PCSettings.json`); `build_launcher.cmd` compila
  los tres `.c` y enlaza `gdi32`.

## Contenido de la build distribuible

En `dist/LosAngelesCrimes-PC/`:

- `LAC.exe` = lanzador compilado.
- `LACGame.exe` = stub original de Unity renombrado (`WindowsPlayer.exe`).
- `LACGame_Data/` = antigua `LAC_Data` renombrada (Unity exige
  `<exe>_Data`); su `boot.config` incluye `force-vulkan=1` (el lanzador pasa
  la API elegida por `argv`: desde T27 `PCSettings.json` trae `graphicsApi:
  "gles"` y el lanzador añade `-force-gles30` + `GALLIUM_DRIVER=d3d12`; con
  `"vulkan"` añade `-force-vulkan` + flags T21).
- `UnityPlayer.dll` parcheado con `patch_unityplayer.py` (tabla Vulkan y
  timeout de presentación de 2000 ms).
- `opengl32.dll` (Mesa 26.3.2 WGL con backend D3D12, 16.779.264 B SHA1
  `096b7a18d11ab78e64107540914a41f1d1dc836e`) y `D3D12\D3D12Core.dll` (Agility
  SDK 1.618.5, 4.821.064 B SHA1
  `36460c41a26295bfef1e72ee99c337ba9c30903c`): necesarios para
  `graphicsApi: "gles"` (Mesa/D3D12). Deben ir junto a `LAC.exe`; solo
  `D3D12\D3D12Core.dll` funciona, una copia en la raíz sin la carpeta falla.
- `lac_windowing.dll`: host de ventana en Rust (`UnityRecomp/recomp/windowing_rs`),
  obligatorio junto a `LACGame.exe`/`GameAssembly.dll` para la subclase de
  ventana, F11 a pantalla completa real y el resize diferido. Desde T25 los
  botones de la barra de título funcionan (la rama anidada del WndProc reenvía
  con `PostMessageW` los `WM_SYSCOMMAND` y `WM_CLOSE` que Windows genera dentro
  del WndProc de Unity). **T26** (130.560 B SHA1
  `5805bc8bb153671789b49ef6fc3f71f4bce00a45`) completa: la rama anidada usa
  `DefWindowProcW` por defecto (restaurar desde la barra de tareas ya no se
  pierde), reaplica el maximizado que `SetResolution_Injected` deshace
  (`WANT_ZOOMED` + `maybe_rezoom()`), restaura maximizada desde minimizada y
  cierra el proceso con `PostQuitMessage(0)` en `WM_DESTROY` (la X termina el
  proceso en ~2–4 s). Trazas con `LAC_WINDOW_TRACE=1`; log de FPS con
  `LAC_FPS_LOG=1`. Validado en vivo con clics reales en menú y en partida.
- `vulkan-1.dll`, `vk_swiftshader.dll`, `vk_swiftshader_icd.json` (copiados de
  Brave; ver `LICENCIAS-TERCEROS.txt`).
- `licenses/`: `Mesa-LICENSE.txt` (MIT + SGI-B-2.0),
  `Microsoft-DirectX-AgilitySDK-LICENSE.txt` (cláusula DISTRIBUTABLE CODE) y
  `Microsoft-DirectX-AgilitySDK-LICENSE-CODE.txt` (MIT).
- `LICENCIAS-TERCEROS.txt` (incluye Mesa, Agility SDK, SwiftShader y Vulkan
  Loader).

La carpeta `userdata/` no se distribuye: la crea el juego al arrancar (datos de
usuario y almacenamiento Android privado). **Entregable de prueba actual
(2026-12-20): solo la carpeta `dist/LosAngelesCrimes-PC/` con el ejecutable
actualizado**; no regenerar ni comprimir `dist/LosAngelesCrimes-PC.zip` hasta
que el usuario determine una versión estable. El ZIP T23 se eliminó para no
dejar un paquete obsoleto; cuando el usuario lo autorice, regenerarlo desde la
carpeta limpia (sin `userdata/` ni logs).

## Modo consola (`-console`)

Abrir `LAC.exe` sin argumentos funciona igual que siempre (sin consola propia).
Con `-console` (por ejemplo `LAC.exe -console` desde `cmd`/PowerShell, o un
acceso directo con ese argumento) el lanzador abre o reutiliza una consola y
muestra en tiempo real, con hora local `[HH:MM:SS]`:

- `[unity]`: `%USERPROFILE%\AppData\LocalLow\Unknown Vendor\Unknown Unity Application\Player.log`
  (mensajes de Unity y del juego, incluidos los `Debug.Log` del juego).
- `[port]`: `unityrecomp_recomp.log` de la carpeta del juego.
- `[stderr]`: `unityrecomp_stderr.log`, sin repetir las líneas `UnityRecomp: `
  que ya salen por `[port]` (incluye traps/errores directos de stderr).
- `[chat]`, `[server]`, `[net]`, `[recurso]` (T33): al activar `-console` (o la
  casilla **Modo desarrollador**), el lanzador exporta `LAC_DEV_CONSOLE=1`,
  filtra los mensajes ruidosos de traducción/arranque/extensiones GLES/warnings
  (sin recortar los archivos de log en disco) y resalta el chat entrante/saliente
  (también guardado en `userdata\chat_history.log`), IP:puerto de servidores
  (`JOIN`/`KCP`) y URLs HTTP/`OpenURL`/recursos (skins, mapas, noticias, etc.).
  Para desactivar el filtro y ver absolutamente todo en la consola, definir
  `LAC_CONSOLE_VERBOSE=1`.
- `[estado]`: inicio del juego, ventana detectada, cambio a `El juego NO RESPONDE`
  / `vuelve a responder` y fin del proceso.

El argumento `-console` se quita antes de lanzar `LACGame.exe`; el juego arranca
con `DETACHED_PROCESS` (igual que sin consola, sin consola propia), así que
cerrar la consola no cierra el juego. Al arrancar en modo consola se intentan
borrar los dos logs del port de la ejecución anterior para mostrar la nueva
desde el principio (si están en uso, se empieza desde el final actual). Si la
consola es una ventana nueva creada por el lanzador, al terminar el juego espera
a pulsar Enter; si se ejecutó desde una consola existente, termina y devuelve el
control.

## Renderizador gráfico (`graphicsApi`, T22; GLES-Mesa desde T24)

El renderizado real sigue en `UnityPlayer.dll` + driver gráfico; el lanzador elige
la API que pide al reproductor Unity con `graphicsApi` en `PCSettings.json` o la
variable `LAC_GRAPHICS_API`. **Desde T27 la build distribuible trae
`"graphicsApi": "gles"`**: GLES 3.0 sobre Mesa/D3D12, la opción recomendada y
estable (43,1 fps en la escena controlada; confirmada como perfecta por el
usuario). El resto de APIs se muestran en el menú como inestables/
experimentales con crasheos; Vulkan rinde más (57,4 fps con prioridad High)
pero tiene crasheos intermitentes y no es el valor por defecto.

- `"gles"` (**valor por defecto en el código si falta `PCSettings.json`**; o
  `LAC_GRAPHICS_API=gles`, alias `gles30`/`gles-mesa`/`gles-d3d12`/
  `mesa`/`opengl-es`/`opengles`/`gl`): añade **`-force-gles30`** (Mesa WGL solo
  ofrece ES 3.0; `-force-gles` pide ES 3.2 y falla) y define
  `GALLIUM_DRIVER=d3d12` si el usuario no lo definió. Unity crea su contexto
  OpenGL ES con el `opengl32.dll` local de **Mesa 26.3.2**, que traduce GLES a
  **D3D12 hardware** (Intel HD 620) usando `D3D12\D3D12Core.dll` (Agility SDK
  1.618.5). Evita el compilador `igc64` de Intel (crash del GLES nativo) y el
  driver Vulkan `igvk64`. Requiere `opengl32.dll` y `D3D12\D3D12Core.dll` junto a
  `LAC.exe` (si faltan, MessageBox y no lanza). No añade flags T21 ni toca
  variables de ICD Vulkan. Sondas sandbox: contexto ES 3.0 con renderer
  `D3D12 (Intel(R) HD Graphics 620)`, shaders GLSL ES 3.00 compilan/enlazan y
  dibujan (~390 fps triviales), 51 formatos comprimidos y ETC2_RGBA8_EAC,
  ETC2_RGB8 y ETC1_RGB8_OES con muestreo correcto (`(255,2,2)`). **Confirmado
  en vivo por el usuario el 2026-12-21 ~00:13** («correctamente») y de nuevo el
  2026-12-21 ~12:34 («funciona perfecto»); riesgo conocido: 4 cadenas
  `#version 310 es` en `resources.assets` sobre un contexto ES 3.0 (no
  rompieron el render en la prueba real).
- `"vulkan"` (**inestable/experimental**): añade `-force-vulkan` y los flags
  Vulkan de T21. Abre, muestra el splash y llega al mapa/partida
  (`ThreadLog initialized`, `InitializeOrResetSwapChain 1280x720`,
  `NewTerrainRamps`, `[PlayerControl] MehmarAktir Respawned.`). **Aviso**: tras
  ese punto el usuario sufrió un crash el 2026-12-20 a las 22:33 con el ZIP T22
  desde `dist`; el log no contiene pila. Aquel crash fue anterior a T24, cuando
  aún se cargaban capas Vulkan implícitas; desde T24 se define
  `VK_LOADER_LAYERS_DISABLE=~all~` y `renderer` solo se aplica con API efectiva
  Vulkan/Auto. En T26 Vulkan aguantó 12 min en partida sin crash ni `Crash_*`
  nuevos, pero el usuario reporta crasheos con esta y las demás APIs
  experimentales; usar GLES recomendada y enviar logs si se prueba.
- `"d3d11"` / `"d3d12"` / `"glcore"`: **inestables/experimentales (sin
  shaders)**; añaden su flag de API y `-force-gfx-without-build`. D3D11 y GL
  Core abren ventana pero no tienen shaders en los datos («Desired shader
  compiler platform 4/15 is not available in shader blob»; pantalla
  morada/negra). D3D12 fallaba al crear el dispositivo (`0x887e0003`) por
  faltar `D3D12\D3D12Core.dll`; con Agility SDK 1.618.5 ya lo crea, pero sigue
  sin shaders D3D12 en los datos. No son jugables.
- `"auto"`: **inestable**; no fuerza API (manda `boot.config`, que tiene
  `force-vulkan=1`); añade los flags T21.

Los flags T21 se añaden solo en `vulkan`/`auto`. Si se pasa el flag directamente a
`LAC.exe` (`-force-gles`, `-force-vulkan`, `-force-d3d11`, `-force-d3d12`,
`-force-glcore`) se omite el menú, el lanzador no añade otro flag de API ni
`GALLIUM_DRIVER`, y el modo de ICD Vulkan (`renderer`) solo se aplica si el flag
efectivo es Vulkan. En `-console` se muestra `[estado] Renderizador gráfico
solicitado: ...`. Sin archivo de configuración ni variable de entorno, el
lanzador usa GLES por defecto (`LAC.exe -no-menu` o `-direct` omite el menú).

## GLES 3.0 con Mesa/D3D12 (T24) y capas Vulkan

- **Por qué**: en la Intel HD 620 los shaders del juego solo existen para
  `GLES3Plus` y `Vulkan`; D3D11/D3D12/GL Core no tienen shaders, el GLES nativo
  de Intel crashea en `igc64` y SwiftShader (Vulkan CPU) rinde ~3 fps. Mesa
  26.3.2 `opengl32.dll` con backend Gallium D3D12 ofrece ES 3.0 por hardware sin
  el driver Vulkan de Intel.
- **Archivos**: `dist/LosAngelesCrimes-PC/opengl32.dll` (Mesa, build
  `mesa-d3d12`; no hacen falta `libEGL.dll`/`libGLESv2.dll` para WGL) y
  `dist/LosAngelesCrimes-PC/D3D12/D3D12Core.dll` (Agility SDK 1.618.5). El
  `LACGame.exe` exporta `D3D12SDKPath=".\D3D12\"` y `D3D12SDKVersion=618`, por
  eso esa ruta es la válida.
- **Variables**: `GALLIUM_DRIVER=d3d12` (solo si el usuario no la definió) y
  `VK_LOADER_LAYERS_DISABLE=~all~` por defecto en todas las APIs (el loader
  Vulkan deja de cargar capas implícitas de terceros como OBS/TikTok/RTSS); un
  valor propio del usuario o `LAC_KEEP_VK_LAYERS=1` lo anula. No desactiva hooks
  inyectados por DLL (OBS `graphics-hook64.dll`, TikTok `game_detour_64.dll`),
  así que para pruebas con Vulkan conviene cerrarlos también.
- **Pruebas sandbox** (`C:\Users\Admin\AppData\Local\Temp\opencode\mesa_probe`):
  `probe_render.exe` (shaders ES 3.00, triángulo correcto, 240 frames en
  ~0,61 s, 118 extensiones, `maxTex=16384`, `texFloatLinear=1`, `srgb=1`,
  `astc=1`, S3TC/BPTC) y `probe_etc.exe` (51 formatos comprimidos; ETC2_RGBA8,
  ETC2_RGB8 y ETC1 suben y muestrean `(255,2,2)` con `glError=0x0`).
- **Pruebas del lanzador** (`logs/launcher_test_t24.log`): stub `LACGame.exe`
  con `cmd.exe`, 36/36 OK: GLES con `renderer: swiftshader` en JSON no recibe
  variables de ICD y sí `-force-gles30`/`GALLIUM_DRIVER=d3d12`; Vulkan sigue
  recibiendo T21 e ICD; D3D12 no recibe variables Vulkan; entorno del usuario y
  `LAC_KEEP_VK_LAYERS=1` se respetan; `LAC_GRAPHICS_API` y flags manuales
  funcionan. Compilación `build_launcher.cmd` OK (209.408 B SHA1
  `faa337e332519983187123b4cb62f09d5fb7a697`).

## Flags Vulkan de estabilidad (T21)

Unity 6000.3.18f1 solo consulta estas opciones en el `argv` global del proceso
(`UnityPlayer.dll` RVA `0x180683030`), **no** en `boot.config`; por eso las añade
`LAC.exe` al lanzar `LACGame.exe` cuando la API es Vulkan/auto (con GLES no se
añaden):

- `-vulkan-disable-secondary-commandbuffers`: Unity deja de grabar en command
  buffers secundarios y no llama a `vkCmdExecuteCommands`. Evita el crash del
  driver Intel `igvk64` 31.0.101.2134 en `igvk64+0x5BC9E3` (puntero interno nulo
  `[r14+0x8af0]`) al ejecutar command buffers secundarios durante la partida.
- `-disable-vulkan-command-buffer-recycling`: Unity no recicla/reutiliza command
  buffers; con la fence de presentación del driver Intel poco fiable, reutilizar
  listas aún en vuelo podía reejecutar el frame anterior (imagen que alterna
  entre el frame anterior y el actual, texturas corruptas).

Opciones de prueba sin recompilar:

- `PCSettings.json`: `"language": "es"|"en"|"pt"` (T27; por defecto `"es"`),
  `"renderer": "auto"` (o `"gpu"`/`"swiftshader"`, solo
  aplica con Vulkan/Auto), `"graphicsApi": "gles"` (valor por defecto desde
  T27; actual en `dist`; `"vulkan"` es inestable/experimental),
  `"gameArgs": "-flag1 -flag2"` (se añade a los flags por defecto y a los
  argumentos que reciba `LAC.exe`).
- `set LAC_GAME_ARGS=-flag1 -flag2` antes de lanzar `LAC.exe`: se añade al final.
- `set LAC_NO_VK_SAFE_ARGS=1`: no añade los dos flags por defecto (para comparar
  comportamiento); se puede combinar con `LAC_GAME_ARGS`.
- `set LAC_GRAPHICS_API=vulkan` (o `gles`, `d3d11`, `d3d12`, `glcore`, `auto`):
  anula `graphicsApi` de `PCSettings.json`. Con `gles` no se tocan variables de
  ICD; para volver a Vulkan desde `dist` sirve `set LAC_GRAPHICS_API=vulkan` o
  elegir Vulkan en el menú.
- `set LAC_KEEP_VK_LAYERS=1`: no define `VK_LOADER_LAYERS_DISABLE=~all~` (deja
  cargar las capas Vulkan implícitas, como antes de T24). También se respeta
  cualquier `VK_LOADER_LAYERS_DISABLE` definido por el usuario.
- Con `-console`, la primera línea `[estado] Línea de lanzamiento: ...` muestra la
  línea de comandos exacta con la que se inició `LACGame.exe`.

En la build distribuible `PCSettings.json` trae `"graphicsApi": "gles"`
(T27): GLES 3.0 con Mesa/D3D12, la API recomendada y estable (43,1 fps en la
escena controlada; el usuario la confirma como perfecta). El resto de APIs
(Vulkan, D3D11, D3D12, GL Core, Auto) son inestables/experimentales y tienen
crasheos: Vulkan rinde 57,4 fps con capas implícitas desactivadas + flags T21
+ prioridad High, pero no se usa por defecto. Los flags de T21 son reversibles:
si algún caso empeorara, `LAC_NO_VK_SAFE_ARGS=1` restaura el comportamiento
anterior sin tocar la dist. `UnityPlayer.dll` mantiene el timeout de
presentación de 2000 ms como red de seguridad contra el cuelgue infinito de
`vkWaitForFences`.

## Cómo regenerar

```bat
cd soporte_vulkan
build_launcher.cmd
python patch_unityplayer.py ..\dist\LosAngelesCrimes-PC\UnityPlayer.dll
python patch_unityplayer.py --check ..\dist\LosAngelesCrimes-PC\UnityPlayer.dll

cd ..\UnityRecomp\recomp\windowing_rs
cargo build --release
copy target\release\lac_windowing.dll ..\..\..\dist\LosAngelesCrimes-PC\
copy target\release\lac_windowing.dll ..\..\run\LAC\
```

El parche de `UnityPlayer.dll` también debe aplicarse a
`UnityRecomp/run/LAC/UnityPlayer.dll` si se prueba desde `run/LAC` o si se
vuelve a copiar el player desde la plantilla de Unity.

## Validación

- Con GPU Vulkan (Intel HD 620): el log muestra Intel `deviceType=1` y
  SwiftShader `deviceType=4`; Unity elige Intel (`Selected physical device`).
- Simulando un PC sin GPU: `VK_LOADER_DRIVERS_DISABLE=igvk64.json` deja solo
  SwiftShader; el log muestra `deviceType=4`, `Vulkan renderer=[SwiftShader
  Device (Subzero)]` y continúa hasta el menú (lento por CPU: ~50–60 s la
  primera carga del menú y ~2,75 FPS a 1280×720 en un i5-7300U).
- Con `graphicsApi: "gles"` + Mesa/D3D12 (T24), el log de Unity debe mostrar
  renderer de Mesa/D3D12 y ya no aparecer `igc64`; las sondas sandbox muestran
  `D3D12 (Intel(R) HD Graphics 620)` con ES 3.0, shaders y ETC1/ETC2 correctos.
  **Confirmado en vivo por el usuario el 2026-12-21 ~00:13** («Ahora en GLES
  3.0 (MESA/D3D12, experimental) correctamente»); snapshot T24 en
  `C:\Users\Admin\Documents\proyectos\lac_snapshot_2026-12-21_T24_GLES_Mesa_D3D12\`.
- Botones de la barra de título y ciclo de ventana (T25/T26, 2026-12-21):
  validados en vivo con clics reales `win_live.exe` sobre
  `dist/LosAngelesCrimes-PC/` con `lac_windowing.dll` 130.560 B SHA1
  `5805bc8bb153671789b49ef6fc3f71f4bce00a45`: maximizar (rect (-9,-9)
  1938×1048, cliente 1920×1001, estilo `0x15cf0000`), restaurar
  ((311,156) 1298×767), minimizar (`iconic=1`, `showCmd=2`), clic en el icono
  de LAC de la barra de tareas (posición variable según el orden de iconos;
  restaura normal con foco; si estaba maximizada vuelve maximizada), doble clic
  en el título (maximiza/restaura) y cierre con X (proceso termina en ~2–4 s
  con `Player.log` cerrando Input System), tanto en menú como en partida (tras
  F3, con Vulkan por defecto en T26 y cierre en 2 s). Lanzador T27 (2026-12-21):
  `LAC.exe` 227.840 B SHA1 `5b0d83eff2d24bb55544aab311ce0493e3eba0df` (en
  `soporte_vulkan/`, `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`);
  UI multiidioma es/en/pt verificada en vivo con capturas reales (cambio con
  clic en el combo de idioma, sin solapes), GLES 3.0 (Mesa/D3D12) primera y
  recomendada en el combo de API, resto inestables/experimentales, aviso de
  crasheos y «Modo Vulkan (ICD)» deshabilitado salvo Vulkan/Auto; harness
  `test_config.exe` OK (defaults `language=es`/`graphicsApi=gles`, round-trip
  `language`/`graphicsApi`/`renderer`).
- Rendimiento (T26, escena controlada menú → LAN → PLAY, media de 7 bloques
  `fps:` del host): GLES-Mesa/D3D12 43,1 fps; Vulkan con capas implícitas
  desactivadas + flags T21 51,7 fps, y con prioridad High del lanzador
  (`LAC_NO_HIGH_PRIORITY=1` lo evita) **57,4 fps** (56,0–58,2); 12 min seguidos
  en partida sin crash ni `Crash_*` nuevos. Opciones Mesa (`wgl_frame_latency`,
  `wgl_swap_interval`, `mesa_glthread`) no mejoraron GLES; zink no es usable
  con WGL en este build. `PCSettings.json` de `dist` en `"graphicsApi": "gles"`
  (SHA1 `52393b88cff204139cf4ef30f6f10aa3721d97e0`, cambio del usuario desde el
  menú; sin `"language"` hasta pulsar «Jugar»).

## Limitaciones

- SwiftShader es renderizado por CPU: sirve como respaldo funcional, no para
  jugar con fluidez en equipos lentos.
- Mesa WGL expone ES **3.0** (no 3.1/3.2); aunque los 4 shaders `#version 310
  es` de `resources.assets` no impidieron el render en la prueba real T24,
  podrían fallar en mapas o efectos no probados.
- El crash de Vulkan en `igvk64` con hardware (reportes de T20–T22) no tiene
  pila/diagnóstico definitivo; T24 desactiva las capas implícitas de terceros
  y T21 evita command buffers secundarios/reciclado, y con ello Vulkan aguantó
  12 min seguidos en partida en T26, pero el usuario reporta crasheos con las
  APIs experimentales. GLES 3.0 con Mesa/D3D12 es la opción recomendada y
  estable (~43 fps en la escena controlada).
- Si el usuario define `VK_DRIVER_FILES`/`VK_ICD_FILENAMES`, el loader Vulkan
  usa esos ICD solo; el lanzador no pisa `VK_ADD_DRIVER_FILES` si ya existe.
- Ejecutar `LACGame.exe` directamente se salta el lanzador y no añade
  SwiftShader ni `GALLIUM_DRIVER`.

## Entrada de juego: disparo desde vehículo (T28, 2026-12-21)

- `pc_input.cpp` (stock/custom y `nativeInput`) exceptúa los gates de
  `DrivingActive()` dentro de `PlayerWeapon::Update`: `PS4_R2`/`PS4_L2`
  (clic izquierdo/derecho) ejecutan el disparo/apuntado real también dentro
  del vehículo, y `GetButton("Q")` del arma de asiento se alimenta del clic
  izquierdo/melee solo en ese método. Los controles del vehículo siguen sin
  leer clics como acelerador/freno.
- `dist/LosAngelesCrimes-PC/GameAssembly.dll` y `UnityRecomp/run/LAC/`
  actualizados a SHA1 `69dd9568fa03f6d143057bc319da1861dcb8deb4` (rebuild
  mínimo `logs/build_lac_vehicle_fire.log`); sin cambios en `LAC.exe`,
  `lac_windowing.dll`, `UnityPlayer.dll` ni `PCSettings.json`. **Sin ZIP**.
- Confirmado en vivo por el usuario el 2026-12-21 («Listo, ya se puede disparar
  desde el auto»). Instrucción vigente: no lanzar el juego en pruebas propias;
  pedir al usuario que pruebe y reporte. Detalle en `docs/PATCHES.md` §39 y
  `docs/AGENT_HANDOFF.md` §4v.

## Entrada de juego: clic izquierdo sin apuntar (T29, 2026-12-21, pendiente de prueba)

- **Problema**: a pie, con arma y ratón bloqueado, el clic izquierdo sin
  apuntar recargaba en vez de disparar. `PlayerWeapon::Update` (`1695c2c`)
  llama a `ReloadIt()` con `GetButton("Q")` + no apuntar + `!InVehicleSeat()`,
  y el mapeo de T28 alimentaba `Q` con el clic izquierdo en todo ese método.
- **Cambios (`pc_input.cpp`, stock y `nativeInput`)**: `GetButton("Q")` solo se
  alimenta del clic izquierdo/melee dentro de `PlayerWeapon::Update` y con
  `DrivingActive()` (vehículo); a pie `Q` sigue siendo la tecla física/melee.
  `FireAimAssist()` hace que el eje de apuntado `PS4_L2` devuelva 1 mientras se
  mantiene el fuego a pie dentro de `PlayerWeapon::Update`, de modo que el mismo
  frame apunta y dispara; el clic derecho sigue apuntando manualmente y en
  vehículo se conserva T28. `PlayerWeaponInputInert()` bloquea fuego/apuntado/
  melee cuando el puntero está libre (F3, teléfono, rueda de armas, editor,
  pausa/menús/pre-spawn u override nativo).
- `dist/LosAngelesCrimes-PC/GameAssembly.dll` y `UnityRecomp/run/LAC/`
  actualizados a SHA1 `845c18c809915f9c5a42a1e9a2fcc7304949971a` (PDB SHA1
  `5aad8e64841ad41ed7f5699248c23592d937cb6f`; rebuild `logs/build_lac_t29.log`);
  sin cambios en `LAC.exe`, `lac_windowing.dll`, `UnityPlayer.dll` ni
  `PCSettings.json` (SHA1 `68be337d3c8663d4fd1c069b32151e0ce3cda0f4`). **Sin ZIP**.
- La partida abierta del usuario seguía usando la DLL anterior; se copió la
  nueva encima y quedó `dist/LosAngelesCrimes-PC/GameAssembly.dll.old` (DLL de
  la sesión antigua; borrar cuando se cierre). Hay que cerrar la partida actual
  y abrir `LAC.exe` de nuevo para cargar T29.
- **Prueba pendiente del usuario**: a pie con arma y ratón bloqueado, clic
  izquierdo sin apuntar → apuntar+disparar (no recargar); clic derecho →
  apuntar; ratón desbloqueado (F3/teléfono/rueda/editor) → clic inerte;
  vehículo → sigue disparando. Detalle en `docs/PATCHES.md` §40 y
  `docs/AGENT_HANDOFF.md` §4w.

## Calidad gráfica y optimización GLES 3.0 (T30, 2026-12-21, pendiente de prueba)

- **Selector en el menú** (`IDC_QUALITY`, multiidioma `es`/`en`/`pt`): guarda
  `"quality"` en `PCSettings.json` (si falta, usa `"simple"`):
  - `Simple (recomendada — equilibrada)` (`"simple"`, nivel Unity 2): 1 luz por
    píxel, sombras duras bajas, 1 cascada, `shadowDistance<=20`, sin reflection
    probes ni soft vegetation, `lodBias<=0.7`.
  - `Rápida (más FPS, luces simples)` (`"fast"`, nivel Unity 1): 0 luces por
    píxel, sombras duras bajas, `shadowDistance<=20`, `lodBias<=0.4`.
  - `Mínima (máx. FPS, sin sombras)` (`"fastest"`, nivel Unity 0): 0 luces por
    píxel, **sin sombras**, `shadowDistance<=15`, `lodBias<=0.3`, texturas a
    media resolución (`globalTextureMipmapLimit>=1`), `skinWeights<=1`.
  - `Original del juego (Good — más pesada)` (`"original"`): desactiva los
    topes (nivel 3 del juego: 3 luces por píxel, 2 cascadas, distancia 70,
    reflection probes y `lodBias=2.0`).
- **Implementación**: `pc_input.cpp` aplica `QualityApply()` e intercepta los
  setters `QualitySettings` que el juego reaplica (`SetQualityLevel`,
  `shadowDistance`, `pixelLightCount`, `lodBias`, `shadows`, `shadowResolution`,
  `antiAliasing`, `anisotropicFiltering`, `globalTextureMipmapLimit` y
  `skinWeights`), manteniendo `vSyncCount=0` y `targetFrameRate`; `g_methodFrames`
  pasa a pila fija de 256 frames. `boot.config` y Mesa threading sin cambios.
- **Binarios desplegados** (`dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`):
  - `LAC.exe`: `230.400 B`, SHA1 `9c78725f54797f4065ed91bc1199562b77281412`
    (`-Wall -Wextra` sin warnings; `test_cfg.exe` OK).
  - `GameAssembly.dll`: `164.857.856 B`, SHA1 `1a035bc9c1ee1f8d9be95b087f6bc3c547718eeb`
    (PDB SHA1 `7b836abfc6cfeb81f2807b685fbf9d112228a629`; build completo
    `logs/build_lac_t30.log` con `glue: 35/35`).
  - `dist/LosAngelesCrimes-PC/PCSettings.json`: `"quality": "simple"` (SHA1
    `ab0c48fb60e2cd79a7d461ed3a5f5796db60c6d1`). **Sin ZIP**.
- **Prueba pendiente del usuario**: cerrar la partida antigua, abrir `LAC.exe`,
  probar `Simple`, `Rápida` y `Mínima` en rampas, ciudad y mundo LAN con
  1000/3000 objetos (y T29). Detalle en `docs/PATCHES.md` §41 y
  `docs/AGENT_HANDOFF.md` §4x.

## Lista de servidores: sin límite de ping (T31, 2026-12-21, pendiente de prueba)

- `UnityRecomp/tools/patch_server_list.py` (`--check`) quita el tope de
  `<= 300 ms` en `MenuCommunity::ShowServerPing` (`recomp_003.cpp`, `153ae64`) y
  la ocultación inicial `SetActive(false)` en
  `MenuCommunity/<GetServers>d__78::MoveNext` (`recomp_000.cpp`, `15407b4`), de
  modo que los servidores con ping `> 300 ms` o `X` siempre muestren el botón
  **JOIN**. Conserva `Password..`, `UPDATE` (versión distinta) y servidores
  llenos.
- `dist/LosAngelesCrimes-PC/GameAssembly.dll` y `UnityRecomp/run/LAC/`
  actualizados a SHA1 `6eb3b0107657bdc888a038a22f5e59307c8b6073` (PDB SHA1
  `0457591b98aaacfd1b77c57e2471fb8a2658b26d`; `logs/build_lac_t31.log`). La DLL
  anterior en uso quedó como `GameAssembly.dll.old_t31`. **Sin ZIP**.
- Detalle en `docs/PATCHES.md` §42 y `docs/AGENT_HANDOFF.md` §4y.

## Modo desarrollador (`-console`) en el menú (T32, 2026-12-21, pendiente de prueba)

- La UI de configuración de `LAC.exe` añade la casilla **Modo desarrollador
  (`-console`)** (`IDC_DEV_MODE`, multiidioma `es`/`en`/`pt`), junto a «Pantalla
  completa al iniciar».
- Se guarda como `"devMode": true|false` en `PCSettings.json` (por defecto
  `false`). Cuando está activa, `LAC.exe` arranca en modo `-console` mostrando
  la consola de logs en tiempo real (`[unity]`, `[port]`, `[stderr]`,
  `[estado]`).
- `LAC.exe`: `231.936 B`, SHA1 `ed97fc650e226ee079a2e77cdf7e4aa6cf3bedec`
  (`-Wall -Wextra` sin warnings; `test_cfg.exe` OK; desplegado en
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`). Detalle en
  `docs/PATCHES.md` §43 y `docs/AGENT_HANDOFF.md` §4z.
