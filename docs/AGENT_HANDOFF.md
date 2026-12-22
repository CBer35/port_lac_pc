# Handoff para un agente nuevo — Port nativo de Los Angeles Crimes (LAC) a Windows x64

> Última actualización: 2026-12-21 (sesión 18: T24 GLES/Mesa-D3D12 confirmado
> en vivo y snapshot; T25 botones minimizar/maximizar/cerrar de la barra de
> título; ver §4q y §4r). Las sesiones 12–17 (T16–T24) están en §4l–§4q.
> Si algo no coincide con el estado real de los archivos, prevalece el estado de
> los archivos y `docs/BITACORA.md`.
> Las secciones 4–4h describen el historial de las sesiones 1–8; para el estado
> vigente ver **4i** y `docs/PATCHES.md` §22.

> **Regla de entorno (obligatoria desde 2026-12-21): TODOS los comandos de
> este proyecto se ejecutan desde WSL (Ubuntu 24.04, bash), no desde
> PowerShell/CMD de Windows.** Las rutas de Windows se acceden como
> `/mnt/c/...`; los scripts y ejecutables de Windows (`.cmd`, `.exe`, `LAC.exe`,
> `git.exe`, etc.) se invocan desde WSL con su ruta `/mnt/c/...` o mediante
> `cmd.exe /c ...` cuando haga falta el entorno Windows (p. ej. `env.cmd`). Ver
> §3 («Entorno y rutas») y `docs/PATCHES.md` §38.

## 1. Qué se está haciendo

Portar el juego Android **Los Angeles Crimes** (`com.MA.LAC`, de Mohammad Alizadeh /
RAIN CITY STUDIO) a **Windows x86_64 nativo**, sin emulador de Android ni capa de emulación,
reutilizando los assets originales (APK + OBB) y la lógica original del juego, con rendimiento
decente en el PC del usuario, y de forma **mantenible/actualizable** cuando el juego saque
nuevas versiones.

Enfoque elegido: **recompilación estática** de `libil2cpp.so` (ARM64 → C++ → x86_64) para generar
un `GameAssembly.dll` que carga el **reproductor oficial de Unity para Windows** de la misma
versión (`6000.3.18f1`), usando el proyecto open-source **UnityRecomp**
(https://github.com/UnityRecomp/UnityRecomp). Después se añaden controles nativos de
teclado/ratón y se corrigen plugins/shaders/datos específicos del juego.

## 2. Instrucciones del usuario (resumen literal de lo pedido)

- Port nativo a Windows x64 (sin emuladores ni capas de emulación), ARM64→x86_64.
- Reutilizar assets (OBB) y lógica original; debe ser el mismo juego.
- Rendimiento decente en el PC del usuario.
- Investigar antes de improvisar: ports previos de Unity Android→Windows, métodos de
  recompilación con IA, repos open-source bien documentados; comprobar si LAC ya estaba porteado.
- Usar herramientas/repos open-source existentes (no de memoria); documentar el proceso.
- El resultado debe quedar **editable y actualizable**: si el juego se actualiza, poder
  incorporar cambios sin rehacer todo desde cero; código fácil de editar/descompilar.
- **Ir documentando las cosas importantes** y mantener un handoff para un agente nuevo
  (esta carpeta `docs/`).
- Responder al usuario **en español**.

Restricciones prácticas derivadas:
- No publicar archivos del juego; todo se queda local.
- El usuario posee su copia del juego en su teléfono.
- Evitar tocar/revertir anti-cheat si apareciera algo así; documentar bloqueos con honestidad.

## 3. Entorno y rutas

### Windows
- PC: Intel Core i5-7300U (4 hilos), 16 GB RAM, GPU Intel HD 620, C: ~250 GB (quedan ~21 GB libres),
  Y: share `\\172.16.20.101\nginx_dl` (~32 GB libres), Z: share `\\172.16.20.102\Archivos`
  (~750 GB libres; no montable en WSL sin admin, pero Windows sí lo ve).
- **WSL: Ubuntu 24.04 (sin sudo). Todos los comandos del proyecto se ejecutan desde WSL (bash), para TODOS los comandos usar WSL; nunca directamente en PowerShell/CMD.** Los repos de investigación están en `/tmp/opencode/`.
- **Raíz de trabajo del port (Windows, ruta corta): `C:\Users\Admin\Documents\proyectos\port_lac_pc` = `/mnt/c/Users/Admin/Documents/proyectos/port_lac_pc` en WSL.**
  - `C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp\` — checkout de UnityRecomp (copia de `/tmp/opencode/UnityRecomp`).
  - `C:\Users\Admin\Documents\proyectos\port_lac_pc\deps\ndk\android-ndk-r27c\` — Android NDK r27c Windows (zip en `C:\Users\Admin\Documents\proyectos\port_lac_pc\deps\`).
  - `C:\Users\Admin\Documents\proyectos\port_lac_pc\env.cmd` — define `ANDROID_NDK_HOME`, `ANDROID_NDK_ROOT`, `UNITYRECOMP_MSYS2_BIN`,
    y añade `C:\msys64\ucrt64\bin` y el NDK al PATH.
  - `C:\Users\Admin\Documents\proyectos\port_lac_pc\run.cmd` — hace `call C:\Users\Admin\Documents\proyectos\port_lac_pc\env.cmd`, `cd /d C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp` y `call dur.bat %*`.
    Uso desde WSL: `cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/run.cmd <comando> LAC ...`
  - `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\` — logs de etapas (p. ej. `analyze.log`).
  - `C:\Users\Admin\Documents\proyectos\port_lac_pc\msys_setup.cmd` — script usado para instalar paquetes MSYS2 UCRT64.

### Herramientas instaladas / encontradas
- **Python 3.12.10** (usuario): `C:\Users\Admin\AppData\Local\Programs\Python\Python312\python.exe`.
  El venv de UnityRecomp (`C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp\.venv`) se creó con este Python.
- **MSYS2**: `C:\msys64` con `mingw-w64-ucrt-x86_64-clang` y `mingw-w64-ucrt-x86_64-binutils`
  (`clang-cl.exe`, `c++filt.exe`, `objdump.exe` en `C:\msys64\ucrt64\bin`).
- **Android NDK r27c** (Windows) en `C:\Users\Admin\Documents\proyectos\port_lac_pc\deps\ndk\android-ndk-r27c` (clang 18.0.3).
- **JDK 21**: UnityRecomp encontró `Z:\programas\android crear aplicaciones\jdk\jdk-21.0.13.1+2`
  y lo usa (descargas Maven/JARs ya hechas en `C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp\downloads`).
- **Visual Studio Build Tools 2022**: `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools`,
  MSVC 14.44.35207 x64 (`cl.exe`, `ml64.exe`), CMake y Ninja incluidos.
  Windows Kits 10.0.26100.0 con headers C++/WinRT. `vsenv.cmd` los localiza con vswhere.
- **Unity 6000.3.18f1**: descargada de CDN oficial (MD5 OK) y extraída por UnityRecomp en
  `C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp\unity\6000.3.18f1\`:
  - `editor_data\il2cpp\libil2cpp` + `external` (1764 archivos; 7 archivos de `libil2cpp`
    vienen a 0 bytes en el instalador oficial, ver Notas).
  - `windowsstandalonesupport\Variations\win64_player_nondevelopment_il2cpp` (+ dev, win32, mono).
  - Instaladores en `C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp\downloads\unity\6000.3.18f1\` (4.17 GB editor + 250 MB
    módulo Windows IL2CPP). Se pueden borrar si hace falta espacio, pero se re-descargarían.
- Git no está en Windows (sí en WSL); no parece necesario para el pipeline.
- 7-Zip en `C:\Program Files\7-Zip\7z.exe`.

### Entrada del juego
- Original extraído del teléfono (Infinix X688B, adb en
  `C:\Users\Admin\Desktop\programas portables\scrcpy-win64-v5.0.1\adb.exe`):
  - `com.MA.lac/base.apk` (99,173,242 B)
  - `com.MA.lac/obb/main.64.com.MA.LAC.obb` (402,438,061 B)
- APK: Unity `6000.3.18f1`, changeset `5ebeb53e4c07`, IL2CPP ARM64 (v8a), metadata IL2CPP v39
  sin cifrar (`global-metadata.dat` 6,865,384 B), `libil2cpp.so` 50.8 MB, `libunity.so` 28.6 MB.
  Libs nativas extra: `lib_burst_generated.so`, `libapminsighta/b.so`,
  `libapplovin-native-crash-reporter.so`, `libbuffer_pgl.so`, `libfile_lock_pgl.so`, `libnms.so`,
  `libpglarmor.so`, `libtacrashclone*.so`, `libtt_ugen_layout.so`, `libunitycoherencenative.so`.
- OBB: contiene `assets/bin/Data/data.unity3d` (346 MB, bundle UnityFS 8 construido con
  6000.3.18f1; el APK trae un stub de 2.3 MB), `resources.resource` (28 MB),
  `sharedassets1..10.resource`, `UnityServicesProjectConfiguration.json`, `unity_obb_guid`.
- **Ya se extrajo el contenido del OBB dentro de `C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp\jogos\LAC\apk\assets\`**
  (sobrescribiendo `data.unity3d` con el del OBB; el stub original está en
  `jogos\LAC_apk_stub_data.unity3d`). Así `dur.bat dados` empaqueta los datos completos.

## 4. Estado al cierre de la sesión 1 (histórico)

### Hecho
- Investigación de antecedentes (ver `docs/INVESTIGACION.md`): no existe port de LAC; elegido UnityRecomp.
- Toolchain instalada y verificada (Python 3.12 + venv, MSYS2 UCRT64 clang/binutils, NDK r27c,
  JDK 21, MSVC x64, Unity 6000.3.18f1 fuentes + player Windows IL2CPP).
- `dur.bat novo LAC ...`: OK. `jogos/LAC/verificacao.json` sin bloqueos (metadata 39, sección
  `il2cpp` presente, Unity 6000.3.18f1).
- `dur.bat unity LAC`: OK (extracción sólida NSIS funcionó con el código actual de
  `nsis_extract.py`, que ya trae `SolidStream`).
- Parche en `tools/il2cpp_layouts.py` para derivar el layout v39 de Unity 6000.3
  (`SerializedIndexSizes` sin inicializadores): layout v39, 31 tablas, 12 bytes/entrada, sin problemas.
- `dur.bat localizar LAC`: OK. `pipeline.json` generado:
  - `code_registration` 0x2d24900, `metadata_registration` 0x2e2ab38,
    `codegen_options` 0x7a62a4, `registration_function` 0x125b950, `wrapper_typeinfo` 0x2d24898.
  - `libil2cpp.so`: 173,708 funciones (49,611 `.text` + 124,097 sección `il2cpp`),
    6,123 funciones con landing pads / 54,360 call sites.
- **En curso al escribir esto**: `cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/run.cmd analyze LAC > C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\analyze.log`
  lanzado en background. Consume NDK/MSYS2 para construir la referencia ARM64 de libil2cpp y
  emparejar nombres de runtime; luego `icall_names`, etc. Revisar `logs/analyze.log` y
  `jogos/LAC/frontier.json`, `runtime_names.json`, `interface.json`, `methods.json`.

### Pendiente (orden previsto)
1. Terminar/verificar `analyze LAC` (puede tardar bastante: compila libil2cpp de referencia).
2. `dur.bat translate LAC` (genera C++ en `build/LAC/recomp_gen`, ~cientos de MB).
3. `dur.bat glue LAC` (necesita MSVC + clang-cl + c++filt; genera bridges e imports).
4. `dur.bat build LAC` (compila `build/LAC/GameAssembly.dll`; vigilar espacio en C:).
5. `dur.bat dados LAC` (copia player Windows, descomprime `data.unity3d`, retargetea bundles
   Android→StandaloneWindows64=19, convierte texturas ETC con mipmaps, StreamingAssets).
   - Revisar shaders con `tools/shader_inventory.py` y `tools/asset_compat.py`; Unity 6 Windows
     no tiene GLES: probablemente usar `-force-vulkan` si hay SPIR-V, o convertir shaders.
6. `dur.bat java LAC` y `dur.bat jvm LAC` (capa JVM/Android; Ads/Play Games pueden requerir
   stubs o desactivación vía configuración del juego, no tocar anti-cheat).
7. Ejecutar `run/LAC/LAC.exe`, revisar `unityrecomp.log`/`unityrecomp_stderr.log`, iterar
   (plugins nativos faltantes, JNI, shaders, texturas, datos).
8. Añadir controles nativos teclado/ratón (ver `recomp/winbuild/pc_input.cpp`,
   `recomp/native/android_input_map.h`, y ports como MarbleKnightsRecompiled/Among Us).
9. Optimizar rendimiento (compilación, carga, render), empaquetar/launcher y documentar.
10. Preparar flujo de actualización: guardar overrides (`pipeline.json`, `manual_names.json`,
    `supplemental_functions.json`, `imports_excluded.txt`) y scripts para re-diferenciar
    APK/OBB nuevos sin rehacer todo.

## 4b. Estado actual (sesión 2, 2026-12-16)

### Hecho en la sesión 2
- **`analyze LAC` completado** (`EXIT=0`, log `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\analyze.log`):
  - `elf_functions`: 173,708 funciones (49,611 `.text` + 124,097 `il2cpp`), LSDA en 6,123.
  - `il2cpp_metadata` (v39): 52,525 métodos con código, 15 wrappers reverse P/Invoke.
  - `generated_set`: 124,097 función generada; 38,622 en `.text`
    (`reverse_pinvoke` 15, `generic_adjustor` 13,169, `invoker` 14,673,
    `unresolved_call` 4,573, `interop` 1,998, `adjustor` 4,194).
  - `elf_interface`: 6,807,853 instrucciones; 4,556 funciones runtime con dirección
    tomada; 5,998 targets externos (5,937 `.text` + 61 `.plt`); 4,555 address-taken
    añadidas al código generado.
  - `build_ref_arm64`: 314 fuentes, 0 fallos (NDK r27c Windows, `build/ref_arm64_6000.3.18f1`).
  - `match_runtime_elf`: 4,644 funciones de referencia; 1,420 emparejadas;
    interface targets nombrados 156/5,937 (llamadas cubiertas 280,352/522,896).
  - `icall_names`: 292 implementaciones nombradas (115 sustituyeron conjetura de
    call-graph), tabla con 650 entradas.
  - `runtime_frontier`: 309 PLT propios; `translate` 752 funciones, frontera 766
    (376 nombradas, 390 sin nombre); libc usada: `free malloc memcpy memmove memset modf
    posix_memalign strchr strcpy strlen vsnprintf`.
- **`translate LAC` completado** (`EXIT=0`, log `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\translate.log`):
  - 168,026 funciones, 6,905,317 instrucciones, 168,026 totalmente traducidas;
    86 stubs erratum 843419 encontrados, 85 pliegues; 5 call sites nativos sin firma
    (icalls no resueltos, ver `unsupported` en `arm64_recomp.py`).
  - 96 archivos `build/LAC/recomp_gen/recomp_000..095.cpp` (~678 MB) + `recomp_table.cpp`.
  - 850 targets `CallImport` en `build/LAC/callimport_targets.txt`.
- **`glue LAC` completado** (`EXIT=0`, log `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\glue.log`):
  - `bridges_gen.cpp`: 16,584 entradas / 16,584 funciones distintas, 0 sin traducir;
    15 reverse P/Invoke puenteados.
  - `runtime_imports_gen.cpp`: 379→373 bound, 393 stubs, 84 plt, compila tras 2 rondas;
    excluidos en `jogos/LAC/imports_excluded.txt`.
- **`java LAC` completado** (`EXIT=0`, log `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\java.log`):
  - 14,570 literales de cadena; 639 puntos de entrada del puente Java; 47 métodos C#
    llegan a Java; 11 clases citadas (3 framework, 8 en dex del APK, 0 ausentes);
    84,393 clases en los dex. Reparto: Yodo1 ads (27), Android permisos/AssetPack (13),
    `Runnable`/varios (5). Archivos: `jogos/LAC/java_survey.md/.json`.
- **Build nativo de libil2cpp (Unity 6) desbloqueado** (ver `docs/PATCHES.md` 7-8):
  - `/Zc:__cplusplus` (baselib exige C++17 real).
  - `/DNTDDI_VERSION=0x0A000000` (baselib definía Win7 antes de `sdkddkver.h` y
    `roerrorapi.h` ocultaba `GetRestrictedErrorInfo`/`RoOriginateLanguageException`).
  - `/DBASELIB_USE_DYNAMICLIBRARY=1` (`__declspec(dllimport)` para datos de baselib:
    `Detail_Baselib_Cpu_FeatureData_CpuIdArray`, `Baselib_Timer_TickToNanosecondsConversionFactor`).
  - **`build_stub.cmd` OK**: 315 fuentes `libil2cpp` + API + GC + zlib + 12 glue,
    0 fallos; enlazado `build/LAC/GameAssembly.dll` de 1.6 MB (modo stub, sin
    `recomp_gen`) en 2 s; log `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\build_stub.log`.
  - `dur.py build` ahora pasa `--recomp-jobs 4` (antes 8) para no agotar 16 GB de
    RAM con los 96 TUs grandes de `recomp_gen`.
- **Investigación adicional**: `java_survey` confirma que el juego no depende de Firebase;
  los SDKs de anuncios son Java/Yodo1 + plugins Android de protección.

### Hecho en la sesión 2 (continuación, 19:25)
- **`dados LAC` OK**: 763 texturas ETC con mipmaps → BC1/BC3; datos retargeteados
  13→19; `run/LAC/LAC_Data` (1.4 GB) y `LAC.exe` creados.
- **Split APK/OBB corregido**: faltaban `globalgamemanagers` (incluye
  `InputManager.asset`), `globalgamemanagers.assets`, `sharedassets0.assets(.resS)`,
  `level0` y `Resources/unity_builtin_extra` del stub `data.unity3d` del APK
  (`jogos/LAC_apk_stub_data.unity3d`). Desempaquetados manualmente en
  `run/LAC/LAC_Data`, retarget 13→19, `texture_compat` (1 textura). Ver
  `docs/PATCHES.md` §12 (pendiente automatizar en el flujo de staging/actualización).
  `player_settings_compat.py` falla en Unity 6000.3 (`ValueError: Expected to read
  936 bytes, but only read 932`); revisar si aparece diálogo de resolución.
- **`glue` OK tras 3 arreglos** (ver `docs/PATCHES.md` §9-11):
  `custom_imports.cpp` `GenericMethod::GetMethod(*gm)`,
  `jni_unity_natives.cpp` `Il2CppGCHandle`→`void*` con `reinterpret_cast`,
  WebView2 SDK 1.0.3856.49 descargado de NuGet a `downloads/webview2-1.0.3856.49/`.
  Glue: 35/35 compilado, 0 fallos.
- **`jvm LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\jvm.log`): dex2jar 15 dex (flags restauradas),
  host Android, partición de sistema (237 archivos), runtime Java jlink,
  `run/LAC/unityrecomp_java.cfg` (20 entradas classpath).
- **Shaders**: `tools/shader_inventory.py run/LAC/LAC_Data C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\shaders.json`:
  66 shaders, **todos con Vulkan y GLES3Plus** (ningún D3D11). Arrancar con
  **`-force-vulkan`** (el player Windows tiene `GfxDeviceVK`). `unique_programs: 0`
  (posible incompatibilidad de parseo UnityPy con Unity 6; revisar si los shaders
  fallan en runtime).
- **InputManager del juego** (de `globalgamemanagers`): ya incluye ejes/teclas de
  teclado/ratón (`Horizontal` A/D/flechas, `Vertical` W/S/flechas, `Fire1/2/3`
  mouse 0/1/2, `Jump` space, `Mouse X/Y`, `Submit/Cancel`, `LeftShift`, `C`, `E`,
  `Q`, `R`, `Tab`, `F`, etc.). `CnControls.CnInputManager` consulta primero
  `UnityEngine.Input` (fallback) y combina con ejes/botones virtuales del joystick
  táctil. Probablemente el teclado/ratón ya funcione en gran parte; probar al
  ejecutar y ajustar captura de ratón/sensibilidad/overlay táctil.
- **`build LAC` real en curso**: relanzado tras los arreglos de glue con
  `--recomp-jobs 4`; `glue` 3/3 recompilado OK, `recomp_gen` compilando
  (33/96 objetos en caché a las 19:22; ~2/min). Logs `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\build.log`,
  `build/LAC/build.log`. Al terminar: copiar `build/LAC/GameAssembly.dll` (y `.pdb`)
  a `run/LAC/` manualmente (el build no lo copia).

### Pendiente inmediato (orden previsto)
1. Esperar fin de `build LAC`; si falla el enlace o alguna TU, revisar
   `build/LAC/build.log` (caché en `build/LAC/obj/recomp-recomp_gen-*`).
2. Copiar `build/LAC/GameAssembly.dll` (y `.pdb`) a `run/LAC/` y ejecutar la prueba
   automática (captura pantalla + logs + resumen):
   `cmd.exe /c "cd /d C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp && .venv\Scripts\python.exe -I tools\run_test.py LAC --seconds 40 --args \"-force-vulkan -screen-fullscreen 0 -screen-width 1280 -screen-height 720\""`
   (o `LAC.exe -force-vulkan`). Logs: `run/LAC/unityrecomp_recomp.log`,
   `run/LAC/unityrecomp_stderr.log`, `%USERPROFILE%\AppData\LocalLow\...\Player.log`
   y `run/LAC/test_runs/<timestamp>/summary.json`. Probar también con
   `DUR_CURSOR_NATIVE=1` (cursor nativo Windows) y `DUR_TRACE_JNI=1`/`DUR_TRACE_CURSOR=1`
   si hace falta diagnosticar; iterar sobre plugins/JNI/shaders/datos.
   Notas: `DUR_SCREEN_NATIVE=1` desactiva el shim Android de `Screen.SetResolution`;
   `DUR_CURSOR_NATIVE=1` desactiva el shim de `Cursor.lockState/visible` (por defecto
   mantiene semántica Android y no bloquea el ratón).
3. Validar teclado/ratón y completar controles nativos (pausa, fullscreen,
   sensibilidad, captura de ratón); el juego usa CnControls
   (`CnInputManager::GetAxis/GetAxisRaw/GetButton/GetButtonDown/GetButtonUp`),
   `PCSettings.json` y `recomp/winbuild/pc_input.cpp` ya existen como base.
4. Rendimiento (i5-7300U/HD 620): limitar FPS, resolución escalable, medir con
   `DUR_PC_TRACE`/logs del player; opciones de compilación de recomp; shaders.
5. Automatizar la restauración del stub APK (globalgamemanagers/level0) en el
   flujo de staging/actualización y documentar/actualizar `docs/`.

## 4c. Estado actual (continuación sesión 2, 2026-12-16 ~19:20)

- **`dados LAC` OK**, **`java LAC` OK**, **`jvm LAC` OK** (logs en `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\`;
  detalle en `BITACORA.md`). `run/LAC/` tiene player Windows + `LAC_Data` completa
  (incluidos `globalgamemanagers` y `level0` restaurados del stub del APK, ver
  `PATCHES.md` 12) + `java/` + `unityrecomp_java.cfg` + `WebView2Loader.dll`.
- **Shaders**: 66 shaders, todos con variantes `GLES3Plus` y `Vulkan` (ninguno solo
  desktop). `shaders.json`/`shaders.log` en `C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\`. Al ejecutar, probar
  `-force-vulkan` si el render falla.
- **Build real en curso**: `cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/run.cmd build LAC > C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\build.log`
  (background; log detallado `build/LAC/build.log`). Glue ya compila 35/35 sin fallos
  (fallos 9–11 de `PATCHES.md` corregidos; `jni_unity_natives.cpp` `ProxyFree`
  arreglado en esta continuación). `recomp-recomp_gen`: 96 TUs clang-cl `/O1` con
  **4 workers** (parche `memory_jobs`, `PATCHES.md` 13); ~25/96 objs al empezar
  19:17; ETA ~40–50 min. Los objetos se cachean en
  `build/LAC/obj/recomp-recomp_gen-e6949a8e7e/`; si el build se corta, relanzarlo
  retoma desde ahí. **No lanzar `git status` en `C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp`** (el árbol
  tiene GB de untracked/ignorados en `/mnt/c` y bloquea el disco varios minutos).
- **Siguiente al terminar el build**:
  1. Confirmar `linked ... GameAssembly.dll` (tamaño esperado decenas–cientos MB,
     no 1.6 MB de stub) y copiarlo a `run/LAC/GameAssembly.dll` (y `.pdb` si se quiere).
  2. Ejecutar `run/LAC/LAC.exe` (ventana 1280x720; añadir `-force-vulkan` o
     `-force-d3d11` para probar render). Revisar `run/LAC/unityrecomp.log` y
     `run/LAC/unityrecomp_stderr.log`. Iterar sobre plugins/JNI/shaders/datos.
  3. Controles nativos teclado/ratón (CnControls; ver `recomp/winbuild/pc_input.cpp`,
     `PCSettings.json`, hooks `arm64_recomp.py --override/--hook` o icalls).
  4. Rendimiento en i5-7300U/HD 620, launcher, y flujo de actualización.

## 4d. Estado actual (sesión 4, 2026-12-17, juego v65 / 2.0.1)

### Hecho
- **Build v65 operativo**: `libil2cpp.so`/metadata v65, `glue` y `build` OK;
  `run/LAC/GameAssembly.dll` actualizado (último enlace ~165.4 MB). El juego
  arranca con `-force-vulkan`, llega al menú, carga `Island` y hace spawn
  (`Respawned`) sin NRE ni cuelgues.
- **Controles PC LAC** (`recomp/winbuild/pc_input.cpp`, `profiles/lac/PCSettings.json`
  y copia activa en `run/LAC/PCSettings.json`): perfil LAC activado por
  `"profile":"lac"`/`"actions"` (Temple Run intacto). Acciones por defecto:
  `W/S/A/D`, `LeftShift` correr, `Space` saltar, `C`/`LeftCtrl` agacharse,
  clic izq. disparar, clic der. apuntar, `R` recargar, `E` interactuar,
  `F` vehículo, `V` cámara, `T` chat, `Tab` rueda de armas (mantener/soltar),
  `Esc` pausa, `G` claxon, `X` luces, `Space` freno de mano, `F11` pantalla
  completa, `Q` melee. Resolución 1280x720, 60 FPS, `mouseSensitivity` e
  `invertY` en el JSON.
- **Interceptación de icalls**: `ResolveIcallImpl` (`recomp/xlat/custom_imports.cpp`)
  llama `pc::Icall(name)` antes del nativo; si devuelve puntero lo registra en
  `icall_abi::Register` y retorna sin wrappers posteriores. `pc::Icall` solo
  actúa con `pc::Enabled()` (existe `run/LAC/PCSettings.json`). Tabla completa
  en `docs/PATCHES.md` §14.
- **NRE de `TouchScreenKeyboard` resuelto** con teclado virtual completo y
  `ToUnicodeEx` (`PATCHES.md` §15).
- **Cuelgue de mapa/spawn resuelto**: `Object::GetName_Injected` saneado
  (`GetNameImpl` + pool + `VirtualQuery` + `Free` protegido; `PATCHES.md` §16).
- **HUD móvil oculto (implementación final, build 21:37)**: `SetActive(false)`
  sobre los objetos táctiles era revertido por `HUDLayout::ApplyView`/`ShowGroup`
  y además el BFS sobre `Canvas` era pesado y peleaba con el layout. Ahora
  `HideMobileUi()` (cada 30 frames) busca por nombre con
  `GameObject::Find_Injected` (`FindNativeGo`) los 14 objetos táctiles
  (`VoiceChat`, `PauseTrigger`, `LACEditor`, `CustomizeSave/Reset/Vehicle`,
  `Cam`, `CarEnter`, `CellPhone`, `EmotesTrigger`, `PlayerCtrl`,
  `VehicleControl`, `JoystickCtrl`, `Shootside`) y les aplica
  `Transform::set_localScale_Injected` a `(0,0,0)` vía
  `GameObject::get_transform_Injected` + `UnmarshalObject` (token il2cpp →
  `GCHandle::GetTarget`/`*(Il2CppObject**)raw` → `m_CachedPtr` en `obj+0x10`).
  La escala 0 sobrevive a los `SetActive(true)` del HUD, elimina dibujo y
  raycast. `ChatInput` se gestiona aparte en `UpdateChatInput` (escala 0 por
  defecto; `(1,1,1)` mientras `kbCreated` o `T`/`?` mantenido en gameplay,
  con 10 frames de gracia). Se conservan minimapa, vida y armas/munición.
  `PATCHES.md` §17. **No usar** `il2cpp_runtime_invoke` reentrante desde
  `OnUpdate` (`Resources.FindObjectsOfTypeAll` o `GameObject.Find` gestionado):
  crashean `UnityPlayer` al inicio.
- **Cursor y rueda de armas**: `UpdateCursorReal` bloquea/oculta el ratón solo
  si `GameplayActive()` (`gameplaySeen`, último update de
  `PlayerControl`/`PlayerWeapon`/`PlayerOrbitCamera` ≤180 frames y
  `Time.timeScale > 0.01`) y no se está manteniendo `Tab`
  (`locked = GameplayActive() && !wheelFree`), de modo que en la rueda el
  cursor queda libre para elegir segmento con `Input.mousePosition` (rama de
  escritorio de `PlayerWeapon::SelectWeaponWheel`), re-bloqueándose al soltar
  `Tab`. Verificado en `logs/test_full14.log`: `cursor lock=1 frame=22412`
  tras spawn, `lock=0 frame=25374` al abrir `Tab`, `lock=1 frame=26177` al
  soltar y `lock=0 frame=30918` al pausar con `Esc`.
- **Chat `T`**: hook `Application::get_platform()` que devuelve 2
  (WindowsPlayer) solo mientras `PlayerKillFeed::Update` está activo (flag en
  `OnUpdate`/`AfterUpdate`) y 11 (Android) el resto, para que el chat use la
  rama de escritorio. Validado visualmente en `logs/repro_sniper_202907/`,
  `logs/shots_lac_212242/13-15` y `logs/shots_full_213719/16-18b`
  (`Player3 hola mundo`).
- **Cuelgue al apuntar/disparar/dejar de apuntar**: reproducido en
  `logs/test_lac11.log` y `logs/test_lac12.log` (capturas congeladas tras
  `action aim up`); tras pasar el HUD a escala 0 y liberar el cursor en la
  rueda, `test_lac13` (`logs/test_lac13.log`) y `test_full14`
  (`logs/test_full14.log`) completan sin cuelgue: `OUTCOME respawned`,
  `NRE (0, 0)`, `alive True`, `hung False` tras `unaim` y en 5 ciclos de
  estrés `aim`/`fire`/`unaim`, `EXIT=0` (watcher `logs/watch_hang_<pid>.log`
  sin cuelgue).
- **Pruebas**: `_test_lac.py` (integral con capturas en `logs/shots_lac_*`),
  `_test_lac_full.py` (integral + francotirador + estrés aim/fire + intento de
  vehículo F/G/X/Space, capturas en `logs/shots_full_*`), `_test_wheel.py`,
  `_diag_tsk.py` (mapa/spawn/chat), `_launch_lac.py`, `_probe_lac.py`
  (diagnóstico de arranque/HUD), `_watch_hang.py`/`_stack_dump.py` (vigilancia
  y volcado de pila) y `_dummy_proxy.py 8123` (proxy local que responde 502 a
  CONNECT para que el juego no dependa de internet). El arranque completo hasta
  menú interactivo tarda ~360–370 s por los reintentos de red internos del
  juego (los `Curl error 56 ... 502` son normales con el proxy).
  `[RadioPlayerUI]` en `Player.log` solo aparece tras pulsar LAN→MAPA→PLAY.

### Pendiente / siguiente
1. **Vehículo/moto (validación visual)**: en `test_full14` las acciones
   `vehicle`, `horn`, `lights` y `handbrake` se registran y llegan al juego
   (`PC input LAC: action ... down/up`), pero el intento de subir al coche no
   lo montó (capturas `logs/shots_full_213719/21_f.png`–`23b_handbrake.png`:
   el jugador sigue a pie junto al coche gris). Falta una prueba dirigida
   (orientarse al coche rojo del spawn y pulsar `F` junto a la puerta) para
   confirmar visualmente subir/conducir/claxon `G`/luces `X`/freno `Space`, y
   ajustar mapeos si hiciera falta.
2. **Rueda de armas con ratón (build 21:55)**: `ApplicationPlatform()` devuelve
   2 también mientras se mantiene `Tab` para forzar la rama de escritorio de
   `SelectWeaponWheel`. Validado en `_test_wheel.py`
   (`logs/test_wheel15.log`, capturas `logs/shots_full_215541/`):
   `02_wheel_open.png` (rueda con AKM), `03_wheel_moved.png` (segmento del
   francotirador resaltado en rojo), `04_equipped.png` (francotirador
   equipado 10/100), `05_aim.png` (mira); `cursor lock=0` al abrir `Tab` y
   `lock=1` al soltar; `NRE (0, 0)`, `hung False`, `EXIT=0`.
3. Incidencias conocidas de red/arranque: el retraso de ~6 min viene de los
   reintentos Curl del juego; no es un cuelgue (la ventana responde y no hay
   NRE). Se podría acelerar redirigiendo/proxy local con respuestas válidas.
4. `docs/COORDINACION.md`: pendiente de Agente B corregir `tools/actualizar.py`
   (el rollback restaura `pipeline.json`/`game_config.cpp`/`imports_excluded.txt`
   previos a `localizar` y no regenera `supplemental_functions.json` ni nombres
   custom). No tocado aún.
5. Documentación viva: `docs/PATCHES.md` §14–17, `docs/BITACORA.md` sesión 4 y
   este handoff actualizados.

## 4e. Estado actual (sesión 5, 2026-12-18: build distribuible + compatibilidad sin Vulkan)

### Hecho
- **`force-vulkan=1` en `boot.config`**: el player Windows solo tiene Vulkan
  compilado (`-force-d3d11/-d3d12/-glcore` no construidos; `-force-gles` inicia
  y aborta a los ~1,3 s). Con `force-vulkan=1` (sin argumentos) arranca en
  `LAC_Data/boot.config` (run/LAC) y `LACGame_Data/boot.config` (dist).
- **Firewall**: el diálogo «Seguridad de Windows» aparece al pulsar PLAY y roba
  foco (parece cuelgue porque `TickLac` no oculta HUD sin foco). Aceptar
  Permitir (o Cancelar) lo cierra; con `LACGame.exe` el aviso puede salir una
  vez. `_iso_play.py` lo detecta y pulsa Permitir por defecto (`FW_BUTTON`).
- **SwiftShader (Vulkan por CPU)**: `vulkan-1.dll` (950.864 B),
  `vk_swiftshader.dll` (5.605.968 B) y `vk_swiftshader_icd.json` copiados de
  Brave a `dist/LosAngelesCrimes-PC/`; licencias en
  `LICENCIAS-TERCEROS.txt`. `UnityPlayer.dll` parcheado por
  `soporte_vulkan/patch_unityplayer.py`: offset `0x1f6be20` (VA `0x181f6cc20`)
  `{2,1,3,0}` → `{2,1,3,4}` para aceptar dispositivos CPU (4) sin dejar de
  preferir hardware (2,1,3). Ojo: el parche está aplicado también a
  `UnityRecomp/run/LAC/UnityPlayer.dll`; si se recopia el player de Unity hay
  que volver a aplicarlo (`--check` lo comprueba).
- **Lanzador**: `soporte_vulkan/launcher.c` → `soporte_vulkan/LAC.exe`
  (160.256 B, MinGW UCRT64, icono `LAC.ico` extraído del exe original con
  `make_ico_from_exe.py`). Fija `VK_ADD_DRIVER_FILES` al JSON local si no
  estaba definido y arranca `LACGame.exe` (stub original renombrado) con cwd =
  carpeta del juego y los mismos argumentos; datos renombrados a
  `LACGame_Data`. El lanzador termina (rc=0) y el juego sigue.
- **Contenido de `dist/LosAngelesCrimes-PC/`**: `LAC.exe` (lanzador),
  `LACGame.exe`, `LACGame_Data/`, `UnityPlayer.dll` parcheado,
  `vulkan-1.dll`, `vk_swiftshader.dll`, `vk_swiftshader_icd.json`,
  `LICENCIAS-TERCEROS.txt`, `GameAssembly.dll` (165.373.440 B),
  `GameAssembly_arm64.so` (50.849.904 B), `PCSettings.json`, `java/`, etc.;
  634 archivos, sin logs/PDB/scripts/`*.orig`, sin `userdata/` de pruebas ni
  sello local `java/runtime/unityrecomp_jdk.txt` (la carpeta `userdata` se
  recrea sola al ejecutar). ZIP final `dist/LosAngelesCrimes-PC.zip`:
  1.168.999.825 bytes (1,09 GiB), SHA256 `94ae42dc...`, `unzip -t` OK y 634
  archivos / 0 entradas de desarrollo en el listado. SHA256:
  `UnityPlayer.dll` `3ba82e4e...`, `LAC.exe` `c469dd9e...`,
  `LACGame.exe` `01d7eab1...`, `GameAssembly.dll` `0a86b514...`.
- **Validación GPU nativa** (`C:\LAC_final_iso`, `_iso_play.py` adaptado):
  `logs/full_final_hw2.log` / `logs/shots_full_final_hw2/`: flujo completo sin
  argumentos y perfil nuevo, Firewall aceptado, `Player3 Respawned.`,
  `t+5/10/20 alive=True hung=False`, HUD móvil oculto (10 objetos), `W`, rueda
  `Tab` con ratón, francotirador 10/100 y mira, `DONE_ALIVE t=170.5 hung=False
  alive=True fw=2`, sin NRE. El loader enumeró Intel HD 620 `deviceType=1` y
  SwiftShader `deviceType=4`, Unity eligió Intel. Un primer intento
  (`full_final_hw`) salió de forma transitoria tras aceptar privacidad sin
  crash dump; `_diag_final.py` y el segundo intento completaron normal.
- **Copia limpia sin `userdata/`**: en `C:\LAC_final_iso` se borró `userdata`
  y `_final_probe.py` (`logs/probe_clean.log`) confirmó arranque normal:
  `LAC.exe` rc=0, `LACGame.exe`, Intel HD 620, swapchain 1280x720; el juego
  recreó `userdata/android/com.MA.LAC/...`.
- **Validación SwiftShader**: en `C:\LAC_iso1` con `_soft_flow2.py`
  (`logs/softflow2.log`): flujo completo hasta `Player3 Respawned.` en
  t=202,5 s, primera carga del menú ~50–60 s, ~2,75 FPS a 1280×720 (i5-7300U)
  con sonda de píxeles, `hung=False`. En la build final con lanzador
  (`C:\LAC_final_iso`, `_soft_final.py`, `logs/soft_final.log`,
  `logs/shots_soft_final/`) y `VK_LOADER_DRIVERS_DISABLE=igvk64.json`:
  SwiftShader seleccionado (`deviceType=4`), flujo completo hasta
  `Player3 Respawned.` t=202,5 s, `FINAL t=219.9 alive=True hung=False`,
  ~2,75 FPS, HUD móvil oculto con foco y `W` mueve al jugador.

### Pendiente / siguiente
1. Vehículo/moto (heredado): falta prueba dirigida para validar visualmente
   subir/conducir/claxon `G`/luces `X`/freno `Space`.
2. `tools/actualizar.py` (heredado, Agente B): rollback/regen del pipeline.
3. SwiftShader es lento por CPU; no sirve para jugar fluido en equipos lentos,
   solo como respaldo funcional cuando no hay Vulkan hardware.

## 4f. Estado actual (sesión 6, 2026-12-18: nativeInput, controles nativos y editor)

### Entregables (dist)
- **`dist/LosAngelesCrimes-PC/`**: entrega principal v65 (perfil stock LAC
  anterior, `PCSettings.json` con `actions` y sin `nativeInput`), con
  `GameAssembly.dll` `native10` (incluye fixes de rutas/PAL/MonoIO y editor;
  también los arreglos de crashes ya conocidos). Sin `userdata/` ni logs de prueba.
- **`dist/LosAngelesCrimes-PC-native/`**: copia de prueba con
  `"nativeInput": true` en `PCSettings.json` (sin `actions`) y el mismo
  `GameAssembly.dll` `native10`. Controles nativos del player Windows, cursor
  capturado/oculto en gameplay, F3 libera/recaptura, Tab rueda, ESC pausa.
- `UnityRecomp/build/LAC/` y `UnityRecomp/run/LAC/`: `native10`
  (`GameAssembly.dll` SHA1 `2d27390d8267c903b4b7d31b6d9966b3452d285a`,
  165.396.992 B). `run/LAC/PCSettings.json` usa `nativeInput: true`;
  `profiles/lac/PCSettings.json` conserva el perfil stock con acciones.
- Backup temporal fuera del repo: `/tmp/opencode/v65_backup/` (DLL/PDB antiguos
  y `PCSettings`); no forma parte de la entrega. El ZIP antiguo
  `dist/LosAngelesCrimes-PC.zip` (sesión 5) no se regeneró; usar las dos carpetas.
- Limpieza: eliminado `UnityRecomp/jogos/LAC/_apk_anterior/` (481 MB de
  extracción antigua) y scripts/recortes temporales (`_editor_probe*.py`,
  `_native_test9.py`, `logs/_crop_*.png`, `logs/_sheet_*.png`,
  `logs/_pltmap.py`, `logs/_scan200.py`).

### Hecho en la sesión 6 (detalle en `docs/PATCHES.md` §19 y `docs/BITACORA.md`)
- **Modo `nativeInput`** (opt-in por `PCSettings.json`; sin el campo se mantiene
  el perfil stock): en `pc_input.cpp`/`custom_imports.cpp` se dejan de instalar
  los shims Android de `Input`/`Cursor`/`Screen` y se envuelven las icalls
  nativas de `UnityEngine.Input`/`Cursor`. `Application.get_platform()` → 2
  (`WindowsPlayer`) en `nativeInput` para que el juego use sus ramas de
  escritorio.
- **Cursor/F3/Tab/ESC**: el juego bloquea/oculta el cursor por sí mismo; F3
  alterna `nativeCursorFree` (solo gameplay, comprobado que el juego no usa F3),
  Tab mantenido libera el cursor para la rueda de armas, ESC abre la pausa y
  libera el cursor. Mientras el override está activo se neutralizan ejes/botones
  de ratón (sin girar cámara, disparar ni golpear); `Input.mousePosition` sigue
  vivo para la rueda.
- **Mapeo por función** (no bindings Android): `Space` solo salta (`jump`),
  `Shift` solo corre (`leftshift` held; `GetButtonDown/Up` falsos para que el
  doble Shift no salte), clic izquierdo = disparo/melee (`PS4_R2`/`vehicleweapon`/
  `fire1` → ratón 0 salvo vehículo), clic derecho = apuntar (`PS4_L2`/`fire2` →
  ratón 1 salvo vehículo), `PS4_R1`/`up` → Space, `Tab` rueda, `cancel` →
  Escape, `backspace`, `down` → LeftCtrl, letras/dígitos de un carácter y ejes
  `Horizontal`/`Vertical` con flechas/WASD; ejes de ratón pasan al player salvo
  override. En `PlayerOrbitCamera::LateUpdate`, `GetMouseButtonDown(0)` devuelve
  0 para que el doble clic izquierdo no dispare el salto de `PlayerControl`.
- **Z = menú de interacción**: en `PlayerKillFeed::Update` se redirige
  `KeyCode 105` (I) → `122` (Z); `Z` abre el menú e `I` no hace nada. Rastreo de
  método actual con `g_methodFrames`/`PushCurrentMethod`/`InMethod`.
- **HUD móvil**: en `nativeInput` `HideMobileUi()` se ejecuta en gameplay
  (`GameplayContext() && !InEditor()`) y oculta los widgets táctiles; el botón
  `CHAT` (`ChatInput`) sigue visible en `nativeInput` (cosmético, no gestionado
  por `TickNativeInput`). En stock `TickLac()` oculta el HUD como antes pero no
  en la escena del editor.
- **Editor de mapas**:
  - Detección de escena por `LACEditor::Update` (`InEditor()`, 60 frames).
  - `nativeInput`: cursor libre y ratón→toque activo para la UI del editor; no
    se anulan botones/ejes.
  - Perfil stock: `GameplayActive()` devuelve false en `InEditor()` y `TickLac()`
    no oculta el HUD en el editor (antes `HideMobileUi` escalaba a 0 la UI del
    editor y el cursor quedaba bloqueado; reproducido con el backup antiguo en
    `logs/editor_probe8_stock.log` / `logs/shots_stocked/`).
  - Guardado: `My Map.txt` (748 B) se crea en
    `<dist>/userdata/game/editor/My Map.txt`; `Directory.*` y `StreamWriter`
    usan las capas PAL/`HostPath`/`WithHostPaths` existentes. El `/C:/...` del
    log es cosmético. Carga/miniatura verificadas en native9 (`Loaded from disk:
    0.7 KB`, `My Map.jpg` 62.906 B).
- **Pruebas en vivo** (todas con v65; sin FATAL ni `hs_err`):
  - `logs/native_lac_test9.log` + `logs/shots_test9/`: Z/I, Space (salto,
    `space_jump` 36 frames), doble Shift (no salto, `shift_double` 41 frames),
    doble clic izquierdo (melee sin salto, `dblclick_melee` 47 frames), W, F3,
    ESC. Parte final contaminada por aviso Bluetooth de Windows.
  - `logs/native_lac_test10.log` + `logs/shots_test10/`: native9, flujo completo
    limpio (F3, Tab/rueda + mover cursor, AKM, clic derecho apuntar, clic
    izquierdo disparar 30/300→0/300, ESC pausa). Aún con iconos móviles visibles.
  - `logs/native_lac_test10n.log` + `logs/shots_test10n/` + `logs/recomp_test10n.log`:
    native10, flujo completo limpio; HUD móvil oculto (solo `CHAT`).
  - `logs/editor_probe8_n10ed.log` + `logs/shots_n10ed/`: editor en native10 con
    `nativeInput`, guarda `My Map.txt` 748 B.
  - `logs/editor_probe8_stocked10.log` + `logs/shots_stocked10/`: editor en
    native10 con perfil stock, UI visible, cursor libre, guarda `My Map.txt`
    748 B.

### Pendiente / siguiente
1. Probar en vivo el flujo completo de gameplay en la dist principal stock
   (no se repitió tras el último cambio; el único cambio en stock fue el trato
   especial del editor). `_native_test.py` está pensado para `nativeInput`;
   para stock usar los scripts históricos o adaptar uno.
2. Vehículo/moto (heredado): falta prueba dirigida para validar visualmente
   subir/conducir/claxon `G`/luces `X`/freno `Space` (en `nativeInput` los
   controles de vehículo se dejan al player salvo alias).
3. No probado en `nativeInput`: chat `T` (y botón `CHAT` visible), misiones o
   combate prolongado, todos los vehículos.
4. Crash JVM esporádico de Yandex Ads (`hs_err`, OpenJDK 21) es externo al port;
   no se toca. `libnms`/`libpglarmor` no se revirtieron.

## 4g. Estado actual (sesión 7, 2026-12-18: teléfono con cursor y ventana redimensionable)

### Entregables (dist)
- **`dist/LosAngelesCrimes-PC/`**: entrega principal v65, perfil stock/custom
  (`PCSettings.json` con `actions`, sin `nativeInput`, `renderer:"auto"`,
  1280x720), `GameAssembly.dll` final SHA1
  `e298a449f20493a956990f12f58a5f586a32e878` (165.403.136 B) y `.pdb`.
- **`dist/LosAngelesCrimes-PC.zip`**: ZIP regenerado desde la carpeta actual
  (mismo DLL final; `PCSettings.json` stock, `renderer:"auto"`, 1280x720; sin
  `userdata/` ni logs).
- **Nota**: por petición posterior del usuario, `dist/` conserva solo
  `LosAngelesCrimes-PC/` y `LosAngelesCrimes-PC.zip`; se eliminó
  `dist/LosAngelesCrimes-PC-native/` y el ZIP antiguo de la sesión 5. La
  carpeta y el ZIP actuales mantienen `globalgamemanagers` original
  (`bfc5a7327d240d301671ef9ea622abc778950f89`).
- `UnityRecomp/build/LAC/` y `UnityRecomp/run/LAC/`: mismo DLL/PDB final;
  `run/LAC/PCSettings.json` con `nativeInput: true`;
  `profiles/lac/PCSettings.json` stock con `actions`.
- `UnityRecomp/jogos/LAC/`: APK v65; `manual_names.json` con
  `ScopedThreadAttacherCtor/Dtor` (sesión 6).

### Hecho en la sesión 7 (detalle en `docs/PATCHES.md` §20 y `docs/BITACORA.md`)
- **Teléfono**: `CellPhoneUI` (script 308, flag mostrado `+0x20`,
  `CellPhoneUI::Update` 0x15c2cb4, abre/cierra con `Backspace` o
  `D-PadVertical < 0`). `NoteGameplayUpdate` sigue el flag (`phoneShown`,
  `lastPhoneUpdateFrame`); `PhoneOpen()` = mostrado reciente (`<= 10` frames) y
  `!InEditor()`. `D-PadVertical` recibe `-1` con flecha arriba física (`VK_UP`)
  en gameplay y fuera del editor, en `nativeInput` (`NativeMappedAxis`) y en
  stock/custom (`EvalAxisName`). Con el teléfono abierto: cursor libre/visible
  en ambos perfiles (stock `GameplayActive()` false; native override con motivo
  `phone`), `NativeMouseButton` deja pasar clics a la UI y se anulan ejes/
  botones/alias de gameplay (disparo/aim/melee incluidos). Logs
  `cell phone open/closed (frame=N)`, `cursor override on (reason=phone ...)`.
- **Ventana redimensionable/maximizable/restaurable** (`pc_input.cpp`,
  compartido por ambos perfiles): `EnsureResizableWindow` añade
  `WS_THICKFRAME|WS_MAXIMIZEBOX|WS_MINIMIZEBOX` (estilo `0x14ca0000` →
  `0x14cf0000`) y subclasea `ResizeWindowProc`; `WM_GETMINMAXINFO` con
  `DefWindowProcW` y mínimo 640x480; staging en `WM_WINDOWPOSCHANGING` +
  `ApplyPendingWindowResize`: congela la ventana, llama a
  `Screen::SetResolution_Injected(cw,ch,3)` y deja pasar el resize de Unity
  cuando coincide (logs `resize stage 1`, `resize stage 2: allowing Unity
  window resize...`). Si el tamaño pedido ya coincide con el cliente actual o
  con `Screen::get_width()/get_height()`, se deja pasar (arregla el arranque
  cuando el registro de Unity tenía 1600x900/1920x1051 y `PCSettings` pide
  1280x720); `SetUnityResolution` fija objetivo/`allowNext`. Maximizar/restaurar
  por `WM_SYSCOMMAND` (`SC_MAXIMIZE`/`SC_RESTORE`) y doble clic en barra
  (`WM_NCLBUTTONDBLCLK`/`HTCAPTION`): `SetResolution` al cliente máximo del
  área de trabajo (1920x1001 en 1920x1030) y `ShowWindow(SW_MAXIMIZE)` con
  `g_resizeAllow=true`; restaurar vuelve a `normalClientW/H` o `PCSettings`.
  Si `IsZoomed`, se ignora el resize de monitor completo que pide Unity.
- **Pruebas con el DLL final** (sin `Crash!!!` en `Player.log`):
  - `logs/native12_phone_test.out` + `logs/shots_native12phone/`: teléfono en
    `nativeInput`: flecha arriba abre, cursor libre/movible, clic en Ajustes
    cambia home → Ajustes (`22` vs `23`), `Backspace` cierra/recaptura, `F3`,
    `ESC` pausa, reapertura/cierre. Evidencia previa
    `logs/native11_phone_test3.out`/`shots_nat11c`.
  - `logs/stock12_phone_test.out` + `logs/shots_stock12phone/`: igual en
    stock/custom (cursor oculto en gameplay, visible/libre con teléfono, clic
    en Ajustes funciona). Evidencia previa `logs/stock11_phone_test.out`/
    `shots_stock11`.
  - `logs/native12_window_test.out` + `logs/shots_native12/`: 10/10 checks
    PASS (boot 1280x720, maximizar/restaurar con clic ×2, doble clic barra ×2,
    arrastre real de borde `SendInput` a 1460x822), `RESULT PASS`.
  - `logs/stock12_window_test.out` + `logs/shots_stock12/`: 10/10 PASS
    (arrastre a 1469x827), `RESULT PASS`.
  - `logs/native12_controls_test.out` + `logs/shots_native12ctl/`: regresión
    final de controles `nativeInput` (melee clic izquierdo/`Q`, `W`, `F3`,
    `Tab` rueda, apuntar/disparar, `ESC`), `ALIVE_END alive=True hung=False`.
  - Editor de mapas: no se re-ejecutó con el DLL final; lógica sin cambios desde
    `native10` (`logs/editor_probe8_n10ed.log`, `logs/editor_probe8_stocked10.log`,
    `logs/shots_n10ed/`, `logs/shots_stocked10/`, `My Map.txt` 748 B).
- **Limpieza**: retirados `userdata/` y logs de las dists, y scripts/backups/
  capturas temporales `logs/_*` (backups de `pc_input.cpp`, DLL antiguo,
  scripts de resize, builds intermedias). Conservadas las evidencias de
  `logs/shots_*`, `logs/editor_probe*`, `.out` y `.log` de prueba.

### Pendiente / siguiente
1. Prueba manual/visual con ratón real de maximizar/restaurar y arrastre de
   bordes en otra GPU/driver (solo verificado con `SendInput` en Intel
   `igvk64`); opcionalmente re-probar el editor de mapas con el DLL final.
2. Vehículo/moto (heredado): prueba dirigida de subir/conducir/claxon `G`/
   luces `X`/freno `Space` (en `nativeInput` los controles de vehículo se dejan
   al player salvo alias).
3. No probado en `nativeInput`: chat `T` (botón `CHAT` visible), misiones o
   combate prolongado, todos los vehículos, todos los ajustes del teléfono.
4. Crash JVM esporádico de Yandex Ads (`hs_err`, OpenJDK 21) externo al port;
   no se toca. `libnms`/`libpglarmor` no se revirtieron.

## 4h. Estado actual (sesión 8, 2026-12-19: bugs v65 F3/editor/menú/Z/F11 y crashes)

### Entregables (dist)
- **`dist/LosAngelesCrimes-PC/`**: copia limpia con el build final (perfil stock/custom,
  `PCSettings.json` con `actions`, sin `nativeInput`, `renderer:"auto"`, 1280x720),
  `GameAssembly.dll` SHA1 `05cc23e803e6f844cc3dcd532809e61b576c7112` (165.413.376 B) y
  `GameAssembly.pdb` SHA1 `bdec9d47ff883bb06f0c0fd753f2733c0712a404`; sin `userdata/` ni
  logs. `globalgamemanagers` original SHA1 `bfc5a7327d240d301671ef9ea622abc778950f89`.
- **`dist/LosAngelesCrimes-PC.zip`**: regenerado desde esa carpeta: 1.208.743.139 B,
  708 entradas, SHA1 `5ff92ba542c7fbbde0f75c6f921f2922a540d734`, SHA256
  `2116ac93888f5da762ffe80cb76d7ae80b489917e34c4d52983e13e36af16857`; `unzip -tq` sin
  errores y sin `userdata/` ni logs (incluye la carpeta `LosAngelesCrimes-PC/`). No hay
  `dist/LosAngelesCrimes-PC-native/`: para probar `nativeInput`, copiar la carpeta y añadir
  `"nativeInput": true` a `PCSettings.json`.
- `UnityRecomp/build/LAC/` y `UnityRecomp/run/LAC/`: mismo DLL/PDB final; build log
  `logs/build_lac_final.log`. `UnityRecomp/run/LAC/PCSettings.json` sigue con
  `nativeInput: true`; `profiles/lac/PCSettings.json` es el perfil stock.

### Hecho en la sesión 8 (detalle en `docs/PATCHES.md` §21 y `docs/BITACORA.md`)
- **T1 F3**: en stock/custom `TickLac()` alterna `stockCursorFree` con el flanco físico de
  `VK_F3` en gameplay; `GameplayActive()` false libera el cursor y se anulan mirada,
  disparo, apuntado y melee mientras está libre; se limpia al salir de gameplay. `nativeInput`
  ya lo tenía. Sin prueba en vivo.
- **T2 editor de mapas**: `HideEditorOverlays()` colapsa a escala 0 el Canvas del teléfono y
  todos los hijos directos del Canvas de HUD salvo la UI esencial (`LACEditor`,
  `LACEditorSaveICOn`, `LACEditor_Loading_Slider`, `PauseMenu`); shim de toque siempre
  instalado y gateado dinámicamente por `pc::TouchAllowed()` (solo editor en stock/custom;
  siempre en `nativeInput` con supresión de gameplay); `UpdateChatInput` no corre en editor.
- **T3 menú**: `pc::KeepGameResolution()` + `screen_android::SetResolution` ignoran los
  `Screen.SetResolution(1280,720,...)` de `GtaMenuControl::CheckRes`/`SettingsControl::CheckRes`
  tras `applied`, manteniendo cliente/modo reales de la ventana (solo resincronizan el motor
  si diverge).
- **T4 Z**: redirect `I` (105)→`Z` (122) en `EvalKeyCode` (stock/custom) cuando
  `InKillFeedUpdate()`, como en `nativeInput`; Z física abre/cierra interacción, I no hace
  nada.
- **T5 F11**: `EnterFullscreen`/`ExitFullscreen`/`ToggleFullscreenLac` usan el
  `SetResolution` nativo directo (sin staging; `g_resizeAllow` solo alrededor de la llamada)
  a `FullScreenWindow` (modo 1) en resolución de monitor, guardan/restauran estilo, marco,
  rect, cliente y maximizado (limpiando `WS_MAXIMIZE`/`WS_MINIMIZE`; si estaba maximizado
  encolan `wantMaximize` staged al salir); `TickLac` usa `actions.fullscreen`,
  `TickNativeInput` el flanco físico de esas teclas y `ApplySettings` usa `EnterFullscreen`
  al arrancar con `fullscreen:true`.
- **T6 crashes/hangs**: auditoría de 13 `Crash_2026-12-19_*` (todos pre-T1): 11/13
  `igvk64.dll` (`+0x5d65f6` ×9, `+0x5ea642` ×2, driver Intel 31.0.101.2134), 2/13
  `UnityPlayer.dll+0x8b15d6` (tabla de objetos gráficos); `033208898` con tormenta de swapchain
  `1920x1001`/`1280x720`/`1920x1051` previa, atacada por staging/T3/T5. `Player.log` recientes
  acaban en `Respawned.` sin `Crash!!!` ni dump (builds pre-T1). Sin causa reproducible
  adicional en el código del port; sin cambio especulativo. Hooks Vulkan de terceros (OBS,
  TikTok, RTSS) y crash JVM de Yandex Ads (`hs_err`) siguen siendo externos.
- **T7**: build final, copia a dist/run, limpieza de dist y de `logs/_*`, ZIP regenerado y
  docs actualizados (`PATCHES.md` §21, `BITACORA.md`, este archivo, TODO).

### Verificación y límites
- **Solo compilación/enlace y análisis de logs/dumps**; **ninguna prueba en vivo de T1–T5
  ni del build final** (instrucción del usuario de no ejecutar pruebas interactivas en su
  PC). Las pruebas de §20 son de builds anteriores pre-T1 y no validan estos cambios.
- Pendiente de prueba del usuario (ver instrucciones al final de la respuesta de la sesión):
  F3, editor de mapas completo, volver de partida al menú sin encoger/barras, Z en ambos
  perfiles, F11 entrar/salir (incluido desde maximizado), y partida normal con salida de
  vehículo para intentar reproducir el cuelgue/crash. Recomendado cerrar OBS/TikTok LIVE/
  RTSS y overlays Vulkan durante la prueba; si falla, guardar hora + `Player.log` + carpeta
  `Crashes` nuevos.

## 4i. Estado actual (sesión 9, 2026-12-19: sin anuncios en PC y `LAC.exe -console`)

### Entregables (dist)
- **`dist/LosAngelesCrimes-PC/`**: build final sin publicidad. `GameAssembly.dll`
  164.847.616 B SHA1 `8ae453b22f49937f3f89e902b4d45abd27b5c800`; `GameAssembly.pdb` SHA1
  `4b2aefe571745bb5c3f1f5b76a27613aec9ea271`; `LAC.exe` 169.472 B SHA1
  `051130249dd99fab67d58adfa050d464e2ac6c27` (soporta `-console`). Sin `userdata/`, logs
  ni `java/apk/`; `PCSettings.json` sigue siendo el perfil stock/custom (para `nativeInput`,
  copiar la carpeta y añadir `"nativeInput": true`).
- **`dist/LosAngelesCrimes-PC.zip`**: 1.022.924.528 B, 688 entradas, SHA1
  `32b91691e17f140658b3afb2a0e302fbe34c2277`, SHA256
  `07e796f3748e544350593a9c94ab20cd4c29d42abec066ddc46ad9935ba167cd`; `unzip -tq` sin
  errores, sin `userdata/` ni logs, con carpeta `LosAngelesCrimes-PC/`.
- `UnityRecomp/build/LAC/` y `UnityRecomp/run/LAC/`: mismo DLL/PDB; logs
  `logs/build_lac_ads.log`, `logs/translate_lac_ads.log`, `logs/jvm_lac_ads.log`.

### Hecho en la sesión 9 (detalle en `docs/PATCHES.md` §22 y `docs/BITACORA.md`)
- **Anuncios fuera solo de la versión PC**: 624 métodos C#/il2cpp neutralizados con stubs
  nativos (`ad_removal_void` ×502, `ad_removal_zero` ×122) vía `jogos/LAC/pc_hooks.json` +
  `--override` de `tools/dur.py`; `recomp/winbuild/ad_removal.cpp` con los stubs.
- **Java**: `"strip_ad_sdks": true` en `jogos/LAC/pipeline.json`; `tools/java_runtime.py`
  filtra 58.043 clases de SDKs de los 14 JARs (26.350 conservadas, 0 referencias colgantes),
  12 meta/6 permisos/105 componentes/87 actividades del manifiesto, los 6 `.so`
  publicitarios, y reduce `app.apk` de 99.246.563 a 63.250.466 B (sin dex, `.so` ni
  assets/META-INF de anuncios; `resources.arsc` y recursos del juego intactos). El APK
  original `com.MA.lac/base.apk` no se modificó.
- **`-console`**: el lanzador crea/adjunta consola, separa `-console` del hijo, lanza
  `LACGame.exe` con `DETACHED_PROCESS`, sigue `[unity]`/`[port]`/`[stderr]` e imprime
  `[estado]`; el arranque normal sin argumentos no cambia. Documentado en
  `soporte_vulkan/README.md`.
- **Verificación estática**: 14 JARs, 26.350 clases, 0 referencias colgantes, 0
  clases/componentes/librerías publicitarias, `app.apk` sin dex ni `.so` de anuncios,
  `app.json` con 11 meta/16 permisos/3 actividades/17 componentes (provider solo
  `androidx.startup.InitializationProvider`).

### Verificación y límites
- **Ninguna prueba en vivo** (instrucción del usuario). La eliminación de anuncios está
  verificada solo estáticamente; si el cuelgue de T8 reaparece, no era solo la publicidad y
  T8 sigue abierto.
- **Reprueba T8 (2026-12-19 17:57)**: el cuelgue reapareció con el build sin anuncios
  (`Player.log` acaba en `[PlayerControl] MRHRSA Respawned.`, sin `Crash!!!`, sin dump ni
  evento WER; el port acaba en el icall `Random.Range`; renderer Intel HD 620
  `igvk64.dll`). Mismo patrón que T6 pre-T1 → no era la publicidad. Para capturar la pila
  real del hilo principal se corrigieron `_stack_dump.py` (mapa `p[1]`, nombres C# vía
  `methods.json`, `--samples/--raw`, módulo del RIP) y `_watch_hang.py --launch`, y se
  añadió `watch_hang.cmd`; el usuario debe ejecutarlo, reproducir el giro y enviar
  `logs/hang_stack_<pid>_<hora>.txt`. Detalle en `docs/PATCHES.md` §23.
- **Volcado T8 18:12 (pid 17940)**: 10 muestras idénticas con el hilo principal bloqueado
  en `win32u.dll+0x5fa4` (`NtGdiDdDDIWaitForSynchronizationObjectFromCpu`), llamado desde
  `igvk64.dll+0x5ef195` (driver Vulkan Intel 31.0.101.2134). Sin crash/dump/WER/TDR;
  `Player.log` acaba en `[PlayerControl] MRHRSA Respawned.`. Confirma bloqueo en el driver
  GPU, no publicidad ni código traducido. `StackWalker.walk()` de `_stack_dump.py` quedó
  corregido (layout `STACKFRAME64`, callbacks `Sym*`) y validado con un proceso Python
  auxiliar; falta repetir la repro en vivo para la pila desenrollada exacta. Opciones a
  valorar con el usuario: repetir `watch_hang.cmd` con el dumper nuevo, cerrar overlays
  Vulkan de terceros, actualizar driver Intel y prueba diagnóstica con SwiftShader
  (`VK_LOADER_DRIVERS_DISABLE=igvk64.json`).
- T9 (controles del helicóptero) sigue pendiente y debe hacerse después de T8.
- El APK embebido en `java/app.apk` conserva su `AndroidManifest.xml` original (el host no
  lo lee; usa `app.json`) y un `res/color/mbridge_*` inerte; no se reescribe
  `resources.arsc` para no romper recursos del juego.

## 4j. Estado actual (sesión 10, 2026-12-19: T8 mitigado y T9 controles del helicóptero)

### Entregables (dist)
- **`dist/LosAngelesCrimes-PC/`**: build sin publicidad con la mitigación de T8 y T9.
  `GameAssembly.dll` 164.850.176 B SHA1 `9b431f35adcab98b83bccb49ad0b52cd91fbbaa9`;
  `GameAssembly.pdb` SHA1 `bdf060f42117e46424fe81522ca513e9f86a854a`; `LAC.exe` 169.472 B
  SHA1 `051130249dd99fab67d58adfa050d464e2ac6c27`; `LACGame_Data/boot.config` con
  `force-gfx-direct=1` (SHA1 `897daaf7893113b11bad3e2d591ad19576e1ff2d`); sin `userdata/`,
  logs ni `Crash_*`; `LACGame_Data/globalgamemanagers` original SHA1
  `bfc5a7327d240d301671ef9ea622abc778950f89`; `java/app.apk` 63.250.466 B SHA1
  `8e988de79997051742a4ad518fbd599766bfa56e`; APK original `com.MA.lac/base.apk` intacto
  (SHA1 `a26c73b2185462519141fba553051a85e1b42789`). `PCSettings.json` sigue siendo el
  perfil stock/custom (para `nativeInput`, copiar la carpeta y añadir `"nativeInput": true`).
- **`dist/LosAngelesCrimes-PC.zip`**: 1.007.065.523 B, 688 entradas, SHA1
  `dc83a8c4dc45f6f297c64c3719931aa7ef61f45f`, SHA256
  `00eb3c5f4dd3df81c340b3912f6e12d5f2b0d4f9d603fe5faa96e4e9f9e258f5`; `unzip -tq` sin
  errores, sin `userdata/` ni logs, con carpeta `LosAngelesCrimes-PC/`.
- `UnityRecomp/build/LAC/` y `UnityRecomp/run/LAC/`: mismo DLL/PDB;
  `UnityRecomp/run/LAC/LAC_Data/boot.config` también con `force-gfx-direct=1` (SHA1
  `5c651a135c49c907ef13d537f06e3caeeac69e2d`). Logs `logs/build_lac_t8t9_final.log`,
  `logs/zip_t8t9_final.log`, `logs/unzip_t8t9_final.log`.

### Hecho en la sesión 10 (detalle en `docs/PATCHES.md` §23–§24 y `docs/BITACORA.md`)
- **T8 (mitigado, pendiente de confirmación en vivo)**: el volcado 18:46 (pid 11152,
  `logs/hang_stack_11152_20261219_184626.txt`) muestra 10/10 muestras idénticas:
  `win32u` `NtGdiDdDDIWaitForSynchronizationObjectFromCpu` (`rax=0x1268`) ←
  `igvk64.dll+0x5ef195` ← `igvk64.dll+0x54ea4c` (driver Intel 31.0.101.2134) ←
  `UnityPlayer.dll+0x8dc141` (`GfxDeviceVK::WaitForPresentationImpl+0x301`) ← … ←
  `MainMessageLoop`/`UnityMain` ← `LACGame.exe+0x11f6`, sin `GameAssembly` ni `Crash!!!`.
  `vkWaitForFences` con `waitAll=1` y timeout `UINT64_MAX` sobre una fence de presentación
  que no se señaliza. Mitigación: `force-gfx-direct=1` en los dos `boot.config` (Direct
  evita el hilo de render separado y esa espera). Las claves originales
  `gfx-disable-mt-rendering=1` y `gfx-threading-mode=4` son ignoradas/no válidas y no se
  tocaron; `force-gfx-direct` sí es clave válida del parser (`0x700d10`). Alternativas si
  persiste: `force-gfx-st=1`, `wait-for-present=after-script-late-update`, cerrar overlays
  Vulkan de terceros, actualizar driver Intel (31.0.101.2145+); SwiftShader solo
  diagnóstico (~2,75 FPS); `-force-gles` aborta (~1,3 s, código `3221226356`);
  `-force-d3d11/-d3d12/-glcore` no construidos.
- **T9 (hecho)**: en `pc_input.cpp`, `LacState` guarda `heliObject`/`lastHeliUpdateFrame`;
  `NoteGameplayUpdate` detecta `HelicopterControl::Update` con `[+0x118]` (isLocalPlayer
  fijado por `SlowUpdate` desde el ocupante `[+0x108]`); `HelicopterActive()` exige
  refresco en ≤5 frames, fuera del editor, memoria legible y flag local. En stock/custom
  (rama móvil con `GetButton("W"/"S")` y ejes WASD) `EvalButtonName` mapea `"w"` →
  Espacio/Shift y `"s"` → Ctrl; `EvalKeyCode` hace lo mismo en la rama escritorio para
  `LeftShift/RightShift` y `LeftCtrl/RightCtrl`. En `nativeInput` (rama escritorio con
  `GetKey(LeftShift/LeftCtrl)`) `NativeKey` acepta además `RightShift` o Espacio para
  `LeftShift=304` y `RightCtrl` para `LeftCtrl=306`; los ejes WASD nativos no cambian.
  Resultado: Espacio/Shift suben, Ctrl baja, WASD mueve el helicóptero local; el override
  solo se activa en helicóptero local, así que coches/motos/infantería no cambian.
- **Verificación**: compilado OK (`logs/build_lac_t8t9_final.log`; 1 TU de glue,
  `pc_input.obj` 6 s, enlace 7 s, 0 fallos); ZIP regenerado y `unzip -tq` OK. **Sin prueba
  en vivo** (instrucción del usuario); la mitigación de T8 y los controles de T9 quedan
  pendientes de validación del usuario.

### Instrucciones de prueba para el usuario
- **T8**: cerrar OBS/TikTok LIVE/RTSS y otros overlays Vulkan; ejecutar
  `dist/LosAngelesCrimes-PC/LAC.exe` (o `LAC.exe -console`), entrar en partida, girar la
  cámara rápido y cargar mapas varias veces. Si vuelve "No Responde", relanzar con
  `watch_hang.cmd` para capturar la pila; probar alternativas del `boot.config` o driver
  Intel actualizado.
- **T9**: con el perfil por defecto entrar en un helicóptero como piloto local: Espacio o
  Shift suben, Ctrl baja, W/S avanzan/retroceden y A/D mueven lateralmente; al salir,
  comprobar a pie (WASD, Espacio saltar, Shift correr, Ctrl agacharse), coche (W/S
  acelerar/frenar, Espacio freno de mano) y moto. Repetir opcionalmente en una copia con
  `"nativeInput": true` en `PCSettings.json`.

## 5. Cómo continuar (comandos)

Desde WSL:
```bash
# Logs de etapas
tail -f /mnt/c/Users/Admin/Documents/proyectos/port_lac_pc/logs/build_stub.log
# Etapas (analyze/translate/glue/java ya pasaron)
cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/run.cmd dados LAC
cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/run.cmd jvm LAC
cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/run.cmd build LAC
# Validación rápida de compilación/enlace de libil2cpp+glue sin recomp_gen:
cmd.exe /c C:/Users/Admin/Documents/proyectos/port_lac_pc/build_stub.cmd > /mnt/c/Users/Admin/Documents/proyectos/port_lac_pc/logs/build_stub.log 2>&1
```
Notas de invocación:
- Build distribuible: abrir `dist\LosAngelesCrimes-PC\LAC.exe` sin argumentos
  (lanzador). Para probar el respaldo sin Vulkan:
  `cmd /c "set VK_LOADER_DRIVERS_DISABLE=igvk64.json&& ...\LAC.exe"` en una
  copia aislada; para pruebas automatizadas usar `_iso_play.py <carpeta> <tag>`
  (GPU nativa) o `_soft_final.py <carpeta> <tag>` (SwiftShader forzado).
- Pasar rutas Windows sin comillas internas a `cmd.exe /c` desde WSL (WSL las entrecomilla mal);
  usar `C:/...` con barras normales o scripts `.cmd`.
- `dur.bat` y `build.bat` fueron parcheados para usar `%ROOT%.venv\Scripts\python.exe`
  (el original llamaba al `python` del PATH e ignoraba el venv).
- Si se mueve el checkout: regenerar `origem.txt`/`pipeline.json` (rutas absolutas).

## 6. Parches aplicados a UnityRecomp (mantener registro en docs/PATCHES.md)
- `dur.bat`, `build.bat`: usar Python del `.venv`.
- `tools/il2cpp_layouts.py`: leer miembros de `struct SerializedIndexSizes` cuando no hay
  inicializadores `int x = 0;` (Unity 6000.3+); `serialized_named/fields/struct_sizes/
  serialized_layout`; `TYPEDEF_KEYS parent=parentIndex`.
- `tools/il2cpp_metadata.py`: metadata v39 (cabecera 12 bytes, `strings`/`stringLiterals`,
  filas serializadas con anchos variables, `ReadIndex` todo-unos→-1, `typesCount` de
  MetadataRegistration@48, enum `parentIndex`).
- `tools/java_survey.py`: literales v39 (`stringLiterals` int32 + longitudes por delta).
- `tools/build_ref_arm64.py`: NDK Windows (`ANDROID_NDK_HOME/ROOT`, sysroot autodetectado).
- `tools/build_gameassembly.py`: `/Zc:__cplusplus`, `/DNTDDI_VERSION=0x0A000000`,
  `/DBASELIB_USE_DYNAMICLIBRARY=1` (ver `docs/PATCHES.md` 7).
- `tools/dur.py`: flags de glue con `/DNTDDI_VERSION=0x0A000000`, `/Zc:__cplusplus`,
  `/DBASELIB_USE_DYNAMICLIBRARY=1` (ver `docs/PATCHES.md` 8).
- `C:\Users\Admin\Documents\proyectos\port_lac_pc\env.cmd`: `DUR_JDK` + JDK bin al PATH; `C:\Users\Admin\Documents\proyectos\port_lac_pc\run.cmd`, `C:\Users\Admin\Documents\proyectos\port_lac_pc\build_stub.cmd`.
- `recomp/winbuild/pc_input.cpp`: perfil LAC stock completo (acciones, snapshot
  Win32, cursor/ratón, teclado virtual, wrappers Android, ocultado del HUD móvil)
  + modo opt-in `nativeInput` (icalls nativas de Input/Cursor, `get_platform`→2,
  F3/Tab/ESC, mapeo por función, `GetMouseButtonDown` acotado a
  `PlayerOrbitCamera::LateUpdate`, Z→interacción en `PlayerKillFeed::Update`,
  detección de editor `InEditor()` y HUD oculto en nativeInput) + teléfono
  (`PhoneOpen()`, flag `CellPhoneUI+0x20`, `D-PadVertical`←flecha arriba,
  cursor/clics de UI con teléfono abierto) + gestión de ventana/fullscreen en Rust
  (`recomp/windowing_rs` → `lac_windowing.dll`: subclase WndProc, minimizar/maximizar/
  restaurar/cerrar, resize diferido, `SetResolution` desde `tick()`, F11 borderless real;
  sustituyó al antiguo `ResizeWindowProc`/staging C++ en la sesión 12).
- `recomp/xlat/custom_imports.cpp` + `host_path.h` + `pal_windows.cpp`:
  `pc::Icall`/`WrapNativeInputIcall`, `WithHostPaths`/`DUR_MONOIO_PATH`,
  `recomp::HostPath` y `SystemNative_*` de PAL (`RegisterPalImports`) para
  `Directory`/`StreamWriter` con rutas `/C:/...` → `C:/...`; `ScopedThreadAttacher`
  en `manual_names.json`.
- `profiles/lac/PCSettings.json` y `run/LAC/PCSettings.json`: configuración de
  controles LAC.
- `tools/dur_setup.py`: no sobrescribir `Resources/unity default resources` del
  player Windows con el de Android (`parts[-1]`).
- `recomp/xlat/pinvoke_typed.cpp`: `kMaxSlots=32`/`CallMask` de 32 ranuras
  (icalls Unity 6 con más de 16 argumentos, p. ej. `TextGenerator::Populate_Internal_Injected`).
- Detalle completo y problemas en `docs/PATCHES.md`.

## 7. Riesgos / avisos conocidos
- UnityRecomp no tiene evidencia de ejecución Android→Windows en Unity 6 (solo perfiles/
  validaciones de componentes); este port es territorio parcialmente inexplorado.
- 7 archivos de `libil2cpp` extraídos pesan 0 bytes en el instalador oficial de 6000.3.18f1
  (`icalls/mscorlib/System/Number.cpp`, `System.Reflection/Module.cpp/.h`,
  `MonoMethod.cpp`, `ParameterInfo.cpp`, `os/ClassLibraryPAL/pal_sizecheck.cpp/.h`).
  **Comprobado en sesión 2**: las 315 fuentes de `libil2cpp` compilan y el enlace no se
  queja de esos archivos (Unity 6 ya no los usa o están vacíos a propósito); no hizo
  falta reconstruirlos.
- Espacio en C: (~21 GB libres al cierre de la sesión): vigilar al descomprimir `data.unity3d`,
  generar C++ y compilar. Z: tiene ~750 GB por si hay que mover descargas/builds (symlinks
  requieren admin; se puede ejecutar desde Z:\lac o mover carpetas).
- Los SDKs de anuncios (AppLovin, Yandex, Vungle, Pangle, Bigo, Fyber, InMobi, Moloco,
  MBridge, Unity Ads, BidMachine, Yodo1, AppMetrica) y sus plugins nativos Android ya se
  eliminaron de la versión PC (sesión 9, `docs/PATCHES.md` §22). Si se actualiza el APK,
  revisar que los nuevos SDKs queden cubiertos por `jogos/LAC/pc_hooks.json` y por las listas
  de `tools/java_runtime.py`.
- `libnms`/`libpglarmor` (protección/anti-tamper de terceros) aparecen como WARN en UnityRecomp;
  no intentar revertir anti-cheat; documentar si bloquean.
- Shaders: Android usa GLES3/Vulkan y el player Windows Unity 6 no soporta GLES; comprobar
  plataformas de shader en el bundle y usar Vulkan/D3D según lo que haya.

## 4k. Estado actual (sesión 11, 2026-12-19 noche: bugs/19-12 ventana/minimizar/editor)

- **Diagnóstico**: 4/5 hangs de `bugs/19-12` (pids 4396 resize, 16308, 17308, 16700) son
  esperas `WaitForPresentationImpl`/`igvk64` (fence Intel 31.0.101.2134) y el de resize
  muestra reentrada `ResizeWindowProc` → `CallWindowProcW` → WndProc Unity →
  `DefWindowProcW` → uxtheme → `SendMessageW` → `ResizeWindowProc`; 1/5 (14584) es espera
  en `ig9icd64`/`USER32` al restaurar desde minimizada. `Crash_2026-12-20_004451744` y
  `_004641614` son `PlayerLoop ... called recursively` por la misma reentrada (el segundo
  al cargar el mapa de las rampas con swapchain `1920x1001`); `_004824164` es crash en
  `igvk64` durante render sin `ResizeWindowProc` (driver/overlays OBS/TikTok/RTSS).
  Bug del HUD/cursor editor: `InEditor()` usaba solo la presencia de `LACEditor::Update`,
  pero ese script actualiza para todos en mapas de modo editor; el estado real es
  `LACEditor.editing` en `+0x68`.
- **Código (`UnityRecomp/recomp/winbuild/pc_input.cpp`)**:
  - `ResizeWindowProc`: guarda `thread_local g_resizeWndProcDepth` (no reenvía mensajes
    anidados al WndProc de Unity; `DefWindowProcW` solo para
    `WM_GETMINMAXINFO`/`WM_NCHITTEST`/`WM_NCCALCSIZE`/`WM_NCACTIVATE`, `WM_SIZE` anidado a
    `NoteWindowSizeMessage`, resto 0), `WM_ENTERSIZEMOVE`/`WM_EXITSIZEMOVE` con resize
    interactivo diferido, `WM_SIZE` minimizado/restaurado/maximizado con
    resincronización diferida al restaurar, `SC_*` sin interceptar con `IsIconic`,
    `WM_WINDOWPOSCHANGING` usa `engineW/H` cacheados.
  - `CacheEngineSize()` por frame en `TickLac`/`TickNativeInput` tras
    `EnsureResizableWindow`; `ApplyPendingWindowResize()` retorna si
    `IsIconic`/`minimized` y aplica debounce de 2 frames a `g_resizePending`.
  - `LacState`: `editorObject/editorEditing/editorEditingFrame`; `NoteGameplayUpdate`
    guarda `LACEditor` y lee `+0x68` en `Update`/`SlowUpdate`; nueva `InEditorScene()`;
    `InEditor()` = `editorEditing` refrescado ≤60 frames; `HideMobileUi` no oculta
    `LACEditor` en escena de editor; F3 permitido en escena de editor para liberar cursor
    y pulsar `LACEditor`.
- **Build/entrega**: `run.cmd build LAC` OK (`logs/build_lac_t8t13.log`);
  `GameAssembly.dll` 164.853.248 B SHA1
  `da220c07f687002e212efeaa03fb3142dd90ba87`; PDB SHA1
  `a64396c38f514feef467c18094a5142157f45ba5`; copiados a `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`; ZIP: 1.007.258.715 B, 688 archivos, SHA1 `672b92b2906150c90b722f475a8c74b84a5dd646`, SHA256 `1a05e5374defbba49314481dc4dc00f25bb09dc913e2ca5dea3582b215f6841a`; `unzip -tq` sin errores (`logs/zip_t8t13.log`, `logs/unzip_t8t13.log`); sin `userdata/`, `CONSOLA.bat` ni logs de partida. Ver `docs/BITACORA.md` sesión 11 / `docs/PATCHES.md` §28.
- **Pendiente de prueba en vivo (usuario)**: cerrar OBS/TikTok/RTSS; redimensionar
  arrastrando bordes, maximizar/restaurar, minimizar y reabrir, cargar mapas varias veces
  y el mapa de las rampas; en mapa de modo editor (incluido servidor público) verificar
  HUD/barra de vida/mensajes visibles y ratón bloqueado, y con F3 + botón `LACEditor`
  entrar a editar y salir comprobando que vuelve el HUD; helicóptero T9. Si falla,
  adjuntar `logs/hang_stack_*` y `Player.log`. Alternativas de driver si persiste
  `igvk64`: `force-gfx-st=1` o `wait-for-present=after-script-late-update` en
  `LACGame_Data/boot.config`, actualizar driver Intel; ver `docs/PATCHES.md` §25/§27.

## 4l. Estado actual (sesión 12, 2026-12-20: host de ventana Rust + timeout presentación)

> Nota: el timeout de 100 ms, el SHA1 de `UnityPlayer.dll` y el ZIP de esta sección quedaron
> sustituidos por la sesión 13/T20 (§4m): timeout de 2000 ms, `UnityPlayer.dll` SHA1
> `0b2f733133a8fbb9f5cd0a5a6454c487f03c31ff` y ZIP regenerado.

- **Diagnóstico**: `UnityPlayer.dll` RVA `0x8dc12f` (`WaitForPresentationImpl`) fija
  `timeout=-1` para `vkWaitForFences` (call en `0x8dc13b`, retorno ignorado en `0x8dc141`);
  con Intel `igvk64` 31.0.101.2134 la fence puede no llegar y el hilo principal queda en
  espera infinita. El renderizado real (`UnityPlayer.dll` + driver Vulkan) no es
  reescribible en Rust; sí la capa de ventana/WndProc que causaba reentradas, cuelgues y
  recreaciones de swapchain.
- **Rust (`UnityRecomp/recomp/windowing_rs`)**: nuevo crate `cdylib` sin dependencias
  (`Cargo.toml`, `src/lib.rs`) → `lac_windowing.dll` (106.496 B, SHA1
  `797cbde02eab08ab10d969e2544e579e28ca1615`). Exporta `lac_window_configure/start/tick/
  toggle_fullscreen/client_size/is_fullscreen`. Subclase WndProc con guarda de profundidad
  (no reenvía mensajes anidados a Unity), minimizar/maximizar/restaurar nativos, resize
  diferido fuera del WndProc, debounce de 2 frames, nunca `SetResolution` en icónico, y
  fullscreen real `WS_POPUP` al rect del monitor con `HWND_TOPMOST`/restauración de
  estilo/rect/estado maximizado. `lac_window_tick` se llama una vez por frame desde
  `pc_input.cpp` y todos los callbacks gestionados se ejecutan fuera de cualquier WndProc.
- **`pc_input.cpp`**: eliminados `g_resize*`, `ResizeWindowProc`, campos de ventana de
  `LacState`, `EnterFullscreen`/`ExitFullscreen`/`ToggleFullscreenLac` viejos,
  `EnsureResizableWindow`, `CacheEngineSize`, `ApplyPendingWindowResize`. Nuevo cargador
  `LacWin()` (`LoadLibraryW` de `lac_windowing.dll` junto al ejecutable/`GameAssembly.dll`)
  con callbacks `SetResolution`, `get_width/height` y log. `ApplySettings` (LAC) llama a
  `LacWindowStart`; `TickNativeInput`/`TickLac` a `LacWindowTick()`; `KeepGameResolution`
  usa `lac_window_client_size` (modo 3). Perfiles custom sin LAC conservan
  `SetUnityResolution`/`ToggleFullscreen`.
- **`UnityPlayer.dll` y script**: `soporte_vulkan/patch_unityplayer.py` parchea tabla
  Vulkan `{2,1,3,0}→{2,1,3,4}` (`0x1f6be20`) **y** timeout de presentación `-1 → 100 ms`
  (`0x05F5E100` en offset `0x8db52f`, RVA `0x8dc12f`), con `--check` para ambos. Aplicado a
  `dist/LosAngelesCrimes-PC/UnityPlayer.dll` y `UnityRecomp/run/LAC/UnityPlayer.dll`:
  36.529.064 B SHA1 `3e2946ab2ca45ea658781007ed8bcd208af91df8`.
- **Build**: `run.cmd build LAC` OK (`logs/build_lac_rust.log`; glue 1 TU 7 s, enlace 28 s,
  0 fallos). `GameAssembly.dll` 164.846.080 B SHA1
  `4c35bd3e68dce52f8de26ab80a389b6aed703d0c`; PDB SHA1
  `73a2eb898e40cef7d0b1a95091aea0883ae494e8`; `lac_windowing.dll` copiada a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/` junto a `GameAssembly.dll/.pdb`.
  `dist/` limpio (`userdata/`, `unityrecomp_recomp.log`, `unityrecomp_stderr.log` fuera);
  ZIP: 1.023.004.046 B, 689 archivos, SHA1 75e9c69a94e274245da31f0671ca5dbc0bb7b76b, SHA256 de4b78bdfdddb84dcd93ee968a638ab64b81dd2eec05d6554d6b67c11195347e; `unzip -tq` sin errores (`logs/zip_20261220.log`,
  `logs/unzip_20261220.log`). **Sin prueba en vivo** en la PC del usuario.
- **Instrucciones de prueba para el usuario**:
  1. Copiar/descomprimir `dist/LosAngelesCrimes-PC.zip` en una carpeta local (no borrar
     `lac_windowing.dll`, debe quedar junto a `LAC.exe`/`LACGame.exe`/`GameAssembly.dll`);
     mejor cerrar antes OBS, TikTok LIVE, RTSS y overlays Vulkan.
  2. Abrir `LosAngelesCrimes-PC\LAC.exe -console` (opcional, para ver logs en vivo).
  3. Probar botón **minimizar**, **maximizar/restaurar** (varias veces, también doble clic
     en barra de título), **cerrar** (debe salir del juego), arrastrar bordes para
     redimensionar y `Win+flechas` para snap.
  4. Probar **F11**: debe alternar pantalla completa real sin barra de tareas ni título, y
     volver a la ventana con su tamaño/posición/maximizado anteriores. Si se edita
     `PCSettings.json` con `"fullscreen": true`, debe arrancar ya en pantalla completa.
  5. Jugar partida normal un rato (incluido mapa de las rampas) y anotar si hay cuelgues,
     destellos/crashes o "No responde". Si falla, guardar/enviar `Player.log`
     (`%USERPROFILE%\AppData\LocalLow\Unknown Vendor\Unknown Unity Application\Player.log`),
     la carpeta `Crashes` nueva y `LACGame_Data\..\unityrecomp_recomp.log` de la carpeta del
     juego (en `dist` el juego está en `dist/LosAngelesCrimes-PC`; si se usa `LAC.exe
     -console` los logs se ven en pantalla).
  6. Medir RAM (Administrador de tareas) y FPS aproximados durante la partida; opcional
     `set DUR_PC_TRACE=1` antes de lanzar para ver `PC input: ... measured FPS` en
     `unityrecomp_recomp.log`. La meta es 1.5–2 GB; el renderizado sigue siendo
     `UnityPlayer.dll` + Vulkan Intel, así que la medición real definirá si hace falta más
     ajuste de configuración. Si persiste un cuelgue de `igvk64`, alternativas en
     `LACGame_Data/boot.config`: `force-gfx-st=1` o
     `wait-for-present=after-script-late-update`; actualizar driver Intel y cerrar overlays.

## 4m. Estado actual (sesión 13, 2026-12-20: parpadeo/corrupción de texturas, T20)

- **Reporte del usuario**: con el build de la sesión 12 el juego parpadea/corrompe texturas
  al entrar y a mitad de partida (pantalla negra con ruido/personaje blanco; vista anterior
  congelada con audio; texturas checkerboard/ruido, cielo blanco, barra de tareas).
- **Causa**: el parche de T18 dejaba el timeout de `vkWaitForFences` en
  `WaitForPresentationImpl` en 100 ms; con hitches de carga/compilación de shaders la fence
  puede tardar más, `vkWaitForFences` devuelve `VK_TIMEOUT`, el retorno se ignora
  (`0x8dc141`) y Unity reutiliza swapchain/recursos del frame aún en GPU → corrupción.
  El log de la prueba no muestra actividad del host Rust posterior al arranque, así que
  `lac_windowing.dll` no es la causa.
- **Corrección (`soporte_vulkan/patch_unityplayer.py`)**: timeout de presentación
  **2000 ms (`2.000.000.000` ns, `0x77359400`)** en offset `0x8db52f` (RVA `0x8dc12f`),
  el mayor positivo en imm32; `--check` acepta `-1` original o 2000 ms y marca obsoleto
  el de 100 ms. Aplicado y verificado con `--check` en `dist/LosAngelesCrimes-PC/UnityPlayer.dll`
  y `UnityRecomp/run/LAC/UnityPlayer.dll`: 36.529.064 B SHA1
  `0b2f733133a8fbb9f5cd0a5a6454c487f03c31ff`. Sin rebuild de Rust/glue (no se tocó código
  del port).
- **Entrega**: `dist/LosAngelesCrimes-PC/` limpio de `userdata/` y logs de la prueba;
  `dist/LosAngelesCrimes-PC.zip` regenerado: 1.028.824.990 B, 689 archivos, SHA1
  d2a073619350848e684f8588374768a4ed0123c1, SHA256 1257dec9a3e9e1d5591a9ce7725ad01a11e754f5721df178b47dcd390180b899; `unzip -tq` sin errores (`logs/zip_t20.log`,
  `logs/unzip_t20.log`). **Sin prueba en vivo.**
- **Instrucciones de prueba para el usuario**:
  1. Cerrar OBS, TikTok LIVE, RTSS y overlays Vulkan; usar solo `dist/LosAngelesCrimes-PC/`
     del ZIP regenerado (no copiar solo el exe; `UnityPlayer.dll` nuevo debe estar junto a
     `LAC.exe`/`LACGame.exe`/`lac_windowing.dll`/`GameAssembly.dll`).
  2. Lanzar `dist\LosAngelesCrimes-PC\LAC.exe` (opcional `-console`).
  3. Jugar partida normal (menú → mapa, también mapa de las rampas) un buen rato: no debe
     parpadear ni verse ruido/checkerboard/congelación de vista, ni colgarse.
  4. Si el parpadeo persistiera, probar en `LACGame_Data/boot.config`
     `wait-for-present=after-script-late-update` o `force-gfx-st=1`, actualizar driver Intel
     (31.0.101.2145+) y enviar `Player.log` (`%USERPROFILE%\AppData\LocalLow\Unknown
     Vendor\Unknown Unity Application\Player.log`), `unityrecomp_recomp.log` de la carpeta
     del juego y cualquier `Crash_*` nuevo. Ver `docs/PATCHES.md` §30.

## 4n. Estado actual (sesión 14, 2026-12-20: T21, flags Vulkan por argv + crash `vkCmdExecuteCommands`)

- **Prueba en vivo de T20 (17:15–17:17, sin éxito)**: con el timeout de presentación a
  2000 ms el audio funciona, pero la imagen sigue alternando entre el fotograma anterior
  y el actual, hay bugs gráficos y a los ~2 min la partida cae con `Crash!!!`; último log
  `[GameManager][Ad] played long enough to show ads.`. `Player.log`: arranque Vulkan
  correcto (Intel HD 620, `InitializeOrResetSwapChain 1280x720` una vez, sin mensajes de
  ventana posteriores). Volcado `Crash_2026-12-20_211734357` (17:17:34, `crash.dmp`
  279.717 B): `igvk64+0x5BC9E3` ← `igvk64+0x56A9D7` ← `UnityPlayer+0x88CF66` (tras
  `call vkCmdExecuteCommands`) ← … ← `LACGame+0x11F6` ← `KERNEL32` ← `ntdll`;
  `igvk64+0x5bc9d5: mov 0x8af0(%r14),%rdx` (r14=`0x36d2d5018`, rdx=0),
  `igvk64+0x5bc9e3: xor 0x4(%rdx),%rcx` → puntero interno nulo del driver Intel
  31.0.101.2134 al ejecutar command buffers secundarios. Módulos de terceros cargados en
  el proceso: OBS `graphics-hook64.dll`, TikTok `game_detour_64.dll`, RTSS
  `RTSSVkLayer64.dll`.
- **Análisis de `UnityPlayer.dll` (confirmado)**: `180683030("clave")` recorre **solo**
  el `argv` global (`0x1821da138`/`0x1821dc148`, guardado por `180682db0`), no el mapa de
  `boot.config` (`0x1821d85a8`, cargado por `1808001b0+` → `1812ac920`/`1812ac680`/
  `1812ac410`). `1808de28b` fija `[rdi+0x890] =
  !180683030("vulkan-disable-secondary-commandbuffers")` (cadena `0x181dfec50`) y
  `1808de406` fija `[rdi+0x8a6] = (!180683030("disable-vulkan-command-buffer-recycling")
  && [[0x1821c1a50]+0x296]!=0)` (cadena `0x181dfec28`): ambos flags deben ir en la línea
  de comandos del hijo. `force-vulkan-onscreen-swapchain` (`0x181dfde98`) es un
  `NamedOption` en `0x182142d38` que solo se consulta en `1808b89d1` para validar la clave
  XR `xr-use-vulkan-offscreen-swapchain-no-main-display-buffer` (`0x181d9c998`); no
  controla el swapchain de escritorio.
- **T21 implementado (`soporte_vulkan/launcher.c`)**: `LoadExtraGameArgs` añade siempre a
  la línea de comandos de `LACGame.exe` `-vulkan-disable-secondary-commandbuffers`
  (evita `vkCmdExecuteCommands`/crash del driver) y
  `-disable-vulkan-command-buffer-recycling` (evita reutilizar listas del frame anterior
  aún en vuelo → alternancia). Extensible sin recompilar: `"gameArgs"` en
  `PCSettings.json`, `LAC_GAME_ARGS=...`, y `LAC_NO_VK_SAFE_ARGS=1` para quitar los flags
  por defecto. Corregido de paso el espacio que faltaba tras el exe en modo `-console`
  con argumentos extra (`AppendArgText`); en `-console` se imprime `[estado] Línea de
  lanzamiento: ...`. Verificado con un `LACGame.exe` de prueba que escribe su
  `GetCommandLineW` (no se ejecutó el juego): casos por defecto, argumentos del usuario,
  `gameArgs` JSON, `LAC_GAME_ARGS`, `LAC_NO_VK_SAFE_ARGS` y `-console -foo "bar baz"`.
- **Build/entrega**: `LAC.exe` recompilado con `soporte_vulkan/build_launcher.cmd`:
  171.520 B SHA1 `5f16643a91df59e5d1cd842a8a1c2683c0ef7851`; copiado a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. Sin rebuild de Rust/glue: no se
  tocó `pc_input.cpp`, `lac_windowing.dll` (SHA1 `797cbde02eab08ab10d969e2544e579e28ca1615`),
  `GameAssembly.dll` (SHA1 `4c35bd3e68dce52f8de26ab80a389b6aed703d0c`) ni `UnityPlayer.dll`
  (SHA1 `0b2f733133a8fbb9f5cd0a5a6454c487f03c31ff`, timeout 2000 ms mantenido como red de
  seguridad). `dist/LosAngelesCrimes-PC/` limpio de `userdata/` y logs de la prueba
  17:15; `dist/LosAngelesCrimes-PC.zip` regenerado: 1.023.004.827 B, 689 entradas, SHA1
  `a8f765421a80ec6aeef8fd523a16bc4fea144de1`, SHA256
  `fbf3bf7611586862c1804812d76a42ea99edb9cac1ae1af66efb5bd531f3c55b`; `unzip -tq` sin
  errores (`logs/zip_t21.log`, `logs/unzip_t21.log`). **Sin prueba en vivo.**
- **Instrucciones de prueba para el usuario**:
  1. Cerrar OBS, TikTok LIVE, RTSS y overlays Vulkan; usar solo el ZIP nuevo
     (`dist\LosAngelesCrimes-PC\LAC.exe`; no copiar solo el exe: debe ir con el resto de
     archivos del ZIP). Opcional: `set VK_LOADER_LAYERS_DISABLE=~all~` en la consola antes
     de lanzar para que el loader Vulkan no cargue capas implícitas de terceros (RTSS).
  2. Lanzar `dist\LosAngelesCrimes-PC\LAC.exe` (opcional `LAC.exe -console`; la línea
     `[estado] Línea de lanzamiento: ...` debe terminar en
     `-vulkan-disable-secondary-commandbuffers -disable-vulkan-command-buffer-recycling`).
  3. Jugar partida normal un buen rato (menú → mapa, mapa de las rampas, combate,
     vehículos): la imagen no debe alternar entre el frame anterior y el actual, ni
     corromperse texturas, ni aparecer `Crash!!!`/`igvk64`.
  4. Si el fallo persistiera: probar `set LAC_NO_VK_SAFE_ARGS=1` (comparar) y enviar
     `Player.log` (`%USERPROFILE%\AppData\LocalLow\Unknown Vendor\Unknown Unity
     Application\Player.log`), el `Crash_*` nuevo (`%USERPROFILE%\AppData\Local\Temp\
     Unknown Vendor\Unknown Unity Application\Crashes\`), `unityrecomp_recomp.log`,
     `unityrecomp_stderr.log` y la línea de lanzamiento de `-console`. Alternativas aún
     no aplicadas: `wait-for-present=after-script-late-update` o `force-gfx-st=1` en
     `LACGame_Data/boot.config`, actualizar driver Intel 31.0.101.2145+.
  Detalle en `docs/PATCHES.md` §31 y `docs/BITACORA.md` sesión 14.

## 4o. Estado actual (sesión 15, 2026-12-20: selector de renderizador T22; GLES falla y vuelve Vulkan por defecto)

- **Petición del usuario**: «Ponlo sin vulkan, con otro renderizador?». Se revisaron las API
  del `UnityPlayer.dll` 6000.3.18f1 y los 66 shaders del juego: todos tienen variantes
  `GLES3Plus` y `Vulkan`; D3D11/D3D12/GL Core no están construidos en el player
  (`Forced GfxDevice '...' was not built from editor, shaders will not be available` →
  `InitializeEngineGraphics failed`). Con `-force-gfx-without-build` se saltaría esa
  comprobación, pero faltan shaders D3D/GLCore: experimental, no usable para jugar.
  `-force-gles` = OpenGL ES 3 sobre WGL (`opengl32.dll`; sin `libEGL`/`libGLESv2`) es la
  única alternativa con shaders. Antecedente: la prueba de `-force-gles` del 18-dic 00:50
  (`logs/backend_gles.log`, build anterior a `force-gfx-direct=1` y al host Rust) creó
  `OpenGL ES 3.2 - Build 31.0.101.2134` sobre Intel HD 620, pasó física/input y abortó a
  los 1,3 s con `3221226356` (`0xC0000409`) antes de `InitializeOrResetSwapChain`, sin
  dump. Pendiente de comprobar en vivo con el build actual.
- **Cambio (`soporte_vulkan/launcher.c`)**: nuevo `graphicsApi` en `PCSettings.json` o
  `LAC_GRAPHICS_API`: `gles` (por defecto; añade `-force-gles`), `vulkan`
  (`-force-vulkan` + flags T21), `d3d11`/`d3d12`/`glcore` (experimentales; flag de API +
  `-force-gfx-without-build`), `auto` (sin flag de API; añade T21). Los flags T21 solo se
  añaden en `vulkan`/`auto`; con GLES no se pasan. Un flag `-force-vulkan`, `-force-gles*`,
  `-force-d3d11`, `-force-d3d12` o `-force-glcore` pasado a `LAC.exe` tiene prioridad y el
  lanzador no añade otro flag de API (T21 sí si es Vulkan). En `-console` se muestra
  `[estado] Renderizador gráfico solicitado: ...`. Añadido `"graphicsApi": "gles"` a
  `dist/LosAngelesCrimes-PC/PCSettings.json`, `UnityRecomp/run/LAC/PCSettings.json` y
  `UnityRecomp/profiles/lac/PCSettings.json`. `boot.config` no cambia (`force-vulkan=1`
  sigue para arranques directos; `-force-gles` en argv tiene prioridad, comprobado el
  18-dic).
- **Build/verificación**: `LAC.exe` recompilado con `soporte_vulkan/build_launcher.cmd`:
  174.592 B SHA1 `08710815af2b777b0a75159b98dd57ac40c89c13`
  (`logs/build_launcher_gles.log`); copiado a `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`. Stub `LACGame.exe` con `GetCommandLineW`
  (`logs/launcher_test`, eliminado después): 12 casos OK (GLES por defecto sin T21; config
  Vulkan con T21; `gameArgs` + `LAC_GAME_ARGS`; `-force-vulkan`/`-force-d3d11` de usuario;
  `d3d12`; valor inválido → GLES; `LAC_GRAPHICS_API=vulkan`/`auto`;
  `LAC_NO_VK_SAFE_ARGS=1`; `-console`). Sin rebuild de Rust/glue: no se tocó
  `pc_input.cpp`, `GameAssembly.dll` (SHA1 `4c35bd3e68dce52f8de26ab80a389b6aed703d0c`),
  `lac_windowing.dll` (SHA1 `797cbde02eab08ab10d969e2544e579e28ca1615`) ni `UnityPlayer.dll`
  (SHA1 `0b2f733133a8fbb9f5cd0a5a6454c487f03c31ff`, timeout 2000 ms mantenido como red).
- **Entrega**: `dist/LosAngelesCrimes-PC/` limpiado de `userdata/`, `unityrecomp_recomp.log`
  y `unityrecomp_stderr.log`; `dist/LosAngelesCrimes-PC.zip` regenerado: 1.023.006.247 B,
  689 entradas, SHA1 `983d4e9ede8a804642405dcc79b31368a64abeba`, SHA256
  `e1917073573ef0a30d6923e65cfc2323b8c0f25cf57cdc9e1b4451ae2f480d6c`; `unzip -tq` sin
  errores (`logs/zip_t22.log`, `logs/unzip_t22.log`); `LAC.exe` en el ZIP SHA1
  `08710815af2b777b0a75159b98dd57ac40c89c13`, `PCSettings.json` SHA1
  `6de73f05261e62368040d6bfb8813d58d5767fb2`. **Sin prueba en vivo.**
- **Instrucciones de prueba para el usuario**:
  1. Cerrar OBS, TikTok LIVE, RTSS y overlays; descomprimir/usar solo el ZIP nuevo
     (`dist\LosAngelesCrimes-PC\LAC.exe` junto al resto de archivos).
  2. `LAC.exe -console`: confirmar `[estado] Renderizador gráfico solicitado: OpenGL ES 3
     (WGL)` y que `[estado] Línea de lanzamiento: ...` incluye `-force-gles` y **no** los
     flags Vulkan.
  3. Jugar partida normal (menú → mapa, mapa de las rampas, vehículos): debe renderizar sin
     Vulkan; en `Player.log` (`%USERPROFILE%\AppData\LocalLow\Unknown Vendor\Unknown Unity
     Application\Player.log`) deben aparecer `Forcing GfxDevice: OpenGL ES 3` y `OPENGL LOG:
     Creating OpenGL ES 3.2 graphics device ...`. Anotar FPS/RAM y cualquier fallo visual.
  4. Si GLES vuelve a abortar antes de renderizar (`0xC0000409`, sin
     `InitializeOrResetSwapChain`), volver a Vulkan sin tocar código: `"graphicsApi":
     "vulkan"` en `PCSettings.json` (o `set LAC_GRAPHICS_API=vulkan`); entonces el
     lanzador añade `-force-vulkan` + flags T21. Enviar `Player.log`,
     `unityrecomp_recomp.log`, `unityrecomp_stderr.log`, `Crash_*` y la línea de
     lanzamiento. Opcional con GLES: `"gameArgs": "-force-desktop-glcontext"` en
     `PCSettings.json`.
  Detalle en `docs/PATCHES.md` §32 y `docs/BITACORA.md` sesión 15.

### Cierre T22 (22:23–22:45): prueba en vivo y vuelta a Vulkan

- **Prueba en vivo** (autorizada por el usuario: «prueba únicamente que abra el juego»;
  `dist/LosAngelesCrimes-PC/`):
  - GLES (`-force-gles`, también `-force-gles20/30/31/32` y
    `-force-desktop-glcontext`): crashea a los ~1,8–2,0 s en el compilador OpenGL del
    driver Intel (`igc64`/`OpenCompiler9` tras `glDrawElements`; acceso `C0000005` en
    `igc64+0x1314C21`, salida `0xC0000374`), sin `InitializeOrResetSwapChain`.
  - D3D11 (`-force-d3d11 -force-gfx-without-build`): ventana viva pero sin shaders
    (plataforma 4, pantalla magenta). D3D12: falla el dispositivo (`0x887e0003`) y cae
    a Vulkan. GL Core: sin shaders (plataforma 15).
  - `LAC.exe -force-vulkan` (Vulkan + flags T21): abre, splash y llega a partida
    (`InitializeOrResetSwapChain 1280x720`, `ThreadLog initialized`, `NewTerrainRamps`,
    `MehmarAktir Respawned.`), vivo >28 s; el usuario confirmó «Ya abre correctamente».
- **Decisión final**: `"graphicsApi": "vulkan"` en los tres `PCSettings.json`
  (`dist/LosAngelesCrimes-PC/`, `UnityRecomp/run/LAC/`, `UnityRecomp/profiles/lac/`);
  se conserva el selector (`gles`/`vulkan`/`auto`/`d3d11`/`d3d12`/`glcore`) y el
  `LAC.exe` T22 (174.592 B SHA1 `08710815af2b777b0a75159b98dd57ac40c89c13`).
  `boot.config` sigue con `force-vulkan=1`. Sin cambios en Rust, `GameAssembly.dll`
  ni `UnityPlayer.dll`.
- **Entrega**: `dist/LosAngelesCrimes-PC/` limpio y `dist/LosAngelesCrimes-PC.zip`
  regenerado con `graphicsApi: "vulkan"` y `unzip -tq` OK (tamaño/hashes en
  `docs/BITACORA.md` sesión 15, cierre T22; logs `logs/zip_t22b.*`, `logs/unzip_t22b.*`).
  El usuario ya no necesita hacer más pruebas para abrir el juego; Vulkan sigue siendo
  el renderizador que funciona en la Intel HD 620. *(Nota posterior, 22:33: el
  usuario probó el ZIP desde `dist` con Vulkan+flags T21 y el juego volvió a
  crashear tras `[PlayerControl] MehmarAktir Respawned.`; ver §4p.)*

## 4p. Estado actual (sesión 16, 2026-12-20: menú gráfico del lanzador T23; aviso de crash Vulkan)

### Menú gráfico de `LAC.exe` (T23, implementado; prueba del usuario pendiente)

- **Qué hace**: al abrir `LAC.exe` sin flags aparece «Los Angeles Crimes -
  Configuración» (Win32 clásico, clase `LacLauncherMenu`, 620x636 de cliente)
  antes de lanzar `LACGame.exe`. Ajustes: API gráfica (`Vulkan`, `GLES`,
  `D3D11`, `D3D12`, `GL Core`, `Auto`), modo Vulkan (`auto`/`gpu`/
  `swiftshader`), resolución (preajustes o ancho×alto 640–7680 × 360–4320),
  pantalla completa, límite FPS, volumen (0.0–1.0), sensibilidad (0.05–10),
  invertir Y y las 21 acciones con «Cambiar tecla...» / doble clic (captura
  tecla o botones `Mouse0`–`Mouse4`; Esc cancela), «Restablecer este control»
  y «Restablecer todos» (con confirmación, solo acciones); avisa de teclas
  duplicadas. «Jugar» valida, guarda `PCSettings.json` de forma atómica
  (`profile: "lac"` + `actions`) y lanza; «Salir» cierra sin lanzar.
- **Omisión del menú**: `-console`, `-no-menu`, `-direct`,
  `-force-gfx-without-build` o cualquier flag de API por argv
  (`-force-vulkan`, `-force-gles*`, `-force-d3d11/12`, `-force-glcore`)
  lanzan directamente como antes.
- **Archivos**: `soporte_vulkan/launcher_ui.c/h`,
  `soporte_vulkan/launcher_config.c/h` (nuevos), `launcher.c` y
  `build_launcher.cmd` (actualizados). `LAC.exe` 207.872 B SHA1
  `139b7c68bf0075accbb203835df6846f2c5b9f28`, copiado a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. Sin cambios en Rust,
  `pc_input.cpp`, `GameAssembly.dll` ni `UnityPlayer.dll`.
- **Verificado en sandbox** (`logs/config_test.exe`, `logs/ui_test*`): carga y
  guardado JSON válido (`ALL OK`), captura del menú `logs/ui_test/menu.png`
  (775x795), cambios de API/resolución/preset/volumen con coma/sensibilidad/
  controles con stub `LACGame.exe` (`-force-d3d11 -force-gfx-without-build`,
  `-force-vulkan` + flags T21), Esc y restablecer control/todos, «Salir» sin
  lanzar, `-no-menu`/`-force-vulkan` directos; compilación `-Wall -Wextra` sin
  warnings. No se lanzó el juego real con el menú.

### Aviso: el crash de Vulkan sigue abierto

- El cierre T22 (§4o) reflejaba que `LAC.exe -force-vulkan` llegó a partida y
  el usuario confirmó «Ya abre correctamente». **Después, a las 22:33:16**, el
  usuario ejecutó el ZIP T22 desde `dist` y el juego **volvió a crashear** tras
  `[PlayerControl] MehmarAktir Respawned.`; el log no contiene pila y no hay
  diagnóstico definitivo. En la Intel HD 620 solo Vulkan abre (GLES crashea en
  `igc64` a los ~1,8–2,0 s; D3D11/D3D12/GL Core sin shaders), así que el menú
  T23 no evita ese crash: solo permite cambiar de API y de ajustes.
- **Para la próxima prueba del usuario**: abrir `LAC.exe` desde
  `dist/LosAngelesCrimes-PC/`, elegir API `Vulkan (recomendado)` y pulsar
  «Jugar»; si vuelve a crashear, enviar `Player.log`,
  `unityrecomp_recomp.log`, `unityrecomp_stderr.log`, la carpeta `Crash_*`
  nueva y la línea de lanzamiento (p. ej. `LAC.exe -console` o
  `LAC.exe -no-menu ...`). Cerrar OBS/TikTok LIVE/RTSS y probar
  `LAC.exe -console` para ver el estado del puerto.
- Detalle técnico en `docs/PATCHES.md` §33, `docs/TODO_BUGS_2026-12-19.md`
  (T23 + nota T21/T22) y `soporte_vulkan/README.md`.

### Entrega T23

- `dist/LosAngelesCrimes-PC/` limpiado (sin `userdata/` ni logs), con `LAC.exe`
  final (207.872 B SHA1 `139b7c68bf0075accbb203835df6846f2c5b9f28`, igual en
  `UnityRecomp/run/LAC/LAC.exe`) y `PCSettings.json` con
  `"graphicsApi": "vulkan"` (SHA1 `22ca982dde4c9a16aadececd4b65b1ef0fa9d85e`).
- `dist/LosAngelesCrimes-PC.zip` regenerado: 1.023.021.056 B, 689 archivos,
  SHA1 `4c0076f6aeb2ae9ab6c9db25bfdc5f2be1074e64`, SHA256
  `0c5cb2614c573307d2174c0a8b3a1b23b168a963b5bf8a89aa869310348cd169`;
  `unzip -tq` sin errores (`logs/unzip_t23.log`, `logs/zip_t23_list.txt`); sin
  `userdata/` ni `*.log`; `LAC.exe` dentro del ZIP con el mismo SHA1.
### Regla de empaquetado vigente (2026-12-20, instrucción del usuario)

- **NO regenerar ni comprimir `dist/LosAngelesCrimes-PC.zip`** hasta que el
  usuario determine que hay una versión estable. El entregable de prueba es
  solo la carpeta `dist/LosAngelesCrimes-PC/` con el ejecutable y los archivos
  actualizados (`LAC.exe` nuevo en `dist/LosAngelesCrimes-PC/`).
- El ZIP T23 generado antes de esta instrucción se eliminó para que la carpeta
  sea la única fuente de verdad; no hay ZIP distribuible mientras la versión
  siga sin validarse como estable. Cuando el usuario lo indique, regenerar el
  ZIP desde `dist/LosAngelesCrimes-PC/` limpio (sin `userdata/` ni logs).
- Repo `port_lac_pc_repo` sincronizado con `soporte_vulkan/`, `docs/` y
  `README.md` actualizados; commit y push a `main`.

## 4q. Estado actual (sesión 17, 2026-12-21: T24 confirmado en vivo, GLES 3.0 con Mesa/D3D12)

- **Confirmación del usuario (2026-12-21 ~00:13)**: «Ahora en GLES 3.0
  (MESA/D3D12, experimental) correctamente». El camino `-force-gles30` +
  Mesa 26.3.2 `opengl32.dll` + backend D3D12 + Agility SDK 1.618.5
  (`D3D12\D3D12Core.dll`) funciona en el juego real; los shaders
  `#version 310 es` de los assets no impidieron el render. T24 cerrado en
  `docs/TODO_BUGS_2026-12-19.md`.
- **Configuración de `dist/LosAngelesCrimes-PC/`**: `PCSettings.json` con
  `renderer: "auto"`, `graphicsApi: "gles"` (752 B SHA1
  `52393b88cff204139cf4ef30f6f10aa3721d97e0`), `opengl32.dll` SHA1
  `096b7a18d11ab78e64107540914a41f1d1dc836e`, `D3D12\D3D12Core.dll` SHA1
  `36460c41a26295bfef1e72ee99c337ba9c30903c`, `LAC.exe` SHA1
  `faa337e332519983187123b4cb62f09d5fb7a697`. Sin ZIP.
- **Snapshot T24 (pre-T25)**: en
  `C:\Users\Admin\Documents\proyectos\lac_snapshot_2026-12-21_T24_GLES_Mesa_D3D12\`
  (2,2 GB, fuera de `port_lac_pc`): `LosAngelesCrimes-PC/` completo y
  jugable con la configuración GLES confirmada, `fuentes/` (soporte_vulkan,
  docs, `windowing_rs/src/lib.rs` pre-T25, repo commit `a6794dd`) y
  `README-SNAPSHOT.txt` con hashes. La copia inicial capturó un
  `PCSettings.json` intermedio `d3d11` durante las pruebas del usuario; se
  sustituyó por el `gles`/`auto` confirmado y se actualizaron los logs.
  Esta snapshot conserva `lac_windowing.dll` SHA1
  `797cbde02eab08ab10d969e2544e579e28ca1615` (anterior a T25).
- **Aviso histórico**: este §4q faltaba como sección (el encabezado ya lo
  citaba); se añadió en la sesión 18. Detalle técnico en `docs/PATCHES.md`
  §34.

## 4r. Estado actual (sesión 18, 2026-12-21: T25 botones minimizar/maximizar/cerrar de la barra de título)

- **Reporte del usuario**: «la UI de la ventana (minimizar, agrandar y cerrar
  la ventana) les doy click y no hacen nada, literalmente están totalmente
  bug».
- **Causa raíz**: en `UnityRecomp/recomp/windowing_rs/src/lib.rs`,
  `handle_message()`. Al pulsar un botón de la barra de título,
  `DefWindowProcW` (invocado desde el WndProc original de Unity) envía a la
  ventana un `WM_SYSCOMMAND` **anidado** (`SC_MINIMIZE 0xF020`,
  `SC_MAXIMIZE 0xF030`, `SC_CLOSE 0xF060`; doble clic `0xF032`/`0xF122`) y
  `SC_CLOSE` deriva en un `WM_CLOSE` anidado. La rama `if nested` devolvía 0
  para todo lo no listado, así que esos mensajes se descartaban y los botones
  no hacían nada. Era la causa pendiente de T16.
- **Corrección**: nueva constante `WM_CLOSE` e import de `PostMessageW`; la
  rama `nested` añade `WM_SYSCOMMAND | WM_CLOSE`, registra
  `nested WM_SYSCOMMAND 0x... deferred` / `nested WM_CLOSE deferred` y los
  reenvía con `PostMessageW(hwnd, msg, wparam, lparam)` devolviendo 0. El
  bucle de mensajes los procesa después a profundidad 0: `SC_MINIMIZE/
  MAXIMIZE/RESTORE` → `DefWindowProcW` nativo y `SC_CLOSE`/`WM_CLOSE` →
  WndProc original de Unity (salida ordenada). Se mantiene la guarda de
  reentrancia (no se llama a Unity desde la rama anidada).
- **Build**: `cargo build --release` OK (`logs/build_windowing_t25.log`);
  `lac_windowing.dll` 107.008 B SHA1
  `85fca7b9fb8985064dde0dbc4570d426c3a7328e`, copiada a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. No se recompiló
  `GameAssembly.dll` ni se tocó `UnityPlayer.dll`.
- **Pruebas sandbox** (`logs/windowing_t25_test.log`):
  - clics reales `SendInput` sobre ventana activa: minimizar `iconic=1` y
    restaurar; maximizar `zoomed=1` y restaurar; cerrar `close_seen=1
    valid=0`, con los logs `nested WM_SYSCOMMAND 0xf020/0xf030/0xf060
    deferred` y `nested WM_CLOSE deferred`;
  - determinista: `WM_SYSCOMMAND` a profundidad 0 minimizar/maximizar/
    restaurar/cerrar; doble clic de título (`0xF032`/`0xF122`) maximiza y
    restaura; cierre a profundidad 0 por el WndProc original.
  - No se lanzó el juego real (regla vigente).
- **Pendiente de prueba en vivo**: abrir `dist/LosAngelesCrimes-PC/LAC.exe`
  (GLES-Mesa/D3D12 por defecto) y probar minimizar, maximizar/restaurar y
  cerrar, además de doble clic en la barra de título; enviar logs si algo
  falla. `PCSettings.json` sigue `gles`/`auto`. **Sin ZIP** (regla vigente).
- Detalle en `docs/PATCHES.md` §35, `docs/TODO_BUGS_2026-12-19.md` T25 y
  `docs/BITACORA.md` sesión 18. Repo `port_lac_pc_repo` sincronizado.

## 4s. Estado actual (sesión 19, 2026-12-21: T26 ventana minimizar/restaurar/maximizar/cerrar y rendimiento GLES vs Vulkan)

- **Reporte del usuario**: al minimizar y pulsar el icono de la barra de
  tareas la ventana no volvía a abrir; maximizar no estaba disponible; el
  cierre con X también fallaba. Además: GLES/Mesa-D3D12 iba a 28–30 fps en su
  partida, mientras que Vulkan le iba a 60 estables pero con crashes «de la
  nada»; pidió optimizar la build y mejorar mucho el rendimiento sin crashes,
  usando su PC para verificar minimizar/maximizar/cerrar.
- **T26 ventana** (`UnityRecomp/recomp/windowing_rs/src/lib.rs`):
  - Rama `nested` de `handle_message()`: el default pasó de `_ => 0` a
    `_ => DefWindowProcW(hwnd, msg, wparam, lparam)`. Se conservan los casos
    explícitos: `WM_GETMINMAXINFO` (clamp mínimo 640×480),
    `WM_SIZE` (`note_size`) y `WM_SYSCOMMAND | WM_CLOSE` (diferidos con
    `PostMessageW` a profundidad 0). Esto arregla la restauración desde la
    barra de tareas y los mensajes reentrantes que antes se perdían.
  - Maximizar: `SetResolution_Injected` de Unity aplica un placement diferido
    que quita `WS_MAXIMIZE`, redimensiona y deja el estilo en `0x14ca0000`.
    Nuevos `WANT_ZOOMED`, rect normal `ZOOM_L/T/R/B`, `ZOOM_HOLD_UNTIL`,
    `ZOOM_STABLE_SIZE/FRAMES` y `RESTORING`; `save_normal_placement()` en
    `SC_MAXIMIZE`, `WM_NCLBUTTONDBLCLK(HTCAPTION)` y
    `WM_SIZE(SIZE_MAXIMIZED)`; `send_sync()` guarda el rect si estaba
    maximizada y marca `ZOOM_HOLD_UNTIL = frame + 4`; `maybe_rezoom()` (en
    `lac_window_tick()`, fuera del WndProc) reaplica
    `SetWindowPlacement(SW_SHOWMAXIMIZED)` con el rect normal cuando cliente y
    motor llevan 3 frames estables; `restore_window()` usa
    `WPF_RESTORETOMAXIMIZED || WANT_ZOOMED` y rect `ZOOM`; limpieza de
    `WANT_ZOOMED` en `SC_RESTORE` no-iconic, doble clic sobre maximizada,
    `WM_SIZE(SIZE_RESTORED)` y `WM_EXITSIZEMOVE`.
  - Cierre con X: la ventana se destruía pero el proceso quedaba colgado (el
    `WM_DESTROY` reentrante no llegaba al bucle de Unity). Ahora la rama
    `nested` de `WM_DESTROY` y la de nivel superior llaman a
    `PostQuitMessage(0)` (import de `user32`), con ramas explícitas
    `WM_CLOSE`/`WM_DESTROY`/`WM_NCDESTROY` en nivel superior (`WM_NCDESTROY`
    limpia `HWND`/`ORIG_PROC`/`SUBCLASSED`). El proceso sale en ~2–4 s.
  - Trazas solo con `LAC_WINDOW_TRACE=1`; log de FPS con `LAC_FPS_LOG=1`
    (`window host: fps: N (120 frames in X ms, avg Y ms)` cada 120 frames en
    `unityrecomp_recomp.log`).
  - `lac_windowing.dll` 130.560 B SHA1
    `5805bc8bb153671789b49ef6fc3f71f4bce00a45`, en
    `windowing_rs/target/release/`, `dist/LosAngelesCrimes-PC/` y (al cierre)
    `UnityRecomp/run/LAC/`. No se recompiló `GameAssembly.dll` ni se tocó
    `UnityPlayer.dll`/`opengl32.dll`.
- **Validación en vivo (clics reales `win_live.exe`, DPI-aware, ventana normal
  en (311,156) 1298x767)**:
  - maximizar (1510,171) → `zoomed=1`, rect (-9,-9) 1938x1048, cliente
    1920x1001, estilo `0x15cf0000`; restaurar (1832,15) → normal (311,156)
    1298x767;
  - minimizar (1455,171) → `iconic=1`, `showCmd=2`; clic en el icono de LAC
    de la barra de tareas (la posición varía con el orden de iconos: 853,1052
    en la prueba de menú y 912,1052 en la de partida) → restaura normal con
    foco (`fg=1`);
  - maximizada → minimizar (1779,15) → icono → vuelve maximizada;
  - doble clic en título maximiza; doble clic sobre maximizada restaura;
  - cierre X en menú (1571,172) → traza `nested WM_SYSCOMMAND 0xf060 deferred`
    → `top WM_SYSCOMMAND cmd 0xf060` → `nested WM_CLOSE deferred` →
    `top WM_CLOSE -> orig` → `nested WM_DESTROY -> PostQuitMessage(0)` → sale
    en ~2 s; `Player.log` termina con `Input System module state changed to:
    Shutdown`/`Input polling thread exited`;
  - cierre X maximizada (1885,15) → sale en ~4 s;
  - en partida (tras F3, Vulkan por defecto) con la DLL final: maximizar
    (1510,171) → `zoomed=1`; minimizar (1779,15) → `iconic=1`; clic en el
    icono de la barra de tareas (912,1052) → vuelve maximizada con foco
    (`zoomed=1 fg=1`, `window restored (kind maximized, client 1920x1001)`);
    cierre X (1885,15) → proceso fuera en 2 s, sin `LACGame.exe`/
    `UnityCrashHandler64.exe` residuales.
  - Nota: con la ventana sin foco (`fg=0`) el primer clic solo la activa
    (comportamiento normal de Windows).
- **Rendimiento (escena controlada `/tmp/opencode/perf3.sh`: menú → LAN → PLAY,
  media de los 7 últimos bloques `fps:` del host)**:
  - GLES 3.0 Mesa 26.3.2/D3D12 (configuración actual): **43,1 fps**
    (42,4–44,1). Perfil: hilo principal ~41 % de muestras bloqueado en
    `win32u!NtGdiDdDDIWaitForSynchronizationObjectFromCpu` ← `D3D12Core.dll` ←
    `OPENGL32.dll` (Present WGL de Mesa); GPU 3D ~32 %; `opengl32.dll` solo
    trae gallium `d3d12` (no zink).
  - Opciones Mesa sin mejora: `wgl_frame_latency=1` 39,3; `=3` 42,2; `=4` 42,9;
    `wgl_swap_interval=0` 34,4 (steady 38,4–39,0); `mesa_glthread=true` 39,4.
    Prioridad High manual: 44,7 (+1,6).
  - Build Mesa zink separado (`/tmp/opencode/mesa/zink/opengl32.dll`):
    `ChoosePixelFormat` falla con WGL (loader de System32 y `vulkan-1.dll` de
    dist); con `ZINK_DEBUG=all` crashea `0xC0000005` en validación y Unity cae
    a Vulkan nativo. Descartado.
  - Vulkan nativo (`-force-vulkan`, con `VK_LOADER_LAYERS_DISABLE=~all~` de
    T24 y flags T21): **51,7 fps** de media (47,4–53,3) en la misma escena;
    sesión continua de **12 min** en partida sin crash ni `Crash_*` nuevos
    (45–57 fps, últimos minutos 53–56 fps). Capas implícitas desactivadas por
    T24: TikTok LIVE, Steam overlay, Steam Fossilize, RTSS y OBS (×2); el
    crash de Vulkan reportado en T22 (22:33) ocurrió antes de T24, cuando aún
    se cargaban.
  - **Lanzador con prioridad High** (`SetPriorityClass(..., HIGH_PRIORITY_CLASS)`,
    escape `LAC_NO_HIGH_PRIORITY=1`; `LAC.exe` 209.920 B SHA1
    `91eb341cef67a7c84c67365df930aede3e30e220`) + Vulkan: **57,4 fps**
    (56,0–58,2), +5,7 fps sobre Vulkan sin prioridad y +33 % sobre GLES.
- **Decisión de API/entrega**: `dist/LosAngelesCrimes-PC/PCSettings.json` con
  `"graphicsApi": "vulkan"` + `"renderer": "auto"` (752 B SHA1
  `7c4a7bc47655230be4c9084034e6be6910562b74`; `UnityRecomp/run/LAC/` ya estaba
  en Vulkan); `LAC.exe` SHA1 `91eb341cef67a7c84c67365df930aede3e30e220`;
  `lac_windowing.dll` 130.560 B SHA1
  `5805bc8bb153671789b49ef6fc3f71f4bce00a45` copiada también a
  `UnityRecomp/run/LAC/`; `opengl32.dll` SHA1
  `096b7a18d11ab78e64107540914a41f1d1dc836e` y `D3D12\D3D12Core.dll`
  conservados. GLES-Mesa/D3D12 sigue disponible en el menú como alternativa
  estable. **Sin ZIP** (regla vigente).
- Detalle técnico en `docs/PATCHES.md` §36, `docs/TODO_BUGS_2026-12-19.md`
  T25/T26 y `docs/BITACORA.md` sesión 19. Repo `port_lac_pc_repo`
  sincronizado.

## 4t. Estado actual (sesión 20, 2026-12-21: T27 GLES recomendada por defecto, APIs inestables y UI multiidioma es/en/pt)

- **Petición vigente del usuario**: «Asi como está, en GLES 3.0 (MESA/D3D12)
  FUNCIONA PERFECTO, coloca esa como recomendada, y despues las despues como
  inestable, que son experimentales y que tienen muchos crasheos. Pon una
  opción para cambiar de idioma, traduce la UI de las configuraciones a:
  Ingles, portugues (y español que ya está)».
- **Política de APIs (T27)**: GLES 3.0 (Mesa 26.3.2 `opengl32.dll` + backend
  D3D12 + `D3D12\D3D12Core.dll` de Agility SDK) es la **recomendada y por
  defecto**. Vulkan, D3D11, D3D12, GL Core y Auto quedan marcadas en el menú
  como **inestables/experimentales** (Vulkan «inestable, experimental»;
  D3D11/D3D12/GL Core «sin shaders»; Auto «inestable») con aviso de crasheos.
  Se revierte la decisión T26 de poner Vulkan por defecto: los 57,4 fps de
  Vulkan no compensan los crasheos intermitentes reportados por el usuario;
  GLES/Mesa-D3D12 (~43 fps en escena controlada) es la opción que él confirma
  que funciona perfecto. `launcher_config.c` (`LacConfigDefaults`,
  `LacConfigSave`) y `launcher.c` (`LoadGraphicsApi`, `GraphicsApiName`,
  fallback) usan `gles`.
- **UI multiidioma** (`soporte_vulkan/launcher_ui.c`): combo «Idioma:» arriba
  a la izquierda con Español/English/Português (`LANG_ES`/`LANG_EN`/`LANG_PT`,
  `IDC_LANGUAGE 114`); `kStrings[3]` + `kKeyLabels[3][29]` traducen toda la UI
  (títulos, grupos, etiquetas, botones, checkboxes, etiquetas de API/ICD,
  preajustes, «Sin límite», 21 acciones, 29 teclas/ratón, estados, avisos y
  validaciones); `ApplyLanguage()` reconstruye controles en caliente
  conservando selección; cliente 620x676. `LacConfig` añade
  `char language[16]`, leído/escrito como `"language"` en `PCSettings.json`
  (`"es"` por defecto, `"en"`, `"pt"`); `pc_input.cpp` ignora la clave.
- **Build y entrega**: `LAC.exe` 227.840 B SHA1
  `5b0d83eff2d24bb55544aab311ce0493e3eba0df`, en `soporte_vulkan/`,
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`.
  `dist/LosAngelesCrimes-PC/PCSettings.json` sigue en `"graphicsApi": "gles"`
  (SHA1 `52393b88cff204139cf4ef30f6f10aa3721d97e0`, cambiado por el usuario
  desde el menú T26; sin `"language"` hasta pulsar «Jugar», que lo añadirá).
  `lac_windowing.dll` 130.560 B SHA1
  `5805bc8bb153671789b49ef6fc3f71f4bce00a45` sin cambios. `opengl32.dll`
  SHA1 `096b7a18d11ab78e64107540914a41f1d1dc836e` y `D3D12\D3D12Core.dll`
  presentes. No se recompiló `GameAssembly.dll`/`UnityPlayer.dll`/Rust. **Sin
  ZIP** (regla vigente).
- **Validación**:
  - Capturas reales del lanzador T27 en carpeta aislada
    (`Temp/opencode/launcher_test`): español (GLES recomendada primera, aviso
    de inestabilidad, layout sin recortes), English y Português (cambio con
    clic real en el combo; título y toda la UI traducidos), combo de API
    abierto (GLES recomendada primera; Vulkan/D3D11/D3D12/GL Core/Auto
    inestables/experimentales) y estado al elegir Vulkan («Modo Vulkan (ICD)»
    habilitado). Proceso de prueba cerrado.
  - Harness `test_config.exe`: defaults `language=es`/`graphicsApi=gles`;
    round-trip `pt`/`vulkan`/`gpu` y `en`/`gles` OK.
  - No se cerró la partida en curso del usuario (PID 43488) ni su lanzador
    (PID 54524); las pruebas se hicieron en carpeta temporal aislada.
- Detalle técnico en `docs/PATCHES.md` §37 y `docs/TODO_BUGS_2026-12-19.md`
  T27; `docs/BITACORA.md` sesión 20. Repo `port_lac_pc_repo` sincronizado.

## 4u. Regla de entorno (sesión 21, 2026-12-21)

- **Para TODOS los comandos usar WSL** (Ubuntu 24.04, bash), nunca
  directamente PowerShell/CMD de Windows. Las rutas de Windows se acceden como
  `/mnt/c/...`; los `.cmd`/`.exe` se invocan desde WSL (`cmd.exe /c ...` o su
  ruta `/mnt/c/...`). Sin cambios de código, binarios, `dist/` ni ZIP; detalle
  en `docs/PATCHES.md` §38 y `docs/BITACORA.md` sesión 21.

## 4v. Estado actual (sesión 22, 2026-12-21: T28 disparo desde vehículo)

- **Petición cumplida**: «Haz los cambios en la carpeta dist, pero todavía no armes el zip, solo la carpeta con el control para disparar en el vehiculo como te lo pedi». Solo se actualizó `dist/LosAngelesCrimes-PC/`; **no se creó ni regeneró ZIP** (`dist/LosAngelesCrimes-PC.zip` no existe).
- **Código (`UnityRecomp/recomp/winbuild/pc_input.cpp`)**: pila `g_methodFrames` con `PushCurrentMethod`/`PopCurrentMethod` en `pc::OnUpdate`/`AfterUpdate` y `InPlayerWeaponUpdate()`; en stock/nativeInput los gates de `DrivingActive()` se exceptúan dentro de `PlayerWeapon::Update` para `PS4_R2`/`PS4_L2` (disparo/apuntado real con clic izquierdo/derecho) y `GetButton("Q")` (arma de asiento) se mapea a clic izquierdo/melee solo dentro de ese método. `CarControl`/`MotorcycleControl`/`HelicopterControl` siguen sin recibir clics como acelerador/freno; `PhoneOpen()`/`StockCursorFree()`/`NativeInputOverrideActive()` mantienen prioridad. `InKillFeedUpdate` se limpia en `AfterUpdate` stock.
- **Build y entrega**: rebuild mínimo (`logs/build_lac_vehicle_fire.log`): `glue: 35 sources, 1 compiled, 0 failed, 15s`, enlace 19 s. `GameAssembly.dll` 164.848.128 B SHA1 `69dd9568fa03f6d143057bc319da1861dcb8deb4`; PDB 82.972.672 B SHA1 `d85efb2a774db4d4973649568159e6dca383f76e`; en `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC/PCSettings.json` 772 B SHA1 `68be337d3c8663d4fd1c069b32151e0ce3cda0f4` (perfil stock: `language es`, `renderer auto`, `graphicsApi gles`). `LAC.exe` T27 y `lac_windowing.dll` sin cambios; `UnityPlayer.dll` sin cambios.
- **Validación**: el usuario probó en vivo y confirmó «Listo, ya se puede disparar desde el auto. Ya lo hiciste, bien». La prueba automática en carpeta aislada stock (`C:\LAC_vehicle_stock`) se interrumpió a petición del usuario (`IN_CAR True t=106.7`, sin verificación final de disparo); la carpeta aislada `nativeInput` (`C:\LAC_vehicle_native`) no se probó en vivo; los procesos de prueba quedaron cerrados.
- **Instrucción vigente del usuario (2026-12-21)**: «para la próxima no lo pruebes tú, dime para probarlo, y te digo si funcionó o no». **No lanzar el juego en pruebas propias** (ni siquiera en copia aislada); entregar el cambio y pedir al usuario que lo pruebe y reporte el resultado. Detalle en `docs/PATCHES.md` §39 y `docs/TODO_BUGS_2026-12-19.md` T28; repo `port_lac_pc_repo` sincronizado.

## 4w. Estado actual (sesión 23, 2026-12-21: T29 clic izquierdo sin apuntar)

- **Petición**: «con un arma en mano y el ratón bloqueado, el clic izquierdo sin apuntar debe disparar (apuntar y disparar al instante) en vez de recargar; con el ratón desbloqueado el clic no debe hacer nada». Mantener apuntado manual (clic derecho) y disparo en vehículo (T28).
- **Causa**: en `PlayerWeapon::Update` (`1695c2c`) la recarga se dispara con `GetButton("Q")` + no apuntar (`player+0x260==0`) + `!InVehicleSeat()`; el mapeo de T28 hacía que `Q` respondiera al clic izquierdo en todo `PlayerWeapon::Update`, por lo que a pie el clic izquierdo recargaba en vez de disparar. El bloque de disparo (`16956f4`) usa `[x19+0x69]` desde `PS4_R2` y el apuntado (`player+0x260=1`) desde `PS4_L2`.
- **Código (`UnityRecomp/recomp/winbuild/pc_input.cpp`)**:
  - `GetButton("Q")` → clic izquierdo/melee solo dentro de `PlayerWeapon::Update` y con `DrivingActive()` (vehículo), en stock (`EvalButtonName`) y `nativeInput` (`NativeMappedButton`); a pie `Q` queda como tecla física/melee.
  - `FireAimAssist()`: a pie, dentro de `PlayerWeapon::Update` y con el puntero capturado en partida, si se mantiene fuego (`LFire`) el eje `PS4_L2` devuelve 1 aunque no se esté apuntando; así ese mismo `Update` fija el apuntado y dispara (stock `EvalAxisName` y alias de ejes `nativeInput`). Clic derecho sigue apuntando manualmente; en vehículo se conserva T28.
  - `PlayerWeaponInputInert()`: bloquea `PS4_R2`/`PS4_L2`, `LFire`/`LAim`/`LMelee` y alias de botón cuando el puntero está libre: F3/`StockCursorFree`, teléfono, rueda de armas, editor de mapas, pausa/menús/pre-spawn y override de `nativeInput` (stock y nativo).
- **Build y entrega**: `logs/build_lac_t29.log` (glue 35 fuentes, 1 compilada, 0 fallos, 14 s; enlace 13 s). `GameAssembly.dll` 164.848.128 B SHA1 `845c18c809915f9c5a42a1e9a2fcc7304949971a`; PDB 82.972.672 B SHA1 `5aad8e64841ad41ed7f5699248c23592d937cb6f`; copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `PCSettings.json` stock SHA1 `68be337d3c8663d4fd1c069b32151e0ce3cda0f4` sin cambios. `LAC.exe` T27, `lac_windowing.dll` y `UnityPlayer.dll` sin cambios. **Sin ZIP**.
- **Nota de entrega**: la partida abierta del usuario seguía usando la DLL anterior bloqueada; se sustituyó `dist/LosAngelesCrimes-PC/GameAssembly.dll` por la nueva y quedó `GameAssembly.dll.old` (la DLL de la partida en curso). Hay que cerrar esa partida y abrir `LAC.exe` de nuevo para cargar T29; el `.old` se puede borrar cuando el proceso antiguo haya cerrado.
- **Validación**: **pendiente de prueba en vivo del usuario** (no se lanzó el juego en pruebas propias, según la instrucción vigente). Probar: (1) a pie, arma en mano, ratón bloqueado, clic izquierdo sin apuntar → apuntar+disparar al instante y no recargar; (2) clic derecho → apuntado manual; (3) ratón desbloqueado con F3, teléfono, rueda de armas o editor → clic izquierdo/derecho inerte; (4) en vehículo → clic izquierdo sigue disparando (T28). Reportar resultado. Detalle en `docs/PATCHES.md` §40 y `docs/TODO_BUGS_2026-12-19.md` T29; repo `port_lac_pc_repo` sincronizado.

## 4x. Estado actual (sesión 24, 2026-12-21: T30 optimización GLES 3.0 / Intel HD 620)

- **Petición**: mejorar el rendimiento en GLES 3.0 (Mesa/D3D12, Intel HD 620, i5-7300U 2C/4T): referencias ~50–60 fps en rampas, 30–45 en ciudad, 20–30 con 1000 objetos y 10–15 con 3000 objetos en mundo LAN; sin causar crashes.
- **Código (`UnityRecomp/recomp/winbuild/pc_input.cpp`)**:
  - `"quality"` en `PCSettings.json` (parseo seguro `JsonValueType::String`): `simple` (nivel 2, por defecto), `fast` (1), `fastest` (0: sin sombras, texturas 1/2, `skinWeights=1`) u `original` (`-1`, sin override).
  - `QualityApply()` (en `ApplySettings`) e interceptores `QsSet*` en `pc::Icall` para `SetQualityLevel`, `shadowDistance`, `pixelLightCount`, `lodBias`, `shadows`, `shadowResolution`, `antiAliasing`, `anisotropicFiltering`, `globalTextureMipmapLimit` y `skinWeights` (tipos ABI exactos `int32_t`/`bool`/`float`); `ApplyFrameSettings()` mantiene `vSyncCount=0` y `targetFrameRate`.
  - `g_methodFrames` en pila fija por hilo (`kMethodFrameCap=256`) sin reservas heap en `OnUpdate`/`AfterUpdate`. T28 y T29 intactos.
- **Lanzador (`soporte_vulkan/launcher_config.h/c`, `launcher_ui.c`)**: campo `quality` en `LacConfig` (defaults/parser/saver) y combo **Calidad gráfica** (`IDC_QUALITY`) en es/en/pt (`CLIENT_H=708`, `gfxGroup` `240` px). `-Wall -Wextra` sin warnings; `test_cfg.exe` `ALL CONFIG TESTS OK`. `boot.config` y variables de threading de Mesa sin cambios por seguridad.
- **JDK local**: `Z:\` estaba desconectado; se ejecutó `tools/jdk.py --ensure` → OpenJDK 21 oficial de Microsoft en `UnityRecomp/ext/jdk-21.0.13.1+2` (ahora `run.cmd build LAC` funciona incluso sin `Z:\`).
- **Build y entrega**: `logs/build_lac_t30.log` (`glue: 35/35`, 105 s, enlace 9 s). `GameAssembly.dll` 164.857.856 B SHA1 `1a035bc9c1ee1f8d9be95b087f6bc3c547718eeb`; PDB 82.997.248 B SHA1 `7b836abfc6cfeb81f2807b685fbf9d112228a629`; `LAC.exe` 230.400 B SHA1 `9c78725f54797f4065ed91bc1199562b77281412`; copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC/PCSettings.json` con `"quality": "simple"` (SHA1 `ab0c48fb60e2cd79a7d461ed3a5f5796db60c6d1`). **Sin ZIP**.
- **Validación**: **pendiente de prueba en vivo del usuario** (regla vigente: no lanzar el juego en pruebas propias). Cerrar la partida antigua (`LACGame.exe` PID 60136), borrar `GameAssembly.dll.old`, abrir `dist/LosAngelesCrimes-PC/LAC.exe` y probar T29 + T30 (`Simple`, `Rápida` y `Mínima` en rampas, ciudad y LAN 1000/3000 objetos). Detalle en `docs/PATCHES.md` §41 y `docs/TODO_BUGS_2026-12-19.md` T30; repo `port_lac_pc_repo` sincronizado.

## 4y. Estado actual (sesión 25, 2026-12-21: T31 lista de servidores sin límite de ping)

- **Petición**: quitar el límite de 300 ms en la lista de servidores y mostrar el botón `JOIN` también cuando el ping es `X` o no responde.
- **Causa**: `MenuCommunity::ShowServerPing` (`recomp_003.cpp`, `153ae60`/`153ae64`) hacía `SetActive((uint32_t)ping < 301)` sobre el botón `JOIN`, y `MenuCommunity/<GetServers>d__78::MoveNext` (`recomp_000.cpp`, `15407b4`) lo ocultaba inicialmente con `SetActive(false)` hasta recibir respuesta de ping.
- **Solución**: parche idempotente `UnityRecomp/tools/patch_server_list.py` (`--check` OK) que deja ambos `SetActive` en `1`, manteniendo `Password..`, `UPDATE` (versión distinta, p. ej. `v1.9.9`), servidores llenos y colores/textos de ping. Re-ejecutar ese script si alguna vez se regenera `recomp_gen` con `dur.bat translate LAC`.
- **Build y entrega**: `logs/build_lac_t31.log` (`glue: 35/1 compiled`, `recomp-recomp_gen: 97/2 compiled, 112s`, enlace 18 s). `GameAssembly.dll` SHA1 `6eb3b0107657bdc888a038a22f5e59307c8b6073`, PDB SHA1 `0457591b98aaacfd1b77c57e2471fb8a2658b26d`; desplegados en `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. La DLL anterior en uso se movió a `dist/LosAngelesCrimes-PC/GameAssembly.dll.old_t31`. **Sin ZIP**.
- **Validación**: **pendiente de prueba en vivo del usuario** (sin pruebas propias). Cerrar la partida abierta, abrir `dist/LosAngelesCrimes-PC/LAC.exe` → `COMMUNITY` → `SERVERS` y comprobar que servidores con ping `> 300` o `X` muestran `JOIN` y permiten conectar. Detalle en `docs/PATCHES.md` §42; repo `port_lac_pc_repo` sincronizado.

## 4z. Estado actual (sesión 26, 2026-12-21: T32 modo desarrollador `-console` en lanzador)

- **Petición**: añadir en la UI de configuración de `LAC.exe` una casilla para activar el modo desarrollador (`-console`).
- **Cambios (`soporte_vulkan/`)**: `LacConfig.devMode` en `launcher_config.h/c` (defaults/parser/saver, `"devMode": true|false`, default `false`); casilla `IDC_DEV_MODE` en `launcher_ui.c` (`es`/`en`/`pt`); `ReadJsonBool`/`LoadDevMode` en `launcher.c` activando `consoleMode = TRUE` cuando `"devMode": true`. Sin cambios en `GameAssembly.dll`.
- **Build y entrega**: `-Wall -Wextra` sin warnings; `test_cfg.exe` `ALL T32 CONFIG TESTS OK` (`logs/build_launcher_t32.log`). `LAC.exe` `231.936 B` SHA1 `ed97fc650e226ee079a2e77cdf7e4aa6cf3bedec` copiado a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. No se modificó `PCSettings.json` del usuario ni se tocó `dist/LosAngelesCrimes-PC.zip` (existente de 19:12).
- **Validación**: **confirmado en vivo por el usuario** (abrió `-console` con la casilla T32 y reportó el log que motivó T33). Detalle en `docs/PATCHES.md` §43; repo `port_lac_pc_repo` sincronizado.

## 4aa. Estado actual (sesión 27, 2026-12-21: T33 consola de desarrollador útil)

- **Petición**: quitar ruido de traducción/warnings en la consola `-console` y mostrar historial de chat persistente, conexiones HTTP/OpenURL (origen de recursos) e IP:puerto de servidores.
- **Cambios**:
  - `soporte_vulkan/launcher.c`: exporta `LAC_DEV_CONSOLE=1`, filtra prefijos ruidosos de `[port]`/`[unity]` (sin alterar `unityrecomp_recomp.log`/`Player.log` en disco; `LAC_CONSOLE_VERBOSE=1` desactiva el filtro), re-etiqueta `[chat]`, `[server]`, `[net]` y `[recurso]`, e imprime la ruta `userdata\chat_history.log`.
  - `UnityRecomp/recomp/winbuild/pc_input.cpp` (`namespace devlog`): envuelve `UnityWebRequest::SetUrl_Injected` y `Application::OpenURL_Injected` en `WrapNativeInputIcall` (ambos perfiles), y exporta `lac_devlog_chat` (limpia tags rich-text y persiste `[YYYY-MM-DD HH:MM:SS] [IN|OUT] <texto>` en `<root>/userdata/chat_history.log`) y `lac_devlog_connect` (IP:puerto).
  - `UnityRecomp/tools/patch_devlog.py` (`--check` OK, sin tocar `recomp_bridge.h`): inserta llamadas en `PlayerKillFeed::ShowChat` (`recomp_001.cpp`), `PlayerKillFeed::SendChat` (`recomp_047.cpp`), `kcp2k.KcpClient::Connect` (`recomp_088.cpp`) y `MenuCommunity::JoinServer` (`recomp_093.cpp`). `patch_server_list.py --check` sigue OK.
- **Build y entrega**: `LAC.exe` `235.008 B` SHA1 `3ca84206ee1f69838f23e0c762dfa13d84934f14` (`logs/build_launcher_t33.log`, `-Wall -Wextra` limpio); `GameAssembly.dll` `164.869.120 B` SHA1 `7f45a05299e5c521c09c1afafb2937a8f48f5dec`, PDB `83.054.592 B` SHA1 `9658ac07cc8ffb2ac942475527dc44ae2d9b2216` (`logs/build_lac_t33.log`: `glue: 35/1`, `recomp_gen: 97/4`, enlace 48 s). Copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `PCSettings.json` y ZIP (19:12) intactos.
- **Validación**: **pendiente de prueba en vivo del usuario** (regla vigente: no lanzar el juego en pruebas propias). Detalle en `docs/PATCHES.md` §44; repo `port_lac_pc_repo` sincronizado.
