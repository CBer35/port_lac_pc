# Port nativo Windows x64 de Los Angeles Crimes (`port_lac_pc`)

Repositorio de desarrollo y documentación del port nativo Windows x64 de
*Los Angeles Crimes* (Unity 6000.3.18f1 / IL2CPP Android → Windows).
**No contiene el juego, assets, binarios propietarios ni datos de usuario**:
solo código del port, parches reproducibles, scripts y documentación para que
otra persona pueda continuar el trabajo.

> **Regla de entorno (obligatoria): para TODOS los comandos usar WSL**
> (Ubuntu 24.04, bash); no ejecutar comandos directamente en PowerShell/CMD de
> Windows. Las rutas de Windows se acceden como `/mnt/c/...`; los scripts y
> ejecutables de Windows (`.cmd`, `.exe`, `LAC.exe`, `git.exe`, etc.) se
> invocan desde WSL con su ruta `/mnt/c/...` o mediante `cmd.exe /c ...` cuando
> haga falta el entorno Windows (p. ej. `env.cmd`). Ver
> `docs/AGENT_HANDOFF.md` §3 y `docs/PATCHES.md` §38.

## Estado actual (2026-12-21)

- El renderizado real lo hace `UnityPlayer.dll` + el driver gráfico de la GPU
  (probado en Intel HD 620 con Vulkan `igvk64.dll` 31.0.101.2134 y, desde T24,
  con GLES 3.0 sobre Mesa 26.3.2 con backend D3D12). El port no
  reescribe el motor gráfico: aporta el host de ventana/entrada, la capa de
  compatibilidad y parches documentados sobre `UnityPlayer.dll`.
- **Resuelto y empaquetado**: host de ventana/WndProc en Rust
  (`UnityRecomp/recomp/windowing_rs` → `lac_windowing.dll`), resize diferido,
  F11 a pantalla completa real, minimizar/maximizar/restaurar/cerrar, entrada
  teclado/ratón, controles de helicóptero, HUD/editor de mapas, ventana sin
  recrear swapchain en tormenta. **T25/T26 (2026-12-21, validado en vivo con
  clics reales en menú y en partida)**: corregidos los botones
  minimizar/maximizar/cerrar de la barra de título (los `WM_SYSCOMMAND`/
  `WM_CLOSE` anidados que genera `DefWindowProcW` se reenvían con
  `PostMessageW` y se procesan a profundidad 0), la restauración desde la barra
  de tareas (default `DefWindowProcW` en la rama anidada), el maximizado que
  Unity deshacía (`WANT_ZOOMED` + `maybe_rezoom()` en `lac_window_tick()`,
  conservando el rect normal y restaurando maximizada desde minimizada) y el
  cierre con X (`PostQuitMessage(0)` en `WM_DESTROY`: el proceso termina en
  ~2–4 s). `lac_windowing.dll` 130.560 B SHA1
  `5805bc8bb153671789b49ef6fc3f71f4bce00a45`.
- **T27 (2026-12-21, probado en vivo)**: el usuario confirmó que GLES 3.0
  (Mesa/D3D12) «funciona perfecto»; pasa a ser la **API recomendada y por
  defecto** (`LacConfigDefaults`, `LoadGraphicsApi`, fallback y
  `dist/LosAngelesCrimes-PC/PCSettings.json` en `"graphicsApi": "gles"`). El
  resto de APIs se muestran en el menú como **inestables/experimentales con
  crasheos**: Vulkan «inestable, experimental», Direct3D 11/12 y OpenGL Core
  «inestable, experimental (sin shaders)», Auto «inestable», con aviso bajo el
  combo. El lanzador añade un selector de **idioma** arriba a la izquierda
  (Español / English / Português) que traduce toda la UI en caliente (etiquetas,
  botones, combos, 21 acciones, teclas/ratón, estados, avisos y validaciones)
  y guarda `"language": "es"|"en"|"pt"` en `PCSettings.json` (por defecto
  `es`; `pc_input.cpp` ignora la clave). `LAC.exe` 227.840 B SHA1
  `5b0d83eff2d24bb55544aab311ce0493e3eba0df`, copiado a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. Capturas reales de la
  UI en es/en/pt, combo de API y harness `test_config.exe` OK. Detalle en
  `docs/PATCHES.md` §37 y `docs/AGENT_HANDOFF.md` §4t.
- **T28 (2026-12-21, confirmado en vivo por el usuario)**: disparo desde
  vehículo con clic izquierdo. En `pc_input.cpp` los gates de `DrivingActive()`
  se exceptúan dentro de `PlayerWeapon::Update` (disparo/apuntado real con
  `PS4_R2`/`PS4_L2`) y `GetButton("Q")` del arma de asiento se mapea a clic
  izquierdo/melee solo dentro de ese método; los controles del vehículo siguen
  sin leer clics como acelerador/freno. `GameAssembly.dll` SHA1
  `69dd9568fa03f6d143057bc319da1861dcb8deb4` en `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`; `PCSettings.json` stock SHA1
  `68be337d3c8663d4fd1c069b32151e0ce3cda0f4`; **sin ZIP**. Regla del usuario:
  no lanzar el juego en pruebas propias; pedirle que pruebe y reporte. Detalle
  en `docs/PATCHES.md` §39 y `docs/AGENT_HANDOFF.md` §4v.
- **T29 (2026-12-21, pendiente de prueba en vivo del usuario)**: clic izquierdo
  sin apuntar con arma en mano y ratón bloqueado → apuntar y disparar al
  instante en vez de recargar. Causa: `PlayerWeapon::Update` (`1695c2c`)
  recarga con `GetButton("Q")` + no apuntar + `!InVehicleSeat()`, y el mapeo
  de T28 hacía que `Q` respondiera al clic izquierdo a pie. En `pc_input.cpp`
  el mapeo `Q`→clic queda restringido a `DrivingActive()` (vehículo) en stock
  y `nativeInput`; `FireAimAssist()` hace que `PS4_L2` (apuntar) devuelva 1
  con el fuego mantenido a pie dentro de `PlayerWeapon::Update` (apuntar+disparar
  en el mismo frame), manteniendo el clic derecho manual y T28 en vehículo;
  `PlayerWeaponInputInert()` deja inertes fuego/apuntado/melee con el ratón
  desbloqueado (F3, teléfono, rueda de armas, editor, pausa/menús/pre-spawn y
  override nativo) en stock y `nativeInput`. `GameAssembly.dll` SHA1
  `845c18c809915f9c5a42a1e9a2fcc7304949971a`, PDB SHA1
  `5aad8e64841ad41ed7f5699248c23592d937cb6f` en `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`; `PCSettings.json` SHA1
  `68be337d3c8663d4fd1c069b32151e0ce3cda0f4`; **sin ZIP**. La partida abierta
  del usuario usaba la DLL antigua; quedó `dist/LosAngelesCrimes-PC/GameAssembly.dll.old`
  (borrar al cerrar esa partida) y hay que reiniciar el juego para cargar T29.
  Detalle en `docs/PATCHES.md` §40 y `docs/AGENT_HANDOFF.md` §4w.
- **T30 (2026-12-21, pendiente de prueba en vivo del usuario)**: optimización de
  rendimiento GLES 3.0 (Mesa/D3D12, Intel HD 620) para rampas/ciudad/LAN con
  1000–3000 objetos. En `pc_input.cpp`, calidad efectiva `QualitySettings`
  configurable con `"quality"` en `PCSettings.json` (`simple` nivel 2 defecto /
  `fast` nivel 1 / `fastest` nivel 0 sin sombras + texturas 1/2 +
  `skinWeights=1` / `original` sin override), interceptores `QsSet*` en
  `pc::Icall` (`SetQualityLevel`, `shadowDistance`, `pixelLightCount`,
  `lodBias`, `shadows`, `shadowResolution`, `antiAliasing`,
  `anisotropicFiltering`, `globalTextureMipmapLimit`, `skinWeights`) con tipos
  ABI exactos y parseo JSON seguro, más `g_methodFrames` en pila fija (256
  frames). En el lanzador (`soporte_vulkan/launcher_config.h/c`,
  `launcher_ui.c`), selector **Calidad gráfica** multiidioma (`es`/`en`/`pt`).
  `GameAssembly.dll` SHA1 `1a035bc9c1ee1f8d9be95b087f6bc3c547718eeb`, PDB SHA1
  `7b836abfc6cfeb81f2807b685fbf9d112228a629`, `LAC.exe` SHA1
  `9c78725f54797f4065ed91bc1199562b77281412` en `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`; `PCSettings.json` con `"quality": "simple"` (SHA1
  `ab0c48fb60e2cd79a7d461ed3a5f5796db60c6d1`); **sin ZIP**. Detalle en
  `docs/PATCHES.md` §41 y `docs/AGENT_HANDOFF.md` §4x.
- **T31 (2026-12-21, pendiente de prueba en vivo del usuario)**: lista de
  servidores sin límite de ping (`<= 300 ms`) ni ocultación inicial del botón
  **JOIN** para servidores con `X` o sin respuesta de ping. Parche reproducible
  `UnityRecomp/tools/patch_server_list.py` sobre
  `MenuCommunity::ShowServerPing` (`recomp_003.cpp`, `153ae64`) y
  `MenuCommunity/<GetServers>d__78::MoveNext` (`recomp_000.cpp`, `15407b4`);
  conserva `Password..`, `UPDATE` (versión distinta) y servidores llenos.
  `GameAssembly.dll` SHA1 `6eb3b0107657bdc888a038a22f5e59307c8b6073`, PDB SHA1
  `0457591b98aaacfd1b77c57e2471fb8a2658b26d` en `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`; **sin ZIP**. Detalle en `docs/PATCHES.md` §42 y
  `docs/AGENT_HANDOFF.md` §4y.
- **T32 (2026-12-21, confirmado en vivo)**: casilla **Modo
  desarrollador (`-console`)** en la UI de configuración de `LAC.exe`
  (`soporte_vulkan/launcher_config.h/c`, `launcher_ui.c`, `launcher.c`),
  traducida a `es`/`en`/`pt` y guardada como `"devMode": true|false` en
  `PCSettings.json`. Al activarla, el lanzador abre la consola de registros en
  tiempo real igual que `-console`. Detalle en `docs/PATCHES.md` §43 y
  `docs/AGENT_HANDOFF.md` §4z.
- **T33 (2026-12-21, pendiente de prueba en vivo del usuario)**: consola de
  desarrollador útil sin spam de traducción. `soporte_vulkan/launcher.c` exporta
  `LAC_DEV_CONSOLE=1`, filtra ruido de `[port]`/`[unity]` (manteniendo logs
  completos en disco; `LAC_CONSOLE_VERBOSE=1` muestra todo) y re-etiqueta
  `[chat]`, `[server]`, `[net]` y `[recurso]`. `pc_input.cpp`
  (`namespace devlog`) envuelve `UnityWebRequest::SetUrl_Injected` y
  `Application::OpenURL_Injected`, limpia y persiste el chat en
  `userdata/chat_history.log` y registra IP:puerto de servidores; parche
  reproducible `UnityRecomp/tools/patch_devlog.py` sobre `ShowChat`, `SendChat`,
  `KcpClient::Connect` y `JoinServer`. `LAC.exe` `235.008 B` SHA1
  `3ca84206ee1f69838f23e0c762dfa13d84934f14`, `GameAssembly.dll` `164.869.120 B`
  SHA1 `7f45a05299e5c521c09c1afafb2937a8f48f5dec`, PDB SHA1
  `9658ac07cc8ffb2ac942475527dc44ae2d9b2216` en `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`. Detalle en `docs/PATCHES.md` §44 y
  `docs/AGENT_HANDOFF.md` §4aa.
- **T22 (probado en vivo el 2026-12-20)**: selector de renderizador con
  `"graphicsApi"` en `PCSettings.json` o `LAC_GRAPHICS_API` (`gles`, `vulkan`,
  `d3d11`, `d3d12`, `glcore`, `auto`). Se probaron todos en la Intel HD 620:
  el `-force-gles` nativo (OpenGL ES 3 sobre WGL del driver Intel, variantes
  2.0/3.0/3.1/3.2 y `-force-desktop-glcontext`) crashea a los ~1,8–2,0 s en
  `igc64` (`C0000005`/`0xC0000374`); D3D11 y GL Core abren ventana pero no
  tienen shaders en los datos (plataforma 4/15 ausente; pantalla magenta);
  D3D12 falla el dispositivo (`0x887e0003`) y cae a Vulkan. Desde T24 GLES 3.0
  se ejecuta sobre Mesa/D3D12 (ver abajo), que es la opción recomendada desde
  T27; Vulkan rinde más pero es inestable/experimental.
- **Menú gráfico al iniciar (T23)**: al abrir `LAC.exe` sin flags aparece una
  ventana Win32 sencilla («Los Angeles Crimes - Configuración») para elegir API
  gráfica y modo Vulkan, resolución/pantalla completa, límite de FPS, volumen,
  sensibilidad, invertir Y y las 21 acciones de teclado/ratón (con captura de
  tecla o botón del ratón, restablecer y aviso de duplicados). «Jugar» valida,
  guarda `PCSettings.json` de forma atómica y lanza el juego; «Salir» cierra sin
  lanzar. `-console`, `-no-menu`, `-direct`, `-force-gfx-without-build` o
  cualquier flag de API por argv omiten el menú. Probado en sandbox con stub de
  `LACGame.exe` (sin lanzar el juego real); detalle en `soporte_vulkan/README.md`.
- **T24 (confirmado en vivo 2026-12-21 ~00:13)**: «Ahora en GLES 3.0
  (MESA/D3D12, experimental) correctamente». GLES 3.0 de Unity
  (`-force-gles30`) sobre **Mesa 26.3.2 `opengl32.dll` con
  backend D3D12** (`GALLIUM_DRIVER=d3d12`) y **Agility SDK 1.618.5**
  (`D3D12\D3D12Core.dll`), para usar la GPU Intel sin el compilador `igc64` ni
  el driver `igvk64`. El `renderer`/ICD Vulkan solo se aplica con API efectiva
  Vulkan/Auto o `-force-vulkan`; por defecto se define
  `VK_LOADER_LAYERS_DISABLE=~all~` (escape `LAC_KEEP_VK_LAYERS=1`) para evitar
  capas implícitas OBS/TikTok/RTSS. Sondas sandbox: contexto ES 3.0
  `D3D12 (Intel(R) HD Graphics 620)`, shaders GLSL ES 3.00, ETC2/ETC1 correctos
  (`(255,2,2)`), ~390 fps triviales; lanzador probado 36/36 con stub. La
  carpeta `dist/LosAngelesCrimes-PC/` añade `opengl32.dll`,
  `D3D12\D3D12Core.dll`, `licenses/` (Mesa MIT/SGI-B, Microsoft DirectX/Agility)
  y `PCSettings.json` con `graphicsApi: "gles"` + `renderer: "auto"` (sin ZIP).
  Detalle en `docs/PATCHES.md` §34 y `docs/AGENT_HANDOFF.md` §4q.
- **Snapshot T24 (2026-12-21)**: copia completa de la versión GLES/Mesa-D3D12
  funcionando en
  `C:\Users\Admin\Documents\proyectos\lac_snapshot_2026-12-21_T24_GLES_Mesa_D3D12\`
  (2,2 GB; `LosAngelesCrimes-PC/` jugable, `fuentes/` pre-T25 y
  `README-SNAPSHOT.txt`; fuera del árbol de trabajo y sin ZIP).
- **T25/T26 (2026-12-21, probado en vivo)**: botones minimizar/maximizar/
  cerrar de la barra de título, restauración desde la barra de tareas,
  maximizado persistente y cierre limpio con X (ver arriba). Rendimiento en la
  escena controlada (menú → LAN → PLAY): GLES-Mesa/D3D12 **43,1 fps**;
  Vulkan nativo con `VK_LOADER_LAYERS_DISABLE=~all~` y flags T21 **51,7 fps**,
  y con prioridad High del lanzador **57,4 fps** (56,0–58,2), más 12 min
  seguidos en partida sin crash ni `Crash_*` nuevos. Las
  opciones Mesa probadas (`wgl_frame_latency`, `wgl_swap_interval`,
  `mesa_glthread`) no mejoraron GLES y zink no es usable con WGL en este build.
  El lanzador fija prioridad High al juego (`LAC_NO_HIGH_PRIORITY=1` lo evita).
  Aunque en T26 se puso Vulkan por defecto por su rendimiento, el usuario
  reportó crasheos y confirmó GLES como estable; desde T27
  `dist/LosAngelesCrimes-PC/PCSettings.json` está en `"graphicsApi": "gles"`
  (SHA1 `52393b88cff204139cf4ef30f6f10aa3721d97e0`, cambio hecho por el usuario
  desde el menú; sin `"language"` hasta pulsar «Jugar» con el `LAC.exe` T27).
  `LAC.exe` 227.840 B SHA1 `5b0d83eff2d24bb55544aab311ce0493e3eba0df`.
  Detalle en `docs/PATCHES.md` §36–§37 y `docs/AGENT_HANDOFF.md` §4s–§4t.
- **T21 (con Vulkan/auto)**: parpadeo/alternancia entre el fotograma anterior y
  el actual con audio funcionando, bugs gráficos persistentes y `Crash!!!` en
  `igvk64.dll` (`+0x5BC9E3`, ejecutando command buffers secundarios desde Unity).
  El timeout de presentación de 2 s (T20) no resolvió el fallo. Con API
  Vulkan/auto, `LAC.exe` (`soporte_vulkan/launcher.c`) añade a la línea de
  comandos de `LACGame.exe` `-vulkan-disable-secondary-commandbuffers` y
  `-disable-vulkan-command-buffer-recycling` (Unity solo los lee de `argv`, no de
  `boot.config`); con GLES esos flags no se añaden. Con ellos el juego abre y
  llega a partida; falta validar la estabilidad prolongada. **Aviso (22:33)**:
  el usuario probó el ZIP desde `dist` con Vulkan+flags T21 y el juego volvió a
  crashear tras `[PlayerControl] MehmarAktir Respawned.` (sin pila en el log).
  Ese crash fue anterior a T24, cuando aún se cargaban capas Vulkan implícitas
  de terceros (TikTok LIVE, Steam×2, RTSS, OBS×2); desde T24 se define
  `VK_LOADER_LAYERS_DISABLE=~all~` y en T26 Vulkan aguantó 12 min seguidos en
  partida sin crash. Pero el usuario reporta crasheos con Vulkan y las demás
  APIs experimentales; desde T27 GLES 3.0 con Mesa/D3D12 es la recomendada y
  estable en el menú. Ver `docs/TODO_BUGS_2026-12-19.md` (T20–T27),
  `docs/PATCHES.md` §30–§37 y `soporte_vulkan/README.md`.
- **Empaquetado (regla vigente desde 2026-12-20)**: no regenerar ni comprimir
  `dist/LosAngelesCrimes-PC.zip` hasta que el usuario determine que hay una
  versión estable. El entregable de prueba es solo la carpeta
  `dist/LosAngelesCrimes-PC/` con el ejecutable actualizado (`LAC.exe`); el ZIP
  T23 se eliminó y solo se volverá a crear cuando el usuario lo autorice.
- Las pruebas en vivo se hicieron solo cuando el usuario las autorizó (T22:
  comprobar que el juego abre); este repo no contiene binarios ni datos del juego.

## Contenido

| Ruta | Contenido |
| --- | --- |
| `docs/` | Bitácora, handoff, parches, TODO de bugs e investigación. Empezar por `docs/AGENT_HANDOFF.md` y `docs/TODO_BUGS_2026-12-19.md`. |
| `soporte_vulkan/` | Lanzador y menú gráfico Win32 (`launcher.c`, `launcher_ui.c/h`, `launcher_config.c/h`), parche reproducible `patch_unityplayer.py` y notas de soporte Vulkan/SwiftShader. |
| `UnityRecomp/recomp/` | Código del port: capa Windows (`winbuild/pc_input.cpp`), imports/xlat, runtime y host Rust `windowing_rs/`. |
| `UnityRecomp/tools/` | Herramientas de build/recompilación de UnityRecomp (base upstream + ajustes del port). |
| `run.cmd`, `env.cmd`, `build_stub.cmd`, etc. | Scripts de build/prueba usados en la máquina de desarrollo. Ajustar rutas locales de `env.cmd` antes de usarlos. |
| `_watch_hang.py`, `_stack_dump.py`, `watch_hang.cmd` | Utilidades para volcar la pila si la ventana queda "No responde". |

## Dependencias que no se suben

Hay que aportarlas localmente (no se distribuyen por ser propietarias o
pesadas; ver `docs/AGENT_HANDOFF.md`):

- Instalación/plantilla de Unity 6000.3.18f1 y el juego Android extraído
  (`com.MA.lac`), más la build generada `GameAssembly.dll`/`.pdb`.
- `deps/` (NDK, JDK, MSYS2/Clang, Python/venv de `UnityRecomp`).
- Salida de build/ejecución (`UnityRecomp/build`, `run`, `jogos`, `unity`,
  `downloads`, `ext`, `recomp_gen`, `recomp_extra`, `glue`, `obj`, `target`).
- `dist/` y el ZIP distribuible (se regeneran localmente; el ZIP contiene
  binarios del juego y **no** debe subirse a GitHub). Mientras no haya una
  versión declarada estable por el usuario, solo se deja la carpeta
  `dist/LosAngelesCrimes-PC/` con el ejecutable y **no** se comprime el ZIP.

`UnityRecomp/.gitignore` y el `.gitignore` raíz excluyen binarios, datos de
juego, logs, `userdata/`, credenciales y artefactos de compilación. Antes de
hacer commit, comprobar que no se cuela nada propietario ni datos personales.

## Cómo continuar

1. Leer `docs/AGENT_HANDOFF.md` (estado y decisiones), `docs/TODO_BUGS_2026-12-19.md`
   (tareas abiertas) y `docs/PATCHES.md` (detalle técnico por cambio).
2. Reconstruir el entorno local según `docs/AGENT_HANDOFF.md` y
   `UnityRecomp/docs/SETUP.md`; copiar este repo sobre la copia de trabajo si
   se parte de cero.
3. Para el host de ventana Rust (desde WSL):
   ```bash
   cd /mnt/c/Users/Admin/Documents/proyectos/port_lac_pc/UnityRecomp/recomp/windowing_rs
   cargo build --release
   ```
4. Para el glue/enlace de `GameAssembly.dll` (desde WSL; evitar rebuilds
   largos si no se tocó el código traducido):
   ```bash
   cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/run.cmd build LAC
   ```
5. Tras tocar `UnityPlayer.dll` o copiarlo de la plantilla, reaplicar (desde
   WSL, con la raíz del port como directorio de trabajo):
   ```bash
   python3 soporte_vulkan/patch_unityplayer.py <ruta>/UnityPlayer.dll
   python3 soporte_vulkan/patch_unityplayer.py --check <ruta>/UnityPlayer.dll
   ```
6. No publicar binarios del juego ni assets. Las pruebas en vivo se coordinan
   con el usuario; en desarrollo solo se analiza código/logs, se compila y se
   empaqueta.

## Licencias de terceros

El código base de UnityRecomp y sus licencias están en
`UnityRecomp/THIRD_PARTY_NOTICES.md` y `UnityRecomp/licenses/`; el lanzador y
las notas de componentes de terceros están en `soporte_vulkan/`. La build
distribuible incluye `licenses/Mesa-LICENSE.txt` (Mesa 26.3.2, MIT + SGI-B-2.0),
`licenses/Microsoft-DirectX-AgilitySDK-LICENSE.txt` y
`LICENSE-CODE.txt` (DirectX 12 Agility SDK 1.618.5), además de SwiftShader y
Vulkan Loader (Apache 2.0) en `LICENCIAS-TERCEROS.txt`.
