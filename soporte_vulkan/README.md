# Soporte Vulkan / SwiftShader para LAC en Windows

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
  `graphicsApi` (`gles`, `vulkan`, `auto`, `d3d11`, `d3d12`, `glcore`); en la
  build distribuible queda en `vulkan` (añade `-force-vulkan` + flags T21) porque
  es el único que abre el juego en la Intel HD 620 (ver «Renderizador gráfico»).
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

- **Gráficos**: API gráfica (`Vulkan`, `OpenGL ES 3`, `Direct3D 11/12`,
  `OpenGL Core`, `Auto`), modo Vulkan (`Automático`, `Solo GPU`, `Solo CPU
  SwiftShader`), resolución (preajustes o ancho x alto personalizado, 640–7680 ×
  360–4320), pantalla completa al iniciar, límite de FPS y volumen (0.0–1.0).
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
- En este equipo la ventana avisa de que solo Vulkan ha abierto el juego: GLES
  crashea en el driver Intel y D3D11/D3D12/GL Core no tienen shaders. Si falta
  `PCSettings.json`, el menú y el lanzador usan Vulkan por defecto.
- **Aviso (22:33)**: el usuario probó el ZIP desde `dist` con Vulkan + flags T21
  y el juego volvió a crashear tras `[PlayerControl] MehmarAktir Respawned.` (sin
  pila en el log); el menú no evita ese crash, solo permite cambiar de API y
  ajustes. Próxima prueba: pulsar «Jugar» con Vulkan y, si vuelve a caer, enviar
  `Player.log`, `unityrecomp_recomp.log`, `unityrecomp_stderr.log` y `Crash_*`.
- Archivos: `launcher_ui.c/h` (interfaz Win32) y `launcher_config.c/h`
  (lectura/escritura JSON de `PCSettings.json`); `build_launcher.cmd` compila
  los tres `.c` y enlaza `gdi32`.

## Contenido de la build distribuible

En `dist/LosAngelesCrimes-PC/`:

- `LAC.exe` = lanzador compilado.
- `LACGame.exe` = stub original de Unity renombrado (`WindowsPlayer.exe`).
- `LACGame_Data/` = antigua `LAC_Data` renombrada (Unity exige
  `<exe>_Data`); su `boot.config` incluye `force-vulkan=1` (el lanzador pasa
  `-force-vulkan` por `argv` con `graphicsApi: "vulkan"`, el valor de la build).
- `UnityPlayer.dll` parcheado con `patch_unityplayer.py` (tabla Vulkan y
  timeout de presentación de 2000 ms).
- `lac_windowing.dll`: host de ventana en Rust (`UnityRecomp/recomp/windowing_rs`),
  obligatorio junto a `LACGame.exe`/`GameAssembly.dll` para la subclase de
  ventana, F11 a pantalla completa real y el resize diferido.
- `vulkan-1.dll`, `vk_swiftshader.dll`, `vk_swiftshader_icd.json` (copiados de
  Brave; ver `LICENCIAS-TERCEROS.txt`).
- `LICENCIAS-TERCEROS.txt`.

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

## Renderizador gráfico (`graphicsApi`, T22)

El renderizado real sigue en `UnityPlayer.dll` + driver gráfico; el lanzador elige
la API que pide al reproductor Unity con `graphicsApi` en `PCSettings.json` o la
variable `LAC_GRAPHICS_API`. **En la build distribuible está `"vulkan"`**, porque
es la única API que abre el juego en la Intel HD 620 (probado el 2026-12-20):

- `"vulkan"` (valor actual): añade `-force-vulkan` y los flags Vulkan de T21.
  Abre, muestra el splash y llega al mapa/partida (`ThreadLog initialized`,
  `InitializeOrResetSwapChain 1280x720`, `NewTerrainRamps`,
  `[PlayerControl] MehmarAktir Respawned.`). **Aviso**: tras ese punto el
  usuario sufrió un crash el 2026-12-20 a las 22:33 con el ZIP T22 desde `dist`;
  el log no contiene pila y la causa sigue pendiente de diagnóstico.
- `"gles"` (o `LAC_GRAPHICS_API=gles`): añade `-force-gles` (OpenGL ES 3 sobre
  WGL/`opengl32.dll`). Tiene shaders `GLES3Plus`, crea el contexto ES 3.2, pero
  **crashea directamente** (~1,8 s) dentro del compilador OpenGL del driver
  Intel (`igc64`/`OpenCompiler9`, tras `glDrawElements`), con `0xC0000374` y sin
  llegar a `InitializeOrResetSwapChain`. Probado también con `-force-gles20/30/31/32`
  y `-force-desktop-glcontext`: mismo fallo. No usar.
- `"d3d11"` / `"d3d12"` / `"glcore"`: **experimentales**; añaden su flag de API y
  `-force-gfx-without-build`. D3D11 y GL Core abren ventana pero no tienen shaders
  en los datos («Desired shader compiler platform 4/15 is not available in shader
  blob»; pantalla magenta/negra). D3D12 falla al crear el dispositivo
  (`0x887e0003`) y cae a Vulkan. No son jugables.
- `"auto"`: no fuerza API (manda `boot.config`, que tiene `force-vulkan=1`);
  añade los flags T21.

Los flags T21 se añaden solo en `vulkan`/`auto`. Si se pasa el flag directamente a
`LAC.exe` (`-force-gles`, `-force-vulkan`, `-force-d3d11`, `-force-d3d12`,
`-force-glcore`) se omite el menú, el lanzador no añade otro flag de API (los flags
T21 se añaden solo si es Vulkan). En `-console` se muestra `[estado] Renderizador
gráfico solicitado: ...`. Sin archivo de configuración ni variable de entorno, el
lanzador usa Vulkan por defecto (`LAC.exe -no-menu` o `-direct` omite el menú).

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

- `PCSettings.json`: `"gameArgs": "-flag1 -flag2"` (se añade a los flags por
  defecto y a los argumentos que reciba `LAC.exe`).
- `set LAC_GAME_ARGS=-flag1 -flag2` antes de lanzar `LAC.exe`: se añade al final.
- `set LAC_NO_VK_SAFE_ARGS=1`: no añade los dos flags por defecto (para comparar
  comportamiento); se puede combinar con `LAC_GAME_ARGS`.
- `set VK_LOADER_LAYERS_DISABLE=~all~`: el `vulkan-1.dll` incluido lo soporta;
  evita que el loader cargue capas implícitas de terceros (p. ej.
  `RTSSVkLayer64.dll`) en el proceso del juego. No desactiva hooks inyectados por
  DLL (OBS `graphics-hook64.dll`, TikTok `game_detour_64.dll`), así que para la
  prueba conviene además cerrar OBS, TikTok LIVE y RTSS.
- Con `-console`, la primera línea `[estado] Línea de lanzamiento: ...` muestra la
  línea de comandos exacta con la que se inició `LACGame.exe`.

En la build distribuible `PCSettings.json` trae `"graphicsApi": "vulkan"` (con
`-force-vulkan` + flags T21). Para probar GLES u otras APIs, cambiar esa clave o
lanzar con `LAC_GRAPHICS_API=gles`; en esta GPU Intel HD 620 GLES crashea en
`igc64`, así que Vulkan es la opción que abre el juego. Los flags de T21 son
reversibles: si algún caso empeorara, `LAC_NO_VK_SAFE_ARGS=1` restaura el
comportamiento anterior sin tocar la dist. `UnityPlayer.dll` mantiene el timeout
de presentación de 2000 ms como red de seguridad contra el cuelgue infinito de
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

## Limitaciones

- SwiftShader es renderizado por CPU: sirve como respaldo funcional, no para
  jugar con fluidez en equipos lentos.
- Si el usuario define `VK_DRIVER_FILES`/`VK_ICD_FILENAMES`, el loader Vulkan
  usa esos ICD solo; el lanzador no pisa `VK_ADD_DRIVER_FILES` si ya existe.
- Ejecutar `LACGame.exe` directamente se salta el lanzador y no añade
  SwiftShader.
