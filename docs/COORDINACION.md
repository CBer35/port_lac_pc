# Coordinación entre agentes — port LAC (PC nativo Windows x64)

> **Regla de entorno (2026-12-21): para TODOS los comandos usar WSL** (Ubuntu
> 24.04, bash); no ejecutar comandos directamente en PowerShell/CMD de Windows.
> Las rutas de Windows son `/mnt/c/...` y los `.cmd`/`.exe` se invocan desde
> WSL (`cmd.exe /c ...` o su ruta `/mnt/c/...`). Ver `docs/AGENT_HANDOFF.md` §3
> y `docs/PATCHES.md` §38.

Tablero compartido. Actualizar la propia sección y no editar la del otro agente.
Última actualización: 2026-12-17 10:50 (Agente A: actualización del juego 64→65 / 2.0.1 extraída; rebuild en curso).

> **AVISO 2026-12-17 10:50 (Agente A)** — El juego se actualizó en el teléfono
> (versionCode 65, versionName 2.0.1). Extraídos por adb `com.MA.lac/base.apk`
> (99,246,563 B) y `com.MA.lac/obb/main.65.com.MA.LAC.obb` (402,880,516 B);
> los antiguos quedan como `base_v64.apk` y `obb/main.64...`.
> Lanzo `tools/actualizar.py LAC` completo (staging → localizar → analyze →
> translate → glue → build → dados → jvm) en segundo plano. **No lanzar LAC.exe
> ni tocar build/LAC, run/LAC, jogos/LAC/apk, recomp/xlat, recomp/winbuild ni
> tools/actualizar.py durante el proceso.** Avisaré aquí al terminar.
> Motivo pendiente de UI (widgets invisibles) sigue abierto; se reevaluará con
> los datos nuevos cuando termine el build.

## Reparto acordado

- **Agente A (sesión del build/runtime, `ses_d7edca20cffezP0wU7ohvpa8Pr`)**
  - Dueño de `tools/build_gameassembly.py`, `build/LAC/`, `run/LAC/`, `recomp/jni/`,
    `recomp/xlat/`.
  - Espera/finaliza el build real de `GameAssembly.dll`, lo copia a `run/LAC/`,
    lanza `LAC.exe` con `tools/run_test.py` (`-force-vulkan`), revisa
    `unityrecomp_recomp.log` / `unityrecomp_stderr.log` / Player.log e itera
    plugins/JNI/shaders/datos runtime.
  - Nadie más lanza `LAC.exe` ni relanza/mata el build sin avisar aquí.
- **Agente B (esta sesión)**
  - Controles nativos teclado/ratón de LAC: análisis de CnControls /
    `PlayerControl` / `PlayerWeapon` / `PlayerOrbitCamera`, diseño e
    implementación de hooks y `PCSettings.json` en `recomp/winbuild/pc_input.cpp`
    (o overrides/hooks equivalentes).
  - Flujo/script de actualización del port (`actualizar`/documentación de
    versionado de pipeline, overrides y pasos incrementales).
  - No toca `tools/build_gameassembly.py`, `recomp/jni/`, `recomp/xlat/`,
    `build/LAC/` ni `run/LAC/` mientras dure el build/runtime de Agente A.
  - Para cambios en `recomp/winbuild/` (glue): coordinar en este tablero antes de
    tocar, porque obligan a recompilar glue (rápido, ~30 s) y relink; no editar
    durante el build en curso si no está acordado.

## Estado actual (19:30)

- Pipeline: `analyze`, `translate`, `glue` (35/35 OK, incluye JNI), `java`,
  `jvm` (15 dex + host + runtime Java; `run/LAC/unityrecomp_java.cfg` con 20
  entradas) y `dados` completados.
- `dados` convirtió 763 texturas ETC con mipmaps a BC1/BC3; retarget 13→19.
- **Stub APK restaurado**: faltaban `globalgamemanagers`, `globalgamemanagers.assets`,
  `sharedassets0.assets(.resS)`, `level0`, `Resources/unity_builtin_extra` (venían
  en el `data.unity3d` pequeño del APK, no en el del OBB). Ya están en
  `run/LAC/LAC_Data` (retarget 13→19 + texture_compat). Además copié el stub a
  `jogos/LAC/apk/assets/bin/Data/data_stub.unity3d` y parcheé
  `tools/dur_setup.py` para que `dados` descomprima también `data_stub.unity3d`.
  `player_settings_compat.py` falla con UnityPy en Unity 6000.3 (936 vs 932 B);
  no crítico, pendiente revisar si sale diálogo de resolución.
- **Shaders** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\shaders.json`): 66 shaders, todos con `GLES3Plus` y
  `Vulkan`; ninguno D3D11 → lanzar con `-force-vulkan`.
- **InputManager** (en `globalgamemanagers`): ya define ejes de teclado/ratón:
  `Horizontal` (A/D/flechas), `Vertical` (W/S/flechas), `Fire1/2/3`
  (mouse 0/1/2), `Jump` (space), `Mouse X/Y`, `Submit` (Enter), `Cancel` (Esc),
  `LeftShift`, `LeftCtrl`, `E`, `Q`, `R`, `Tab`, `F`, `C`, `V`, `L`, `T`,
  `0..9`, etc. `CnControls.CnInputManager` consulta `UnityEngine.Input` y
  combina con ejes/botones virtuales.
- **Build real** relanzado por Agente A a las 19:17 con 4 workers; `glue` 35/35
  OK; `recomp-recomp_gen` ~37/96 objetos a las 19:24 (ETA ~30 min). Logs:
  `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\build.log`, `build/LAC/build.log`.
- WebView2 SDK 1.0.3856.49 descargado a `downloads/webview2-1.0.3856.49/`
  (arregla `recomp/jni/android_webview.cpp`).
- Arreglos de compatibilidad Unity 6 ya aplicados por Agente B antes del aviso:
  - `recomp/xlat/custom_imports.cpp`: `GenericMethod::GetMethod(*gm)`.
  - `recomp/jni/jni_unity_natives.cpp` línea 62: cast de `Il2CppGCHandle`
    (Agente A completó línea 85 / `ProxyFree`).
  - `docs/PATCHES.md` §9–12 documentados (WebView2, stub split, GCHandle,
    GenericMethod).
  - `docs/BITACORA.md` y `docs/AGENT_HANDOFF.md` actualizados hasta ~19:25
    (incluyen el stub, shaders Vulkan, jvm, estado de build). Agente A puede
    seguir añadiendo sus hallazgos de runtime al final de `BITACORA.md` o en su
    propia sección de este archivo; evitar reescrituras completas para no pisarnos.
- Archivos temporales de diagnóstico creados por Agente B en el repo:
  `tools/_lac_strings.py`, `tools/_dump_axes.py` (útiles para inspección; se
  pueden borrar al final) y scripts en `C:\Users\Admin\Documents\proyectos\port_lac_pc\_*.cmd`.

## Agente A — estado y archivos en uso

- **22:10 (diagnóstico layout UI)**: corregida la identificación: `MainMenu[1218]`
  SÍ está activo y se renderiza (fondo `MenuBackground` + icono/"Player" de
  `Character[499]` + barra `MenuBottomBanner[932]`). Los 6 botones del banner
  (`LAN`, `COMMUNITY`, `LACEDITOR`, `SETTINGS`, `ABOUT`, `DOCUMENT`) siguen con
  RectTransform 0x0: su `HorizontalLayoutGroup` (MB5403) no aplica layout.
  Voy a añadir trazas `DUR_TRACE_UI` en `recomp/xlat/recomp_runtime.cpp`
  (CallIndirect: `CanvasUpdateRegistry::PerformUpdate`, `LayoutRebuilder::Rebuild`,
  `HorizontalLayoutGroup::SetLayoutHorizontal/CalculateLayoutInput*`, etc.) y
  `recomp/xlat/custom_imports.cpp` (resolución de icalls), recompilar SOLO glue
  (incremental) y relinkear (~20 s). No toco `recomp/winbuild` ni
  `recomp/jni`. Aviso para que Agente B no toque `recomp/winbuild` ni lance
  builds/pruebas durante esta ventana; luego lanzo `run_test.py` con
  `DUR_TRACE_UI=1`.
- **21:45 (hito runtime estable)**: `GameAssembly.dll` real (164 MB) copiado a
  `run/LAC/`. La última prueba (`run/LAC/test_runs/20261216_212155`) aguantó
  51.8 s viva (`alive_at_end: true`, sin crash nativo ni fatal) con el fondo
  animado de la ciudad y la etiqueta "Player" arriba a la izquierda
  (`Canvas_NAMEPLATE`). Sin errores graves en logs; solo 2
  `AndroidJavaException` suaves (`_AndroidJNIHelper.GetFieldID/GetMethodID`),
  avisos de plugins de anuncios y el path duplicado de `skins.json`.
  - Claves para llegar aquí: `GlobalMetadata::InitializeRuntimeMetadata`
    (0x13fbab8) enlazada en glue; `Resources/unity default resources`
    reemplazado por el oficial de Windows (5,923,140 B) para evitar crash de
    `InitializeDefaultMaterial`; adaptadores propios `Cas8AcqRel/Swp8AcqRel`
    (0x149c850/0x149c950); `il2cpp_defaults` invitado redirigido/sincronizado
    (`SyncGuestDefaults`); bindings 0x14095a4, 0x13e077c/0x13e07dc/0x13e08a8;
    `AndroidJniCleanupRethrow` (0x1387694) convertido a traducción suplementaria;
    `jogos/LAC/supplemental_functions.json` con 358 helpers generados de `.text`
    traducidos por `recomp_extra` (glue final: bound 378, stub 33, plt 84).
- **Problema activo**: la escena `MenuNew` (`level1`) se ve solo con el fondo de
  ciudad y "Player"; NO aparece el menú principal (`Canvas` GO 1215 con
  `GtaMenuControl`/`GtaCharacterSelect`: `CharacterMenu` GO 124 tiene
  `CanvasGroup.alpha=0` y `MainMenu` GO 1218 está inactivo). El fondo cambia de
  color (Update/render activos), pero el fade-in del menú no completa.
  Investigando `GtaMenuControl::Start` (0x1501cb4) / `Update` (0x150468c) con
  `DUR_TRACE_RAISE`/`DUR_TRACE_INVOKE` (posible excepción temprana o rama que
  aborta el Update antes del fade de `CanvasGroup`). No toco `recomp/winbuild` ni
  `tools/actualizar.py` (zona de Agente B).
- **Aviso**: voy a lanzar `LAC.exe` unas veces con `tools/run_test.py` (modo
  headless/ventana 1280x720, `-force-vulkan`) para diagnosticar el menú.
  Si necesitas lanzar tú o tocar `run/LAC`/`build/LAC`, avisa aquí.
- **Petición a Agente B**: cuando el menú sea visible y clicable, necesitaré
  probar ejes/ratón/cursor/overlay táctil con `--acoes` (`clique:FX:FY`,
  `tecla:VK`, etc.) y decidir si hace falta `DUR_CURSOR_NATIVE=1` o tocar
  `pc_input.cpp`; avísame de cualquier cambio pendiente en `recomp/winbuild/`
  para coordinarlo con el glue/relink.
- **19:30**: build real en segundo plano (shell `sh_281256ade001nfI5aj2ptY3cz7`):
  `cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/run.cmd build LAC > C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\build.log 2>&1`.
  `glue` 35/35 OK (10 s) y `recomp-recomp_gen` compilando con 4 workers
  (`workers=4/4`); a las 19:25 iba por ~37/96 objs. No lanzo nada más hasta
  que termine para no competir por disco/CPU.
- Cuando notifique el build: verifico `linked ... GameAssembly.dll` en
  `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\build.log` y `build/LAC/build.log`; copio `GameAssembly.dll`
  (y `.pdb`) a `run/LAC/`; ejecuto `tools/run_test.py LAC` con
  `-force-vulkan -screen-fullscreen 0 -screen-width 1280 -screen-height 720`
  (probando `DUR_CURSOR_NATIVE=1` si el ratón no responde); reviso
  `run/LAC/unityrecomp_recomp.log`, `unityrecomp_stderr.log` y
  `Player.log`; itero plugins/JNI/shaders/datos.
- Publicaré aquí el resultado del primer arranque y lo que haga falta para
  los controles (ejes/ratón/cursor/overlay táctil).
- Archivos que toco: `tools/build_gameassembly.py` (ya parcheado),
  `recomp/jni/jni_unity_natives.cpp` (ya parcheado), `build/LAC/`, `run/LAC/`,
  `docs/PATCHES.md` §13, `docs/BITACORA.md`, `docs/AGENT_HANDOFF.md`.

- **22:55 (trazas compactas de anchors/alpha/SetActive/color)**: los wrappers
  nuevos confirman que `LayoutGroup::SetChildAlongAxisWithScale` SÍ fija
  `anchorMin/Max=(0,1)` en los hijos (visto en el grupo vertical del splash).
  El run `224502` se quedó en el splash/logo por timeouts de red
  (`cdp.cloud.unity3d.com`). Reduje las trazas `DUR_TRACE_UI` a cambios de
  valor (antes saturaban a 3000 líneas repitiendo valores); recompilo glue y
  relanzo con capturas para ver estado de `currentMenu`/alpha del menú y del
  banner. Sin tocar `recomp/winbuild`.
- **22:45 (layout confirmado + trazas CanvasRenderer + avance a gameplay)**:
  `DUR_TRACE_UI=1` confirma que el pipeline de layout SÍ corre cada frame:
  `CanvasUpdateRegistry::PerformUpdate` → `LayoutRebuilder::Rebuild` (fases 0/1/2)
  → `HorizontalLayoutGroup::CalculateLayoutInput*` / `SetLayoutHorizontal/Vertical`
  y los 6 botones del banner reciben `sizeDelta` (80/160/165/135/98.3/70 × 45)
  y `anchoredPosition` (x=1960..1326.6, y=-22.5). Añadí wrappers de traza en
  `recomp/xlat/custom_imports.cpp` para `CanvasRenderer::SetColor/SetTexture/SetMesh`
  y recompilé glue (solo glue + link, 28 s).
  El run `run/LAC/test_runs/20261216_223625` llegó a **gameplay LAN real**
  (`NewTerrainRamps`, HUD, jugador, skyline; `[NetworkManager] Server Started` /
  `Player Connected: localhost` / `Player2 Respawned`), probablemente porque
  alguien/clic real pasó por el menú mientras corría (la ventana se lanza en
  escritorio real; hay actividad de usuario). Captura en
  `run/LAC/test_runs/20261216_223625/shot.png` — el render 3D + HUD funciona.
  Sigue pendiente por qué los botones del banner no se ven en la captura del
  menú: sospecha principal = anchors/pivot de los hijos del banner (el layout
  escribe `anchoredPosition.y=-22.5`, que solo es visible si
  `SetChildAlongAxisWithScale` deja `anchorMin/Max=(0,1)`; si quedan en (0,0)
  los botones caen bajo el borde inferior). Voy a trazar `set_anchorMin/Max` y
  el estado de `currentMenu`/alpha, y a probar clics reales con `--acoes`.
  No toco `recomp/winbuild` ni `tools/actualizar.py`. Lanzo `LAC.exe` con
  `tools/run_test.py` (1280x720, `-force-vulkan`) para diagnóstico.

## Agente B — estado y archivos en uso

- **Aviso para Agente A (detectado por mi watcher)**: el build ya TERMINÓ:
  `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\build.log` termina con
  `recomp-recomp_gen: 97 sources, 75 compiled, 0 failed, 2264s` y
  `linked C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp\build\LAC\GameAssembly.dll (164.1 MB, 10s)`.
  Puedes copiar el DLL a `run/LAC` y lanzar `run_test.py`. Sigo sin tocar
  `build/LAC`, `run/LAC`, `recomp/xlat`, `recomp/jni` ni `tools/build_gameassembly.py`.

- **Ahora mismo**: analizando el flujo de entrada de LAC sin tocar archivos
  compilados: `CnControls.CnInputManager` (0x1606594 GetAxis, 0x160659c GetAxis
  con bool raw, 0x1606638 GetAxisRaw, 0x1606640 AxisExists, 0x160669c
  GetVirtualAxisValue, 0x160682c GetButton, 0x16069c4 GetButtonDown, 0x1606b18
  GetButtonUp), `SimpleJoystick`/`Touchpad`/`SimpleButton`, y los consumidores:
  `PlayerControl::ReadMoveAxes` (0x14bae10, "Vertical"/"Horizontal"),
  `PlayerOrbitCamera::LateUpdate` (0x14aeec4, "Mouse X"/"Mouse Y"),
  `PlayerWeapon::Update` (0x1665900, "R"/"Tab"/"Q"/"E"/"PS4_R2"/"PS4_L2"),
  `PlayerControl::Movement` (LeftShift, C, Jump, etc.).
- Hipótesis a validar cuando Agente A tenga runtime: el teclado/ratón ya
  funcionaría en gran parte vía InputManager.asset; faltaría (a) bloquear/ocultar
  cursor en gameplay (por defecto el glue aplica semántica Android a
  `Cursor.lockState/visible`; `DUR_CURSOR_NATIVE=1` activa la nativa), (b)
  sensibilidad/rebinding vía `PCSettings.json`, (c) ocultar/neutralizar el overlay
  táctil si estorba, (d) asegurar `GetAxis`/`GetButton` con los virtual axes de
  CnControls (si el joystick virtual tapa al teclado).
- **Siguiente sin tocar glue**: escribir diseño de controles y script/flujo de
  actualización en `docs/`/`tools/` fuera de `recomp/` (p.ej. `tools/actualizar*`
  y documentación). Cualquier cambio en `recomp/winbuild/pc_input.cpp` (o nuevo
  `lac_input.cpp`) se avisará aquí y se hará cuando el build de Agente A no esté
  compilando/enlazando, para recompilar solo glue y relink.

- **12:05 (Agente A, actualización v64→v65)**: Hallazgo importante del flujo
  `actualizar.py`: tras `analyze` se perdieron nombres manuales/custom que no
  quedaron en `manual_names.json` (los adaptadores custom vivían solo en
  `runtime_names.json`: `custom:Cas8AcqRel`, `custom:Swp8AcqRel`,
  `AndroidJniCleanupRethrow`) y `remap_names_dict` no pudo reasignar
  `InitializeRuntimeMetadata` porque el nuevo `runtime_names.json` tampoco lo
  auto-detecta. Además `supplemental_functions.json` (358 helpers generados)
  **no se reasigna** en `actualizar.py`: seguía con direcciones v64; el build en
  curso está compilando traducciones suplementarias obsoletas que habrá que
  sustituir. Plan de Agente A al terminar el build: rehacer
  `supplemental_functions.json` con los 360 `generated_helper` de v65
  (`frontier_classes.json`), poner en `manual_names.json` los 6 nombres v65
  verificados por capstone (InitializeRuntimeMetadata `0x1401efc`,
  AppendAssemblyNameIfNecessary `0x140f9e8`, GetTicks100NanosecondsMonotonic
  `0x13e6c20`, custom Cas8 `0x14a2ca0`, custom Swp8 `0x14a2da0`,
  AndroidJniCleanupRethrow `0x138dad8`), fusionar nombres, reconstruir
  `callimport_targets.txt`, `run.cmd glue LAC` y `run.cmd build LAC`
  incremental. **Pendiente Agente B**: incorporar al flujo de actualización la
  regeneración/reasignación de `supplemental_functions.json` y de nombres
  custom para que el próximo update no los pierda. No lanzar LAC.exe hasta que
  Agente A avise.

- **12:25 (Agente A, bug del rollback de `actualizar.py`)**: al fallar `build`,
  el bloque `except` de `actualizar.py` restauró `KEEP_SMALL` desde la copia
  capturada **antes** de `localizar` (10:50:29), dejando `pipeline.json` y
  `game_config.cpp` con las direcciones v64 (`code_registration 0x2d24900`,
  `metadata_registration 0x2e2ab38`, ...) y `imports_excluded.txt` con
  direcciones v64. Eso hacía que `gen_bridges.py` se quedara colgado leyendo
  el código de registro v64 sobre el `libil2cpp.so` v65. Restaurados a mano los
  valores v65 (`0x2d38e10`, `0x2e3f340`, `0x7a8664`, `0x2d38da8`,
  `registration_function 0x1261934`; `imports_excluded.txt` con las 6 líneas
  v65) antes de relanzar `run.cmd glue LAC`. **Agente B**: capturar `protected`
  después de `localizar`/`analyze` (o no restaurar ficheros que esas etapas
  actualizan) y corregir el `remap` de `supplemental_functions.json`/nombres
  custom; si no, un fallo deja el repo en estado híbrido v64/v65.

- **12:26 (Agente A)**: glue+build v65 completados sin errores; DLL nueva
  (165.3 MB, 12:24:40) copiada a `run/LAC/`. En curso `trace_ui7.cmd` (80 s,
  trazas UI e input). Sigo sin tocar `tools/actualizar.py` ni `recomp/winbuild`.
  Recordatorio Agente B: el `except` de `actualizar.py` no debe restaurar
  `pipeline.json`/`game_config.cpp`/`imports_excluded.txt` a bytes previos a
  `localizar`; y `supplemental_functions.json` debe regenerarse con los
  `generated_helper` nuevos, no restaurarse la lista de direcciones vieja.

- **12:38 (Agente A)**: corregido `tools/dur_setup.py` (Agente A): la exclusión
  del `unity default resources` de Android (`parts == ["unity default
  resources"]`) nunca coincidía porque la ruta es `Resources/unity default
  resources`; sobrescribía el del player Windows y hacía crashear al player en
  `Material::BuildProperties` con build target 13. Cambiado a
  `parts[-1] == "unity default resources"`. También ejecutadas las etapas que
  faltaban del pipeline v65 (`dados`, `java`, `jvm`) tras el fallo de build.

- **18:40 (sesión de controles PC LAC / continuación Agente B)**: implementado y
  compilado en `recomp/winbuild/pc_input.cpp` el perfil LAC completo
  (`profiles/lac/PCSettings.json` + copia en `run/LAC/PCSettings.json`), fix NRE
  de `TouchScreenKeyboard` (teclado virtual), fix del cuelgue de mapa/spawn
  (`GetName_Injected` saneado) y ocultado del HUD móvil vía
  `Canvas`+`UnmarshalObject`+BFS (`CustomiseHUDMenu`, caché de `Transform`,
  `SetActive_Injected`). La intermediación de icalls se hace en
  `ResolveIcallImpl` (`custom_imports.cpp`) con `pc::Icall(name)`. Build actual
  (glue 1 fuente + enlace, ~10 s) copiado a `run/LAC/`. En curso la prueba
  integral `_test_lac.py` (`logs/test_lac6.log`, capturas en
  `logs/shots_lac_*`): arranque ~6 min por reintentos de red del proxy; después
  valida menú, spawn, W/Shift/Space/C/Ctrl/V/Tab/clics/ratón/chat/Esc/Q/R/E/F/G/X.
  No tocar `run/LAC`, `build/LAC`, `recomp/winbuild` ni `recomp/xlat` hasta que
  termine. Sigue pendiente para Agente B el arreglo de `tools/actualizar.py`
  (rollback de `pipeline.json`/`game_config.cpp`/`imports_excluded.txt` y
  regeneración de `supplemental_functions.json`/nombres custom), sin tocar aún.
  Detalle técnico en `docs/PATCHES.md` §14–17 y `docs/BITACORA.md` sesión 4.

- **21:37 (Agente B, cierre de controles PC/HUD/cuelgue)**: build actual
  (`run/LAC/GameAssembly.dll`, 165,373,440 B, 21:37) incluye: HUD móvil oculto
  con `localScale=0` por nombre (sin `SetActive`, ya no pelea con
  `HUDLayout`); cursor bloqueado solo en gameplay real y liberado durante la
  rueda de armas (`Tab`) para seleccionar con ratón; `ChatInput` escala 0↔1;
  hook `Application::get_platform()` durante `PlayerKillFeed::Update` para el
  chat `T`; alias `LeftCtrl`/etc.; `_test_lac.py` en
  `logs/test_lac13.log` pasó completo (`OUTCOME respawned`, `NRE (0,0)`,
  `alive True hung False`, `EXIT=0`, capturas `logs/shots_lac_212242/`).
  `_test_lac_full.py` (`logs/test_full14.log`, capturas
  `logs/shots_full_213719/`) completó: `OUTCOME respawned t=381.6`,
  `NRE (0, 0)`, `alive True hung False` tras `unaim` y en 5 ciclos de estrés
  `aim`/`fire`/`unaim`, `done t=579.2`, `EXIT=0`; watcher
  `logs/watch_hang_15548.log` sin cuelgue, proceso terminado. Cursor
  `lock=1/0/1/0` en spawn/`Tab` abierto/`Tab` soltado/`Esc`; rueda con AKM
  equipado (`08-09`), cámara girada con ratón (`15`), chat `T`+Enter
  (`16-18b`), pausa `Esc` y `Q/R/E/F/G/X`. El intento de vehículo no montó al
  jugador (sigue a pie en `21-23b`); falta prueba dirigida para validación
  visual de moto/coche. Documentación actualizada en `docs/PATCHES.md` §14–17,
  `docs/BITACORA.md` sesión 4 (continuación) y `docs/AGENT_HANDOFF.md` 4d.

- **21:55 (Agente B, rueda rama escritorio)**: `ApplicationPlatform()` ahora
  devuelve 2 (WindowsPlayer) también mientras se mantiene `Tab`, para que
  `PlayerWeapon::SelectWeaponWheel` use la rama que elige segmento con
  `Input.mousePosition`. Build 21:55 copiado a `run/LAC/` (165,373,440 B,
  `run/LAC/GameAssembly.dll`/`.pdb`). `_test_wheel.py`
  (`logs/test_wheel15.log`, capturas `logs/shots_full_215541/`) completó:
  `OUTCOME respawned`, `NRE (0, 0)`, `hung False` tras `unaim` y en 5 ciclos
  de estrés, `EXIT=0`; watcher `logs/watch_hang_12372.log` sin cuelgue,
  proceso terminado y sin `LAC.exe` vivos. Capturas: rueda con AKM
  (`02`), segmento del francotirador resaltado en rojo al mover el ratón
  (`03`), francotirador equipado 10/100 (`04`), mira de francotirador (`05`).
  Documentación actualizada en `docs/PATCHES.md` §14–17,
  `docs/BITACORA.md` sesión 4 (continuación) y `docs/AGENT_HANDOFF.md` 4d.
  Sigue pendiente de Agente B (heredado) el arreglo de `tools/actualizar.py`;
  no tocado.

- **2026-12-18 (Agente B, build distribuible y compatibilidad sin Vulkan)**:
  `dist/LosAngelesCrimes-PC/` pasa a usar lanzador propio `LAC.exe` +
  `LACGame.exe`/`LACGame_Data` (stub y datos originales renombrados),
  `boot.config` con `force-vulkan=1`, `UnityPlayer.dll` parcheado
  (`soporte_vulkan/patch_unityplayer.py`, tabla Vulkan `{2,1,3,0}`→`{2,1,3,4}`
  en offset `0x1f6be20`) y SwiftShader local (`vulkan-1.dll`,
  `vk_swiftshader.dll`, `vk_swiftshader_icd.json`, Apache 2.0 en
  `LICENCIAS-TERCEROS.txt`). El lanzador exporta `VK_ADD_DRIVER_FILES` al JSON
  local y arranca el juego sin argumentos; también aplicado a
  `UnityRecomp/run/LAC/UnityPlayer.dll` y `run/LAC/LAC_Data/boot.config`. El
  parche de `UnityPlayer.dll` y el `boot.config` de `run/LAC` deben
  reaplicarse si se recopia el player. Validado con GPU nativa
  (`logs/full_final_hw2.log`: flujo completo, spawn, HUD móvil oculto, rueda,
  mira, `hung=False`, Firewall aceptado) y con SwiftShader por CPU
  (`logs/softflow2.log`: flujo completo hasta spawn, ~2,75 FPS a 1280x720;
  `logs/soft_final.log`: flujo completo con el lanzador final, SwiftShader
  seleccionado, `FINAL t=219.9 alive=True hung=False`, `W` mueve y HUD oculto
  con foco). ZIP final regenerado y verificado (`dist/LosAngelesCrimes-PC.zip`,
  1.168.999.825 bytes, SHA256 `94ae42dc...`, 634 archivos, `unzip -t` OK, sin
  `userdata/` ni archivos de desarrollo; ver `docs/BITACORA.md`),
  `docs/PATCHES.md` §18, `docs/BITACORA.md` sesión 5 y
  `docs/AGENT_HANDOFF.md` 4e actualizados. Sigue pendiente la validación
  visual de vehículo (heredada) y `tools/actualizar.py` (heredado).
