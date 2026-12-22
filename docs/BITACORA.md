# Bitácora del port de Los Angeles Crimes (LAC) a Windows x64

Formato: fecha/hora (WSL, -04) — hecho — evidencia/resultado.

## 2026-12-16 — Sesión 1

- **Extracción del dispositivo**: APK `base.apk` (99,173,242 B) y OBB
  `main.64.com.MA.LAC.obb` (402,438,061 B) desde Infinix X688B con adb. Verificado tamaño.
- **Análisis inicial**: Unity 6000.3.18f1 (changeset 5ebeb53e4c07), IL2CPP ARM64 + ARMv7,
  metadata v39 (`0xAF1BB1FA`) sin cifrar (6,865,384 B), `libil2cpp.so` 50.8 MB, 12 `.so` extra
  (ads/protección). OBB: `data.unity3d` 346 MB (bundle UnityFS 8), `resources.resource` 28 MB,
  `sharedassets*.resource`, config de Unity Services.
- **Investigación** (resumen en `docs/INVESTIGACION.md`): no existe port de LAC. Elegido
  UnityRecomp; referencia de diseño MarbleKnightsRecompiled. Repos clonados en `/tmp/opencode/`.
- **Instalación de toolchain**:
  - `winget install Python.Python.3.12` → 3.12.10.
  - `setup.bat` en `C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp` con venv Python 3.12; JARs Maven y JDK 21 (desde Z:).
    Primer intento creó venv con Python 3.15 (PATH); se recreó con Python312.
  - `winget install MSYS2.MSYS2` → `C:\msys64`; `pacman -Syu` + instalar
    `mingw-w64-ucrt-x86_64-clang` y `binutils`. Nota: el primer `pacman -Syu` reinicia procesos;
    el script `C:\Users\Admin\Documents\proyectos\port_lac_pc\msys_setup.cmd` lanzó la segunda pasada y quedó instalado.
  - NDK r27c Windows descargado (`dl.google.com/android/repository/android-ndk-r27c-windows.zip`,
    781,511,249 B) y descomprimido en `C:\Users\Admin\Documents\proyectos\port_lac_pc\deps\ndk\android-ndk-r27c`.
  - Verificado VS Build Tools 2022 (MSVC 14.44.35207 x64, CMake, Ninja, ml64),
    Windows Kits 10.0.26100.0 con C++/WinRT.
- **Parches UnityRecomp** (ver `docs/PATCHES.md`):
  - `dur.bat`/`build.bat` usan `%ROOT%.venv\Scripts\python.exe` (el original usaba el `python`
    del sistema y fallaba con `ModuleNotFoundError: elftools`).
  - `tools/il2cpp_layouts.py`: `SerializedIndexSizes` de Unity 6000.3 se declara sin
    inicializadores (`int typeIndex;` ...), el parser esperaba `int x = 0;` y abortaba con
    "SerializedIndexSizes: 0 campos, 4 inicializadores".
- **Creación de `C:\Users\Admin\Documents\proyectos\port_lac_pc\env.cmd` y `C:\Users\Admin\Documents\proyectos\port_lac_pc\run.cmd`** para lanzar etapas con PATH/NDK/venv correctos.
- **OBB fusionado en el árbol de trabajo**: extraído dentro de `jogos/LAC/apk/assets/`
  (copia del stub de `data.unity3d` en `jogos/LAC_apk_stub_data.unity3d`).
- **`dur.bat novo LAC base.apk`**: OK. `verificacao.json`: Unity 6000.3.18f1, changeset
  5ebeb53e4c07, metadata 39, `secao_il2cpp: true`, 12 libs extra (solo avisos), sin bloqueos.
- **`dur.bat unity LAC`**: descargó editor (4,171,255,344 B, MD5 oficial OK) y módulo Windows
  IL2CPP (250,865,176 B, MD5 OK); extracción sólida LZMA en Python (~6-7 min, streaming a
  ~8 MB/s); 1764 archivos de fuentes il2cpp + 707 del player. `win64_player_nondevelopment_il2cpp`
  presente. Sin `metadata_layout.json` en el primer intento por el fallo de layout (ya corregido;
  el layout se deriva al vuelo).
- **`dur.bat localizar LAC`** (tras el parche de layout): registro en 0x125b950 →
  CodeRegistration 0x2d24900, MetadataRegistration 0x2e2ab38, CodeGenOptions 0x7a62a4,
  wrapper_typeinfo 0x2d24898. Funciones: 173,708 (`.text` 49,611; `il2cpp` 124,097);
  LSDA en 6,123 funciones / 54,360 call sites. `pipeline.json` y `game_config.cpp` escritos.
- **Lanzado `analyze LAC` en background** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\analyze.log`). Estado al escribir:
  en ejecución.

## 2026-12-16 — Sesión 2

- **Adaptaciones v39 y NDK** (detalle en `docs/PATCHES.md`): `il2cpp_metadata.py`
  (cabecera secciones 12 B, tablas serializadas de ancho variable, `ReadIndex`
  todo-unos→-1, `typesCount`@48, enums con `parentIndex`), `il2cpp_layouts.py`
  (`serialized_named/fields/struct_sizes/serialized_layout`), `java_survey.py`
  (literales v39), `build_ref_arm64.py` (NDK Windows y sysroot autodetectado).
- **`analyze LAC` terminó OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\analyze.log`): 173,708 funciones;
  52,525 métodos con código; 15 wrappers reverse; 124,097 funciones generadas
  (38,622 en `.text`); 4,555 address-taken `.text` añadidas; 4,556 funciones runtime
  con dirección tomada; referencia ARM64 (314 fuentes, 0 fallos, NDK r27c);
  1,420 nombres emparejados; 292 icalls nombrados (tabla 650); frontera 752
  traducidas / 766 (376 nombradas, 390 sin nombre); libc: `free malloc memcpy
  memmove memset modf posix_memalign strchr strcpy strlen vsnprintf`.
- **`translate LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\translate.log`): 168,026 funciones,
  6,905,317 instrucciones, todas traducidas; 5 call sites nativos sin firma;
  96 TUs `recomp_000..095.cpp` (~678 MB) + `recomp_table.cpp`; 850 targets
  `CallImport` (`build/LAC/callimport_targets.txt`).
- **`glue LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\glue.log`): 16,584 bridges (0 sin traducir),
  15 reverse P/Invoke; runtime imports 373 bound, 393 stub, 84 plt; compila tras
  2 rondas (`imports_excluded.txt` actualizado).
- **`java LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\java.log`): 47 métodos C# llaman a Java; 11 clases
  (3 framework, 8 del APK, 0 ausentes); 84,393 clases en dex; Yodo1 ads (27),
  permisos/AssetPack Android (13), `Runnable`/varios (5). Sin Firebase.
- **Build nativo Unity 6**: primer build falló 157/315 por C++17; añadido
  `/Zc:__cplusplus` → 315/315 OK, 1 fallo en `Win32/WindowsRuntime.cpp` por
  `NTDDI_VERSION` que baselib fijaba a Win7 → añadido `/DNTDDI_VERSION=0x0A000000`
  → todo compila; enlace falló por 2 datos de baselib sin `dllimport` → añadido
  `/DBASELIB_USE_DYNAMICLIBRARY=1` a `build_gameassembly.py` y `dur.py`.
  **Validación OK**: `build_stub.cmd` compiló 315+1+14+12 fuentes sin fallos y enlazó
  `build/LAC/GameAssembly.dll` (1.6 MB, modo stub) en 2 s (log `build_stub.log`).
- **Hallazgo controles**: el juego usa asset CnControls (joystick/botones virtuales);
  hooks naturales para teclado/ratón: `CnControls.CnInputManager::GetAxis/GetAxisRaw/
  GetButton/GetButtonDown/GetButtonUp` y `SimpleJoystick`/`SimpleButton`. UnityRecomp
  soporta `--override addr=symbol`/`--hook` en `arm64_recomp.py` (integrar en `dur.py`
  cuando toque).
- **`dados LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\dados.log`): 763 texturas ETC con mipmaps
  convertidas a BC1/BC3; bundles retargeteados 13→19; StreamingAssets copiados;
  `run/LAC/LAC.exe` + `LAC_Data` (1.4 GB) creados.
- **Arreglo split APK/OBB**: faltaban `globalgamemanagers` (con `InputManager.asset`),
  `globalgamemanagers.assets`, `sharedassets0.assets(.resS)`, `level0` y
  `Resources/unity_builtin_extra`, que estaban en el stub `data.unity3d` del APK
  (respaldado en `jogos/LAC_apk_stub_data.unity3d`). Desempaquetados a
  `run/LAC/LAC_Data` con `unity_data.unpack`, retarget 13→19 y
  `texture_compat` (1 textura ETC convertida). `player_settings_compat` falla con
  UnityPy (936 vs 932 bytes en PlayerSettings) — revisar más adelante.
- **InputManager del juego** (extraído de `globalgamemanagers`): ya trae ejes
  de teclado/ratón: `Horizontal` (left/right + a/d), `Vertical` (down/up + s/w),
  `Fire1/Fire2/Fire3` (mouse 0/1/2), `Jump` (space), `Mouse X/Y` (ratón),
  `Submit` (return), `Cancel` (escape), `LeftShift`, `LeftCtrl`, `E`, `Q`, `R`,
  `Tab`, `F`, `C`, `V`, `L`, `T`, `0..9`, etc. `CnControls.CnInputManager`
  llama primero a `UnityEngine.Input.GetAxis/GetAxisRaw/GetButtonDown` y
  combina con los ejes/botones virtuales del joystick táctil, así que el
  teclado/ratón debería funcionar casi directamente; habrá que probar en
  `LAC.exe` y ajustar sensibilidad/captura de ratón/overlay táctil.
- **Shaders** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\shaders.json/.log`): 66 shaders, 66/66 con
  `GLES3Plus` y **`Vulkan`** (no hay D3D11). El player Windows de Unity 6 tiene
  `GfxDeviceVK` y acepta `-force-vulkan` → arrancar con `LAC.exe -force-vulkan`.
  (`shader_inventory.py` reporta `unique_programs: 0`: revisar parseo UnityPy
  para Unity 6 si hace falta diagnosticar shaders.)
- **`glue LAC` y `jvm LAC` OK tras arreglos**:
  - `recomp/xlat/custom_imports.cpp`: `GenericMethod::GetMethod(*gm)` (Unity 6
    usa referencia).
  - `recomp/jni/jni_unity_natives.cpp`: `Il2CppGCHandle` es `void*` en Unity 6.
  - Descargado WebView2 SDK 1.0.3856.49 (NuGet) a `downloads/webview2-1.0.3856.49/`
    (`include/WebView2.h`, `WebView2EnvironmentOptions.h`, `WebView2Loader.dll`,
    `WebView2Loader.dll.lib`). Glue 35/35 compila (0 fallos).
  - **`jvm LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\jvm.log`): 15 dex convertidos con dex2jar
    (flags restauradas), host Android compilado, partición de sistema (237
    archivos), runtime Java del juego (jlink), `run/LAC/unityrecomp_java.cfg`
    con 20 entradas de classpath.
- **`build LAC` real en curso**: primera invocación quedó con 3 fallos de glue
  (ya corregidos); relanzado a las 19:17 con `--recomp-jobs 4` y glue OK;
  compilando `recomp_000..095.cpp` (37/96 objetos en caché a las 19:24;
  ~2/min → ~30 min restantes). No hay que copiar el DLL a `run/LAC` hasta que
  termine (`dur.py build` no lo copia; `dados` sí lo hacía al ejecutarse).
- **Automatización stub split**: copiado stub a
  `jogos/LAC/apk/assets/bin/Data/data_stub.unity3d`; `tools/dur_setup.py` ahora
  descomprime también `data_stub.unity3d` (ver `docs/PATCHES.md` §12).
- **`dados LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\dados.log`): copiado el player Windows a `run/LAC`;
  `data.unity3d` (OBB) descomprimido; 11 `sharedassets` + `resources` retargeteados
  13→19; texturas ETC→BC1/BC3 (370 en sharedassets1, 65 en sharedassets10, 72 en
  sharedassets2, etc.; 763 texturas ETC con mipmaps); StreamingAssets copiados.
  - **Faltaban `globalgamemanagers` y `level0`** (estaban en el stub del APK que
    reemplazó el `data.unity3d` del OBB): corregido en `run/LAC/LAC_Data` con
    `tools/unity_data.py unpack jogos/LAC_apk_stub_data.unity3d ...`,
    `retarget(..., 19)` y `texture_compat.py` (1 textura). Ver `PATCHES.md` 12.
    Pendiente integrarlo en el flujo automático de staging/actualización.
  - `player_settings_compat.py` falla con `ValueError: Expected to read 936 bytes,
    but only read 932` (plantilla UnityPy de `PlayerSettings` desfasada para 6000.3);
    no crítico por ahora.
- **`shader_inventory`** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\shaders.log`, `shaders.json`): 66 shaders
  (66 nombres únicos), 0 errores; plataformas por shader: `GLES3Plus` 66/66 y
  `Vulkan` 66/66 (ningún shader solo desktop; `has_desktop: 66`); categorías:
  ui 15, particles 13, other 32, scenery 5, characters 1. `unique_programs: 0`
  (el script no extrajo programas; revisar si hace falta). En Windows Unity 6 no
  hay GLES: probar `-force-vulkan` (HD 620 soporta Vulkan) o conversión.
- **`java LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\java.log`): `java_survey.py` (14,570 literales,
  639 entry points, 47 métodos C# llegan a Java, 11 clases citadas, 84,393 en dex;
  Yodo1 ads 27, permisos/AssetPack 13, Runnable/varios 5; sin Firebase).
- **`jvm LAC` OK** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\jvm.log`): descargados `android-all-14-robolectric`
  y `nativeruntime-dist-compat-1.0.17`, dex2jar sobre 14 `classes*.dex` (flags
  restauradas), host Android compilado, runtime Java en `run/LAC/java/runtime`,
  `run/LAC/unityrecomp_java.cfg` con 20 entradas de classpath. WebView2 SDK
  1.0.3856.49 descargado en `downloads/webview2-1.0.3856.49/` y
  `WebView2Loader.dll` copiado a `run/LAC/`.
- **Primer `build LAC` real** (`C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\build.log`): libil2cpp/API/GC/zlib
  cacheados; glue 35 fuentes, 3 fallos corregidos (PATCHES 9–11:
  `GenericMethod::GetMethod(*gm)`, cast `Il2CppGCHandle` void*, WebView2 SDK ya
  presente); se relanzó el build con `memory_jobs` ajustado (PATCHES 13) para
  usar 4 workers; glue recompiló 3 fuentes, 0 fallos (10 s) y quedó compilando
  `recomp-recomp_gen` (25/96 objs al inicio, 4 workers). Log completo en
  `build/LAC/build.log`; pendiente de terminar/enlazar.

## 2026-12-17 — Sesión 3 (actualización del juego 64→65)

- **Actualización detectada en el teléfono** (Infinix X688B por adb): paquete
  `com.MA.LAC` actualizado a `versionCode=65`, `versionName=2.0.1`
  (`lastUpdateTime=2026-12-17 10:44:08`); OBB nuevo `main.65.com.MA.LAC.obb`.
- **Extracción con adb** (`adb` en `Z:\programas\android crear aplicaciones\sdk\platform-tools\adb.exe`,
  invocado desde `cmd.exe` porque `Z:` no está montado en WSL):
  - `com.MA.lac/base.apk` (nuevo): 99,246,563 B,
    SHA-256 `e3b7fb41fa4bbfd422c3c2371bed4e7d8741f7ea84bf412325f6d3c77a90c023`.
    `unzip -t` sin errores; 2372 entradas; 14 dex; `libil2cpp.so` ARM64
    50,849,904 B; `global-metadata.dat` 6,879,032 B (v39, Unity 6000.3.18f1
    changeset 5ebeb53e4c07, igual que la versión anterior).
  - `com.MA.lac/obb/main.65.com.MA.LAC.obb`: 402,880,516 B,
    SHA-256 `9aef30d5999addd1d8f2c9a850be8d1ef2a338242b16988e04ba8c1bf1e98fc9`.
    ZIP OBB con 11 archivos (`data.unity3d` 346,786,909 B, `resources.resource`
    28,071,936 B, `sharedassets*` y `UnityServicesProjectConfiguration.json`).
  - Anteriores conservados como `com.MA.lac/base_v64.apk` y
    `com.MA.lac/obb/main.64.com.MA.LAC.obb`.
  - `UnityRecomp/jogos/LAC/update.json` apunta a las nuevas rutas.
- **Plan de actualización** (`tools/actualizar.py LAC --plan`): OK; staging
  detecta el stub `data.unity3d` del APK (2,334,604 B) y lo separa como
  `data_stub.unity3d`; OBB aporta el `data.unity3d` grande. Cambios de paquete:
  4 archivos (~66 archivos extraídos). Se lanza la actualización completa en
  segundo plano (`logs/update65.log`): preparar → verificar → localizar →
  analyze → translate → glue → build → dados → java/jvm. Sin cambiar Unity ni
  metadata, pero las direcciones de `libil2cpp.so` cambian: se espera
  regeneración de `recomp_gen` y rebuild de las 97 TUs (incremental con caché
  MSVC). Aviso publicado en `docs/COORDINACION.md` para no lanzar `LAC.exe` ni
  tocar el build durante el proceso.
- **Diagnóstico UI (versión 64, pausado por la actualización)**: antes de
  lanzar la actualización se corrigieron en `recomp/xlat/custom_imports.cpp`:
  (a) `Changed()` ahora indexa por `(objeto, tipo)` para que `get`/`set` del
  mismo objeto no se pisen y no inunden el log; (b) `MaybeSample()` ya no se
  llama desde `Canvas::get_scaleFactor`; (c) el muestreo periódico descarta
  punteros no vistos en los últimos 2.5 s para no llamar icalls sobre objetos
  Unity destruidos (causaba crash `0xC0000005` en `Sample` con un segundo
  `Canvas` obsoleto a los ~20 s); (d) `CR.color` usa kind fijo 6. Observación
  del run `20261217_104320`: el juego pasó solo a `LanMenu` a los pocos segundos
  (probable clic/actividad externa o de otro agente); `MainMenu` se desactivó y
  `Discon` se activó; investigar tras el rebuild.
- **12:08 — primer build v65 falla enlazando y revela fallos del flujo de
  actualización**: `recomp-recomp_gen` compiló las 97 TUs con normalidad, pero
  el enlace falló con `LNK2005` porque `build/LAC/recomp_extra/recomp_000.obj`
  (traducciones suplementarias) seguía generado desde el
  `supplemental_functions.json` de v64 (358 direcciones): al cambiar
  `libil2cpp.so`, muchas de esas direcciones antiguas coinciden ahora con
  funciones generadas v65 de `recomp_gen` y definen los mismos símbolos
  `recomp::f_<addr>`. Además `actualizar.py` había borrado/olvidado los nombres
  manuales y custom que no están en `manual_names.json` fusionado (el fallo
  restauró el `manual_names.json` previo con 8 entradas: `InitializeRuntimeMetadata`,
  `AppendAssemblyNameIfNecessary`, las tres `os::Time::*`, `custom:Cas8AcqRel`,
  `custom:Swp8AcqRel`), y `imports_excluded.txt` restaurado. El estado del APK
  nuevo quedó en `jogos/LAC/apk` y el anterior en `jogos/LAC/_apk_anterior`.
- **Corrección v65 en curso (Agente A)**: reasignadas por capstone todas las
  entradas manuales (InitializeRuntimeMetadata `0x1401efc`; AppendAssemblyName
  `0x140f9e8`; Time: Milliseconds `0x13e6bc0`, 100Nanoseconds `0x13e6c20`,
  SystemTimeAsFileTime `0x13e6cec`; `custom:Cas8AcqRel` `0x14a2ca0`;
  `custom:Swp8AcqRel` `0x14a2da0`; `custom:AndroidJniCleanupRethrow`
  `0x138dad8`); `supplemental_functions.json` regenerado con los 360
  `generated_helper` de v65 (`frontier_classes.json`, incluido `0x138dad8`);
  fusionado con `merge_names.py` en `runtime_names.json` (1605 entradas);
  reconstruido `build/LAC/callimport_targets.txt` (851 direcciones) y borrado
  `build/LAC/recomp_extra` para regenerarlo desde la nueva tabla suplementaria.
  Relanzado `run.cmd glue LAC` (log `logs/glue_v65_fix.log`); después tocará
  `run.cmd build LAC` incremental y `dados`/`java`/`jvm` (el primer intento
  murió antes de `dados`).
- **12:22–12:24 — glue y build v65 correctos**: `run.cmd glue LAC`
  (`logs/glue_v65_fix.log`) terminó con 16,603 bridges, 0 sin traducir,
  360 funciones suplementarias traducidas (7,880 instrucciones, `recomp_extra`)
  y `runtime_imports_gen.cpp`: 379 bound, 31 stub, 84 plt; 410 `RegisterImport`
  (los adaptadores custom `Cas8AcqRel`/`Swp8AcqRel`/`ResumeUnwind` y las
  funciones nativas `InitializeRuntimeMetadata`, `AppendAssemblyNameIfNecessary`,
  `GetTicks100NanosecondsMonotonic` quedaron enlazados; `138dad8` se resuelve
  por la tabla suplementaria). `callimport_targets.txt` quedó en 494 líneas
  tras retirar los 360 objetivos suplementarios y añadir sus CallImport.
  `run.cmd build LAC` (`logs/build_v65_fix.log`) incremental: glue 3 fuentes
  recompiladas en 41 s, `recomp_extra` 2 fuentes en 5 s, sin recompilar
  `recomp_gen`, enlace 16 s → `GameAssembly.dll` 165,321,728 B (12:24:40),
  `GameAssembly.pdb` 82,391,040 B. Copiados ambos a `run/LAC/`.
  Lanzado `trace_ui7.cmd` (80 s, `DUR_TRACE_UI=1` y `DUR_TRACE_INPUT=1`,
  1280x720, prints cada 10 s) para validar la captura DPI y el origen de los
  toques fantasma.
- **12:33–12:38 — dos fallos de arranque v65 corregidos**:
  1. El primer arranque con la DLL v65 nueva (`20261217_122513`) crasheó a
     los 2,6 s en `GlobalMetadata::Initialize/ProcessIl2CppTypeDefinitions`
     porque `run/LAC/LAC_Data/il2cpp_data/Metadata/global-metadata.dat` seguía
     siendo el convertido de v64 (6,865,384 B, SHA
     `b01efb51...`). Las etapas `dados`/`java`/`jvm` no se habían ejecutado al
     morir el pipeline en `build`. Ejecutadas a mano: `run.cmd dados LAC`
     (metadatos v65 `cf7f78de...`, 6,879,032 B; `player_settings_compat`
     sigue avisando 936 vs 932 B), `run.cmd java LAC` (14595 literales, 47
     métodos con Java) y `run.cmd jvm LAC` (paquete 2.0.1/65, classpath de 20
     entradas).
  2. El segundo arranque (`20261217_123314`) crasheó en
     `UnityPlayer!Material::BuildProperties` con
     `Unknown error occurred while loading '.../Resources/unity default resources'`
     y `File's Build target is: 13`. Bug en `tools/dur_setup.py`: al copiar
     los datos del APK, la condición que debía saltar el
     `Resources/unity default resources` de Android comparaba
     `parts == ["unity default resources"]`, pero `parts` es
     `["Resources", "unity default resources"]`, así que sobrescribía el
     fichero de 5,923,140 B del player Windows con el de Android (3,783,412 B,
     build target 13). Corregido a `parts[-1] == "unity default resources"`;
     restaurado el fichero Windows en `run/LAC/LAC_Data/Resources/` y
     relanzado `trace_ui7.cmd` (80 s, trazas UI+input).
- **12:38 — tercer arranque v65**: la escena carga (`first_scene PASS`, UI trace con
  `MainMenu`/widgets y resolución de icalls), pero a los 4,5 s aborta:
  `FATAL: native call UnityEngine.TextGenerator::Populate_Internal_Injected(...)
  ... more than 16 arguments` desde `recomp/xlat/pinvoke_typed.cpp`
  (`kMaxSlots = 16`). Esa icall de Unity 6 tiene 23 argumentos (int, float y
  referencias) y el wrapper Win64 solo cubría 16. Ampliado `kMaxSlots` a 32 y
  `CallMask` a 32 ranuras en `recomp/xlat/pinvoke_typed.cpp`; rebuild
  incremental en marcha (`logs/build_v65_fix2.log`). La captura DPI-aware y el
  render de UI aún no se han podido validar porque el proceso aborta antes de
  terminar el primer frame.

## 2026-12-17 — Sesión 4 (controles PC LAC, NRE de teclado, cuelgue de mapa, HUD móvil)

- **Runtime estable v65**: tras corregir `kMaxSlots=32` en
  `recomp/xlat/pinvoke_typed.cpp` el build v65 arranca, carga la escena y llega
  al menú. Durante la investigación de entrada se confirmó que el juego usa
  `CnInputManager` (CnControls) y `UnityEngine.Input` con ejes/string; los
  métodos traducidos llaman a los icalls de Unity y los `f_<addr>` del juego no
  pasan por `CallImport`, por lo que la interceptación se hace en
  `ResolveIcallImpl` (`recomp/xlat/custom_imports.cpp`) llamando primero a
  `pc::Icall(name)`; si devuelve puntero se registra en `icall_abi::Register` y
  se retorna sin wrappers posteriores. Solo actúa con `pc::Enabled()` (existe
  `run/LAC/PCSettings.json`).
- **Perfil LAC de controles PC implementado** en `recomp/winbuild/pc_input.cpp`:
  detección `"profile":"lac"`/`"actions"`, acciones configurables
  (`W/S/A/D`, `Shift`, `Space`, `C`/`Ctrl`, clic izq/der, `R`, `E`, `F`, `V`,
  `T`, `Tab`, `Esc`, `G`, `X`, `F11`, `Q`), snapshot Win32 por frame,
  recentrado/bloqueo del ratón en gameplay, mapeo de ejes/botones/KeyCode y
  teclado virtual de chat con `ToUnicodeEx` (sin NRE de `TouchScreenKeyboard`,
  desactivando alias mientras se escribe). Configs en
  `profiles/lac/PCSettings.json` y `run/LAC/PCSettings.json`; documentado en
  `docs/PATCHES.md` §14–15.
- **Fix cuelgue de mapa/spawn**: `Object::GetName_Injected` devolvía spans con
  longitud basura; `GetNameImpl` valida y sanea el span (copia UTF-16 a pool
  estático, `VirtualQuery`, `BindingsAllocator::Free` protegido). Validado en
  `logs/tsk_lac2.log` (`OUTCOME respawned`, `nre=0`, `hung=0`) y
  `logs/tsk_lac3.log`; documentado en `docs/PATCHES.md` §16.
- **HUD móvil**: `CustomiseHUDMenu` es hijo directo de `Canvas` y está inactivo
  (`logs/tree_level1.txt`), así que `GameObject.Find` no lo encuentra. Se
  descartaron dos vías que crasheaban `UnityPlayer` al inicio:
  `Resources.FindObjectsOfTypeAll` (`logs/test_lac4.log`) y `GameObject.Find`
  gestionado vía `il2cpp_runtime_invoke`. Descubierto el convenio
  *unmarshal* de los `*_Injected` que devuelven `intptr_t`:
  `(raw & 1) ? GCHandle::GetTarget(raw) : *(Il2CppObject**)raw`, y el puntero
  nativo en `m_CachedPtr` (`obj + 0x10`). Con `UnmarshalObject` + BFS sobre
  `Canvas` (hijos directos primero, límite 4000 nodos) se localiza
  `CustomiseHUDMenu`, se cachea su `Transform` y cada 30 frames
  `HideMobileChildren` desactiva los controles táctiles con
  `GameObject::SetActive_Injected(go, 0)`. En la prueba `_probe_lac.py` se
  ocultaron `VoiceChat`, `PauseTrigger`, `LACEditor`, `CustomizeSave/Reset/Vehicle`,
  `Cam`, `CarEnter`, `CellPhone`, `EmotesTrigger`, `PlayerCtrl` y
  `VehicleControl`, conservando `_Minimap_UI`, `HealthBar`, `_Guns`/`Ammo` y
  `ChatInput`. Documentado en `docs/PATCHES.md` §17.

### Sesión 4 — continuación (controles PC, HUD escala 0, rueda con ratón, cuelgue)

- **Cursor solo en gameplay real** (`test_lac9`, `test_lac10`, `test_lac13`):
  `UpdateCursorReal` bloquea/oculta solo si `GameplayActive()` (señal de
  `PlayerControl`/`PlayerWeapon`/`PlayerOrbitCamera` reciente y
  `Time.timeScale > 0.01`); libera en menú, pantalla previa al spawn, pausa y
  pérdida de foco. Traza `cursor lock=1 frame=22412` tras el primer update de
  gameplay y `cursor lock=0 frame=29197` al pausar con `Esc`.
- **Alias `VirtualKey`** (`LeftCtrl`/`RightCtrl`/`Control`, `LeftShift`,
  `RightShift`, `LeftAlt`, `RightAlt`): validado con `LeftCtrl` →
  `action crouch down/up` (`logs/test_lac12.log`, `logs/test_lac13.log`).
- **Rueda de armas**: `Tab` usa doble flanco (`down || up`) en
  `EvalButtonName`; al mantener `Tab` el cursor se libera
  (`locked = GameplayActive() && !wheelFree`) porque la rueda no cambia
  `timeScale` y `PlayerWeapon::SelectWeaponWheel` (`0x16975a0`) usa la rama de
  escritorio con `Input.mousePosition` respecto al centro de pantalla (o los
  ejes `PS4_RH/PS4_RV` alimentados por `cursorFreeTrack`). Las pruebas
  `test_lac12`/`test_lac13` seleccionaron/equiparon con `Tab` + ratón
  (`08b_wheel_mouse.png`, `09_tab_release.png`, arma equipada 30/300), pero en
  ellas el cursor seguía bloqueado (no había `cursor lock=0` al abrir `Tab`),
  por lo que se corrigió el bloqueo condicional en el build 21:37.
- **Chat `T`**: hook `Application::get_platform()` que devuelve 2 (Windows)
  solo durante `PlayerKillFeed::Update` (flag activado en `OnUpdate`, limpiado
  en `AfterUpdate`), para que el juego use la rama de escritorio que lee `T` en
  vez de la táctil. Validado visualmente en `logs/repro_sniper_202907/`
  (`c01_chat_t`, `c02_chat_typed`, `c03_chat_enter` con
  `Player3 hola mundo`) y de nuevo en `logs/shots_lac_212242/13-15`.
- **HUD móvil oculto con escala 0**: `SetActive(false)` era revertido por el
  HUD y además peleaba con `HUDLayout::ApplyView`/`ShowGroup`. `HideMobileUi`
  ahora busca por nombre (`FindNativeGo`) los 14 objetos táctiles y les pone
  `localScale` a `(0,0,0)` con `Transform::set_localScale_Injected` (a través
  de `GameObject::get_transform_Injected` + `UnmarshalObject`). Validado en
  `logs/test_lac13.log` y `logs/shots_lac_212242/01_spawn.png` (captura
  `-Screen`): sin joystick, sin teléfono, sin botón de recarga ni burbuja CHAT;
  se conservan minimapa, vida/arma/munición. `ChatInput` se controla aparte en
  `UpdateChatInput` (escala 0 ↔ 1).
- **Cuelgue reportado al apuntar/disparar/dejar de apuntar**: reproducido en
  `logs/test_lac11.log` (con juego manual en paralelo) y en
  `logs/test_lac12.log` (prueba automática limpia, última traza
  `action aim up`, `hung=True`, capturas `logs/shots_lac_210446/12+` idénticas
  y congeladas). Tras cambiar el HUD a escala 0 y liberar el cursor en la
  rueda, `logs/test_lac13.log` completó todas las acciones (incluidos
  `fire`/`aim`/`aim up`, `Esc` pausa/reanudar, `Q/R/E/F/G/X` y chat) con
  `alive True hung False`, `NRE (0, 0)` y `EXIT=0`.
- **Prueba ampliada `test_full14`** (`logs/test_full14.log`, capturas
  `logs/shots_full_213719/`): `READY t=368.2`, `OUTCOME respawned t=381.6`,
  `NRE (0, 0)`, `alive True hung False`, `done t=579.2`, `EXIT=0`. El cuelgue
  de apuntar/disparar/dejar de apuntar no se reproduce (`HUNG after unaim?
  False` y 5 ciclos de estrés `aim`/`fire`/`unaim` todos con `hung False`).
  Cursor: `lock=1` tras spawn, `lock=0` al abrir `Tab`, `lock=1` al soltar
  `Tab`, `lock=0` al pausar con `Esc`. Rueda de armas visible con AKM
  seleccionado (`08_tab_hold.png`), equipado al soltar (`09_tab_release.png`,
  30/300); giro de cámara con ratón confirmado (`15_mouse_camera.png`, mira al
  coche gris); chat `T`+texto+Enter (`16-18b`, `Player3 hola mundo`), pausa
  `Esc` y `Q/R/E/F/G/X` registrados. El intento de vehículo no llegó a montar
  al jugador (capturas `21_f.png`–`23b_handbrake.png`: sigue a pie junto al
  coche), aunque las acciones `vehicle`/`horn`/`lights`/`handbrake` llegan al
  juego; falta una prueba dirigida para la validación visual de conducción.
- **`_stack_dump.py`/`_watch_hang.py`**: corregido `GetThreadTimes` (fallaba
  con `None` en `pick_thread`), umbral de cuelgue sostenido 8 s; watcher
  ejecutado sobre PID 11400 en `test_lac13` y PID 15548 en `test_full14` (sin
  cuelgue, proceso terminó limpio).
- **Rama de escritorio de la rueda (build 21:55)**: `ApplicationPlatform()`
  devuelve 2 (WindowsPlayer) también mientras se mantiene `Tab`, forzando la
  rama de escritorio de `PlayerWeapon::SelectWeaponWheel` que elige segmento
  con `Input.mousePosition` relativo al centro de pantalla (en vez de los ejes
  `PS4_RH/PS4_RV`). Validado en `_test_wheel.py` (`logs/test_wheel15.log`,
  capturas `logs/shots_full_215541/`): `OUTCOME respawned`, `NRE (0, 0)`,
  `hung False` tras `unaim` y en 5 ciclos de estrés, `EXIT=0`. Visualmente:
  `02_wheel_open.png` (rueda con AKM), `03_wheel_moved.png` (segmento del
  francotirador resaltado en rojo al mover el ratón), `04_equipped.png`
  (francotirador equipado, 10/100) y `05_aim.png` (mira de francotirador).
  Cursor: `cursor lock=0` al abrir `Tab`, `lock=1` al soltar; watcher PID
  12372 sin cuelgue; sin procesos `LAC.exe` vivos al terminar.

## 2026-12-18 — Sesión 5 (arranque sin argumentos, firewall, compatibilidad sin Vulkan y build distribuible)

- **Arranque sin argumentos**: `force-vulkan=1` añadido a `boot.config`
  (`UnityRecomp/run/LAC/LAC_Data/boot.config` y
  `dist/LosAngelesCrimes-PC/LACGame_Data/boot.config`). El player Windows de
  Unity 6000.3.18f1 de este port solo trae Vulkan compilado:
  `-force-d3d11`/`-force-d3d12`/`-force-glcore` fallan con
  `Forced GfxDevice ... was not built from editor`; `-force-gles` inicializa
  `GfxDevice: OpenGL ES 3` sobre Intel HD 620 pero sale con código
  `3221226356` a los ~1,3 s, antes del menú. Con `force-vulkan=1` arranca sin
  argumentos en copias aisladas.
- **Firewall**: al pulsar PLAY (servidor LAN local) Windows muestra el diálogo
  «Seguridad de Windows» (`Shell_SystemDialog`), que roba foco; `TickLac` sale
  sin foco y el HUD móvil parece no ocultarse (aspecto de cuelgue). En
  automatización se pulsa Permitir (`0.275, 0.90` del rect del diálogo) o
  Cancelar (`0.725, 0.90`). Con el proceso renombrado a `LACGame.exe` el aviso
  puede volver a pedirse una vez; en `full_final_hw2` se manejó correctamente.
- **Compatibilidad sin Vulkan hardware**: se añade SwiftShader (Vulkan por
  CPU) y el Vulkan Loader local a la build. `vulkan-1.dll` (950.864 B),
  `vk_swiftshader.dll` (5.605.968 B) y `vk_swiftshader_icd.json` (API 1.0.5)
  copiados de Brave; avisos y licencia Apache 2.0 en
  `LICENCIAS-TERCEROS.txt`. `UnityPlayer.dll` se parchea con
  `soporte_vulkan/patch_unityplayer.py`: la tabla de preferencia de tipos de
  dispositivo Vulkan de Unity 6000.3.18f1 (offset `0x1f6be20`, VA
  `0x181f6cc20`) pasa de `{2,1,3,0}` a `{2,1,3,4}`; Unity sigue prefiriendo
  discrete/integrated/virtual antes que CPU, pero acepta SwiftShader (tipo 4)
  si no hay GPU. SHA256 original `e702f4b9...`; parcheado `3ba82e4e...`.
- **Lanzador `LAC.exe`**: `soporte_vulkan/launcher.c` (MinGW x64, icono
  `LAC.ico` extraído del exe original) exporta `VK_ADD_DRIVER_FILES` al JSON
  local si el usuario no definió la variable y lanza `LACGame.exe` (stub
  original de Unity renombrado) con cwd = carpeta del juego y los mismos
  argumentos; los datos pasan de `LAC_Data` a `LACGame_Data`. El lanzador sale
  con código 0 y el juego continúa. Probado con GPU nativa: el loader enumera
  Intel HD 620 (`deviceType=1`) y SwiftShader (`deviceType=4`) y Unity elige
  Intel (`Vulkan renderer=[Intel(R) HD Graphics 620]`, `Vulkan device type 1`).
  Simulando ausencia de GPU con `VK_LOADER_DRIVERS_DISABLE=igvk64.json`:
  solo SwiftShader, Unity lo selecciona (`deviceType=4`,
  `Vulkan renderer=[SwiftShader Device (Subzero)]`) e inicializa swapchain
  1280x720 sin crash.
- **Flujo completo con SwiftShader** (`C:\LAC_iso1`, `_soft_flow2.py`,
  `logs/softflow2.log`, `logs/shots_softflow2/`): idioma→privacidad→personalización→atrás→menú→LAN→mapa→PLAY→`Player3 Respawned.` en t=202,5 s (primera
  carga del menú ~50–60 s); captura de gameplay con HUD móvil oculto, `W` y
  sonda de cambios de píxeles con la cámara girando: ~2,75 FPS a 1280x720 en
  i5-7300U; `hung=False`, sin cuelgue. Es un respaldo funcional pero lento.
- **Build final aislada (`C:\LAC_final_iso`, copia de `dist/LosAngelesCrimes-PC`)**:
  `_iso_play.py` adaptado al lanzador (localiza el PID de `LACGame.exe` y
  comprueba vida con `GetExitCodeProcess`) completó el flujo sin argumentos y
  perfil nuevo en `logs/full_final_hw2.log` / `logs/shots_full_final_hw2/`:
  idioma→privacidad→customize→menú→LAN→mapa→PLAY, diálogo de Firewall
  aceptado, `Player3 Respawned.`, `t+5/10/20 alive=True hung=False`, HUD móvil
  oculto (10 objetos, log `PC input LAC: mobile HUD object hidden`), `W`,
  rueda `Tab` con ratón, francotirador equipado (10/100) y mira, `after
  controls alive=True hung=False`, `DONE_ALIVE t=170.5 hung=False
  alive=True fw=2`, sin NRE. Un primer intento (`full_final_hw`) salió de
  forma transitoria tras aceptar privacidad sin crash dump; `_diag_final.py`
  y el segundo intento completaron con normalidad.
- **Prueba final con SwiftShader y lanzador** (`C:\LAC_final_iso`,
  `_soft_final.py`, `logs/soft_final.log`, `logs/shots_soft_final/`): con
  `VK_LOADER_DRIVERS_DISABLE=igvk64.json` (deja solo SwiftShader) el lanzador
  exportó `VK_ADD_DRIVER_FILES` al JSON local y Unity seleccionó SwiftShader
  (`Physical Device ... "SwiftShader Device (Subzero)" deviceType=4`,
  `Vulkan renderer=[SwiftShader Device (Subzero)]`, `Vulkan device type 4`).
  Flujo completo idioma→privacidad→customize→menú→LAN→mapa→PLAY→`Player3
  Respawned.` en t=202,5 s; `FINAL t=219.9 alive=True hung=False`; sonda de
  FPS ~2,75 FPS a 1280×720; `W` avanza al jugador y el HUD móvil queda oculto
  al recuperar foco (`08_after_w.png`; en `07_gameplay.png` aún se veían los
  controles táctiles porque la captura GDI no había activado la ventana).
- **Arranque de copia limpia sin `userdata/`** (`C:\LAC_final_iso` tras borrar
  `userdata`, `_final_probe.py`, `logs/probe_clean.log`): `LAC.exe` sale con
  rc=0, arranca `LACGame.exe` (PID 7740), ventana `LAC`, selecciona Intel
  HD 620 (`deviceType=1`, `Vulkan renderer=[Intel(R) HD Graphics 620]`),
  swapchain 1280x720 y recrea `userdata/android/com.MA.LAC/...` por sí solo.
- **ZIP final**: `dist/LosAngelesCrimes-PC.zip` regenerado desde
  `dist/LosAngelesCrimes-PC/` (634 archivos, sin logs, PDB, scripts, capturas,
  `*.orig`, `userdata/` de pruebas ni sello local `unityrecomp_jdk.txt`),
  verificado con `unzip -t` (`no errors detected`) y con listado `Unzip -Z1`
  (707 entradas = 634 archivos + 73 directorios, 0 entradas de desarrollo);
  `LAC_Data` ya no existe (es `LACGame_Data`). Tamaño
  1.168.999.825 bytes (1,09 GiB) y SHA256
  `94ae42dc9bfd553a3dd4dc240ba4435c73ee029d684a3a716ed62eecda653a1f`.
  Sin procesos `LAC.exe`/`LACGame.exe`/`7z.exe` al terminar.

## 2026-12-18 — Sesión 6 (nativeInput: controles nativos del juego, cursor F3/Tab y editor de mapas)

- **Modo `nativeInput` (opt-in)**: en `pc_input.cpp` con `profile: "lac"` y
  `"nativeInput": true` en `PCSettings.json` el juego usa el `UnityEngine.Input`/
  `Cursor` nativos del player Windows (`inputEntries` se omite; solo quedan los
  arreglos de crashes `TouchScreenKeyboard`, `GetName`, `BindingsAllocator::Free`
  y `persistentDataPath`). Sin `nativeInput` (o `false`) se conserva el perfil LAC
  anterior. Detalle en `docs/PATCHES.md` §19.
  - `Application.get_platform()` se fuerza a 2 (`WindowsPlayer`, log
    `platform override 11 -> 2`) para que el juego ejecute sus ramas de escritorio
    (bloqueo/ocultado del cursor del juego, cámara con ratón, armas).
  - El juego bloquea/oculta el cursor por sí mismo en gameplay; `F3` (verificado
    que el juego no lo usa) lo libera y lo recaptura. `Tab` mantenido libera el
    cursor para elegir arma en la rueda (el juego no distingue teclas Android de
    físicas en `nativeInput`; se mapean por función). `ESC` deja que el propio
    juego abra la pausa y libere el cursor. Mientras el cursor está liberado por
    F3/Tab se neutralizan ejes/botones de ratón (no gira cámara, no dispara ni
    golpea).
  - Mapeo por función del juego: `Space` = saltar (solo salto), `Shift` = correr
    (sin salto por doble Shift: `GetButtonDown/Up("LeftShift")` = false),
    clic izquierdo = disparo/golpe (`PS4_R2`/`vehicleweapon`/`fire1` → ratón 0),
    clic derecho = apuntar (`PS4_L2`/`fire2` → ratón 1), `PS4_R1`/`up` → Space,
    `fire3` → ratón 2, `Tab` → rueda, `cancel` → Escape, `backspace`,
    `leftctrl`/`down`, letras/dígitos. Ejes `Horizontal`/`Vertical` con
    flechas o WASD; ejes de ratón pasan al player salvo override. En el editor
    `down` = LeftCtrl y `up` = Space (cámara voladora).
  - `GetMouseButtonDown(0)` devuelve 0 solo dentro de
    `PlayerOrbitCamera::LateUpdate` (contador de doble toque con clic izquierdo):
    dos clics rápidos hacen melee/disparo y no salto. El doble clic en la UI/editor
    no se toca.
  - Menú de interacción: en `PlayerKillFeed::Update` la consulta de
    `KeyCode 105` (I) se redirige a `122` (Z); `Z` abre el menú, `I` física no hace
    nada. El rastreo del método actual (`PushCurrentMethod`/`PopCurrentMethod`
    desde `OnUpdate`/`AfterUpdate`) sirve para esto y para el doble clic.
  - Toques fantasma: en `nativeInput` el shim ratón→toque se suprime en gameplay
    y rueda de armas (`NativeTouchSuppressed`), pero sigue activo en menús, pausa,
    pantalla de mapa y editor. El HUD móvil también se oculta en gameplay con
    `HideMobileUi()` (cada 30 frames, `GameplayContext() && !InEditor()`); en
    `nativeInput` no se gestiona `ChatInput`, por lo que el botón `CHAT` sigue
    visible (cosmético; no probado en esta sesión). En el perfil custom `TickLac`
    sigue ocultando el HUD cada 30 frames, pero **no** en la escena del editor.
- **Editor de mapas (`LACEditor`) en `nativeInput`**: antes la escena `LacEditor`
  se detectaba como gameplay (el jugador aparece/respawn), con cursor
  oculto/bloqueado y botones de ratón anulados, por lo que no se podía activar
  edición ni guardar. Añadido `LACEditor::Update` como señal (`InEditor`, 60
  frames): libera el cursor y mantiene ratón→toque para la UI del editor sin
  anular los botones/ejes. Comprobado en vivo con `native9` (`logs/editor_probe6.log`,
  `logs/shots_edprobe6/`) y con el build final `native10`
  (`logs/editor_probe8_n10ed.log`, `logs/shots_n10ed/`): cubo (0.087,0.071)
  activa edición; cubo otra vez la desactiva y ejecuta `LACEditor::SaveFiles`;
  log `[LACEditor] saved to: /C:/Users/Admin/.../dist/LosAngelesCrimes-PC/userdata/game/editor/My Map.txt`
  y fichero `My Map.txt` de 748 B en `userdata/game/editor/` (sin carpeta anidada
  `C:`). En `logs/editor_probe7.log` / `logs/shots_edprobe7/` (native9): al
  reentrar, `[LACEditor] Loaded from disk: 0.7 KB`, se crea `My Map.jpg`
  (miniatura, 62.906 B), el panel SAVE-DATA del menú principal lista `My Map`
  (748 Byte) y el editor muestra la rejilla y el jugador. `CommandTutorial.txt`
  (38.139 B) se autogenera al arrancar y no es un guardado.
  - **Perfil stock (sin `nativeInput`)**: el build antiguo (backup de dist,
    `logs/editor_probe8_stock.log`, `logs/shots_stocked/`) ocultaba la UI del
    editor (`HideMobileUi` escalaba a 0 `LACEditor`/botones en la escena
    `LacEditor`) y dejaba el cursor bloqueado en la cámara, por lo que no se
    podía editar ni guardar. Corregido en `native10`: `GameplayActive()` devuelve
    false en `InEditor()` y `TickLac()` no llama a `HideMobileUi()` en el editor.
    Verificado con `native10` y `PCSettings` stock (`logs/editor_probe8_stocked10.log`,
    `logs/shots_stocked10/`): UI visible, cursor libre, edición ON/OFF y
    `[LACEditor] saved to: .../userdata/game/editor/My Map.txt` (748 B).
  - La ruta de guardado funciona con la capa de rutas existente: `GetDataPath()`
    → `Application.persistentDataPath` inyectado (`userdata/game`),
    `Directory.*` → `Interop/Sys` → `SystemNative_*` de `pal_windows.cpp`
    (`RegisterPalImports`, log `Windows ClassLibraryPAL: 19 SystemNative_* imports bound`,
    `Wide()` aplica `recomp::HostPath`), y `StreamWriter` → `MonoIO_Open` con
    `DUR_MONOIO_PATH`/`WithHostPaths` (`custom_imports.cpp`). El `/C:/...` del
    log es cosmético.
- **Builds**: `native8` SHA1 `b56e7d2c6663290d279a43ded46dc285d97e3efd`
  (165.395.968 B); `native9` SHA1 `0c98807548d13a4166a2f63845955832ca185e12`
  (165.396.992 B, añade detección de editor); `native10` SHA1
  `2d27390d8267c903b4b7d31b6d9966b3452d285a` (165.396.992 B, añade HUD móvil
  en `nativeInput` y arreglo del editor en perfil stock). `native10` está en
  `UnityRecomp/build/LAC/`, `UnityRecomp/run/LAC/`, `dist/LosAngelesCrimes-PC/`
  y `dist/LosAngelesCrimes-PC-native/`. Logs `logs/build_lac_native8.log`,
  `logs/build_lac_native9.log`, `logs/build_lac_native10.log`.
- **Pruebas en vivo**:
  - `logs/native_lac_test9.log` + `logs/shots_test9/` (v65, `nativeInput`,
    native9): `Z` abre «Interaction Menu», segundo `Z` lo cierra, `I` no hace
    nada, `Z` lo reabre; `Space` salta (clip `space_jump`, 36 frames); doble
    `Shift` no salta (clip `shift_double`, 41 frames); doble clic izquierdo
    ejecuta puñetazo sin saltar (clip `dblclick_melee`, 47 frames); clic
    izquierdo + `Q` de referencia (`melee_unarmed`); `W` mueve; `F3`
    libera/recaptura el cursor; la parte final de ese test quedó contaminada por
    un aviso Bluetooth de Windows que robó foco y pausó el juego (`17_wheel_open.png`,
    `19b_armed_aim.png` muestran la pausa y el panel de Bluetooth).
  - `logs/native_lac_test10.log` + `logs/shots_test10/` (native9, sin
    contaminación): flujo completo limpio con `F3` (liberar/mover/clic libre sin
    disparar/recapturar), `Tab` (rueda con cursor libre, `17/18_wheel_moved.png`,
    selección de `AKM`), clic derecho apuntar y clic izquierdo disparar
    (`19b_armed_aim.png` 30/300, `19c_armed_firing.png` 0/300), `ESC` pausa con
    cursor libre (`20_pause.png`). En native9 aún se veían iconos móviles
    (`CHAT`, micro, pulgar, cámara, puerta).
  - `logs/native_lac_test10n.log` + `logs/shots_test10n/` + `logs/recomp_test10n.log`
    (build final `native10`, `nativeInput`): mismo flujo completo limpio
    (`F3`, `Tab`/rueda, `AKM`, apuntar/disparar, `ESC`); log
    `PC input LAC: mobile HUD object hidden (scale 0)` para `VoiceChat`,
    `PauseTrigger`, `Cam`, `CarEnter`, `CellPhone`, `EmotesTrigger`, `PlayerCtrl`,
    `VehicleControl`, `JoystickCtrl`, `Shootside`; `17_wheel_open.png` y
    `19b/19c_armed_*.png` muestran solo `CHAT` y minimapa/armas, sin FATAL ni
    `hs_err`.
  - Editor: `logs/editor_probe8_n10ed.log`/`shots_n10ed` (native10+nativeInput)
    y `logs/editor_probe8_stocked10.log`/`shots_stocked10` (native10+stock):
    ambos guardan `My Map.txt` de 748 B.
- **Entrega / empaquetado**:
  - `dist/LosAngelesCrimes-PC/`: entrega principal v65 con el perfil stock
    (`PCSettings.json` con `actions`, sin `nativeInput`) y `GameAssembly.dll`
    `native10`. Incluye los fixes de rutas/PAL/MonoIO, PAL de clase y editor;
    el comportamiento de input por defecto sigue siendo el perfil custom LAC.
  - `dist/LosAngelesCrimes-PC-native/`: copia de prueba con `nativeInput: true`
    en `PCSettings.json` (sin `actions`) y el mismo `GameAssembly.dll` `native10`.
  - Ambas dist limpias (sin `userdata/`, logs de prueba ni `hs_err`).
    `UnityRecomp/run/LAC/` actualizado a `native10` con `PCSettings` de
    `nativeInput`; `UnityRecomp/profiles/lac/PCSettings.json` conserva el perfil
    stock con `actions`. Backup temporal fuera del repo en `/tmp/opencode/v65_backup/`.
    El ZIP antiguo `dist/LosAngelesCrimes-PC.zip` (sesión 5) no se regeneró.
    Eliminado `UnityRecomp/jogos/LAC/_apk_anterior/` (481 MB de extracción
    antigua) y scripts/recortes temporales (`_editor_probe*.py`, `_native_test9.py`,
    `logs/_crop_*.png`, `logs/_sheet_*.png`, `logs/_pltmap.py`, `logs/_scan200.py`).
- **Límites / no verificado**: el flujo completo de gameplay automatizado se
  verificó en `nativeInput` (native10); en la dist principal stock no se repitió
  el flujo completo de gameplay tras el último cambio (solo editor, que es la
  rama tocada; el resto del perfil stock no cambió y ya estaba probado en
  sesiones anteriores). No se probaron misiones/combate prolongado, todos los
  vehículos ni el chat `T` en `nativeInput`. El botón `CHAT` sigue visible en
  `nativeInput`. El crash JVM esporádico de Yandex Ads (`hs_err`, OpenJDK 21) es
  externo al port y no se toca; `libnms`/`libpglarmor` no se revirtieron.

## 2026-12-18 — Sesión 7 (teléfono abierto con cursor y ventana redimensionable/maximizable)

- **Teléfono en juego (flecha arriba)**: `CellPhoneUI` (script 308 en
  `level2..level10`; `CellPhoneControl+0xf0` → `CellPhoneUI`; flag +0x20
  abierto; `CellPhoneUI::Update` en 0x15c2cb4) alterna con `Backspace` o con
  `D-PadVertical < 0` (latch +0x150). En `pc_input.cpp`:
  - `NoteGameplayUpdate` lee el flag `+0x20` de `CellPhoneUI::Update` →
    `st.phoneShown` / `st.lastPhoneUpdateFrame` (log
    `PC input LAC: cell phone open (frame=N)` / `closed`). `PhoneOpen()` exige
    muestra reciente (`<= 10` frames) y `!InEditor()`.
  - `D-PadVertical` se alimenta de la flecha arriba física (`VK_UP` = 273): en
    `nativeInput` por `NativeMappedAxis` (`-1` si `PhysicalKey(0,273)` y
    gameplay sin editor); en stock/custom por `EvalAxisName` con
    `st.keyHeld[VK_UP]`. `Backspace` ya estaba mapeado a `VK_BACK`.
  - Con el teléfono abierto: en stock/custom `GameplayActive()` devuelve false
    (no bloquea ni oculta el cursor); en `nativeInput` el override de cursor se
    activa con motivo `phone` (cursor visible/libre y movible, log
    `cursor override on (reason=phone frame=N)`), `NativeMouseButton` deja pasar
    los clics a la UI uGUI/EventSystem (`StandaloneInputModule`) y se anulan
    ejes/botones/alias de gameplay (`LFire`/`LAim`/`LMelee` incluidos) para que
    el clic sobre el teléfono no gire la cámara ni dispare/golpee.
  - **Verificado con el DLL final**:
    - `nativeInput`: `logs/native12_phone_test.out` + `logs/shots_native12phone/`
      (previo `logs/native11_phone_test3.out` + `logs/shots_nat11c/`). Flecha
      arriba abre el teléfono; `STATE phone_open` cursor `showing=1` libre y
      movible (`959,553` → `1088,626`); clic en Ajustes `(0.703,0.745)` cambia
      la pantalla de inicio del teléfono a la lista de Ajustes (comparar
      `22_phone_moved.png` y `23_phone_click.png`); `Backspace` cierra y
      recaptura; `F3` tras cerrar libera/recaptura; `ESC` pausa; reapertura y
      cierre de nuevo; sin crash (`Player.log` sin `Crash!!!`).
    - stock/custom: `logs/stock12_phone_test.out` + `logs/shots_stock12phone/`
      (previo `logs/stock11_phone_test.out` + `logs/shots_stock11/`). Gameplay
      con cursor oculto/bloqueado; flecha arriba abre con cursor visible/libre;
      el clic en Ajustes también cambia a la pantalla de Ajustes; `Backspace`
      cierra/recaptura; pausa, reapertura y cierre; sin crash.
- **Ventana redimensionable / maximizable / restaurable** (`pc_input.cpp`,
  compartido por ambos perfiles; en la dist stock/custom no hay `nativeInput`
  pero sí se instala el hook):
  - El player Android arranca con estilo `0x14ca0000` (sin `WS_THICKFRAME` ni
    `WS_MAXIMIZEBOX`). `EnsureResizableWindow` añade
    `WS_THICKFRAME|WS_MAXIMIZEBOX|WS_MINIMIZEBOX` (queda `0x14cf0000`) solo en
    ventana de escritorio normal (no `WS_POPUP`/`WS_CHILD`) y subclasea el
    WndProc con `ResizeWindowProc`.
  - `WM_GETMINMAXINFO`: `DefWindowProcW` y mínimo de arrastre 640x480.
  - **Staging anti-crash**: el camino directo de `WM_SIZE` de Unity recrea el
    swapchain Vulkan de forma que crashea el driver Intel (`igvk64`
    31.0.101.2134; también crasheó filtrar solo `WM_SIZE` y `-force-gfx-direct`;
    SwiftShader sí redimensiona sin crash). En `WM_WINDOWPOSCHANGING` (salvo
    `g_resizeAllow`): si el tamaño exterior pedido cambia, se calcula el
    cliente con `AdjustWindowRectEx`; si coincide con el cliente actual o con
    el tamaño interno del motor (`Screen::get_width()/get_height()`), se deja
    pasar; si es el tamaño objetivo con `g_resizeAllowNext`, se registra
    `resize stage 2: allowing Unity window resize...` y se deja pasar; si la
    ventana está maximizada (`IsZoomed`) se ignora el tamaño de monitor
    completo que pide Unity; en otro caso se congela la ventana en su rect
    actual (`return 0`), se guarda el cliente objetivo y `g_resizePending`.
    En el tick siguiente `ApplyPendingWindowResize` llama a
    `Screen::SetResolution_Injected(cw,ch,3,...)` (camino seguro del motor) y
    actualiza `normalClientW/H` si no está maximizada.
  - **Maximizar/restaurar**: `WM_SYSCOMMAND` (`SC_MAXIMIZE`/`SC_RESTORE`) y
    doble clic en barra de título (`WM_NCLBUTTONDBLCLK` en `HTCAPTION`) se
    interceptan (salvo `g_resizeAllow`). `wantMaximize` calcula el cliente
    máximo estándar = ancho del área de trabajo x alto del área de trabajo
    menos la diferencia de marco (1920x1001 en 1920x1030, marco 18x47), fija
    objetivo/`allowNext`, llama a `SetResolution` y al tick siguiente ejecuta
    `ShowWindow(hwnd, SW_MAXIMIZE)` con `g_resizeAllow=true` (queda
    `IsZoomed=1`, rect `-9,-9 1938x1048`, cliente 1920x1001). `wantRestore`
    vuelve al último tamaño normal (`normalClientW/H`, o `PCSettings`) con
    `SetResolution` modo 3. Se descartó `FullScreenMode.MaximizedWindow`
    (modo 2) porque Unity pide 1920x1051 y no deja `IsZoomed`.
  - **Arranque**: si el registro de Unity conserva un tamaño distinto a
    `PCSettings.json` (p. ej. 1600x900 o 1920x1051), antes la ventana quedaba
    en el tamaño viejo porque el `WM_WINDOWPOSCHANGING` de 1280x720 se
    congelaba cuando el swapchain ya estaba en 1280x720. Corregido:
    `SetUnityResolution` fija objetivo/`g_resizeAllowNext`, y
    `WM_WINDOWPOSCHANGING` deja pasar el resize si coincide con el tamaño
    interno del motor (`Screen::get_width()/get_height()`), con log
    `resize stage 2: allowing Unity window resize to client 1280x720 (frame=1)`.
    Verificado arrancando con registro 1280x720: la ventana queda en
    `(311,156,1609,923)` cliente 1280x720 en `native12` y `stock12`.
  - **Verificado con el DLL final**:
    - `nativeInput`: `logs/native12_window_test.out` + `logs/shots_native12/`:
      `CHECK boot_1280x720`, `click_max_1`, `click_restore_1`,
      `dblclick_max_1`, `dblclick_restore_1`, `click_max_2`, `click_restore_2`,
      `dblclick_max_2`, `dblclick_restore_2`, `drag_resize` → todos PASS;
      maximizado `(-9,-9,1929,1039)` cliente `1920x1001` `zoomed=True`; restaurado
      `(311,156,1609,923)` cliente `1280x720` `zoomed=False`; arrastre real de
      borde inferior derecho (eventos de ratón `SendInput`) de 1280x720 a
      1460x822; `NOCRASH` (`Player.log` sin `Crash!!!`).
    - stock/custom: `logs/stock12_window_test.out` + `logs/shots_stock12/`:
      los 10 checks PASS (max/restore por clic y doble clic ×2, arrastre de
      borde a 1469x827, arranque 1280x720); `NOCRASH`.
    - Ciclo programático previo (max/restore con `WM_SYSCOMMAND` y staging
      tras el arreglo) sin crash; los logs temporales de esas iteraciones se
      retiraron en la limpieza.
  - **Límite/no verificado**: el arrastre de borde se probó con eventos de
    ratón simulados (`SendInput`/`mouse_event`) sobre `HTBOTTOMRIGHT`, no con
    arrastre humano; solo en esta máquina Intel HD 620 (`igvk64`); no probado
    con otras GPU/Drivers ni con SwiftShader en esta ronda. El crash esporádico
    de JVM de Yandex Ads (`hs_err`, OpenJDK 21) sigue siendo externo al port.
- **Controles finales (regresión con el DLL final)**: `nativeInput`:
  `logs/native12_controls_test.out` + `logs/shots_native12ctl/` (prueba
  `_native_test.py`): melee clic izquierdo + `Q`, `W`, `F3` libera/mueve/clic
  libre/recaptura, `Tab` rueda con cursor libre/movible/cierre, clic derecho
  apuntar, clic izquierdo disparar, `ESC` pausa con cursor libre;
  `ALIVE_END alive=True hung=False`, `DONE`, sin crash. En `native12phone` y
  `stock12phone` también se validaron flecha arriba/`Backspace`/`F3`/`ESC`.
  El editor de mapas no se re-probó con el DLL final; su lógica (`InEditor`,
  `HideMobileUi`, guardado `My Map.txt`) no cambió desde `native10`, donde se
  verificó en ambos perfiles (`logs/editor_probe8_n10ed.log`,
  `logs/editor_probe8_stocked10.log`, `logs/shots_n10ed/`,
  `logs/shots_stocked10/`).
- **Builds y dists finales**:
  - `native11` (teléfono) SHA1 `0d6b1bf77f5ee5a1ceecfb7a58f9cb4daa32b613`;
    build final `native12` (teléfono + ventana) SHA1
    `e298a449f20493a956990f12f58a5f586a32e878`, 165.403.136 B, compilado con
    `run.cmd build LAC` (`logs/build_lac_final.log`). Copiado e idéntico en
    `UnityRecomp/build/LAC/`, `UnityRecomp/run/LAC/`,
    `dist/LosAngelesCrimes-PC/` y `dist/LosAngelesCrimes-PC-native/`
    (`GameAssembly.dll` y `.pdb`).
  - `dist/LosAngelesCrimes-PC/`: perfil stock/custom (`PCSettings.json` con
    `actions`, sin `nativeInput`, `renderer:"auto"`, 1280x720).
    `dist/LosAngelesCrimes-PC-native/`: `nativeInput: true` (sin `actions`,
    `renderer:"auto"`, 1280x720). Ambas con el DLL final y
    `globalgamemanagers` original verificado por SHA1
    (`bfc5a7327d240d301671ef9ea622abc778950f89`).
  - Limpieza: `userdata/` de ambas dists, `unityrecomp_recomp.log`/
    `unityrecomp_stderr.log` de las dists, scripts/backups/capturas temporales
    `logs/_*` (incluidos backups de `pc_input.cpp`, DLL antiguo, scripts de
    resize y logs de builds intermedias). Se conservan las evidencias
    `logs/shots_native12*`, `logs/shots_stock12*`, `logs/shots_native12ctl`,
    `logs/shots_nat11c`, `logs/shots_stock11`, `logs/editor_probe*`,
    `logs/shots_n10ed`, `logs/shots_stocked10` y los `.out`/`.log` de prueba.
- **Entrega final de `dist/` (petición posterior)**: se conserva únicamente
  `dist/LosAngelesCrimes-PC/` y `dist/LosAngelesCrimes-PC.zip`, regenerado desde
  esa carpeta (mismo DLL final SHA1
  `e298a449f20493a956990f12f58a5f586a32e878`, `PCSettings.json` stock con
  `renderer:"auto"` y 1280x720; sin `userdata/` ni logs). Se eliminaron
  `dist/LosAngelesCrimes-PC-native/` y el ZIP antiguo de la sesión 5.

## 2026-12-19 — Sesión 8: lote de bugs v65 (F3, editor, menú, Z, F11) y auditoría de crashes

- **T1 F3 (stock/custom)**: `TickLac()` alterna `stockCursorFree` con el flanco físico de
  `VK_F3` en gameplay (`!InEditor() && InGameplay() && !PhoneOpen()`); libera/recaptura el
  cursor vía `GameplayActive()` y anula mirada/disparo/apuntado/melee mientras está libre.
  `nativeInput` ya lo tenía. Compilado OK (`logs/build_lac_t1.log`). Sin prueba en vivo.
- **T2 editor de mapas**: `HideEditorOverlays()` colapsa a escala 0 el Canvas del teléfono y
  todos los hijos directos del Canvas de HUD salvo `LACEditor`, `LACEditorSaveICOn`,
  `LACEditor_Loading_Slider` y `PauseMenu`; shim de toque siempre instalado y gateado por
  `pc::TouchAllowed()` (solo editor en stock/custom, siempre en `nativeInput` con su
  supresión dinámica); `UpdateChatInput` no corre en el editor. Compilado OK
  (`logs/build_lac_t2.log`, SHA1 `c0a2f26f7528883bb29f42e3b022400476948784`). Sin prueba en vivo.
- **T3 resolución al volver al menú**: `GtaMenuControl::CheckRes`/`SettingsControl::CheckRes`
  llamaban a `Screen.SetResolution(1280,720,...)`; `pc::KeepGameResolution()` +
  `screen_android::SetResolution` ignoran esas peticiones tras `applied` y mantienen el
  cliente/modo reales de la ventana (solo resincronizan el motor si diverge). Compilado OK
  (`logs/build_lac_t3.log`, SHA1 `b7294f95b21302063646c3582694c78612d9704e`). Sin prueba en vivo.
- **T4 tecla Z**: redirect `KeyCode.I` 105→122 (Z) en `EvalKeyCode` (stock/custom) cuando
  `InKillFeedUpdate()`, igual que `nativeInput`; Z física abre/cierra el menú de interacción,
  I física no hace nada. Compilado OK (`logs/build_lac_t4.log`, SHA1
  `bf0e5051cecee150b53ab869d6db622acf0c264a`). Sin prueba en vivo.
- **T5 F11**: `lac::EnterFullscreen/ExitFullscreen/ToggleFullscreenLac` usan
  `Screen.SetResolution` directo (sin staging, `g_resizeAllow` solo durante la llamada) a
  `FullScreenWindow` (modo 1) en resolución del monitor; guardan/restauran estilo, marco,
  posición, cliente y estado maximizado (`WS_MAXIMIZE`/`WS_MINIMIZE` limpiados del estilo
  normal; si estaba maximizado encola `wantMaximize` staged al salir). `TickLac` usa la acción
  `actions.fullscreen`; `TickNativeInput` detecta su flanco físico (F11 por defecto);
  `ApplySettings` encamina el arranque `fullscreen:true` por `EnterFullscreen`. Compilado OK
  (`logs/build_lac_t5.log`, SHA1 `a4152940e61a99accc3afcd997aa2794e1bb1eff`). Sin prueba en vivo.
- **T6 auditoría de crashes/hangs**: 13 reportes `Crash_2026-12-19_*` (todos pre-T1):
  11/13 `0xc0000005` en `igvk64.dll` (driver Intel HD 620 31.0.101.2134; 9 en `+0x5d65f6`,
  2 en `+0x5ea642`), 2/13 en `UnityPlayer.dll+0x8b15d6` (tabla de objetos gráficos);
  `033208898` precedido de tormenta de swapchain `1920x1001`/`1280x720`/`1920x1051`, ligada
  al path de resize antiguo ya abordado por staging/T3/T5. `Player.log`/`Player-prev.log`
  recientes acaban en `[PlayerControl] ... Respawned.` sin `Crash!!!` ni dump (builds
  pre-T1). Revisado el código del port sin encontrar causa reproducible adicional; sin
  cambio especulativo. Hooks Vulkan de terceros cargados (OBS, TikTok, RTSS) y crash JVM de
  Yandex Ads (`hs_err`) permanecen externos. Se recomienda probar el build final sin esos
  overlays y adjuntar `Player.log`/`Crashes` nuevos si ocurre.
- **Build final y entrega**: `run.cmd build LAC` OK (`logs/build_lac_final.log`), DLL
  165.413.376 B SHA1 `05cc23e803e6f844cc3dcd532809e61b576c7112` (mismo código que T5,
  reenlazado), PDB SHA1 `bdec9d47ff883bb06f0c0fd753f2733c0712a404`. Copiado a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`; limpiados `userdata/` y logs de la
  dist; `globalgamemanagers` original intacto (SHA1
  `bfc5a7327d240d301671ef9ea622abc778950f89`); `dist/LosAngelesCrimes-PC.zip` regenerado
  desde esa carpeta (1.208.743.139 B, 708 entradas, SHA1
  `5ff92ba542c7fbbde0f75c6f921f2922a540d734`, SHA256
  `2116ac93888f5da762ffe80cb76d7ae80b489917e34c4d52983e13e36af16857`; `unzip -tq` sin
  errores, sin `userdata/` ni logs); scripts temporales `logs/_*` eliminados. Entrega sin
  `LosAngelesCrimes-PC-native/`
  (perfil `nativeInput` opt-in con `"nativeInput": true` en una copia de `PCSettings.json`).
- **Verificación**: solo compilación/enlace y auditoría de logs/dumps; **ninguna prueba en
  vivo** de T1–T5 ni del build final (según instrucción). Detalle en `docs/PATCHES.md` §21.

## 2026-12-19 — Sesión 9: eliminación completa de anuncios (solo versión PC) y `LAC.exe -console`

- **Contexto**: el reporte de T8 (cuelgue en gameplay con "No Responde") tenía como última
  línea del `Player.log` `[GameManager][Ad] played long enough to show ads.` + dos
  `Curl error 6` contra `cdp.cloud.unity3d.com`, sin `Crash!!!` ni dump. A petición del
  usuario se eliminó toda la publicidad **solo del port de PC**; el APK original no se tocó
  (SHA1 `a26c73b2185462519141fba553051a85e1b42789`).
- **Código del juego**: 624 métodos de anuncios neutralizados con overrides nativos
  (`ad_removal_void` ×502, `ad_removal_zero` ×122) en `recomp/winbuild/ad_removal.cpp`,
  mapeados en `jogos/LAC/pc_hooks.json`; `tools/dur.py` resuelve los hooks y pasa
  `--override` a `arm64_recomp.py`. Traducción OK (`logs/translate_lac_ads.log`: 168.234
  funciones, 624 overrides); build OK (`logs/build_lac_ads.log`: 96/97 TUs de `recomp_gen`,
  9.535 s, 0 fallos; enlace 13 s).
- **Java**: `java_runtime.py` con `"strip_ad_sdks": true` (solo LAC) elimina 58.043 clases
  de SDKs de los 14 JARs (26.350 conservadas, 0 referencias colgantes), filtra 12 meta, 6
  permisos, 105 componentes y 87 actividades del manifiesto (`app.json`: 11 meta, 16
  permisos, 3 actividades, 17 componentes), omite/borra los 6 `.so` publicitarios (quedan 9,
  incluidos `libnms`/`libpglarmor`), y reduce `app.apk` de 99.246.563 a 63.250.466 B
  quitando 14 dex, los `.so` de anuncios y assets/META-INF de SDKs, conservando
  `resources.arsc` y recursos del juego.
- **Verificación estática**: 14 JARs, 26.350 clases, 0 referencias colgantes, 0 clases/
  componentes/librerías de anuncios, `app.apk` con 0 dex y 0 `.so` publicitarios; sin
  `userdata/`, logs ni `java/apk/` en la dist.
- **`LAC.exe -console`**: lanzador con consola en tiempo real (`[unity]`, `[port]`,
  `[stderr]`, líneas `[estado]`), sin cambios en el arranque normal; documentado en
  `soporte_vulkan/README.md`.
- **Entrega**: DLL 164.847.616 B SHA1 `8ae453b22f49937f3f89e902b4d45abd27b5c800`, PDB SHA1
  `4b2aefe571745bb5c3f1f5b76a27613aec9ea271`; `dist/LosAngelesCrimes-PC.zip` 1.022.924.528 B,
  688 entradas, SHA1 `32b91691e17f140658b3afb2a0e302fbe34c2277`, SHA256
  `07e796f3748e544350593a9c94ab20cd4c29d42abec066ddc46ad9935ba167cd`; `unzip -tq` sin
  errores.
- **Límites**: sin prueba en vivo (instrucción del usuario); T8 sigue abierto si el cuelgue
  reaparece. Detalle en `docs/PATCHES.md` §22.
- **Reprueba T8 (17:57)**: sobre el build sin anuncios el usuario giró la cámara
  "extremadamente rápido" y el juego volvió a quedar en "No Responde". `Player.log` acaba
  en `[PlayerControl] MRHRSA Respawned.` sin `Crash!!!`; sin `Crash_*`, sin `.dmp` nuevo,
  sin evento WER; `unityrecomp_recomp.log` termina en el icall `Random.Range` (81 únicos
  < 400; no se llegó a `ReflectionProbe::RenderProbe`). Renderer Intel HD 620
  (`igvk64.dll`). Mismo patrón que T6 pre-T1: no era la publicidad.
- **Diagnóstico de cuelgues**: `_stack_dump.py` corregido (leía `p[3]`=`f` del mapa en vez
  de `p[1]`; ahora traduce `f_<rva>` a firma C# con `methods.json`, cache
  `logs/recomp_names.json`), con `--samples/--interval-ms/--raw` y módulo real del RIP.
  `_watch_hang.py --launch` lanza el juego, detecta la ventana `UnityWndClass`, espera 8 s
  de cuelgue y guarda `logs/hang_stack_<pid>_<hora>.txt` (10 muestras cada 150 ms);
  `watch_hang.cmd` lo invoca sobre `dist/LosAngelesCrimes-PC/LAC.exe`. Verificado sin
  juego (mensajes de ventana no encontrada) y resolución de símbolos con Python de Windows.
  Detalle en `docs/PATCHES.md` §23.
- **Volcado 18:12 (T8, `logs/hang_stack_17940_20261219_181231.txt`)**: 10 muestras
  idénticas del hilo principal (`hung=True`, pid 17940): RIP `win32u.dll+0x5fa4`
  (`NtGdiDdDDIWaitForSynchronizationObjectFromCpu`, syscall `rax=0x1268`), retorno en
  `[rsp]=igvk64.dll+0x5ef195`. Bloqueado en una espera de fence GPU del driver Vulkan
  Intel `igvk64.dll` 31.0.101.2134, misma zona que los crashes de T6; sin `Crash_*`,
  `.dmp` ni evento WER/TDR; `Player.log` acaba en `[PlayerControl] MRHRSA Respawned.`.
  No es publicidad ni código traducido. Se corrigió el layout `STACKFRAME64` de
  `_stack_dump.py` (offsets 0x00/0x20/0x30 y modos `AddrModeFlat=3`, callbacks
  `SymFunctionTableAccess64`/`SymGetModuleBase64`) y se validó StackWalk64 con un proceso
  Python auxiliar (9 frames, sin lanzar el juego). Pendiente: repetir `watch_hang.cmd` con
  el dumper corregido para obtener la cadena completa, cerrar overlays Vulkan de terceros
  y valorar actualización de driver Intel o SwiftShader como diagnóstico.
  Detalle en `docs/PATCHES.md` §23.

## 2026-12-19 — Sesión 10: mitigación de T8 (driver Vulkan) y controles del helicóptero (T9)

- **T8, volcado 18:46 (pid 11152, `logs/hang_stack_11152_20261219_184626.txt`)**: 10/10
  muestras idénticas del hilo principal: `win32u`
  `NtGdiDdDDIWaitForSynchronizationObjectFromCpu` (`rax=0x1268`) ← `igvk64.dll+0x5ef195`
  ← `igvk64.dll+0x54ea4c` (driver Intel 31.0.101.2134) ← `UnityPlayer.dll+0x8dc141`
  (`GfxDeviceVK::WaitForPresentationImpl+0x301`) ← … ← `MainMessageLoop`/`UnityMain` ←
  `LACGame.exe+0x11f6`; sin `GameAssembly` ni `Crash!!!`. `WaitForPresentationImpl`
  (RVA `0x8dbe40`) llama `vkWaitForFences` (IAT `0x18219e958`) con `waitAll=1` y timeout
  `UINT64_MAX`; la fence de presentación nunca se señaliza y el hilo principal queda
  bloqueado en el driver Vulkan Intel. No es publicidad ni código traducido.
- **Análisis de threading y mitigación**: `CalculateGfxDeviceThreadingMode` (`0x700d10`)
  solo reconoce en `gfx-threading-mode` `native`→4, `legacy`→3, `split`→6, `off`→2; las
  claves de fuerza válidas son `force-gfx-direct=1`→0 (Direct), `force-gfx-st=1`→1
  (NonThreaded), `force-gfx-mt=1`→2 (Threaded). Las líneas originales
  `gfx-disable-mt-rendering=1` (no consumida) y `gfx-threading-mode=4` (valor no válido)
  no hacían nada. `AdjustThreadingModeForAPI` (`0x700fb0`) se llama desde `0x1807011f0` al
  inicializar el renderer y no altera ese resultado. El parser de `wait-for-present`
  (`0x180701662–0x1807016dc`) acepta `end-of-frame`→0, `after-script-update`→1,
  `after-script-late-update`→2, `wait-for-present`→3 y escribe `+0x2654` (getter
  `0xf9600`, setter `0xf9620`), no `+0x2658`. Añadido `force-gfx-direct=1` a
  `dist/LosAngelesCrimes-PC/LACGame_Data/boot.config` y
  `UnityRecomp/run/LAC/LAC_Data/boot.config` (Direct elimina el hilo de render separado y
  la espera contra la fence de presentación). Alternativas si persistiera: `force-gfx-st=1`,
  `wait-for-present=after-script-late-update`, cerrar overlays Vulkan de terceros o
  actualizar driver Intel (31.0.101.2134 → 31.0.101.2145+). `-force-gles` aborta (~1,3 s,
  código `3221226356`); `-force-d3d11/-d3d12/-glcore` no están construidos; SwiftShader
  solo diagnóstico (~2,75 FPS). APK original y
  `UnityRecomp/jogos/LAC/apk/assets/bin/Data/boot.config` sin tocar.
- **T8 sin prueba en vivo** (instrucción del usuario): mitigación aplicada y documentada;
  el usuario debe cerrar overlays, girar la cámara rápido/cargar el mapa y confirmar; si
  vuelve a colgarse, capturar con `watch_hang.cmd` y probar las alternativas.
- **T9 hecho**: análisis de `HelicopterControl` (`Update`→`SlowUpdate`→`Controls`→`Logic`)
  confirmó que `SlowUpdate` fija `[+0x118]` = `isLocalPlayer` del ocupante `[+0x108]`.
  La rama móvil (stock/custom) lee `GetButton("W")`/`GetButton("S")` para el colectivo y
  `GetAxis("Horizontal"/"Vertical")` (WASD) para cíclico; la rama escritorio (`nativeInput`
  o rueda de armas) lee `Input.GetKey(LeftShift=304)` y `LeftCtrl=306` más los ejes.
  Implementado en `pc_input.cpp`: seguimiento del helicóptero local en
  `NoteGameplayUpdate` (`object+0x118`), `HelicopterActive()` (ventana de 5 frames, fuera
  de editor, memoria legible y flag local), override en `EvalButtonName` (`"w"` →
  Espacio/Shift, `"s"` → Ctrl), override en `EvalKeyCode` (Shift/Ctrl de escritorio →
  mismos estados) y en `NativeKey` (`LeftShift=304` acepta además `RightShift` o Espacio;
  `LeftCtrl=306` acepta `RightCtrl`). Los ejes WASD no se tocaron, por lo que WASD mueve
  el helicóptero y coches/motos/infantería conservan su mapeo (el override solo se activa
  con helicóptero local). Compilado OK (`logs/build_lac_t8t9_final.log`: 1 TU de glue
  recompilada, `pc_input.obj` 6 s, enlace 7 s, 0 fallos). Sin prueba en vivo.
- **Entrega final**: `GameAssembly.dll` 164.850.176 B SHA1
  `9b431f35adcab98b83bccb49ad0b52cd91fbbaa9`, `GameAssembly.pdb` SHA1
  `bdf060f42117e46424fe81522ca513e9f86a854a`; copiados a `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC.zip` regenerado (1.007.065.523 B, 688
  entradas, SHA1 `dc83a8c4dc45f6f297c64c3719931aa7ef61f45f`, SHA256
  `00eb3c5f4dd3df81c340b3912f6e12d5f2b0d4f9d603fe5faa96e4e9f9e258f5`); `unzip -tq` sin
  errores; sin `userdata/`, logs ni `Crash_*`; `globalgamemanagers` original intacto
  (SHA1 `bfc5a7327d240d301671ef9ea622abc778950f89`); `java/app.apk` del host SHA1
  `8e988de79997051742a4ad518fbd599766bfa56e`; APK original `com.MA.lac/base.apk` sin
  tocar (SHA1 `a26c73b2185462519141fba553051a85e1b42789`). Logs
  `logs/build_lac_t8t9_final.log`, `logs/zip_t8t9_final.log`,
  `logs/unzip_t8t9_final.log`. Detalle e instrucciones en `docs/PATCHES.md` §23–§24 y
  `docs/AGENT_HANDOFF.md` §4j.

## 2026-12-19 noche — Sesión 11: bugs/19-12 (cuelgues/crashes de ventana y editor)

- **Diagnóstico general (bugs/19-12)**: los 5 volcados `hang_stack_*` y los 3 reportes
  `Crash_2026-12-20_*` se explican por el fallo del port en `ResizeWindowProc` agravado
  por el driver Intel (`igvk64`/`ig9icd64` 31.0.101.2134) y overlays de terceros
  (OBS/TikTok/RTSS):
  - 4/5 hangs (4396 resize, 16308, 17308 servidor público con mapa editor, 16700):
    10/10 muestras en `win32u!NtGdiDdDDIWaitForSynchronizationObjectFromCpu` ←
    `igvk64+0x5ef195` ← `igvk64+0x54ea4c` ← `UnityPlayer+0x8dc141`
    (`WaitForPresentationImpl+0x301`), fence de presentación nunca señalizada. El de
    4396 muestra además la pila anidada `ResizeWindowProc+0x55d` → `CallWindowProcW` →
    WndProc original → `DefWindowProcW` → uxtheme → `SendMessageW` → `ResizeWindowProc`.
  - 1/5 (14584 minimizar/reabrir): 10/10 en `ntdll`/`ig9icd64`/`USER32` durante la
    restauración; `ResizeWindowProc` interceptaba `SC_RESTORE`/`SC_MAXIMIZE` estando
    icónica y se aplicaba resolución en estado minimizado.
  - `Crash_2026-12-20_004451744` (arranque, 959 avisos) y `_004641614` (carga
    `NewTerrainRamps` + swapchain `1920x1001`, 1166 avisos): `PlayerLoop ... called
    recursively` con `ResizeWindowProc` (`pc_input.cpp:1037`) → WndProc/`DefWindowProcW`
    → uxtheme → `SendMessageW` → `ResizeWindowProc` y render/swapchain dentro del
    WndProc. `_004824164` (sin `ResizeWindowProc` en la pila) es crash en `igvk64`
    durante render (mismo patrón driver/overlays).
  - Editor/HUD (100 % del port): `InEditor()` solo miraba si `LACEditor::Update` corría;
    en mapas de modo editor ese script actualiza para todos los jugadores, así que se
    ocultaba el HUD/barra de vida/mensajes y se liberaba el ratón en partida. El estado
    real es `LACEditor.editing` (`+0x68`).
- **T8/T11 implementado** (`UnityRecomp/recomp/winbuild/pc_input.cpp`): guarda de
  reentrada `thread_local` en `ResizeWindowProc` (los mensajes anidados de
  `DefWindowProcW`/uxtheme no reentran al WndProc de Unity; se responde `DefWindowProcW`
  solo a `WM_GETMINMAXINFO`/`WM_NCHITTEST`/`WM_NCCALCSIZE`/`WM_NCACTIVATE`, se rastrea
  `WM_SIZE` anidado y se devuelve 0 al resto), `Screen.get_width/height` eliminados del
  WndProc (cache `engineW/H` por frame con `CacheEngineSize`), resize interactivo
  diferido con `WM_ENTERSIZEMOVE`/`WM_EXITSIZEMOVE`, debounce de 2 frames para resize
  programático, `ApplyPendingWindowResize` bloqueado con `IsIconic`/`minimized`,
  `NoteWindowSizeMessage` para minimizado/restaurado/maximizado y resincronización
  diferida al restaurar si el cliente no coincide con el motor.
- **T13 implementado**: `NoteGameplayUpdate` guarda la instancia de `LACEditor` en
  `Update`/`SlowUpdate` y lee `+0x68` con `IsReadable`; `InEditor()` exige
  `editorEditing` refrescado ≤60 frames e `InEditorScene()` distingue el mapa de modo
  editor. Sin editar: HUD normal (`HideMobileUi`, que no oculta `LACEditor` en escena de
  editor), cursor bloqueado y controles normales; F3 libera el cursor en escena de editor
  para pulsar `LACEditor`; con `editing=true` se mantiene el modo editor (cursor libre,
  `HideEditorOverlays`, `TouchAllowed()`).
- **T14**: `004641614` (mapa de las rampas) coincide con la recursión corregida por T8;
  `004824164` es driver/overlays (`igvk64`) sin `ResizeWindowProc`; `AndroidJavaException`
  de `_AndroidJNIHelper.GetFieldID` es el JNI sin VM Java en Windows (capturada por el
  juego) y las `ArgumentException` de `Directory.CreateDirectory` ruta vacía son del
  editor del juego (capturadas, no fatales).
- **Build**: `run.cmd build LAC` OK (`logs/build_lac_t8t13.log`). `GameAssembly.dll`
  164.853.248 B SHA1 `da220c07f687002e212efeaa03fb3142dd90ba87`; PDB SHA1
  `a64396c38f514feef467c18094a5142157f45ba5`; copiados a `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`.
- **Entrega**: `dist/LosAngelesCrimes-PC/` limpio de `userdata/`, `CONSOLA.bat` y logs de
  la prueba del usuario; `dist/LosAngelesCrimes-PC.zip` regenerado desde
  `dist/` (`LosAngelesCrimes-PC/...`), `globalgamemanagers` original SHA1
  `bfc5a7327d240d301671ef9ea622abc778950f89`, `java/app.apk` SHA1
  `8e988de79997051742a4ad518fbd599766bfa56e`, APK original `com.MA.lac/base.apk` SHA1
  `a26c73b2185462519141fba553051a85e1b42789`. Hashes/tamaño del ZIP:
  1.007.258.715 B, 688 archivos, SHA1 `672b92b2906150c90b722f475a8c74b84a5dd646`, SHA256 `1a05e5374defbba49314481dc4dc00f25bb09dc913e2ca5dea3582b215f6841a`; `unzip -tq` sin errores (`logs/zip_t8t13.log`, `logs/unzip_t8t13.log`); sin `userdata/`, `CONSOLA.bat` ni logs de partida.
- **Sin prueba en vivo** (instrucción del usuario): pendiente que pruebe resize,
  maximizar/minimizar/restaurar, carga repetida de mapas, mapa de las rampas, HUD/ratón
  en mapa de modo editor (y F3 + `LACEditor` para editar), helicóptero T9; cerrar
  OBS/TikTok/RTSS durante la prueba y enviar `logs/hang_stack_*`/`Player.log` si falla.
  Detalle en `docs/PATCHES.md` §25–§28 y `docs/AGENT_HANDOFF.md` §4k.

## 2026-12-20 — Sesión 12: host de ventana Rust + timeout de presentación (T16–T19)

- **Síntomas del usuario**: botones minimizar/maximizar/cerrar muertos (ventana colgada;
  Win+Arriba sí maximizaba), F11 sin pantalla completa real (seguían barra de tareas y
  título) y crash con destello breve de estilo Windows 7 durante partida normal. Encargo:
  reconstruir en Rust las partes críticas que causan cuelgues/crashes y mejorar
  estabilidad/rendimiento (objetivo RAM 1.5–2 GB).
- **Diagnóstico**: `UnityPlayer.dll` `WaitForPresentationImpl` llama `vkWaitForFences` con
  timeout `-1` (RVA `0x8dc12f`, `call` en `0x8dc13b`, retorno ignorado en `0x8dc141`) y no
  comprueba el resultado; con el driver Intel `igvk64` 31.0.101.2134 la fence puede no
  señalizarse y el hilo principal queda colgado para siempre. La gestión de ventana C++
  anterior (`ResizeWindowProc`/staging) quedó sustituida.
- **Rust (`UnityRecomp/recomp/windowing_rs` → `lac_windowing.dll`)**: crate cdylib sin
  dependencias (106.496 B, SHA1 `797cbde02eab08ab10d969e2544e579e28ca1615`) con subclase
  WndProc anti-reentrada, minimizar/maximizar/restaurar nativos, resize diferido fuera del
  WndProc, sincronización `Screen.SetResolution` desde `tick()` (debounce 2 frames, nunca
  en icónico) y fullscreen real sin borde `WS_POPUP` al rect del monitor con
  `HWND_TOPMOST`/restauración exacta de estilo/rect/maximizado.
- **`pc_input.cpp`**: eliminado el bloque C++ de ventana/staging grande; cargador
  `LoadLibraryW` de `lac_windowing.dll` con callbacks `SetResolution`/`get_width/height`/log;
  `ApplySettings`/`TickNativeInput`/`TickLac`/`KeepGameResolution` conectados a Rust.
- **`UnityPlayer.dll`**: `soporte_vulkan/patch_unityplayer.py` ampliado para parchear el
  timeout de presentación a 100 ms (`0x05F5E100` en offset `0x8db52f`; sustituido por 2000 ms en la sesión 13/T20) además de la tabla
  Vulkan; aplicado y verificado con `--check` en `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/` (SHA1 `3e2946ab2ca45ea658781007ed8bcd208af91df8`).
- **Build/entrega**: `run.cmd build LAC` OK (`logs/build_lac_rust.log`; glue 1 TU 7 s,
  enlace 28 s). `GameAssembly.dll` 164.846.080 B SHA1
  `4c35bd3e68dce52f8de26ab80a389b6aed703d0c`; PDB SHA1
  `73a2eb898e40cef7d0b1a95091aea0883ae494e8`; copiados junto a `lac_windowing.dll` a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/` limpio de `userdata/` y
  logs; ZIP regenerado (`1.023.004.046 B, 689 archivos, SHA1 75e9c69a94e274245da31f0671ca5dbc0bb7b76b, SHA256 de4b78bdfdddb84dcd93ee968a638ab64b81dd2eec05d6554d6b67c11195347e`; `unzip -tq` OK). **Sin prueba en vivo**: pendiente
  que el usuario pruebe botones de ventana, F11, partida normal, mida RAM/FPS y envíe logs
  si persiste algún fallo. Detalle en `docs/PATCHES.md` §29 y `docs/AGENT_HANDOFF.md` §4l.

## 2026-12-20 — Sesión 13: parpadeo/corrupción de texturas (T20)

- **Reporte del usuario** tras probar el build de la sesión 12: al entrar el juego empieza
  a parpadear y corromperse. 1er intento: pantalla negra con ruido blanco y personaje
  blanco; 2º intento: audio funcionaba pero quedaba la vista anterior congelada; 3er
  intento: cargó bien y a mitad de partida empezó a parpadear con texturas corruptas
  (checkerboard/ruido), cielo blanco y barra de tareas visible. Capturas adjuntas con
  ruido/checkerboard.
- **Diagnóstico**: `unityrecomp_recomp.log` de la prueba solo tiene la inicialización del
  host (sin mensajes de ventana posteriores), así que no apunta a `lac_windowing.dll`.
  La causa coherente es el parche de T18: el timeout de `vkWaitForFences` en
  `WaitForPresentationImpl` estaba en 100 ms; si la fence tarda más (hitch de carga/
  compilación de shaders en HD 620 + `igvk64`), `vkWaitForFences` devuelve `VK_TIMEOUT`,
  Unity ignora el retorno y reutiliza swapchain/recursos del frame aún en vuelo → frames
  corruptos/parpadeo. El caso opuesto (`-1`) era el cuelgue eterno.
- **Corrección**: `soporte_vulkan/patch_unityplayer.py` pasa el timeout a 2000 ms
  (`2.000.000.000` ns = `0x77359400`, mayor imm32 positivo). `--check` marca el parche de
  100 ms como obsoleto/corrupto y acepta `-1` original o 2000 ms. Re-aplicado y verificado
  en `dist/LosAngelesCrimes-PC/UnityPlayer.dll` y `UnityRecomp/run/LAC/UnityPlayer.dll`
  (SHA1 `0b2f733133a8fbb9f5cd0a5a6454c487f03c31ff`). Sin cambios en Rust ni `pc_input.cpp`.
- **Entrega**: `dist/LosAngelesCrimes-PC/` limpiado de `userdata/`, `unityrecomp_recomp.log`
  y `unityrecomp_stderr.log` generados por la prueba; `dist/LosAngelesCrimes-PC.zip`
  regenerado: 1.028.824.990 B, 689 archivos, SHA1 d2a073619350848e684f8588374768a4ed0123c1, SHA256
  1257dec9a3e9e1d5591a9ce7725ad01a11e754f5721df178b47dcd390180b899; `unzip -tq` sin errores (`logs/zip_t20.log`, `logs/unzip_t20.log`).
  Documentado en `docs/PATCHES.md` §30, `docs/TODO_BUGS_2026-12-19.md` T20,
  `docs/AGENT_HANDOFF.md` §4m y `soporte_vulkan/README.md`.
- **Sin prueba en vivo** (instrucción): el usuario debe probar el ZIP nuevo con OBS/
  TikTok/RTSS cerrados y enviar logs si el parpadeo persistiera.

## 2026-12-20 — Sesión 14: flags Vulkan por argv y crash en command buffers secundarios (T21)

- **Prueba en vivo de T20 (17:15–17:17, fallida)**: `Player.log` con arranque Vulkan
  correcto (Intel HD 620, `InitializeOrResetSwapChain 1280x720` una vez, sin mensajes de
  ventana posteriores), flujo normal hasta `NewTerrainRamps` → `[PlayerControl]
  MehmarAktir Respawned.` → `[GameManager][Ad] played long enough to show ads.` →
  `Crash!!!`. El audio funcionaba, pero la imagen seguía alternando entre el fotograma
  anterior y el actual y persistían bugs gráficos: el timeout de presentación de 2000 ms
  evitó el cuelgue infinito, pero no era la causa raíz.
- **Volcado `Crash_2026-12-20_211734357`** (`crash.dmp` 279.717 B):
  `igvk64+0x5BC9E3` ← `igvk64+0x56A9D7` ← `UnityPlayer+0x88CF66` (tras
  `call vkCmdExecuteCommands`) ← … ← `LACGame+0x11F6`. En `igvk64+0x5bc9d5:
  mov 0x8af0(%r14),%rdx` (r14=`0x36d2d5018`, rdx=0) y `igvk64+0x5bc9e3:
  xor 0x4(%rdx),%rcx`: puntero interno nulo del driver Intel 31.0.101.2134 al ejecutar
  command buffers secundarios desde Unity. Módulos de terceros cargados en el proceso:
  OBS `graphics-hook64.dll`, TikTok `game_detour_64.dll` y RTSS `RTSSVkLayer64.dll`.
- **Análisis de `UnityPlayer.dll`**: `180683030("clave")` recorre **solo** el `argv`
  global (`0x1821da138`/`0x1821dc148`, guardado por `180682db0`), no el mapa de
  `boot.config` (`0x1821d85a8`, cargado por `1808001b0+`). `1808de28b` fija
  `[rdi+0x890] = !180683030("vulkan-disable-secondary-commandbuffers")` (cadena
  `0x181dfec50`) y `1808de406` fija `[rdi+0x8a6] =
  (!180683030("disable-vulkan-command-buffer-recycling") && [[0x1821c1a50]+0x296]!=0)`
  (cadena `0x181dfec28`): por defecto Unity usa command buffers secundarios y los
  recicla; ambos flags deben ir en la línea de comandos del proceso hijo.
  `force-vulkan-onscreen-swapchain` (`0x181dfde98`, `NamedOption` en `0x182142d38`) solo
  se lee en `1808b89d1` para validar la clave XR
  `xr-use-vulkan-offscreen-swapchain-no-main-display-buffer`; no controla el swapchain de
  escritorio y se descartó.
- **Corrección (`soporte_vulkan/launcher.c`)**: el lanzador añade siempre a
  `LACGame.exe` `-vulkan-disable-secondary-commandbuffers` (evita
  `vkCmdExecuteCommands`/crash del driver) y `-disable-vulkan-command-buffer-recycling`
  (evita reutilizar listas del frame anterior aún en vuelo → alternancia). Extensible sin
  recompilar con `"gameArgs"` en `PCSettings.json`, `LAC_GAME_ARGS=...` y
  `LAC_NO_VK_SAFE_ARGS=1` (quita los flags por defecto). Corregido el espacio que faltaba
  tras el exe en modo `-console` con argumentos extra; en `-console` se imprime
  `[estado] Línea de lanzamiento: ...`. Verificado con un `LACGame.exe` de prueba que
  escribe su `GetCommandLineW` (`logs/launcher_test`, eliminado después; no se ejecutó el
  juego) en los casos por defecto, argumentos del usuario, `gameArgs` JSON,
  `LAC_GAME_ARGS`, `LAC_NO_VK_SAFE_ARGS` y `-console -foo "bar baz"`.
- **Build/entrega**: `soporte_vulkan/build_launcher.cmd` OK; `LAC.exe` 171.520 B SHA1
  `5f16643a91df59e5d1cd842a8a1c2683c0ef7851`, copiado a `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`. Sin rebuild de Rust/glue: no se tocó `pc_input.cpp`,
  `lac_windowing.dll` (SHA1 `797cbde02eab08ab10d969e2544e579e28ca1615`),
  `GameAssembly.dll` (164.846.080 B SHA1 `4c35bd3e68dce52f8de26ab80a389b6aed703d0c`) ni
  `UnityPlayer.dll` (SHA1 `0b2f733133a8fbb9f5cd0a5a6454c487f03c31ff`, timeout de 2000 ms
  mantenido como red de seguridad). `dist/LosAngelesCrimes-PC/` limpio (`userdata/`,
  `unityrecomp_recomp.log`, `unityrecomp_stderr.log` de la prueba 17:15 eliminados);
  `dist/LosAngelesCrimes-PC.zip` regenerado: 1.023.004.827 B, 689 entradas, SHA1
  `a8f765421a80ec6aeef8fd523a16bc4fea144de1`, SHA256
  `fbf3bf7611586862c1804812d76a42ea99edb9cac1ae1af66efb5bd531f3c55b`; `unzip -tq` sin
  errores (`logs/zip_t21.log`, `logs/unzip_t21.log`); `LAC.exe` dentro del ZIP con SHA1
  `5f16643a91df59e5d1cd842a8a1c2683c0ef7851`. Documentado en `docs/PATCHES.md` §31,
  `docs/TODO_BUGS_2026-12-19.md` (T20/T21), `docs/AGENT_HANDOFF.md` §4n y
  `soporte_vulkan/README.md`.
- **Sin prueba en vivo** (instrucción): el usuario debe cerrar OBS/TikTok LIVE/RTSS, usar
  el ZIP nuevo y probar partida normal (incluido mapa de las rampas) un buen rato. Opcional:
  `set VK_LOADER_LAYERS_DISABLE=~all~` antes de lanzar y `LAC.exe -console` para ver la
  línea de lanzamiento. Si empeorara, `set LAC_NO_VK_SAFE_ARGS=1`; enviar `Player.log`,
  `unityrecomp_recomp.log`, `unityrecomp_stderr.log` y `Crashes` nuevos si persiste.

## 2026-12-20 — Sesión 15: selector de renderizador (T22); GLES falla y se vuelve a Vulkan por defecto

- **Petición del usuario**: «Ponlo sin vulkan, con otro renderizador?». Se revisaron las API
  del `UnityPlayer.dll` 6000.3.18f1 y los shaders del build: los 66 shaders tienen
  variantes `GLES3Plus` y `Vulkan`; D3D11/D3D12/GL Core no tienen shaders y el player los
  rechaza como «not built from editor» (con `-force-gfx-without-build` serían
  experimentales, sin shaders utilizables). `-force-gles` es OpenGL ES 3 sobre WGL
  (`opengl32.dll`; sin `libEGL`/`libGLESv2`) y la única alternativa realista.
- **Antecedente**: la prueba de `-force-gles` del 18-dic 00:50 (`logs/backend_gles.log`,
  build anterior a `force-gfx-direct=1` y al host Rust) creó el contexto GLES 3.2 sobre
  Intel HD 620, pasó física/input y abortó a los 1,3 s con `3221226356` (`0xC0000409`)
  antes de `InitializeOrResetSwapChain`, sin dump. Falta comprobar en vivo si el build
  actual (direct + host Rust) supera ese punto.
- **Implementación (`soporte_vulkan/launcher.c`)**: nuevo ajuste `graphicsApi` en
  `PCSettings.json` / `LAC_GRAPHICS_API`: `gles` (por defecto, añade `-force-gles`),
  `vulkan` (`-force-vulkan` + flags T21), `d3d11`/`d3d12`/`glcore` (experimentales, con
  `-force-gfx-without-build`), `auto` (sin flag de API + T21). Los flags T21 solo se añaden
  en `vulkan`/`auto`. Si el usuario pasa `-force-vulkan`/`-force-gles*`/`-force-d3d*`/
  `-force-glcore` a `LAC.exe`, se respeta y no se inyecta otro flag de API (T21 según
  corresponda). En `-console` se muestra `Renderizador gráfico solicitado: ...` y la línea
  de lanzamiento. Añadido `"graphicsApi": "gles"` a los tres `PCSettings.json`
  (`dist/LosAngelesCrimes-PC/`, `UnityRecomp/run/LAC/`, `UnityRecomp/profiles/lac/`).
  `boot.config` no cambia (`force-vulkan=1`; el `-force-gles` de `argv` tiene prioridad,
  ya comprobado el 18-dic).
- **Build/verificación**: `LAC.exe` 174.592 B SHA1 `08710815af2b777b0a75159b98dd57ac40c89c13`
  (`logs/build_launcher_gles.log`), copiado a `dist/` y `run/LAC/`. Stub
  `GetCommandLineW` (`logs/launcher_test`, eliminado): 12 casos OK (default GLES sin T21;
  config Vulkan con T21; `gameArgs`/`LAC_GAME_ARGS`; flags de usuario; d3d11/d3d12; valor
  inválido → GLES; env `LAC_GRAPHICS_API`; `LAC_NO_VK_SAFE_ARGS=1`; `-console`). Sin tocar
  Rust, `pc_input.cpp`, `GameAssembly.dll` ni `UnityPlayer.dll`.
- **Entrega**: `dist/LosAngelesCrimes-PC/` limpiado de `userdata/` y logs;
  `dist/LosAngelesCrimes-PC.zip` regenerado: 1.023.006.247 B, 689 entradas, SHA1
  `983d4e9ede8a804642405dcc79b31368a64abeba`, SHA256
  `e1917073573ef0a30d6923e65cfc2323b8c0f25cf57cdc9e1b4451ae2f480d6c`; `unzip -tq` sin
  errores (`logs/zip_t22.log`, `logs/unzip_t22.log`); `LAC.exe` dentro del ZIP SHA1
  `08710815af2b777b0a75159b98dd57ac40c89c13` y `PCSettings.json` SHA1
  `6de73f05261e62368040d6bfb8813d58d5767fb2`. Documentado en `docs/PATCHES.md` §32,
  `docs/TODO_BUGS_2026-12-19.md` T22, `docs/AGENT_HANDOFF.md` §4o y
  `soporte_vulkan/README.md`. **Sin prueba en vivo** (instrucción del usuario).
- **Instrucciones de prueba**: cerrar OBS/TikTok/RTSS; usar el ZIP nuevo; lanzar
  `LAC.exe -console` y confirmar `[estado] Renderizador gráfico solicitado: OpenGL ES 3
  (WGL)` + `-force-gles` en la línea de lanzamiento, y en `Player.log` `Forcing GfxDevice:
  OpenGL ES 3` + `OPENGL LOG: Creating OpenGL ES 3.2 graphics device ...` hasta menú y
  partida. Si GLES vuelve a abortar antes de renderizar (`0xC0000409`), poner
  `"graphicsApi": "vulkan"` en `PCSettings.json` o `set LAC_GRAPHICS_API=vulkan` para
  volver a Vulkan (con T21) y enviar `Player.log`, logs del port y `Crash_*`.

### Cierre T22: prueba en vivo y vuelta a Vulkan (22:23–22:45)

- **Prueba autorizada por el usuario** («prueba únicamente que abra el juego»), en
  `dist/LosAngelesCrimes-PC/`:
  - GLES: `LACGame.exe -force-gles` (y `-force-gles20/30/31/32`,
    `-force-desktop-glcontext`) crashea a los ~1,8–2,0 s en `igc64`
    (`glDrawElements` → `ig9icd64` → `OpenCompiler9`/`OpenOGLCompiler` →
    `igc64+0x1314C21`, acceso `C0000005`; salida `0xC0000374`), sin swapchain.
  - D3D11 (`-force-gfx-without-build`): ventana viva pero shaders ausentes
    (plataforma 4), pantalla magenta; D3D12 falla el dispositivo (`0x887e0003`) y
    cae a Vulkan; GL Core sin shaders (plataforma 15).
  - `LAC.exe -force-vulkan` (Vulkan + flags T21): abre, splash y llega a partida
    (`InitializeOrResetSwapChain 1280x720`, `ThreadLog initialized`,
    `NewTerrainRamps`, `MehmarAktir Respawned.`), vivo >28 s. El usuario confirmó
    «Ya abre correctamente».
- **Estado final**: `"graphicsApi": "vulkan"` en los tres `PCSettings.json`
  (`dist/LosAngelesCrimes-PC/`, `UnityRecomp/run/LAC/`, `UnityRecomp/profiles/lac/`);
  se conserva el selector `gles`/`vulkan`/`auto`/`d3d11`/`d3d12`/`glcore` y el
  `LAC.exe` T22 (174.592 B SHA1 `08710815af2b777b0a75159b98dd57ac40c89c13`).
  `boot.config` sigue con `force-vulkan=1`. Sin cambios en Rust,
  `GameAssembly.dll` ni `UnityPlayer.dll`.
- **Entrega**: `dist/LosAngelesCrimes-PC/` limpiado de logs/`userdata/` y
  `dist/LosAngelesCrimes-PC.zip` regenerado con `graphicsApi: "vulkan"` y validado
  con `unzip -tq` (logs `logs/zip_t22b.*`, `logs/unzip_t22b.*`; tamaño/hashes en
  `docs/AGENT_HANDOFF.md` §4o, cierre T22). Documentado en `docs/PATCHES.md` §32,
  `docs/TODO_BUGS_2026-12-19.md` T22, `docs/AGENT_HANDOFF.md` §4o y
  `soporte_vulkan/README.md`. *(Nota posterior, 22:33: el usuario volvió a
  sufrir un crash con Vulkan+flags T21 desde `dist`; ver sesión 16.)*

## 2026-12-20 — Sesión 16: menú gráfico del lanzador (T23) y aviso de crash Vulkan

- **Petición del usuario (22:45)**: «Crea un menu grafico sencillo sin mucho
  retoque visual y facil de usar, para cambiar TODO al iniciar el juego, que se
  pueda elegir la resolucion, los controles y la api grafica».
- **Implementado**: menú Win32 nativo en `LAC.exe` (T23): `launcher_ui.c/h`
  (ventana `LacLauncherMenu`, 620x636 cliente, controles clásicos Win32),
  `launcher_config.c/h` (parser/guardado atómico de `PCSettings.json` con los
  campos de `LacConfig` y las 21 acciones), `launcher.c` (llama al menú antes
  de lanzar si no hay flags de omisión) y `build_launcher.cmd` (tres `.c` +
  `gdi32`). Incluye API gráfica, modo Vulkan, resolución con preajustes o
  personalizada, pantalla completa, FPS, volumen, sensibilidad, invertir Y y
  edición de las 21 acciones con captura de teclado/ratón (Esc cancela),
  restablecer control/todos con confirmación y aviso de duplicados. «Jugar»
  guarda y lanza; «Salir» cierra sin lanzar. `-console`, `-no-menu`, `-direct`,
  `-force-gfx-without-build` y los flags de API por argv omiten el menú.
- **Corrección**: `BufAppend` de `launcher_config.c` pasaba `NULL` a
  `HeapReAlloc` en el primer bloque; ahora usa `HeapAlloc` si `b->data` es
  nulo. `logs/config_test.exe`: `ALL OK` y JSON válido tras guardar (Python).
- **Verificación en sandbox** (sin juego real; `logs/ui_test*`): captura
  `logs/ui_test/menu.png` (775x795, sin solapes), stub `LACGame.exe` con
  `GetCommandLineW`/cwd; probados preset→personalizada, API d3d11/vulkan y sus
  flags, volumen/sensibilidad con coma, captura de `Z`/`J`/`Mouse0`, Esc,
  restablecer control y todos (con confirmación), «Salir» sin lanzamiento,
  `-no-menu` y `-force-vulkan` directos. Compilación `-Wall -Wextra` sin
  warnings. `LAC.exe` final 207.872 B SHA1
  `139b7c68bf0075accbb203835df6846f2c5b9f28`, copiado a `dist/LosAngelesCrimes-PC/`
  y `UnityRecomp/run/LAC/`. Sin cambios en Rust, `pc_input.cpp`,
  `GameAssembly.dll` ni `UnityPlayer.dll`.
- **Aviso**: a las 22:33:16 el usuario probó el ZIP T22 desde `dist` con
  Vulkan+flags T21 y el juego **volvió a crashear** tras `[PlayerControl]
  MehmarAktir Respawned.`; el log no trae pila y el crash sigue sin
  diagnóstico. En la Intel HD 620 solo Vulkan abre (GLES crashea en `igc64`,
  D3D11/D3D12/GL Core sin shaders), así que el menú no lo evita; pendiente de
  logs/`Crash_*` nuevos. Documentado en `docs/PATCHES.md` §33,
  `docs/TODO_BUGS_2026-12-19.md` (T23 y nota T21/T22), `docs/AGENT_HANDOFF.md`
  §4p y `soporte_vulkan/README.md`.

### Cierre T23: entrega

- `dist/LosAngelesCrimes-PC/` limpio y con el `LAC.exe` T23 (207.872 B SHA1
  `139b7c68bf0075accbb203835df6846f2c5b9f28`); `PCSettings.json` mantiene
  `"graphicsApi": "vulkan"` (SHA1 `22ca982dde4c9a16aadececd4b65b1ef0fa9d85e`).
- `dist/LosAngelesCrimes-PC.zip`: 1.023.021.056 B, 689 archivos, SHA1
  `4c0076f6aeb2ae9ab6c9db25bfdc5f2be1074e64`, SHA256
  `0c5cb2614c573307d2174c0a8b3a1b23b168a963b5bf8a89aa869310348cd169`;
  `unzip -tq` sin errores (`logs/unzip_t23.log`, `logs/zip_t23_list.txt`); sin
  `userdata/` ni `*.log`; `LAC.exe` en el ZIP con SHA1
  `139b7c68bf0075accbb203835df6846f2c5b9f28`. Documentado en
  `docs/PATCHES.md` §33, `docs/TODO_BUGS_2026-12-19.md` T23,
  `docs/AGENT_HANDOFF.md` §4p, `soporte_vulkan/README.md` y `README.md`.

### Regla de empaquetado (instrucción del usuario, 2026-12-20)

- El usuario indicó: «no quiero que comprimas otra vez la dist (solo déjá la
  carpeta con el ejecutable) hasta que haya una versión que yo determine
  estable». Por tanto **no se regenera ni comprime `dist/LosAngelesCrimes-PC.zip`**
  hasta que el usuario determine una versión estable; el entregable de prueba es
  solo `dist/LosAngelesCrimes-PC/` con el `LAC.exe` actualizado (207.872 B SHA1
  `139b7c68bf0075accbb203835df6846f2c5b9f28`).
- El ZIP T23 generado antes de esta instrucción se eliminó (`dist/LosAngelesCrimes-PC.zip`
  ya no existe) para que la carpeta sea la única fuente de verdad y no quede un
  paquete obsoleto. Regenerarlo solo cuando el usuario lo pida tras validar una
  versión estable. Documentado en `docs/PATCHES.md` §33,
  `docs/AGENT_HANDOFF.md` §4p, `docs/TODO_BUGS_2026-12-19.md`,
  `soporte_vulkan/README.md` y `README.md`.

## 2026-12-20 — Sesión 17: GLES 3.0 con Mesa/D3D12 y capas Vulkan desactivadas (T24)

- **Petición del usuario (~23:26)**: D3D12 crashea al cargar el mapa, D3D11 se
  queda en pantalla morada, GLES/Core ni abre, SwiftShader Vulkan corre sin
  crashes a ~3 fps (igual que D3D11/12); «busca soluciones que otras personas
  hayan aplicado» para arreglar Vulkan o encontrar otro motor gráfico con mejor
  rendimiento. Se revisaron los logs del usuario (`logs/Player_user_2326.log`:
  D3D12 `0x887e0003` y caída a SwiftShader) y la evidencia de crashes
  (`igvk64` con capas implícitas OBS/TikTok/RTSS; GLES nativo en `igc64`).
- **Investigación/sondas en sandbox**:
  - Mesa 26.3.2 `opengl32.dll` (WGL) con `GALLIUM_DRIVER=d3d12` → ES 3.0
    sobre `D3D12 (Intel(R) HD Graphics 620)`; sin `igc64` ni `igvk64`.
  - `probe_render.exe`: compila/enlaza shaders ES 3.00, triángulo correcto,
    240 frames en ~0,61 s (~390 fps triviales), 118 extensiones, S3TC/BPTC/
    ASTC, `maxTex=16384`.
  - `probe_etc.exe` (nueva): 51 formatos comprimidos disponibles; subida +
    dibujo + `glReadPixels` correctos `(255,2,2)` para ETC2_RGBA8_EAC,
    ETC2_RGB8 y ETC1_RGB8_OES.
  - Layout: solo `D3D12\D3D12Core.dll` (Agility SDK 1.618.5) junto a
    `opengl32.dll` funciona; copia solo en la raíz falla (error 126).
- **Lanzador T24 (`launcher.c`, `launcher_ui.c`)**:
  - `GFX_GLES` → `-force-gles30` (Mesa solo da ES 3.0) y alias `gles-mesa`,
    `gles-d3d12`, `mesa`, `gles30`; exige `opengl32.dll` y
    `D3D12\D3D12Core.dll`; define `GALLIUM_DRIVER=d3d12` si no existe.
  - `renderer`/ICD Vulkan se aplica **solo** con API efectiva Vulkan/Auto o
    `-force-vulkan` en argv; con GLES/D3D12 ya no se cuela
    `VK_DRIVER_FILES`/`VK_ADD_DRIVER_FILES`.
  - `VK_LOADER_LAYERS_DISABLE=~all~` por defecto (salvo variable propia o
    `LAC_KEEP_VK_LAYERS=1`) para evitar capas implícitas de OBS/TikTok/RTSS.
  - Menú: etiqueta «GLES 3.0 (Mesa/D3D12, experimental)», textos actualizados,
    combo «Modo Vulkan (ICD)» deshabilitado si la API no es Vulkan/Auto.
- **Verificación**: `build_launcher.cmd` OK (`LAC.exe` 209.408 B SHA1
  `faa337e332519983187123b4cb62f09d5fb7a697`); `-Wall -Wextra` sin warnings.
  Stub `LACGame.exe` en sandbox con `cmd.exe` (`logs/launcher_test_t24.log`):
  36/36 comprobaciones OK (gles, vulkan+swiftshader, vulkan+auto, d3d12,
  auto+gpu, entorno del usuario, `LAC_KEEP_VK_LAYERS=1`, `LAC_GRAPHICS_API`,
  flags manuales `-force-gles`/`-force-vulkan`, alias `gles-mesa`).
- **Entrega** (sin ZIP, regla vigente): copiados a `dist/LosAngelesCrimes-PC/`
  `opengl32.dll` (Mesa), `D3D12\D3D12Core.dll` (Agility 1.618.5), `LAC.exe`,
  `licenses/` (Mesa MIT/SGI-B, Microsoft DirectX/Agility) y
  `LICENCIAS-TERCEROS.txt` actualizado; `PCSettings.json` de dist con
  `renderer: "auto"`, `graphicsApi: "gles"` (SHA1
  `52393b88cff204139cf4ef30f6f10aa3721d97e0`). `LAC.exe` también en
  `UnityRecomp/run/LAC/`. Documentado en `docs/PATCHES.md` §34,
  `docs/TODO_BUGS_2026-12-19.md` T24, `docs/AGENT_HANDOFF.md` §4q,
  `soporte_vulkan/README.md` y `README.md`; repo sincronizado (commit+push).
- **Pendiente**: prueba en vivo del usuario con `dist/LosAngelesCrimes-PC/`
  (GLES-Mesa/D3D12 por defecto; si falla, elegir Vulkan en el menú y enviar
  logs, `Crash_*` y FPS). Posible limitación: shaders `#version 310 es` sobre
  contexto ES 3.0; no verificable en sandbox sin lanzar el juego.

## 2026-12-21 — Sesión 18: confirmación GLES/Mesa-D3D12, snapshot T24 y botones de barra de título (T25)

- **Confirmación en vivo de T24**: el usuario reportó «Ahora en GLES 3.0
  (MESA/D3D12, experimental) correctamente». El juego real funciona con
  `-force-gles30` + Mesa 26.3.2/D3D12 + Agility SDK 1.618.5; los shaders
  `#version 310 es` de los assets no impidieron el renderizado. Se cierra
  T24 en `docs/TODO_BUGS_2026-12-19.md`.
- **Snapshot T24**: creada en
  `C:\Users\Admin\Documents\proyectos\lac_snapshot_2026-12-21_T24_GLES_Mesa_D3D12\`
  (2,2 GB, fuera de `port_lac_pc`): `LosAngelesCrimes-PC/` jugable
  (`PCSettings.json` `graphicsApi: "gles"`/`renderer: "auto"`, SHA1
  `52393b88cff204139cf4ef30f6f10aa3721d97e0`), `fuentes/` (soporte_vulkan,
  docs y `windowing_rs/src/lib.rs` pre-T25, repo commit `a6794dd`) y
  `README-SNAPSHOT.txt`. La copia inicial tomó un `PCSettings.json`
  intermedio con `d3d11`; se normalizó al `gles`/`auto` confirmado y se
  refrescaron los logs con los de la última ejecución GLES. No se tocó el
  árbol `dist` ni se creó ZIP.
- **Nuevo bug del usuario**: los botones minimizar/maximizar/cerrar de la
  barra de título «no hacen nada, literalmente están totalmente bug».
  Investigación con arnés Win32 en sandbox (`%TEMP%\opencode\win_click_test`):
  - los clics reales llegan como `WM_NCLBUTTONDOWN` con `HTMINBUTTON=8`,
    `HTMAXBUTTON=9`, `HTCLOSE=20`; el WndProc de prueba llama a
    `DefWindowProcW`, que envía a la ventana un `WM_SYSCOMMAND` anidado
    (`SC_MINIMIZE 0xF020`, `SC_MAXIMIZE 0xF030`, `SC_CLOSE 0xF060`);
  - en `UnityRecomp/recomp/windowing_rs/src/lib.rs`, la rama `nested` de
    `handle_message()` devolvía 0 para cualquier mensaje no listado, así que
    `WM_SYSCOMMAND` (y `WM_CLOSE` anidado) se tragaban: ni minimizaba, ni
    maximizaba, ni cerraba. Es la causa que dejaba abierto T16.
- **Corrección T25** (`windowing_rs/src/lib.rs`): en la rama `nested`, nuevo
  brazo `WM_SYSCOMMAND | WM_CLOSE` que registra el evento
  (`nested WM_SYSCOMMAND 0x... deferred` / `nested WM_CLOSE deferred`) y
  reenvía el mensaje con `PostMessageW(hwnd, msg, wparam, lparam)`
  devolviendo 0. El mensaje se procesa luego a profundidad 0 por el camino
  normal: `SC_MINIMIZE/MAXIMIZE/RESTORE` → `DefWindowProcW` nativo y
  `SC_CLOSE`/`WM_CLOSE` → WndProc original de Unity (salida normal). Se añadió
  la constante `WM_CLOSE` y el import de `PostMessageW`; no se llama a Unity
  desde la rama anidada. `cargo build --release` OK
  (`logs/build_windowing_t25.log`): `lac_windowing.dll` 107.008 B SHA1
  `85fca7b9fb8985064dde0dbc4570d426c3a7328e`, copiada a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`.
- **Verificación sandbox** (`logs/windowing_t25_test.log`):
  - clics reales `SendInput` en ventana activa: minimizar → `iconic=1` y
    restaurar; maximizar → `zoomed=1` y restaurar; cerrar → `close_seen=1
    valid=0` con `nested WM_SYSCOMMAND 0xf020/0xf030/0xf060 deferred` y
    `nested WM_CLOSE deferred`;
  - determinista: `WM_SYSCOMMAND` a profundidad 0 (minimizar/maximizar/
    restaurar/cerrar), doble clic de título (`0xF032`/`0xF122`) maximiza y
    restaura, y cierre a profundidad 0 por el WndProc original.
  - No se lanzó el juego real; pendiente de prueba del usuario desde
    `dist/LosAngelesCrimes-PC/`.
- **Documentación y repo**: `docs/PATCHES.md` §35, `docs/TODO_BUGS_2026-12-19.md`
  T25 (y T24 cerrado/T16 referenciado), `docs/AGENT_HANDOFF.md` §4q (T24,
  que faltaba como sección) y §4r (T25), `soporte_vulkan/README.md` y
  `README.md`; sincronizado `port_lac_pc_repo` con commit+push a `main`.
  **Sin ZIP**.

## 2026-12-21 — Sesión 19: T26 ventana (minimizar/restaurar, maximizar, cerrar con X) y rendimiento GLES vs Vulkan

- **Petición del usuario**: «cuando lo minimizo, y cuando lo intento volver a
  abrir, simplemente le doy al icono en la barra de tareas y no abre, no hace
  nada, esta bug el minimizar y despues volver a abrir, y la opcion de
  maximizar no está disponible. Usa tú mi computadora Y ASEGURATE DE QUE SI
  FUNCIONE BIEN EL MINIMIZAR, MAXIMIZAR Y CERRAR LA VENTANA. Ademas, ahora
  funciona perfectamente con esa opcion de opengl que te dije, va entre
  28-30fps, mientras que en vulkan me iba a 60 estables (obviamente con los
  crashes de la nada como te dije) quiero que optimices la build, y mejores
  mucho mas el rendimiento sin ocasionar crashes».
- **Ventana (T26)** en `UnityRecomp/recomp/windowing_rs/src/lib.rs`:
  - **Minimizar/restaurar**: la rama `nested` de `handle_message()` devolvía
    `0` para todo mensaje no listado, así que los mensajes reentrantes de
    Windows al restaurar desde la barra de tareas se perdían. El brazo por
    defecto ahora es `_ => DefWindowProcW(hwnd, msg, wparam, lparam)`,
    manteniendo `WM_GETMINMAXINFO` (clamp 640×480), `WM_SIZE` (`note_size`) y
    `WM_SYSCOMMAND | WM_CLOSE` diferidos con `PostMessageW` a profundidad 0.
  - **Maximizar**: `SetResolution_Injected` de Unity aplica un placement
    diferido/asíncrono que quita `WS_MAXIMIZE`, redimensiona y resetea el
    estilo a `0x14ca0000`. Se añadieron `WANT_ZOOMED`, rect normal
    `ZOOM_L/T/R/B`, `ZOOM_HOLD_UNTIL`, `ZOOM_STABLE_SIZE/FRAMES`, `RESTORING`;
    `save_normal_placement()` en `SC_MAXIMIZE`, `WM_NCLBUTTONDBLCLK(HTCAPTION)`
    y `WM_SIZE(SIZE_MAXIMIZED)`; `send_sync()` guarda el rect normal si estaba
    maximizada y marca `ZOOM_HOLD_UNTIL = frame + 4`; `maybe_rezoom()` (desde
    `lac_window_tick()`, fuera de WndProc) reaplica
    `SetWindowPlacement(SW_SHOWMAXIMIZED)` con el rect normal cuando cliente y
    motor llevan 3 frames estables; `restore_window()` usa
    `WPF_RESTORETOMAXIMIZED || WANT_ZOOMED` y rect `ZOOM`; limpieza en
    `SC_RESTORE` no-iconic, doble clic sobre maximizada, `WM_SIZE(SIZE_RESTORED)`
    y `WM_EXITSIZEMOVE`.
  - **Cerrar con X**: la ventana se destruía pero el proceso quedaba colgado
    porque el `WM_DESTROY` reentrante no llegaba al bucle de Unity. Ahora
    `WM_DESTROY` (rama `nested` y nivel superior) llama a `PostQuitMessage(0)`
    (import de `user32`), con ramas explícitas `WM_CLOSE`/`WM_DESTROY`/
    `WM_NCDESTROY` en nivel superior (`WM_NCDESTROY` limpia `HWND`,
    `ORIG_PROC`, `SUBCLASSED`); el proceso termina en ~2–4 s.
  - **Diagnóstico**: trazas solo con `LAC_WINDOW_TRACE=1`; `LAC_FPS_LOG=1`
    activa `track_fps()` en `lac_window_tick()` (línea `window host: fps: ...`
    cada 120 frames en `unityrecomp_recomp.log`).
  - **Build**: `cargo build --release` OK; `lac_windowing.dll` 130.560 B SHA1
    `5805bc8bb153671789b49ef6fc3f71f4bce00a45` en
    `windowing_rs/target/release/` y `dist/LosAngelesCrimes-PC/` (copia también
    a `UnityRecomp/run/LAC/`). Sin rebuild de `GameAssembly.dll` ni cambios en
    `UnityPlayer.dll`/`opengl32.dll`.
- **Validación en vivo en la PC del usuario** (clics reales con
  `win_live.exe`, DPI-aware; ventana normal en (311,156) 1298x767):
  - maximizar (1510,171) → `zoomed=1`, rect (-9,-9) 1938x1048, cliente
    1920x1001, estilo `0x15cf0000`; restaurar (1832,15) → (311,156) 1298x767;
  - minimizar (1455,171) → `iconic=1`, `showCmd=2`, rect normal guardado;
    clic en el icono de LAC en la barra de tareas (la posición varía con el
    orden de iconos: 853,1052 en la prueba de menú y 912,1052 en la de partida)
    → restaura normal y foco (`fg=1`);
  - maximizada → minimizar (1779,15) → icono → vuelve maximizada;
  - doble clic en título maximiza; doble clic sobre maximizada restaura;
  - cierre X en menú (1571,172): `nested WM_SYSCOMMAND 0xf060 deferred` →
    `top WM_SYSCOMMAND cmd 0xf060` → `nested WM_CLOSE deferred` →
    `top WM_CLOSE -> orig` → `nested WM_DESTROY -> PostQuitMessage(0)` → el
    proceso sale en ~2 s (`Player.log`: `Input System module state changed to:
    Shutdown`, `Input polling thread exited`);
  - cierre X maximizada (1885,15) → sale en ~4 s;
  - en partida (tras F3, Vulkan por defecto) se repitió el ciclo completo con
    la DLL final: maximizar (1510,171) → `zoomed=1`; minimizar (1779,15) →
    `iconic=1`; clic en icono de barra de tareas (912,1052) → vuelve
    maximizada con foco (`zoomed=1 fg=1`, traza `restore placement`, `window
    restored (kind maximized, client 1920x1001)`); cierre X (1885,15) →
    `PostQuitMessage(0)` y proceso fuera en 2 s, sin `LACGame.exe`/
    `UnityCrashHandler64.exe` residuales.
- **Rendimiento**: benchmark de escena controlada (`perf3.sh`: menú → LAN →
  PLAY, media de los 7 últimos bloques `fps:` del host):
  - GLES 3.0 Mesa 26.3.2/D3D12: **43,1 fps** (42,4–44,1). El hilo principal
    pasa ~41 % de muestras en
    `win32u!NtGdiDdDDIWaitForSynchronizationObjectFromCpu` ← `D3D12Core.dll` ←
    `OPENGL32.dll` (Present WGL de Mesa); GPU 3D ~32 %.
  - Mesa WGL sin mejora: `wgl_frame_latency=1` 39,3; `=3` 42,2; `=4` 42,9;
    `wgl_swap_interval=0` 34,4; `mesa_glthread=true` 39,4. Prioridad High
    manual: 44,7.
  - Mesa zink (`/tmp/opencode/mesa/zink/opengl32.dll`): no usable con WGL
    (`ChoosePixelFormat` falla; con `ZINK_DEBUG=all` crashea `0xC0000005` en
    validación) y Unity cae al Vulkan nativo; descartado.
  - Vulkan nativo (`-force-vulkan` + `VK_LOADER_LAYERS_DISABLE=~all~` de T24 +
    flags T21): **51,7 fps** de media (47,4–53,3) en la misma escena; sesión
    continua de 12 min en partida sin crash ni `Crash_*` nuevos (45–57 fps,
    últimos minutos 53–56 fps). Las capas implícitas desactivadas son TikTok
    LIVE, Steam overlay, Steam Fossilize, RTSS y OBS (×2); el crash de Vulkan
    reportado en T22 (22:33) fue anterior a T24, cuando aún se cargaban.
- **Lanzador**: `soporte_vulkan/launcher.c` fija prioridad High al hijo
  (`SetPriorityClass(..., HIGH_PRIORITY_CLASS)`, escape
  `LAC_NO_HIGH_PRIORITY=1`); `LAC.exe` 209.920 B SHA1
  `91eb341cef67a7c84c67365df930aede3e30e220`, copiado a `dist/`.
- **Vulkan + prioridad High** (mismo `perf3.sh`, `LAC.exe` nuevo): **57,4 fps**
  de media (56,0–58,2), +5,7 fps sobre Vulkan sin prioridad y +33 % sobre GLES
  (43,1). En la misma prueba el log de FPS del host en partida mostró 53–56 fps
  sostenidos.
- **Decisión de API**: `PCSettings.json` de `dist/` pasa a
  `"graphicsApi": "vulkan"` con `"renderer": "auto"` (752 B SHA1
  `7c4a7bc47655230be4c9084034e6be6910562b74`; `UnityRecomp/run/LAC/` ya estaba
  en Vulkan): Vulkan con capas implícitas desactivadas + flags T21 + prioridad
  High = 57,4 fps en la prueba controlada frente a 43,1 fps de GLES y estable
  12 min; GLES/Mesa-D3D12 sigue disponible en el menú del lanzador como
  alternativa. `opengl32.dll` (SHA1
  `096b7a18d11ab78e64107540914a41f1d1dc836e`) y `D3D12\D3D12Core.dll` se
  conservan en `dist/`. `lac_windowing.dll` 130.560 B SHA1
  `5805bc8bb153671789b49ef6fc3f71f4bce00a45` también copiada a
  `UnityRecomp/run/LAC/`.
- **Documentación y repo**: `docs/PATCHES.md` §36, `docs/TODO_BUGS_2026-12-19.md`
  T25/T26, `docs/AGENT_HANDOFF.md` §4s, `soporte_vulkan/README.md` y
  `README.md`; sincronizado `port_lac_pc_repo` con commit+push a `main`.
  **Sin ZIP** (regla vigente).

## 2026-12-21 — Sesión 20: T27 lanzador con GLES recomendada por defecto, aviso de APIs inestables y UI multiidioma (es/en/pt)

- **Petición del usuario**: «Asi como está, en GLES 3.0 (MESA/D3D12) FUNCIONA
  PERFECTO, coloca esa como recomendada, y despues las despues como inestable,
  que son experimentales y que tienen muchos crasheos. Pon una opción para
  cambiar de idioma, traduce la UI de las configuraciones a: Ingles, portugues
  (y español que ya está)».
- **Cambios en el lanzador** (`soporte_vulkan/launcher_ui.c`,
  `launcher_config.c/.h`, `launcher.c`):
  - Orden de APIs: `gles`, `vulkan`, `d3d11`, `d3d12`, `glcore`, `auto`.
    Etiquetas: «GLES 3.0 (Mesa/D3D12) — recomendada»; el resto «inestable,
    experimental» (D3D11/D3D12/GL Core «sin shaders»; Auto «inestable»).
    Aviso: «GLES 3.0 (Mesa/D3D12): recomendada (estable). Las demás APIs son
    inestables/experimentales y tienen muchos crasheos.». Mensajes de estado
    y `GraphicsApiName` coherentes.
  - `LacConfigDefaults`/`LacConfigSave`/`LoadGraphicsApi` y fallbacks usan
    `gles` por defecto; el aviso de archivos Mesa ausentes ya no sugiere
    Vulkan.
  - Nuevo combo «Idioma:» (Español/English/Português) arriba a la izquierda,
    cliente 620x676; `ApplyLanguage()` traduce toda la UI en caliente
    (etiquetas, botones, combos, 21 acciones, 29 teclas/ratón, estados,
    avisos y validaciones) conservando la selección. `LacConfig` añade
    `char language[16]`, leído/escrito como `"language"` en
    `PCSettings.json` (por defecto `"es"`; `pc_input.cpp` ignora la clave).
- **Compilación y copia**: `build_launcher.cmd` OK; `LAC.exe` 227.840 B SHA1
  `5b0d83eff2d24bb55544aab311ce0493e3eba0df`, copiado a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. Sin rebuild de
  Rust/`GameAssembly.dll`/`UnityPlayer.dll`/`opengl32.dll`.
- **Pruebas**:
  - En vivo con `LAC.exe` T27 en carpeta de prueba aislada
    (`Temp/opencode/launcher_test`): capturas reales de la UI en español,
    English y Português (clic real en el combo de idioma), sin solapes;
    combo de API abierto con GLES recomendada primera y el resto
    inestables/experimentales; al elegir Vulkan aparece el aviso y se habilita
    «Modo Vulkan (ICD)». El proceso de prueba se cerró al terminar.
  - Harness `test_config.exe` (sandbox): defaults `language=es`/
    `graphicsApi=gles`; guardar/cargar `pt`/`vulkan`/`gpu` y `en`/`gles`
    conservando el resto de ajustes.
  - `dist/LosAngelesCrimes-PC/PCSettings.json` sigue en `"graphicsApi":
    "gles"` (SHA1 `52393b88cff204139cf4ef30f6f10aa3721d97e0`, cambio del
    usuario desde el menú T26; sin `"language"` hasta que se pulse «Jugar»).
    La partida en curso del usuario no se cerró.
- **Documentación y repo**: `docs/PATCHES.md` §37, `docs/TODO_BUGS_2026-12-19.md`
  T27, `docs/AGENT_HANDOFF.md` §4t, `soporte_vulkan/README.md` y `README.md`;
  sincronizado `port_lac_pc_repo` con commit+push a `main`. **Sin ZIP**
  (regla vigente).

## 2026-12-21 — Sesión 21: regla de entorno — para TODOS los comandos usar WSL

- **Instrucción del usuario**: «En este proyecto se estaba trabajando con wsl,
  para TODOS LOS COMANDOS usa WSL. Deja claro en la documentación».
- **Regla documentada** en `docs/AGENT_HANDOFF.md` (cabecera y §3),
  `docs/TODO_BUGS_2026-12-19.md`, `docs/PATCHES.md` §38,
  `docs/COORDINACION.md`, `soporte_vulkan/README.md` y `README.md` del repo:
  todos los comandos del proyecto (desarrollo, compilación, pruebas,
  diagnóstico, empaquetado y git) se ejecutan desde **WSL (Ubuntu 24.04,
  bash)**, no directamente en PowerShell/CMD de Windows. Las rutas de Windows
  se acceden como `/mnt/c/...`; los scripts/ejecutables de Windows (`.cmd`,
  `.exe`, `LAC.exe`, `git.exe`, etc.) se invocan desde WSL con su ruta
  `/mnt/c/...` o mediante `cmd.exe /c ...` cuando haga falta el entorno
  Windows (p. ej. `env.cmd`).
- **Sin cambios de código, binarios, `dist/` ni ZIP.** Repo
  `port_lac_pc_repo` sincronizado con commit+push a `main`.

## 2026-12-21 — Sesión 22: T28 disparo desde vehículo con clic izquierdo

- **Petición**: «Haz los cambios en la carpeta dist, pero todavía no armes el zip, solo la carpeta con el control para disparar en el vehiculo como te lo pedi».
- **Cambios**: `UnityRecomp/recomp/winbuild/pc_input.cpp`: pila de métodos (`PushCurrentMethod`/`PopCurrentMethod`/`InPlayerWeaponUpdate`), gates de `DrivingActive()` exceptuados dentro de `PlayerWeapon::Update` (stock y nativeInput) para que `PS4_R2`/`PS4_L2` ejecuten el disparo/apuntado real sin que los controles del vehículo lean clics como acelerador/freno, y `GetButton("Q")` (arma de asiento) alimentado por clic izquierdo/melee solo dentro de `PlayerWeapon::Update`. Teléfono, F3/override y rueda de armas mantienen prioridad.
- **Build y entrega**: `cmd.exe /c 'dur.bat build LAC'` OK (`logs/build_lac_vehicle_fire.log`); `GameAssembly.dll` 164.848.128 B SHA1 `69dd9568fa03f6d143057bc319da1861dcb8deb4`, PDB SHA1 `d85efb2a774db4d4973649568159e6dca383f76e`; copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC/PCSettings.json` stock 772 B SHA1 `68be337d3c8663d4fd1c069b32151e0ce3cda0f4`. **Sin ZIP** (no existe `dist/LosAngelesCrimes-PC.zip`).
- **Validación**: el usuario probó en vivo y confirmó «Listo, ya se puede disparar desde el auto. Ya lo hiciste, bien». La prueba automática en carpeta aislada stock se interrumpió al pedirlo el usuario y no llegó a verificar el disparo; nativeInput aislado no se probó en vivo; procesos de prueba cerrados sin restos.
- **Instrucción del usuario**: «para la próxima no lo pruebes tú, dime para probarlo, y te digo si funcionó o no». Documentado en `docs/PATCHES.md` §39, `docs/TODO_BUGS_2026-12-19.md` T28, `docs/AGENT_HANDOFF.md` §4v, `soporte_vulkan/README.md` y `README.md` del repo; repo `port_lac_pc_repo` sincronizado con commit+push.

## 2026-12-21 — Sesión 23: T29 clic izquierdo sin apuntar (apuntar+disparar, no recargar)

- **Petición**: «en LAC, con un arma en mano y el ratón bloqueado, el clic izquierdo sin apuntar debe disparar (apuntar y disparar al instante) en vez de recargar; con el ratón desbloqueado el clic no debe hacer nada». Mantener el apuntado manual y el disparo en vehículo (T28).
- **Causa**: `PlayerWeapon::Update` (`1695c2c`) llama a `ReloadIt()` con `GetButton("Q")` + no apuntar (`player+0x260==0`) + `!InVehicleSeat()`; el mapeo de T28 hacía que `GetButton("Q")` respondiera al clic izquierdo en todo `PlayerWeapon::Update`, así que a pie el clic izquierdo recargaba. El disparo lo activa `PS4_R2` (`[x19+0x69]`) y el apuntado `PS4_L2` (`player+0x260=1`).
- **Cambios**: `UnityRecomp/recomp/winbuild/pc_input.cpp`: mapeo `Q`→clic restringido a `DrivingActive()` dentro de `PlayerWeapon::Update` (stock y `nativeInput`); `FireAimAssist()` permite que `PS4_L2` devuelva 1 con el fuego mantenido a pie dentro de `PlayerWeapon::Update` (apuntar+disparar en el mismo `Update`), manteniendo clic derecho manual y el camino de vehículo; `PlayerWeaponInputInert()` bloquea fuego/apuntado/melee con ratón desbloqueado (F3, teléfono, rueda de armas, editor, pausa/menús/pre-spawn y override nativo) en `EvalAxisName`/`EvalKeyCode`/`EvalButtonName`, `NativeMappedButton` y alias de ejes/botones nativos.
- **Build y entrega**: `cmd.exe /c 'dur.bat build LAC'` OK (`logs/build_lac_t29.log`); `GameAssembly.dll` 164.848.128 B SHA1 `845c18c809915f9c5a42a1e9a2fcc7304949971a`, PDB SHA1 `5aad8e64841ad41ed7f5699248c23592d937cb6f`; copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `PCSettings.json` stock sin cambios (SHA1 `68be337d3c8663d4fd1c069b32151e0ce3cda0f4`). Sin ZIP. La partida abierta del usuario seguía usando la DLL antigua (bloqueada); se copió la nueva encima y quedó `dist/LosAngelesCrimes-PC/GameAssembly.dll.old` (borrar al cerrar la partida antigua).
- **Validación**: pendiente de prueba en vivo del usuario; no se lanzó el juego en pruebas propias (regla vigente). Probar: a pie con arma y ratón bloqueado, clic izquierdo sin apuntar → apuntar+disparar (no recargar); clic derecho → apuntar; ratón desbloqueado (F3/teléfono/rueda/editor) → clic inerte; vehículo → sigue disparando. Documentado en `docs/PATCHES.md` §40, `docs/TODO_BUGS_2026-12-19.md` T29, `docs/AGENT_HANDOFF.md` §4w, `soporte_vulkan/README.md` y `README.md` del repo; repo `port_lac_pc_repo` sincronizado.

## 2026-12-21 — Sesión 24: T30 optimización GLES 3.0 / Intel HD 620

- **Petición**: en mundo LAN solo con GLES 3.0 (Mesa/D3D12, Intel HD 620): ~50–60 fps en rampas, 30–45 en ciudad, 20–30 con 1000 objetos y 10–15 con 3000 objetos; optimizar sin causar crashes.
- **Snapshot previa**: `_snapshots/20261221_1819_pre_work` (4,0 MB, 156 archivos + `git_diff.patch` y SHA1).
- **Cambios (`pc_input.cpp`)**: calidad efectiva `UnityEngine.QualitySettings` vía `"quality"` en `PCSettings.json` (`simple` nivel 2 defecto / `fast` nivel 1 / `fastest` nivel 0 sin sombras + texturas 1/2 + `skinWeights=1` / `original` sin override); `QualityApply()` e interceptores `QsSet*` en `pc::Icall` (`SetQualityLevel`, `shadowDistance`, `pixelLightCount`, `lodBias`, `shadows`, `shadowResolution`, `antiAliasing`, `anisotropicFiltering`, `globalTextureMipmapLimit`, `skinWeights`) con tipos ABI exactos y parseo JSON seguro (`JsonValueType::String`); `g_methodFrames` en pila fija por hilo (256 slots, sin reservas heap por invoke). T28 y T29 intactos.
- **Cambios (lanzador `soporte_vulkan/`)**: `LacConfig.quality` en `launcher_config.h/c` (defaults/parser/saver) y selector **Calidad gráfica** (`IDC_QUALITY`) multiidioma (es/en/pt) en `launcher_ui.c` (`CLIENT_H` 676→708, `gfxGroup` 208→240). `-Wall -Wextra` sin warnings y `test_cfg.exe` `ALL CONFIG TESTS OK`. `boot.config` y Mesa threading sin tocar para evitar regresiones/crashes.
- **Build y entrega**: `Z:\` estaba desconectado (el primer intento sin JDK compiló `glue: 25`, **descartado sin desplegar**); se ejecutó `tools/jdk.py --ensure` (OpenJDK 21 oficial de Microsoft en `UnityRecomp/ext/jdk-21.0.13.1+2`) y se recompiló con `run.cmd build LAC` (`logs/build_lac_t30.log`: `glue: 35 sources, 35 compiled, 0 failed, 105s`, enlace `164.9 MB, 9s`). `GameAssembly.dll` 164.857.856 B SHA1 `1a035bc9c1ee1f8d9be95b087f6bc3c547718eeb`, PDB SHA1 `7b836abfc6cfeb81f2807b685fbf9d112228a629`, `LAC.exe` 230.400 B SHA1 `9c78725f54797f4065ed91bc1199562b77281412`; desplegados en `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC/PCSettings.json` actualizado con `"quality": "simple"` (SHA1 `ab0c48fb60e2cd79a7d461ed3a5f5796db60c6d1`). **Sin ZIP**.
- **Validación**: pendiente de prueba en vivo del usuario (no se lanzó el juego). Cerrar partida antigua, abrir `dist/LosAngelesCrimes-PC/LAC.exe`, probar `Simple`, `Rápida` y `Mínima` (y T29) en rampas/ciudad/LAN 1000 y 3000 objetos, y reportar FPS/estabilidad. Documentado en los 6 archivos y sincronizado en `port_lac_pc_repo`.

## 2026-12-21 — Sesión 25: T31 lista de servidores sin límite de ping ni botón JOIN oculto

- **Petición**: «Quita el límite que tiene la lista de servidores, que si tengo más de 300 de ping no sale el botón de conectarse, y algunos simplemente no muestran el botón de conexión, haz que TODOS sean accesibles, asi tenga una X o ping alto».
- **Causa**: `MenuCommunity::ShowServerPing` (`recomp_003.cpp`, `153ae60`/`153ae64`) evaluaba `(uint32_t)ping < 301` para `SetActive` del botón `JOIN` (ocultando ping `> 300` y `X`/`-1`); `MenuCommunity/<GetServers>d__78::MoveNext` (`recomp_000.cpp`, `15407b4`) inicializaba `JOIN` en `SetActive(false)` hasta recibir un ping válido.
- **Cambio**: parche reproducible `UnityRecomp/tools/patch_server_list.py` (`--check` OK) poniendo ambos `SetActive` a `1`. Se mantienen `Password..`, `UPDATE` (versión distinta), límite de jugadores llenos y colores/textos de ping.
- **Build y entrega**: `run.cmd build LAC` OK (`logs/build_lac_t31.log`: `glue: 35 sources, 1 compiled`, `recomp-recomp_gen: 97 sources, 2 compiled, 112s`, enlace `164.9 MB, 18s`). `GameAssembly.dll` SHA1 `6eb3b0107657bdc888a038a22f5e59307c8b6073`, PDB SHA1 `0457591b98aaacfd1b77c57e2471fb8a2658b26d`; desplegados en `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/` (DLL bloqueada movida a `GameAssembly.dll.old_t31`). **Sin ZIP**.
- **Validación**: pendiente de prueba en vivo del usuario (no se lanzó el juego). Documentado en los 6 archivos y sincronizado en `port_lac_pc_repo`.

## 2026-12-21 — Sesión 26: T32 casilla de modo desarrollador (`-console`) en `LAC.exe`

- **Petición**: añadir en la UI de configuración de `LAC.exe` una casilla para activar el modo desarrollador (`-console`).
- **Cambios (`soporte_vulkan/`)**: `LacConfig.devMode` en `launcher_config.h/c` (`"devMode": true|false`, default `false`); casilla `IDC_DEV_MODE` en `launcher_ui.c` junto a pantalla completa, traducida a `es`/`en`/`pt`; `ReadJsonBool`/`LoadDevMode` en `launcher.c` para activar `consoleMode = TRUE` cuando `"devMode": true`.
- **Build y entrega**: `-Wall -Wextra` sin warnings, `test_cfg.exe` `ALL T32 CONFIG TESTS OK` (`logs/build_launcher_t32.log`). `LAC.exe` 231.936 B SHA1 `ed97fc650e226ee079a2e77cdf7e4aa6cf3bedec` copiado a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/` (sin tocar `PCSettings.json` ni el ZIP existente).
- **Validación**: confirmado en vivo por el usuario (abrió `-console` con la casilla y envió el log que motivó T33). Documentado en los 6 archivos y sincronizado en `port_lac_pc_repo`.

## 2026-12-21 — Sesión 27: T33 consola de desarrollador útil (filtro, chat, servidores, red/recursos)

- **Petición**: eliminar la inundación de logs internos (`icall abi:`, `ui: isActiveAndEnabled`, warnings, extensiones GLES, etc.) de la consola de desarrollador y mostrar información útil: historial persistente del chat, conexiones HTTP/OpenURL (origen de recursos) e IP:puerto del servidor.
- **Cambios**:
  - `soporte_vulkan/launcher.c`: exporta `LAC_DEV_CONSOLE=1`, filtra ruido de `[port]`/`[unity]` (sin recortar logs en disco; escape `LAC_CONSOLE_VERBOSE=1`), re-etiqueta `[chat]`, `[server]`, `[net]` y `[recurso]` e indica la ruta de `userdata\chat_history.log`.
  - `UnityRecomp/recomp/winbuild/pc_input.cpp` (`namespace devlog`): wrappers de `UnityWebRequest::SetUrl_Injected` y `Application::OpenURL_Injected` (antes de `if (!NativeInput())`), `lac_devlog_chat` (limpia tags rich-text y escribe en `userdata/chat_history.log` con timestamp y mutex) y `lac_devlog_connect` (IP:puerto).
  - `UnityRecomp/tools/patch_devlog.py` (`--check` OK, sin tocar `recomp_bridge.h`): engancha `PlayerKillFeed::ShowChat` (`recomp_001.cpp`), `PlayerKillFeed::SendChat` (`recomp_047.cpp`), `kcp2k.KcpClient::Connect` (`recomp_088.cpp`) y `MenuCommunity::JoinServer` (`recomp_093.cpp`). Verificado `patch_server_list.py --check`.
- **Build y entrega**: `LAC.exe` `-Wall -Wextra` sin warnings (`logs/build_launcher_t33.log`), `235.008 B` SHA1 `3ca84206ee1f69838f23e0c762dfa13d84934f14`; `GameAssembly.dll` (`logs/build_lac_t33.log`, `glue: 35/1`, `recomp_gen: 97/4`, enlace 48 s), `164.869.120 B` SHA1 `7f45a05299e5c521c09c1afafb2937a8f48f5dec`, PDB SHA1 `9658ac07cc8ffb2ac942475527dc44ae2d9b2216`. Desplegados en `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`; `PCSettings.json` y ZIP (19:12) intactos.
- **Validación**: pendiente de prueba en vivo del usuario (no se lanzó el juego). Documentado en los 6 archivos y sincronizado en `port_lac_pc_repo`.
