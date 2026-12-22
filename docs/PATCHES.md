# Parches aplicados a UnityRecomp para LAC (Unity 6000.3.18f1)

Repositorio base: `C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp` (copia de
https://github.com/UnityRecomp/UnityRecomp). Todos los cambios están también
descritos aquí para poder reaplicarlos al actualizar UnityRecomp.

## 1. Usar el Python del venv en `dur.bat` y `build.bat`

- **Problema**: `dur.bat`/`build.bat` llamaban al `python` del PATH del sistema
  (Python 3.12 sin `pyelftools`), ignorando `.venv`.
- **Cambio**: prefieren `%ROOT%.venv\Scripts\python.exe` si existe.
- **Archivos**: `dur.bat`, `build.bat`.

## 2. Layout IL2CPP v39 desde fuentes de Unity 6000.3

- **Problema 1**: `tools/il2cpp_layouts.py` (`serialized_rows`) esperaba en
  `struct SerializedIndexSizes` inicializadores `int x = 0;`, pero Unity 6000.3
  declara miembros simples `int typeIndex; ...` inicializados posicionalmente
  en `GlobalMetadata::Initialize`; abortaba con
  `SerializedIndexSizes: 0 campos, 4 inicializadores`.
  - **Cambio**: si no hay inicializadores, leer los miembros `int nombre;` del
    struct.
- **Problema 2**: `serialized_rows` capturaba donde no había. Para v39, se leen
  las filas directamente de `vm/MetadataDeserialization.cpp`:
  - nueva función `serialized_named()` que conserva los nombres de campo de los
    comentarios `// nameIndex` y produce
    `serialized_fields: {struct: [{name, kind, size|table, type, fmt}]}`;
  - `from_sources()` guarda `serialized_fields`, `struct_sizes`;
  - `pipeline_layout()` incluye `row_sizes`, `row_structs`, `serialized`,
    `serialized_fields`, `struct_sizes`, `index_tables`.
- **Problema 3**: `serialized_sizes()` devolvía solo el ancho de `typeIndex`;
  para deserializar hay que conocer los anchos de todos los índices
  (`typeDefinitionIndex`, `genericContainerIndex`, `parameterIndex`).
  - **Cambio**: nueva `serialized_layout()` que devuelve `(rows, widths)`;
    `serialized_sizes()` queda como envoltorio compatible.
- **Problema 4**: `Il2CppTypeDefinition` en v39 ya no tiene
  `elementTypeIndex`; el tipo base de un enum está en `parentIndex`.
  - **Cambio**: `TYPEDEF_KEYS` incluye `parent="parentIndex"`.

## 3. Lectura de `global-metadata.dat` v39 en `tools/il2cpp_metadata.py`

- **Problema**:
  - v39 usa cabecera de 12 bytes por tabla (`offset, size, count`) y la tabla de
    cadenas se llama `strings` (no `string`).
  - Las filas de tipo/método/parámetro/campo/imagen/etc. están serializadas con
    índices de ancho variable (1/2/4 bytes según el tamaño de la tabla).
  - `ReadIndex<T>` de Unity lee little-endian sin signo y solo convierte el
    valor todo-unos en `-1` (no es un entero con signo normal).
  - `Il2CppTypeDefinition` sin `elementTypeIndex` rompía `vt_key` para enums.
- **Cambios**:
  - `Metadata.__init__(path, types_count=None)`: parsea cabecera de 12 bytes,
    guarda `counts`; alias `string`→`strings` y `stringLiteral`→`stringLiterals`;
    calcula `row_sizes/widths` con `il2cpp_layouts.serialized_layout()`.
  - `Metadata.table()`: deserializa filas v39 desde `serialized_fields` con los
    anchos calculados y devuelve tuplas en el mismo orden que la struct
    deserializada (compatibles con los índices `L["typedef"]`/`L["method"]`).
    Implementa la semántica exacta de `ReadIndex` (todo-unos → -1).
  - `main()` pasa `typesCount` leído de `Il2CppMetadataRegistration` (offset 48)
    a `Metadata`.
  - `vt_key()` para enums usa `parentIndex` si no existe `elementTypeIndex`.

## 4. NDK en Windows para `tools/build_ref_arm64.py`

- **Problema**:
  - `--ndk` por defecto apuntaba a `UnityRecomp/deps/ndk/...` (no existe; el
    NDK está en `C:\Users\Admin\Documents\proyectos\port_lac_pc\deps\ndk\android-ndk-r27c`).
  - El sysroot se buscaba en `prebuilt/linux-x86_64`, pero el NDK de Windows lo
    tiene en `prebuilt/windows-x86_64`.
- **Cambios**:
  - `--ndk` por defecto toma `ANDROID_NDK_HOME`/`ANDROID_NDK_ROOT` (definidos en
    `C:\Users\Admin\Documents\proyectos\port_lac_pc\env.cmd`) o la ruta histórica.
  - El sysroot se autodetecta dentro de `toolchains/llvm/prebuilt/*`.

## 5. `tools/java_survey.py`: literales de cadena v39

- **Problema**: `Il2CppStringLiteral` en v39 solo tiene `{ dataIndex }` (4 bytes);
  la longitud se deduce por diferencia con el siguiente literal en
  `stringLiteralData` (ver `GlobalMetadata.cpp`). El código anterior leía
  `{ length, dataIndex }` de 8 bytes y la tabla `stringLiteral` (singular).
- **Cambio**: para `md.version >= 39`, leer la tabla `stringLiterals` como
  `int32[]` y obtener cada literal desde `stringLiteralData[dataIndex[i]]`
  hasta el siguiente `dataIndex` (o el final de la tabla de datos).

## 6. `tools/build_ref_arm64.py`: NDK en Windows

- Se documenta en el punto 4 (ruta del NDK y autodetección de
  `toolchains/llvm/prebuilt/*/sysroot`).

## 7. Compilación nativa de libil2cpp de Unity 6 con MSVC (`tools/build_gameassembly.py`)

- **Problema 1 (C1189 "Baselib requires C++17 support")**: Unity 6 trae
  `external/baselib/Include/Internal/Compiler/CompilerEnvironmentMsvc.h`, que
  comprueba `__cplusplus >= 201703L`. Con `/std:c++17`, MSVC mantiene
  `__cplusplus == 199711L` salvo que se pase `/Zc:__cplusplus`. 157/315 fuentes
  fallaban en el primer build.
  - **Cambio**: `cxx17_compat = ["/Zc:__cplusplus"]` cuando existe `baselib`;
    se añade a `il2cpp_flags` (y por herencia a `glue_flags`).
- **Problema 2 (`os/Win32/WindowsRuntime.cpp` no ve `GetRestrictedErrorInfo`,
  `RoOriginateLanguageException`, `RoSetErrorReportingFlags`,
  `RO_ERROR_REPORTING_USESETERRORINFO`)**: `BaselibPlatformSpecificEnvironment.h`
  define `NTDDI_VERSION 0x06010000` (Win7) si aún no está definido, antes de que
  `<sdkddkver.h>` (vía `<roerrorapi.h>`) lo fije; entonces
  `#if (NTDDI_VERSION >= NTDDI_WIN8)` del SDK 10.0.26100 excluye esas
  declaraciones.
  - **Cambio**: añadir `/DNTDDI_VERSION=0x0A000000` a `common` en
    `build_gameassembly.py` (junto a `/D_WIN32_WINNT=0x0A00`).
- **Problema 3 (LNK2001: `il2cpp_baselib::Detail_Baselib_Cpu_FeatureData_CpuIdArray`
  y `il2cpp_baselib::Baselib_Timer_TickToNanosecondsConversionFactor`)**:
  `Basilib.h` solo declara los símbolos de `baselib` como `__declspec(dllimport)`
  si se define `BASELIB_USE_DYNAMICLIBRARY`; sin ello se referencian como datos
  directos y `baselib.dll.lib` no los resuelve. En Unity 6 esos dos datos son
  las únicas referencias no-función de baselib.
  - **Cambio**: añadir `/DBASELIB_USE_DYNAMICLIBRARY=1` a `baselib_flags`.
- **Archivos**: `tools/build_gameassembly.py`.

## 8. Flags de MSVC en `tools/dur.py` (`glue`)

- **Cambio**: los flags con los que `dur.py glue` compila los bindings
  (`fix_imports_loop.py`) ahora incluyen `/DNTDDI_VERSION=0x0A000000` y
  `/Zc:__cplusplus` (además de `/std:c++17`), para que los headers de Unity 6
  compilen igual que en `build_gameassembly.py`.
- **Cambio 2**: `dur.py build` usa `--recomp-jobs 4` en vez de `8` (16 GB de RAM;
  los 96 TUs de `recomp_gen` son grandes y 8 compiladores clang-cl pueden agotar RAM).
- **Archivos**: `tools/dur.py`.

## 9. `recomp/xlat/custom_imports.cpp`: `GenericMethod::GetMethod` (Unity 6)

- **Problema**: `GenericMethodGetMethod` (glue de `il2cpp::metadata::GenericMethod`,
  usado por `--recomp`) llamaba a
  `GenericMethod::GetMethod(const Il2CppGenericMethod*)`. En Unity 6 (6000.3)
  el header `metadata/GenericMethod.h` declara
  `GetMethod(const Il2CppGenericMethod&)` (referencia), no puntero →
  C2664.
- **Cambio**: `GetMethod(*gm)` en la rama `DUR_METADATA_VERSION >= 27`.
- **Archivos**: `recomp/xlat/custom_imports.cpp`.

## 10. `recomp/jni/jni_unity_natives.cpp`: `Il2CppGCHandle` es `void*`

- **Problema**: en Unity 6 (`il2cpp-api-types.h`) `typedef void* Il2CppGCHandle`
  (antes entero). La capa JNI pasaba `uint32_t(handle)` a
  `il2cpp_gchandle_get_target` / `il2cpp_gchandle_free` → C2664.
- **Cambio**: `reinterpret_cast<Il2CppGCHandle>(static_cast<uintptr_t>(handle))`.
- **Archivos**: `recomp/jni/jni_unity_natives.cpp`.

## 11. WebView2 SDK para `recomp/jni/android_webview.cpp`

- **Problema**: `recomp/jni/android_webview.cpp` incluye
  `../../downloads/webview2-1.0.3856.49/include/WebView2.h` y el build enlaza
  contra `downloads/webview2-1.0.3856.49/WebView2Loader.dll.lib`, pero el repo
  no trae esos archivos (C1083).
- **Solución**: descargar el paquete NuGet oficial
  `https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.3856.49`
  (zip), y extraer en `UnityRecomp/downloads/webview2-1.0.3856.49/`:
  - `build/native/include/WebView2.h` → `include/WebView2.h`
  - `build/native/include/WebView2EnvironmentOptions.h` → `include/...`
  - `build/native/x64/WebView2Loader.dll` y `.dll.lib` → raíz de la carpeta.
  - `tools/java_runtime.py jvm` copia `WebView2Loader.dll` a `run/LAC/`.

## 12. Split APK/OBB: restaurar `globalgamemanagers` y `level0` del stub del APK

- **Problema**: el APK de LAC usa *split application binary*: el
  `assets/bin/Data/data.unity3d` del APK es un stub de 2.3 MB con 7 nodos
  (`globalgamemanagers`, `globalgamemanagers.assets`, `Resources/unity_builtin_extra`,
  `sharedassets0.assets(.resS)`, `level0`) y el OBB trae el `data.unity3d` grande
  (346 MB, 32 nodos: `level1..10`, `sharedassets1..10`, `resources.assets`).
  Al fusionar APK+OBB en `jogos/LAC/apk/`, el `data.unity3d` del OBB reemplazó al
  stub y `dur.bat dados` extrajo solo el grande → faltaban `globalgamemanagers`
  (¡incluido el `InputManager.asset` con los ejes de teclado/ratón!) y `level0`.
- **Solución aplicada a `run/LAC/LAC_Data`**:
  - Se conservó el stub original en `jogos/LAC_apk_stub_data.unity3d`.
  - `python -I tools/unity_data.py unpack jogos/LAC_apk_stub_data.unity3d run/LAC/LAC_Data`
  - `unity_data.retarget([... los 5 serializados ...], 19)` (13→19).
  - `tools/texture_compat.py run/LAC/LAC_Data` convirtió 1 textura ETC de
    `globalgamemanagers.assets` a BC1/BC3.
  - `tools/player_settings_compat.py` falla en Unity 6000.3 con
    `ValueError: Expected to read 936 bytes, but only read 932` (plantilla de
    UnityPy ligeramente desfasada para `PlayerSettings`); no es crítico (el
    jugador lee el archivo igual) pero conviene revisarlo si aparece el diálogo
    de resolución.
- **Integración en el flujo**: el stub se copió a
  `jogos/LAC/apk/assets/bin/Data/data_stub.unity3d` y `tools/dur_setup.py`
  (`dados`) descomprime también `data_stub.unity3d` (mismo tratamiento:
  retarget 13→19, `texture_compat`, etc.). Así un futuro `dados LAC` reproduce
  `run/LAC/LAC_Data` completa. El respaldo original sigue en
  `jogos/LAC_apk_stub_data.unity3d`.

## 13. `tools/build_gameassembly.py`: límite de workers de compilación (`memory_jobs`)

- **Problema**: `memory_jobs()` reservaba 2 GB y contaba 1.28 GB por compilación;
  con 5.5 GB libres en el i5-7300U (16 GB) solo lanzaba 2 de los 4 workers
  pedidos para los 96 TUs de `recomp_gen`, aunque cada `clang-cl` medido usa
  ~280–300 MB de RSS. El build completo tardaría ~2 h.
- **Cambio**: `reserve = 1536 MB`, `per_job = 512 MB` (sigue limitado por
  `--recomp-jobs 4` y por la RAM realmente libre). Resultado: `workers=4/4`.
- **Archivos**: `tools/build_gameassembly.py`.
- **Nota**: los 3 fallos de compilación de glue de la primera pasada del build
  real (`custom_imports.cpp`, `jni_unity_natives.cpp`, `android_webview.cpp`)
  quedaron resueltos con los puntos 9–11: el rebuild de glue compiló
  `35 sources, 3 compiled, 0 failed, 10s`.

## 14. Perfil LAC de controles nativos PC (`pc_input.cpp` + `PCSettings.json`)

- **Archivos**: `recomp/winbuild/pc_input.cpp`, `recomp/xlat/custom_imports.cpp`
  (solo la llamada a `pc::Icall(name)` al inicio de `ResolveIcallImpl`),
  `profiles/lac/PCSettings.json` y copia activa en `run/LAC/PCSettings.json`
  (su existencia activa `pc::Enabled()`).
- **Detección**: el perfil se activa si el JSON tiene `"profile": "lac"` o un
  objeto `"actions"`; si no, se mantiene intacto el perfil Temple Run original.
- **Acciones configurables** (todas por nombre de tecla/botón en el JSON):
  `moveForward W`, `moveBack S`, `moveLeft A`, `moveRight D`,
  `sprint LeftShift`, `jump Space`, `crouch C + LeftCtrl`, `fire Mouse0`,
  `aim Mouse1`, `reload R`, `interact E`, `vehicle F`, `camera V`, `chat T`,
  `weaponWheel Tab`, `pause Escape`, `horn G`, `lights X`, `handbrake Space`,
  `fullscreen F11`, `melee Q`; además `resolution` (1280x720), `fullscreen`,
  `fpsLimit` (60), `volume`, `mouseSensitivity` e `invertY`.
- **Captura de entrada**: snapshot Win32 por frame (`GetAsyncKeyState`,
  botones de ratón, delta de cursor con recentrado/`SetCursorPos`,
  `ClipCursor`/`ShowCursor`), deduplicado con `Time::get_frameCount()`. Al
  perder el foco se limpian estados y se libera el cursor. El ratón se bloquea
  y oculta en gameplay.
- **Interceptación de icalls**: en `ResolveIcallImpl` se consulta
  `pc::Icall(name)` antes del nativo; si devuelve puntero se registra en
  `icall_abi::Register` y se retorna sin aplicar los wrappers posteriores
  (`touch`, `cursor_android`, `screen_android`, `ui_trace`) ni el override de
  `TouchScreenKeyboard::IsInPlaceEditingAllowed`. `pc::Icall` solo interviene
  con `Enabled()`. La tabla cubre:
  - `UnityEngine.Input::` (`GetKey/GetKeyUp/GetKeyDownInt`, `GetMouseButton*`,
    `get_anyKey`, `get_touchCount`, `GetTouch_Injected`, `mousePosition`,
    `mouseScrollDelta`, `GetMousePresentInternal`, `GetTouchSupportedInternal`,
    `CheckDisabled`).
  - `InputUnsafeUtility::` (`GetKey*String`, `GetAxis*`, `GetButton*`, variantes
    `_Injected` y `__Unmanaged`), `Cursor::` (`visible`, `lockState`,
    `SetCursor_Injected`) y `Screen::` (`width/height/dpi/fullScreen`,
    `currentResolution`, `SetResolution`).
  - `TouchScreenKeyboard::` completo (ver §15), `Object::GetName_Injected` (ver
    §16) y `BindingsAllocator::Free*` (ignora punteros del pool estático).
- **Mapeo lógico**: ejes `Horizontal`→MoveRight-MoveLeft,
  `Vertical`→MoveForward-MoveBack, `Mouse X`/`Ps4_RH`→deltaX·sens·0.1,
  `Mouse Y`/`Ps4_RV`/`PS4_RS`→deltaY·sens·0.1·(invertY?-1:1),
  `D-PadHorizontal`→1 si Lights, `PS4_R2`/`Fire1`/`VehicleWeapon`→Fire,
  `PS4_L2`/`Fire2`→Aim, `PS4_R1`→Handbrake; botones `Jump`, `LeftShift`/`Sprint`,
  `C`/`Crouch`/`LeftCtrl`, `Fire1`/`PS4_R2`/`VehicleWeapon`/`Fire`/`Weapon`→Fire,
  `PS4_L2`/`Fire2`/`Aim`, `PS4_R1`/`Handbrake`, `R`/`Reload`, `E`/`Interact`,
  `F`/`Vehicle`, `V`/`Camera`, `T`/`Chat`, `Tab`/`WeaponWheel`, `Cancel`/`Pause`,
  `H`/`Horn`, `L`/`Lights`, `W/S/A/D`, `Q`/`Melee`. Si el nombre no se reconoce
  se delega en el nativo. `GetKeyDownInt/GetKeyInt/GetKeyUpInt(KeyCode)` aplican
  alias semántico (`Space`→Jump, `Tab`→WeaponWheel, `Escape`→Pause, `Shift`→
  Sprint, `Ctrl`→Crouch, `C/F/V/T/R/E/H/G/L/X/Q`) y, si el VK físico pertenece a
  una acción, devuelven el estado de esa acción.
- **Ratón para UI**: `GetMouseButton*` devuelve el clic físico real para que
  `EventSystem`/UGUI siga funcionando en menús; `get_touchCount`=0 y
  `GetTouch_Injected` vacío para que no aparezcan toques fantasma.
- **Cursor**: los wrappers de `Cursor::set_visible`/`set_lockState` registran el
  estado pedido por el juego y lo aplican al cursor real, pero el estado real lo
  decide `UpdateCursorReal` con `GameplayActive()`: `gameplaySeen &&
  lastPlayerUpdateFrame` reciente (≤180 frames) y `Time.timeScale > 0.01`.
  `NoteGameplayUpdate` marca `lastPlayerUpdateFrame` en `PlayerControl`,
  `PlayerWeapon` y `PlayerOrbitCamera`. Solo entonces se hace `ClipCursor` +
  `ShowCursor(FALSE)` + recentrado; en menú, pantalla previa al spawn, pausa
  (`timeScale==0`) o pérdida de foco se libera con `ClipCursor(nullptr)` +
  `ShowCursor(TRUE)`. `OnUpdate` llama a `Tick()` en cada método `*Update`
  (incluido `LateUpdate`) con `object != nullptr`, y `AfterUpdate()` limpia
  `KillFeedUpdateFlag()`. Trazas `cursor lock=1/0 frame=N` con
  `DUR_TRACE_INPUT=1`. Validado en `test_lac9`/`test_lac10`/`test_lac13`:
  `cursor lock=1` tras el primer update de gameplay y `cursor lock=0` al pausar.
- **Alias de teclas**: `VirtualKey` acepta `CONTROL`, `LEFTSHIFT`,
  `RIGHTSHIFT`, `LEFTCTRL`, `RIGHTCTRL`, `LEFTCONTROL`, `RIGHTCONTROL`,
  `LEFTALT`, `RIGHTALT` además de los nombres previos; así `LeftCtrl` del JSON
  agacharse funciona (validado en `test_lac12`/`test_lac13` con
  `action crouch down/up`).
- **Rueda de armas (`Tab`)**: `EvalButtonName` devuelve para `LWeaponWheel`
  `actionDown || actionUp` (doble flanco para abrir y cerrar+equipar con una
  pulsación) y `ActionForName("tab"|"weaponwheel")` = `LWeaponWheel`. Mientras
  `st.actionHeld[LWeaponWheel]` está activo, `UpdateCursorReal` trata el cursor
  como **libre** aunque el jugador esté en gameplay (`locked = GameplayActive()
  && !wheelFree`), porque la rueda no pone `timeScale` a 0 y la rama de
  escritorio de `PlayerWeapon::SelectWeaponWheel` (`0x16975a0`) elige el
  segmento con `Input.mousePosition` respecto al centro de la pantalla. Si en
  lugar de la rama de escritorio se consultan los ejes `PS4_RH/PS4_RV`, el
  movimiento libre del cursor también alimenta `st.mouseDX/DY` desde
  `cursorFreeLast` (`cursorFreeTrack`, reiniciado al perder foco o volver a
  bloquear). Al soltar `Tab` se vuelve a bloquear y recentrar el ratón.
- **Chat (`T`)**: `PlayerKillFeed::Update` (`0x166ed9c`) consulta
  `Application.get_isMobilePlatform`; con plataforma Android toma la rama táctil
  y no lee la tecla `T`. El hook `UnityEngine.Application::get_platform()` en
  `pc::Icall` devuelve `2` (WindowsPlayer) solo mientras
  `KillFeedUpdateFlag()` está activo (se marca en `OnUpdate` al entrar en
  `PlayerKillFeed::Update` y se limpia en `AfterUpdate()`) y `11` (Android) el
  resto. Así el chat usa la rama de escritorio: `T` abre/activa el `InputField`
  y `Escape` lo alterna. El HUD `ChatInput` se gestiona en `UpdateChatInput`:
  escala 0 por defecto y escala base `(1,1,1)` cuando `st.kbCreated ||
  (chatHeld || keyHeld[0xBF]) && GameplayActive()`, manteniéndose 10 frames tras
  soltar; se reaplica escala 0 cada 30 frames. Validado visualmente en
  `logs/repro_sniper_202907/` (`c01_chat_t`, `c02_chat_typed`,
  `c03_chat_enter` con `Player3 hola mundo` en el feed) y en
  `logs/shots_lac_212242/13-15`.

## 15. NRE de `TouchScreenKeyboard`: teclado virtual completo

- **Problema**: al abrir el chat (`T`) el juego crea un `TouchScreenKeyboard`
  Android; en Windows el handle nativo no existe y las propiedades devuelven
  null → `NullReferenceException` en `PlayerKillFeed.Update` y cuelgue del chat.
- **Solución** (en `pc::Icall`, `pc_input.cpp`): estado virtual completo con
  handle dummy `0x4C41434B4244` (`"LACBD"`), texto UTF-16 (`kbText`), flags
  `active`/`status` (Visible=0, Done=1), selección (`GetSelection`/`SetSelection`),
  `characterLimit`, `hideInput`, `inputFieldAppearance=0` y
  `IsInPlaceEditingAllowed=true`.
- `FeedVirtualKeyboard()` traduce las teclas físicas del frame con
  `ToUnicodeEx` (layout activo), soporta Backspace y Enter (pasa `status` a Done).
  Mientras `Typing()` está activo se desactivan los alias de acciones/ejes/botones
  para que escribir en el chat no mueva al personaje ni dispare.
- **Validado** en `logs/tsk_lac2.log` y `logs/tsk_lac3.log`: teclear `hola` en
  chat no genera NRE ni cuelgue.

## 16. Cuelgue al abrir mapa / spawnear: sanear `Object::GetName_Injected`

- **Problema**: al abrir el mapa y al hacer spawn el juego llama a
  `Object::GetName_Injected`; la metadata Android de Unity 6 puede devolver un
  span con longitud basura (p. ej. parte alta sin inicializar) y el constructor
  de `String` intenta copiar gigabytes → cuelgue.
- **Solución**: `GetNameImpl` intercepta
  `UnityEngine.Object::GetName_Injected(System.IntPtr,ManagedSpanWrapper&)`.
  Llama al nativo resuelto, valida que `ptr != null`, `len <= 4096` y que la
  memoria sea legible con `VirtualQuery` (si `len > 4096` prueba el `uint32_t`
  bajo); copia el UTF-16LE a un pool estático (truncado a ~1023 wchar) y
  devuelve `{poolPtr, len}`. Si el span es inválido devuelve `{g_emptyWide, 0}`.
  Libera el buffer nativo solo si pasó la validación, mediante
  `BindingsAllocator::Free`; `Free`/`FreeNativeOwnedMemory` ignoran punteros del
  pool propio.
- **Validado**: `logs/tsk_lac2.log` / `logs/tsk_lac3.log` llegan a mapa + PLAY +
  `OUTCOME respawned` con `nre=0` y `hung=0`.

## 17. Ocultar HUD móvil (`CustomiseHUDMenu`) desde `Canvas`

- **Objetivo**: desactivar `VoiceChat`, `PauseTrigger`, `LACEditor`,
  `CustomizeSave/Reset/Vehicle`, `Cam`, `CarEnter`, `CellPhone`,
  `EmotesTrigger`, `JoystickCtrl`, `Run`, `Crouch`, `Aim`, `Shoot`, `Shootside`,
  `Punch`, `PlayerCtrl` y `VehicleControl`, conservando `_Minimap_UI`,
  `HealthBar`, `_Guns`/`Ammo`, `ChatInput` y `PlayerControl`.
- **Hallazgo de jerarquía** (`logs/tree_level1.txt`, `logs/go_level1.txt`):
  `CustomiseHUDMenu` es hijo directo del `Canvas` raíz de la escena y está
  inactivo (`active False`), por lo que `GameObject.Find("CustomiseHUDMenu")`
  devuelve null; sus hijos siguen con `activeSelf=true`.
- **Vías descartadas** (crashean `UnityPlayer` al inicio):
  1. `Resources.FindObjectsOfTypeAll` invocado con `il2cpp_runtime_invoke`
     reentrante desde `OnUpdate` (`logs/test_lac4.log`).
  2. `GameObject.Find(string)` gestionado vía `il2cpp_runtime_invoke`
     (`Runtime::Invoke` → `FromSystemType`).
- **Solución nativa**:
  - `GameObject::Find_Injected` con `ManagedSpanWrapper` UTF-16LE devuelve un
    `IntPtr` que **no** es el puntero nativo: es el token que el wrapper
    gestionado convierte con `il2cpp_codegen_unmarshal`. `UnmarshalObject(raw)`:
    si `raw & 1` → `GCHandle::GetTarget(raw)`; si no →
    `obj = *(Il2CppObject**)raw`; después el puntero nativo está en
    `m_CachedPtr` = `*(void**)(obj + 0x10)`. El mismo desempaquetado se aplica a
    los retornos de `Transform::GetChild_Injected`,
    `Component::get_gameObject_Injected` y `GameObject::get_transform_Injected`;
    las entradas de los icalls reciben el puntero nativo.
  - Desde `Canvas` se busca `CustomiseHUDMenu` con un BFS sobre
    `Transform::get_childCount_Injected`/`GetChild_Injected` (límite 4000 nodos,
    profundidad 8): los hijos directos del Canvas se revisan antes de bajar,
    porque el árbol del menú tiene >400 nodos y un DFS se agotaba antes de
    llegar a `CustomiseHUDMenu`.
  - La `Transform` encontrada se cachea (`State::hudTf`); cada 30 frames se
    revalida leyendo el nombre de su GameObject y se recorre su subárbol con
    `HideMobileChildren` desactivando con `GameObject::SetActive_Injected(go, 0)`
    los nombres de la lista (incluido `VehicleControl`). Si la caché deja de ser
    válida se vuelve a buscar.
  - Trazas con `DUR_TRACE_INPUT=1`: `CustomiseHUDMenu found under Canvas`,
    `HUD child depth=… name='…'` y `mobile HUD object hidden: <nombre>`.
- **Implementación final (build 21:21 en adelante)**: el `SetActive(false)`
  anterior registraba los objetos como ocultos pero el HUD los reactivaba cada
  frame (el joystick, el teléfono y el botón circular de recarga seguían
  visibles en `logs/shots_lac_210446/`), y además peleaba con el script de HUD
  (`HUDLayout::ApplyView`/`ShowGroup` usan `SetActive`). Ahora `HideMobileUi()`
  ya no recorre el árbol: cada 30 frames llama a
  `FindNativeGo(nombre)` (`GameObject::Find_Injected`) para
  `VoiceChat`, `PauseTrigger`, `LACEditor`, `CustomizeSave`, `CustomizeReset`,
  `CustomizeVehicle`, `Cam`, `CarEnter`, `CellPhone`, `EmotesTrigger`,
  `PlayerCtrl`, `VehicleControl`, `JoystickCtrl`, `Shootside` y les aplica
  `Transform::set_localScale_Injected` a `(0,0,0)` (vía
  `GameObject::get_transform_Injected` + `UnmarshalObject`). La escala 0
  sobrevive a los `SetActive(true)` del juego, elimina el dibujo y colapsa el
  área de raycast; como `PlayerCtrl` es padre de `JoystickCtrl`/`Run`/`Crouch`/
  `Aim`/`Shoot`/`Shootside`/`Punch`, un solo objeto quita todos esos controles.
  El código BFS/`HideMobileChildren` queda como legado sin uso. `gameplaySeen`
  se marca si se encuentra alguno de esos objetos o `ChatInput`/`_Minimap_UI`.
  **Validado** en `logs/test_lac13.log` y `logs/shots_lac_212242/` (capturas
  `-Screen`): joystick, teléfono, botón de recarga y burbuja de chat ausentes;
  solo quedan minimapa, barra de vida/armas y munición.

## 18. Compatibilidad sin Vulkan: SwiftShader, parche de `UnityPlayer.dll` y lanzador `LAC.exe`

- **Problema**: el player Windows de Unity 6000.3.18f1 de este port solo tiene
  Vulkan compilado (`-force-d3d11`, `-force-d3d12` y `-force-glcore` fallan con
  `Forced GfxDevice '...' was not built from editor`; `-force-gles` inicializa
  OpenGL ES 3 pero aborta a los ~1,3 s). Además, Unity rechaza a SwiftShader
  (Vulkan por CPU) porque su tabla de preferencia de tipos de dispositivo
  Vulkan es `{2,1,3,0}` (discrete, integrated, virtual, other) y omite CPU (4):
  el log muestra `Vulkan detection: 0`.
- **`force-vulkan=1` en `boot.config`**: añadido a
  `UnityRecomp/run/LAC/LAC_Data/boot.config` y a
  `dist/LosAngelesCrimes-PC/LACGame_Data/boot.config`. Arranca sin argumentos
  (no hace falta `-force-vulkan`).
- **Parche de tabla en `UnityPlayer.dll`**:
  `soporte_vulkan/patch_unityplayer.py` cambia el único patrón
  `{2,1,3,0}` (offset `0x1f6be20`, VA `0x181f6cc20`) por `{2,1,3,4}`. Así
  Unity sigue prefiriendo cualquier GPU hardware (`2,1,3`) antes que CPU (`4`),
  pero acepta SwiftShader cuando no hay otra. SHA256 original
  `e702f4b9...`, parcheado `3ba82e4e...`; aplicar también a
  `UnityRecomp/run/LAC/UnityPlayer.dll` y a `dist/.../UnityPlayer.dll`.
  `--check` informa del estado sin escribir.
- **SwiftShader y cargador Vulkan**: `vulkan-1.dll` (950.864 B),
  `vk_swiftshader.dll` (5.605.968 B) y `vk_swiftshader_icd.json` (API 1.0.5,
  `library_path: ".\vk_swiftshader.dll"`) copiados de Brave a la carpeta de
  la build; licencias Apache 2.0 de SwiftShader y Khronos Vulkan Loader en
  `LICENCIAS-TERCEROS.txt`.
- **Lanzador `LAC.exe`**: `soporte_vulkan/launcher.c`, compilado con
  `soporte_vulkan/build_launcher.cmd` (MSYS2 UCRT64, icono `LAC.ico` extraído
  del `LAC.exe` original con `make_ico_from_exe.py`). Fija
  `VK_ADD_DRIVER_FILES=<carpeta>\vk_swiftshader_icd.json` si el usuario no
  la definió y lanza `LACGame.exe` (stub original de Unity renombrado) con
  cwd = carpeta del juego y los mismos argumentos. Los datos se renombran de
  `LAC_Data` a `LACGame_Data` porque Unity busca `<exe>_Data`. El lanzador
  termina con código 0; `PCSettings.json` se sigue encontrando junto a
  `LACGame.exe`.
- **Validación GPU nativa** (`_final_probe.py` y `_iso_play.py` sobre
  `C:\LAC_final_iso`): el loader enumera Intel HD 620
  (`deviceType=1`) y SwiftShader (`deviceType=4`); Unity elige Intel
  (`Selected physical device`, `Vulkan renderer=[Intel(R) HD Graphics 620]`,
  `Vulkan device type 1`). Flujo completo sin argumentos y perfil nuevo
  (`logs/full_final_hw2.log`, `logs/shots_full_final_hw2/`): `DONE_ALIVE
  t=170.5 hung=False alive=True fw=2`, diálogo «Seguridad de Windows» aceptado,
  spawn `Player3 Respawned.`, HUD móvil oculto (10 objetos), rueda `Tab` con
  ratón, francotirador equipado y mira, sin NRE. Un primer intento
  (`full_final_hw`) salió de forma transitoria tras aceptar privacidad sin
  crash dump; `_diag_final.py` y el segundo intento completaron con
  normalidad.
- **Validación sin GPU hardware**: con
  `VK_LOADER_DRIVERS_DISABLE=igvk64.json` (deja solo SwiftShader) y el
  lanzador final, el log muestra `SwiftShader Device (Subzero)` `deviceType=4`,
  `Vulkan renderer=[SwiftShader Device (Subzero)]` y swapchain 1280x720. Flujo
  completo con SwiftShader en `C:\LAC_iso1` (`_soft_flow2.py`,
  `logs/softflow2.log`, `logs/shots_softflow2/`): idioma→privacidad→personalización→menú→LAN→mapa→PLAY→`Player3 Respawned.` a t=202,5 s;
  primera carga del menú ~50–60 s; ~2,75 FPS a 1280×720 en i5-7300U según
  sonda de cambios de píxeles. Con la build final y el lanzador
  (`C:\LAC_final_iso`, `_soft_final.py`, `logs/soft_final.log`,
  `logs/shots_soft_final/`): SwiftShader seleccionado (`deviceType=4`), flujo
  completo hasta `Player3 Respawned.` t=202,5 s, `FINAL t=219.9 alive=True
  hung=False`, sonda ~2,75 FPS, HUD móvil oculto con foco y `W` mueve al
  jugador (`08_after_w.png`).
- **Límite**: SwiftShader es respaldo por CPU (funcional pero lento); solo se
  elige si no hay dispositivo Vulkan hardware disponible.
- **Distribución**: `dist/LosAngelesCrimes-PC.zip` (1.168.999.825 bytes,
  SHA256 `94ae42dc9bfd553a3dd4dc240ba4435c73ee029d684a3a716ed62eecda653a1f`)
  contiene 634 archivos en `LosAngelesCrimes-PC/` (sin `userdata/`, logs, PDB,
  scripts ni `*.orig`); `unzip -t` sin errores. El juego recrea `userdata/` al
  arrancar (probado sin esa carpeta en `logs/probe_clean.log`).

## 19. `nativeInput`: controles nativos del juego, cursor F3/Tab/ESC y editor de mapas

- **Objetivo**: opción opt-in (`"nativeInput": true` en `PCSettings.json`, con
  `"profile": "lac"`) para dejar que el juego use el `UnityEngine.Input` y
  `UnityEngine.Cursor` nativos del player Windows en vez de los shims Android
  (toques, cursor, teclado virtual). Sin el campo o con `false` se mantiene el
  perfil LAC anterior (`inputEntries`, `cursor_android::Wrap`, shim de toques,
  `HideMobileUi`); el modo nuevo solo se activa con `Config().nativeInput`.
- **Archivos**: `UnityRecomp/recomp/winbuild/pc_input.cpp` (casi todo),
  `UnityRecomp/recomp/xlat/custom_imports.cpp` (`pc::Icall`/`WrapNativeInputIcall`,
  `WithHostPaths`/`DUR_MONOIO_PATH`), `UnityRecomp/recomp/xlat/host_path.h`,
  `UnityRecomp/recomp/xlat/pal_windows.cpp`, `UnityRecomp/jogos/LAC/manual_names.json`
  (`ScopedThreadAttacherCtor/Dtor`). `PCSettings.json` de la build de prueba.
- **Integración con el dispatcher**: `pc::Icall(name)` devuelve siempre las
  entradas de crashes (`TouchScreenKeyboard*`, `GetName_Injected`,
  `BindingsAllocator::Free*`, `Application::get_persistentDataPath_Injected`) y
  solo devuelve `inputEntries` (wrapper de `Input`/`Cursor`/`Screen` Android,
  `GetKeyInt`, `get_touchCount`→0, `GetTouch`→vacío, etc.) cuando
  `!nativeInput`. En `nativeInput`, `custom_imports.cpp` llama a
  `pc::WrapNativeInputIcall(name, original)` para envolver las icalls nativas
  concretas (Cursor, `Application::get_platform()`, `InputUnsafeUtility::Get*`,
  `Input::GetMouseButton*`, `Input::GetKey*Int`). `cursor_android::Wrap` se salta.
- **Plataforma**: `NativePlatform()` envuelve `get_platform()` y devuelve 2
  (`RuntimePlatform.WindowsPlayer`) en `nativeInput` (el valor original de la
  capa Android es 11); log `PC input LAC native: platform override %d -> 2
  (WindowsPlayer; desktop branches)`. Así `Application.isMobilePlatform` es
  false y el juego toma sus ramas de escritorio: `ServerGameManager` bloquea/
  oculta el cursor en gameplay, `PlayerOrbitCamera` usa ratón, `PlayerWeapon`
  usa el camino de ejes/botones. (El perfil anterior conserva su
  `ApplicationPlatform()`: 11 salvo `PlayerKillFeed::Update`/rueda de armas.)
- **Cursor y F3/Tab/ESC**: los wrappers de `Cursor.set/get_lockState` y
  `set/get_visible` guardan el estado lógico pedido por el juego
  (`g_gameCursorLock`, `g_gameCursorVisible`) y solo aplican el estado real al
  player cuando no hay override:
  - `F3` (`GetAsyncKeyState(VK_F3)` con flanco recordado, incluso sin foco) solo
    cuenta en gameplay; alterna `nativeCursorFree`, libera el cursor
    (`lockState=None`, `visible=true`) y lo recaptura volviendo al estado que
    pidió el juego. El juego no usa F3. Logs `F3 -> mouse released/recaptured`,
    `cursor override on (reason=F3 ...)`, `cursor override off (...)`. Al salir
    de gameplay se limpia la liberación.
  - `Tab` mantenido en gameplay (no en pausa) activa el override con motivo
    `Tab wheel` mientras `nativeWheelHeld`; al soltar se restaura el estado del
    juego. El juego no distingue teclas Android de físicas en `nativeInput`; se
    mapea `Tab` por función.
  - `ESC` no se intercepta: el juego abre su pausa y libera el cursor; los
    wrappers reflejan ese estado.
  - Gateo mientras el override está activo (`NativeInputOverrideActive`, salvo
    en editor): `GetAxis*`/`GetAxisRaw*` (`InputUnsafeUtility::GetAxis*` y
    `UnityEngine.Input::GetAxis*`) devuelven 0 para nombres de ratón
    (`Mouse X/Y/ScrollWheel` y `fire1/2/3`, más alias `PS4_R2/L2/vehicleweapon`),
    `GetButton*/GetButtonDown*/GetButtonUp*` (`InputUnsafeUtility` y `Input`)
    devuelven 0/false para botones de ratón/alias, y `GetMouseButton*` se anulan.
    `GetKey/GetKeyDown/GetKeyUp` anulan `KeyCode.Mouse0..6` (323..329). No se
    gatea `Input.mousePosition`: la rueda de armas necesita la posición del
    cursor libre para elegir segmento. Al recapturar se restaura todo.
- **Mapeo por función en `nativeInput`**: `NativeMappedAxis`/`NativeMappedButton`
  redirigen lo que el juego pide por nombre a teclas/botones físicos. La lectura
  física usa las icalls nativas capturadas `GetKeyInt/GetKeyDownInt/GetKeyUpInt`
  (`EnsureNativeKeyFn`, con fallback `il2cpp::vm::InternalCalls::Resolve`) o
  `GetAsyncKeyState` (`PhysicalKey`, `VkFromKeyCode`, alias de ratón
  `nativeAliasMouse*` muestreados en `TickNativeInput` con
  `GetAsyncKeyState(VK_LBUTTON/VK_RBUTTON)`).
  - Botones (`GetButton*` y `GetButtonDown/Up*`):
    - `jump` → Space (32).
    - `leftshift` → modo held: Left/Right Shift físicos (304/303); modos
      down/up → siempre false (el contador de doble toque de
      `PlayerControl::Movement` no se alimenta con Shift; Shift solo corre, nunca
      salta).
    - `ps4_r2`/`vehicleweapon` → clic izquierdo (ratón 0) salvo en vehículo
      (`DrivingActive()`, se deja el camino propio del juego); `ps4_l2` → clic
      derecho (ratón 1) salvo en vehículo; `fire1/2/3` → ratón 0/1/2;
      `ps4_r1` → Space; `tab` → Tab (9); `cancel` → Escape (27); `backspace` →
      Backspace (8); `up` → Space; `down` → LeftCtrl (306); letras/dígitos de un
      carácter → misma tecla física; desconocidos → stock.
  - Ejes (`GetAxis*`): `horizontal` = (RightArrow/D) - (LeftArrow/A);
    `vertical` = (UpArrow/W) - (DownArrow/S); `fire1/2/3` → botones 0/1/2;
    aliases de ratón → botón; `Mouse X/Y/ScrollWheel` y alias pasan al player
    salvo override; `ps4_rh/rv`, d-pad, `cellphone_tap` y desconocidos → stock.
- **Clic izquierdo/doble clic**: el mapeo de `PS4_R2`/`fire1` a ratón 0 ya hace
  que el clic izquierdo sea solo disparo/melee (y `PS4_L2`/`fire2` solo mirar).
  Para que el doble clic izquierdo no dispare el salto por doble toque de
  `PlayerOrbitCamera::LateUpdate`, el wrapper de `GetMouseButtonDown(0)`
  devuelve 0 únicamente cuando el método actual es `PlayerOrbitCamera::LateUpdate`
  (rastreado con `g_methodFrames` + `PushCurrentMethod` en `OnUpdate` /
  `PopCurrentMethod` en `AfterUpdate` en modo nativeInput, `InMethod`); no es
  global, así editor/UI no se rompen. Un clic normal (y dos clics rápidos)
  sigue ejecutando melee/disparo.
- **Z = menú de interacción**: el juego consulta `KeyCode.I` (105) en
  `PlayerKillFeed.Update`; en `NativeKey<mode>` (GetKey/GetKeyDown/GetKeyUp) si
  `code == 105 && InMethod("PlayerKillFeed", "Update")` se cambia a 122
  (`KeyCode.Z`). `Z` física abre el menú (el juego libera el cursor mientras
  está abierto), `I` física no hace nada. Verificado en vivo junto con
  Space/Shift/doble clic en `logs/native_lac_test9.log`.
- **Toques fantasma y HUD móvil**: `custom_imports.cpp` sigue usando el shim
  ratón→toque en menús/pausa/pantalla de mapa; en `nativeInput`
  `pc::NativeMouseBlocked()` = `NativeInput() && lac::NativeTouchSuppressed()`, y
  `NativeTouchSuppressed()` es `(InGameplay() || NativeWheelOverride()) &&
  !InEditor()`. Así en gameplay y rueda de armas el ratón es solo ratón nativo
  (sin toques sintéticos que dupliquen cámara/clic) y no se generan toques
  fantasma. `TickNativeInput` llama a `HideMobileUi()` cada 30 frames cuando
  `GameplayContext() && !InEditor()` para ocultar los widgets táctiles
  (`VoiceChat`, `PauseTrigger`, `Cam`, `CarEnter`, `CellPhone`, `EmotesTrigger`,
  `PlayerCtrl`, `VehicleControl`, `JoystickCtrl`, `Shootside`); no llama a
  `UpdateChatInput` (el botón `CHAT` queda visible en `nativeInput`, cosmético y
  no probado). En el perfil stock `TickLac` oculta el HUD igual que antes pero
  **no** en la escena del editor.
- **Editor de mapas (`LACEditor`)**:
  - **Problema en `nativeInput`**: la escena `LacEditor` se confundía con
    gameplay (el jugador hace `Respawned`): `InGameplay()` era true, se suprimía
    el ratón→toque de la UI del editor, el cursor quedaba oculto y los botones de
    ratón anulados; no se podía activar edición ni guardar.
  - **Problema en perfil stock** (reproducido con el backup antiguo,
    `logs/editor_probe8_stock.log`, `logs/shots_stocked/`): `HideMobileUi`
    (`HideMobileUi`) escalaba a 0 el objeto `LACEditor` y los botones táctiles
    también en la escena del editor, y `UpdateCursorReal` bloqueaba el cursor
    porque `GameplayActive()` era true (los scripts del jugador corren en el
    editor). Resultado: UI del editor invisible, cámara girando con el ratón y
    sin guardado.
  - **Arreglo** (`pc_input.cpp`): estado `editorUpdateFrame`/`editorLogged`;
    `NoteGameplayUpdate` marca `LACEditor::Update` cada frame (se llama en ambos
    perfiles). `InEditor()` es true si `LACEditor::Update` corrió en los últimos
    60 frames.
    - En `nativeInput`, `TickNativeInput` mantiene el override de cursor (cursor
      visible/libre, motivo `editor`, log `map editor scene detected; cursor freed
      and mouse-as-touch enabled for editor UI`), `NativeInputOverrideActive()`
      devuelve false en editor (no se anulan ejes/botones: cámara y clics de UI
      funcionan) y `NativeTouchSuppressed()` no suprime el ratón→toque.
    - En stock, `GameplayActive()` devuelve false en `InEditor()` (no bloquea ni
      oculta el cursor) y `TickLac()` no ejecuta `HideMobileUi()` en el editor
      (conserva visibles el cubo y demás controles de edición).
  - **Ruta de guardado**: ya se resuelve con la capa de rutas Windows:
    `LACEditor::GetDataPath()` usa `Application.persistentDataPath` inyectado
    (`PersistentDataPathInjected` → `<root>/userdata/game`, con `/` inicial para
    la BCL Unix de Android); `Directory.Exists/CreateDirectory` pasan por
    `Interop/Sys` → `SystemNative_*` de `pal_windows.cpp` (19 imports enlazados
    con `RegisterPalImports`, log `Windows ClassLibraryPAL: 19 SystemNative_*
    imports bound`; `Wide()` aplica `recomp::HostPath` de `host_path.h` para
    quedarse con el último `X:/` tras separador), y `StreamWriter` abre vía
    `MonoIO_Open` con `WithHostPaths` (`DUR_MONOIO_PATH` en
    `custom_imports.cpp`, registro generado `build/LAC/glue/runtime_imports_gen.cpp:273`).
    `recomp::HostPath` normaliza rutas como `…\/C:/Users/…` a `C:/Users/…`.
    Añadido `ScopedThreadAttacherCtor/Dtor` (0x1405a30/0x1405ae0) en
    `manual_names.json`/`custom_imports.cpp` para los wrappers de reverse
    P/Invoke (DeflateStreamNative) que fallaban con «no native binding».
  - **Verificado**:
    - `nativeInput` + `native10`: `logs/editor_probe8_n10ed.log`/`shots_n10ed`
      y `logs/editor_probe6.log`/`shots_edprobe6`: cubo ON/OFF →
      `[LACEditor] saved to: /C:/Users/Admin/.../dist/LosAngelesCrimes-PC/userdata/game/editor/My Map.txt`;
      `My Map.txt` de 748 B creado en `userdata/game/editor/`.
      `logs/editor_probe7.log`/`shots_edprobe7` (native9): al reabrir,
      `Loaded from disk: 0.7 KB`, miniatura `My Map.jpg` (62.906 B), panel
      `SAVE-DATA` con `My Map` (748 Byte) y mapa cargado en el editor.
    - Perfil stock + `native10`: `logs/editor_probe8_stocked10.log`/`shots_stocked10`:
      UI visible, cursor libre, cubo ON/OFF y `My Map.txt` de 748 B guardado en
      `userdata/game/editor/`.
    - No aparece ninguna carpeta `C:` anidada; el `/C:/…` del log es cosmético.
- **Builds y despliegue**: `native8` SHA1 `b56e7d2c6663290d279a43ded46dc285d97e3efd`
  (165.395.968 B); `native9` SHA1 `0c98807548d13a4166a2f63845955832ca185e12`
  (165.396.992 B, añade la detección del editor); `native10` SHA1
  `2d27390d8267c903b4b7d31b6d9966b3452d285a` (165.396.992 B, añade HUD móvil en
  `nativeInput` y arreglo del editor en stock). Compilados con `run.cmd build LAC`
  (`logs/build_lac_native8.log`, `logs/build_lac_native9.log`,
  `logs/build_lac_native10.log`). `native10` está en `UnityRecomp/build/LAC/`,
  `UnityRecomp/run/LAC/`, `dist/LosAngelesCrimes-PC/` y
  `dist/LosAngelesCrimes-PC-native/`.
- **Distribuciones finales**:
  - `dist/LosAngelesCrimes-PC/`: principal v65, perfil stock (`actions` en
    `PCSettings.json`, sin `nativeInput`) + `native10`.
  - `dist/LosAngelesCrimes-PC-native/`: prueba `nativeInput: true` (sin
    `actions`) + `native10`.
  - Ambas limpias (sin `userdata/` ni logs de prueba). `UnityRecomp/profiles/lac/PCSettings.json`
    conserva el perfil stock; `UnityRecomp/run/LAC/PCSettings.json` usa
    `nativeInput`.
- **Pruebas**: `logs/native_lac_test9.log` + `logs/shots_test9/`: Z/I, Space,
  doble Shift, doble clic izquierdo, melee, W, F3 (liberar/recapturar/clic libre),
  ESC; la parte final de ese test quedó invalidada por un aviso Bluetooth de
  Windows que robó foco y pausó el juego (ver capturas 17/19b). `logs/native_lac_test10.log`
  + `logs/shots_test10/` (native9) y `logs/native_lac_test10n.log` +
  `logs/shots_test10n/` + `logs/recomp_test10n.log` (native10) repiten el flujo
  completo sin contaminación: F3 libera/recaptura, Tab abre rueda con cursor
  libre y permite mover/equipar AKM, clic derecho apunta, clic izquierdo dispara
  (30/300 → 0/300), ESC abre pausa con cursor libre; sin FATAL ni `hs_err`. En
  `test10n` se registra `mobile HUD object hidden (scale 0)` para los widgets
  táctiles y las capturas muestran solo `CHAT` y el HUD de minimapa/armas.
- **Límites/no verificado**: el flujo completo de gameplay automatizado se
  verificó en `nativeInput` (native10); en la dist principal stock no se repitió
  el flujo completo de gameplay tras el último cambio (solo editor; el resto del
  perfil stock no se tocó respecto a la sesión anterior). No se probaron
  misiones/combate prolongado, todos los vehículos ni el chat `T` en
  `nativeInput`; el botón `CHAT` queda visible en `nativeInput`. El crash JVM
  esporádico de Yandex Ads (`hs_err`, OpenJDK 21) es externo al port y no se
  toca; `libnms`/`libpglarmor` no se revirtieron.

## 20. Teléfono en juego con cursor y ventana redimensionable/maximizable

- **Objetivo**: (a) que la flecha arriba abra el teléfono (`CellPhoneUI`) en
  ambos perfiles y que con el teléfono abierto se muestre el cursor del ratón
  y se pueda usar su UI táctil; (b) que la ventana de LAC se pueda redimensionar,
  maximizar, restaurar y arrastrar bordes sin crashear el driver Vulkan Intel;
  (c) que el arranque respete el tamaño de `PCSettings.json` aunque el registro
  de Unity tenga otro. Solo `UnityRecomp/recomp/winbuild/pc_input.cpp`.
- **Teléfono (`CellPhoneUI`)**:
  - Hallazgos: `CellPhoneUI` es el script 308 en `level2..level10`;
    `CellPhoneControl+0xf0` apunta a `CellPhoneUI`; `+0x20` es el flag
    mostrado; `CellPhoneUI::Update` (0x15c2cb4) alterna con `Backspace` y con
    `D-PadVertical < 0` (latch `+0x150`); `D-PadVertical` solo lo lee
    `CellPhoneUI::Update`; el `EventSystem` usa `StandaloneInputModule` +
    `UnityEngine.Input.GetMouseButtonDown`.
  - `NoteGameplayUpdate` lee `+0x20` en `CellPhoneUI::Update` → `st.phoneShown`
    y `st.lastPhoneUpdateFrame`; logs `PC input LAC: cell phone open
    (frame=N)` / `closed`. `PhoneOpen()` = `phoneShown` con muestra de hace
    `<= 10` frames y `!InEditor()`.
  - `D-PadVertical`: en `nativeInput`, `NativeMappedAxis` devuelve `-1.0` con
    `PhysicalKey(0,273)` (VK_UP) si `!Typing() && InGameplay() && !InEditor()`;
    en stock/custom `EvalAxisName` usa `st.keyHeld[VK_UP]` con la misma
    condición. `Backspace` ya estaba mapeado a `VK_BACK`.
  - Con `PhoneOpen()`: en stock/custom `GameplayActive()` devuelve false (el
    cursor no se bloquea/oculta en `UpdateCursorReal`); en `nativeInput` el
    override de cursor incluye `phone` (`overrideActive = (gameplay &&
    (nativeCursorFree || phone)) || ...`, log `cursor override on
    (reason=phone ...)`), `NativeMouseButton<Mode>` deja pasar botones si
    `PhoneOpen()` (`if (NativeInputOverrideActive() && !PhoneOpen()) return 0;`)
    para que uGUI reciba el clic, y se anulan ejes/botones/alias de gameplay
    (incluidos `LFire`/`LAim`/`LMelee` en `EvalButtonName`/`EvalAxisName`) para
    que el clic sobre el teléfono no gire la cámara ni dispare/golpee.
- **Ventana redimensionable/maximizable**:
  - Estilo inicial del player Android `0x14ca0000` (sin `WS_THICKFRAME` ni
    `WS_MAXIMIZEBOX`). `EnsureResizableWindow` añade
    `WS_THICKFRAME|WS_MAXIMIZEBOX|WS_MINIMIZEBOX` (→ `0x14cf0000`) en ventana
    normal (sin `WS_POPUP`/`WS_CHILD`) con `SetWindowPos(... SWP_FRAMECHANGED)`
    y subclasea el WndProc con `ResizeWindowProc` (guarda `g_resizeOriginalProc`).
  - `WM_GETMINMAXINFO`: se llama a `DefWindowProcW` y se fija mínimo de
    arrastre 640x480.
  - **Staging**: `WM_WINDOWPOSCHANGING` (si `!g_resizeAllow`) calcula el
    cliente pedido con `AdjustWindowRectEx`; si es igual al cliente actual o al
    tamaño interno del motor (`UnityEngine.Screen::get_width()/get_height()`,
    símbolos resueltos con `Resolve<int (*)()>`) deja pasar el mensaje; si
    `g_resizeAllowNext` y coincide con el objetivo, limpia `allowNext`,
    `resizeWaitingUnity=false`, log `resize stage 2: allowing Unity window
    resize to client WxH (frame=N)` y deja pasar; si `IsZoomed(hwnd)` ignora
    el resize (Unity pide el tamaño de monitor completo tras maximizar) y
    devuelve 0; en otro caso congela la ventana (`pos->x/y/cx/cy` = rect actual,
    `return 0`), guarda `g_resizeTargetClientW/H` y `g_resizePending=true`.
    `ApplyPendingWindowResize()` (cada tick en `TickNativeInput` y en el tick
    del perfil stock) ejecuta `Screen::SetResolution_Injected(cw,ch,3,&{0,1})`
    (etapa 1) y marca `resizeWaitingUnity`, `resizeWaitFrame`,
    `g_resizeAllowNext`. `normalClientW/H` se actualiza con cada resize normal
    (no maximizado).
  - `SetUnityResolution` (cambio de pantalla completa) fija también
    `g_resizeTargetClientW/H = Config` y `g_resizeAllowNext = true`; así el
    arranque con registro de Unity a otro tamaño (1600x900, 1920x1051) deja
    pasar el resize de 1280x720 cuando el swapchain ya coincide y la ventana
    arranca en 1280x720.
  - **Maximizar/restaurar**: en `ResizeWindowProc`, `WM_SYSCOMMAND`
    (`SC_MAXIMIZE` con `!IsZoomed`, `SC_RESTORE` con `IsZoomed`) y
    `WM_NCLBUTTONDBLCLK` en `HTCAPTION` (solo si `!g_resizeAllow`) ponen
    `wantMaximize`/`wantRestore` y devuelven 0. En `ApplyPendingWindowResize`:
    `wantMaximize` obtiene `MONITORINFO`, calcula marco con
    `AdjustWindowRectEx`, `cw = workW`, `ch = workH - (frameH - frameW)`
    (1920x1001 en 1920x1030, marco 18x47), fija objetivo/`allowNext`, llama a
    `SetResolution(cw,ch,3)` y marca `applyMaximizeNext`; al tick siguiente
    ejecuta `ShowWindow(hwnd, SW_MAXIMIZE)` con `g_resizeAllow=true`
    (log `maximize: ShowWindow SW_MAXIMIZE`, `after ShowWindow zoomed=1
    rect=(-9,-9 1938x1048) client=1920x1001`). `wantRestore` llama a
    `SetResolution(normalClientW o Config, normalClientH o Config, 3)` con
    `allowNext`. Se descartó `FullScreenMode.MaximizedWindow` (modo 2): Unity
    pide cliente 1920x1051 y no deja `IsZoomed`.
  - **Por qué staging**: con el driver Intel `igvk64` 31.0.101.2134 el
    redimensionado externo directo (`WM_SIZE` → `InitializeOrResetSwapChain`)
    crashea; filtrar solo `WM_SIZE` y luego `SetResolution` también; y
    `-force-gfx-direct` igual. SwiftShader sí redimensiona sin crash y
    `MaximizedWindow` no sirve para zoom real. Con el staging actual no hay
    crash en encoger/agrandar/max/restore/doble ciclo/arrastre de borde.
- **Verificado (DLL final, SHA1 `e298a449f20493a956990f12f58a5f586a32e878`)**:
  - Teléfono `nativeInput`: `logs/native12_phone_test.out` +
    `logs/shots_native12phone/`: flecha arriba abre, cursor `showing=1` libre y
    movible, clic en Ajustes cambia la pantalla (home → lista de Ajustes;
    `22_phone_moved.png` vs `23_phone_click.png`), `Backspace` cierra y
    recaptura, `F3` tras el teléfono, `ESC` pausa, reapertura/cierre, sin crash.
  - Teléfono stock/custom: `logs/stock12_phone_test.out` +
    `logs/shots_stock12phone/`: cursor oculto en gameplay, visible/libre con el
    teléfono, clic en Ajustes cambia a Ajustes, `Backspace` cierra/recaptura,
    pausa, reapertura/cierre, sin crash.
  - Evidencia previa: `logs/native11_phone_test3.out`/`shots_nat11c`,
    `logs/stock11_phone_test.out`/`shots_stock11`.
  - Ventana: `logs/native12_window_test.out`/`shots_native12` y
    `logs/stock12_window_test.out`/`shots_stock12`: 10 checks PASS en cada
    dist (arranque 1280x720, clic maximizar/restaurar ×2, doble clic en barra
    ×2, arrastre real de borde con `SendInput` a 1460x822 / 1469x827),
    maximizado `zoomed=True` cliente 1920x1001, restaurado `zoomed=False`
    1280x720, `NOCRASH`.
  - Controles (regresión final `nativeInput`): `logs/native12_controls_test.out`
    + `logs/shots_native12ctl/`: melee clic izquierdo/`Q`, `W`, `F3`, `Tab`
    rueda, apuntar/disparar, `ESC`; `ALIVE_END alive=True hung=False`.
  - Editor: sin cambios en esa lógica; evidencia `native10` en
    `logs/editor_probe8_n10ed.log`, `logs/editor_probe8_stocked10.log`,
    `logs/shots_n10ed/`, `logs/shots_stocked10/` (`My Map.txt` 748 B).
- **Límites/no verificado**: arrastre de borde con ratón simulado, no humano;
  solo GPU Intel HD 620 (`igvk64`) en esta máquina; no probado con otras
  GPU/Drivers. El editor no se re-ejecutó con el DLL final. Crash JVM
  esporádico de Yandex Ads (`hs_err`, OpenJDK 21) externo al port.

## 21. Lote de bugs v65 (2026-12-19): F3, editor, resolución al volver al menú, Z, F11 y auditoría de crashes

- **T1 — F3 liberar/recapturar ratón (stock/custom; `nativeInput` ya lo tenía)**:
  `LacState::stockCursorFree`; en `TickLac()`, con `!InEditor() && InGameplay() && !PhoneOpen()`,
  el flanco físico de `VK_F3` lo alterna y se limpia al salir de gameplay/editor/teléfono.
  Mientras está libre, `GameplayActive()` devuelve false (cursor visible/desclipeado en
  `UpdateCursorReal`) y `EvalAxisName`/`EvalButtonName`/`EvalKeyCode` anulan mirada
  (`Mouse X/Y`), disparo, apuntado y melee para que los clics lleguen a la UI sin mover la
  cámara ni atacar. `nativeInput` conserva su override F3 existente.
- **T2 — Editor de mapas: UI esencial, sin HUD móvil/teléfono y con teclas/ratón**:
  en `TickLac()` y `TickNativeInput()`, mientras `InEditor()`, `HideEditorOverlays()` colapsa a
  escala 0 `Canvas(Phone)`/`CellPhoneUI`/`CellPhoneCamera` y todos los hijos directos del
  Canvas de HUD salvo `LACEditor`, `LACEditorSaveICOn`, `LACEditor_Loading_Slider` y
  `PauseMenu`. El shim ratón-como-toque de `custom_imports.cpp` se instala siempre (se quitaron
  `Zero`/`TouchEmpty` de `inputEntries` en `pc::Icall`) y se gatea dinámicamente con
  `pc::TouchAllowed()`: `nativeInput` siempre (con supresión dinámica de gameplay ya
  existente) y stock/custom solo en el editor, reportando 0/vacío fuera de él para no crear
  toques fantasma. `UpdateChatInput` no corre en el editor; el cursor libre del editor ya
  existía. No se usa `SetActive` para no pelear con `LACEditor`.
- **T3 — Volver de partida al menú sin encoger la ventana ni barras negras**:
  causa en el juego: `GtaMenuControl::Start` → `CheckGameSettings` → `CheckRes` y
  `SettingsControl::CheckRes` llaman a `Screen.SetResolution(1280,720,...)` al cargar el menú
  (en Android solo cambiaba el render). Añadido `pc::KeepGameResolution(w,h,mode)` en
  `pc_input.cpp`: una vez aplicada la configuración (`applied`), devuelve al wrapper
  `screen_android::SetResolution` el tamaño cliente real de la ventana y su modo actual;
  `screen_android::SetResolution` ignora las peticiones del juego y solo llama al
  `SetResolution` nativo si el motor diverge del tamaño/modo reales. El tamaño/modo elegido
  por el usuario (ventana, maximizado, F11) se mantiene.
- **T4 — Z abre/cierra el menú de interacción en ambos perfiles**:
  `PlayerKillFeed.Update` lee `Input.GetKeyDown(KeyCode.I)` (105). `nativeInput` ya redirigía
  105→122 (Z) dentro de `PlayerKillFeed.Update`; en stock/custom se añadió el mismo redirect
  105→122 en `EvalKeyCode` cuando `InKillFeedUpdate()` (flag existente en `OnUpdate`/
  `AfterUpdate`). Física `Z` abre/cierra; física `I` no hace nada.
- **T5 — F11 a pantalla completa correcta y salida sin UI/ventana rota**:
  fallaba porque `ToggleFullscreen` usaba `Screen.SetResolution(..., FullScreenWindow=1)` a
  través del WndProc de staging (congelaba la ventana al pedir tamaño de monitor con objetivo
  1280x720); además `nativeInput` no manejaba F11. Añadidos
  `lac::EnterFullscreen/ExitFullscreen/ToggleFullscreenLac`:
  - Entrar: guarda cliente/rect/estilo normal (limpiando `WS_MAXIMIZE`/`WS_MINIMIZE` del
    estilo guardado y usando `normalClientW/H`/`rcNormalPosition` si estaba maximizada),
    llama directo al `SetResolution` nativo con `FullScreenWindow` (modo 1) a resolución
    nativa del monitor con `g_resizeAllow=true` solo durante la llamada (sin staging) y
    marca `borderless=true`.
  - Salir: restaura `Windowed` (modo 3) al cliente guardado con el mismo `g_resizeAllow`,
    repone estilo/marco/posición exactos con `SetWindowLongPtrW`/`SetWindowPos`, y si se
    entró desde maximizado encola `wantMaximize` para reentrar el camino staged de maximizar
    ya probado en el tick siguiente. Logs `fullscreen enter/on/exit/off` con monitor, rect,
    cliente, estilo, `zoom` y `engine WxH mode`.
  - `TickLac` usa el flanco de la acción configurable `actions.fullscreen` (F11 por
    defecto); `TickNativeInput` detecta el flanco físico de las teclas de esa acción;
    `ApplySettings` encamina el arranque con `fullscreen:true` por `EnterFullscreen`.
    `KeepGameResolution` sigue evitando que el juego pise el modo al volver al menú.
- **T6 — Auditoría de crashes/hangs aleatorios ("no responde")**:
  - 13 reportes `Crash_2026-12-19_*` en `AppData/Local/Temp/Unknown Vendor/Unknown Unity
    Application/Crashes/` (todos anteriores a los builds T1–T5; `GameAssembly.dll` de
    `dist/LosAngelesCrimes-PC` pre-T1 SHA1 `e298a449...` o de `C:\LAC_final_iso` aún más
    antiguo `f0eacb79...`): 11/13 `0xc0000005` en `igvk64.dll` del driver Intel
    (31.0.101.2134; 9 en `+0x5d65f6`, 2 en `+0x5ea642`, pilas `igvk64` → `UnityPlayer`),
    2/13 (`032739002`, `033208898`) `0xc0000005` en `UnityPlayer.dll+0x8b15d6` (tabla de
    objetos gráficos); `033208898` muestra antes una tormenta de
    `InitializeOrResetSwapChain` alternando `1920x1001`/`1280x720` y un `1920x1051`
    (petición de maximizado) hasta `Crash!!!`, compatible con el camino de resize antiguo
    que T3/T5 + staging ya evitan.
  - Los `Player.log`/`Player-prev.log` más recientes en `LocalLow` terminan abruptamente tras
    `[PlayerControl] ... Respawned.` sin `Crash!!!` ni dump asociado (builds pre-T1; el
    `Player.log` no muestra excepción del port antes del corte). Módulos de terceros
    cargados en el proceso: OBS `graphics-hook64.dll`, TikTok `game_detour_64.dll`, MSI
    Afterburner RTSS `RTSSVkLayer64.dll`; el crash JVM de Yandex Ads (`hs_err`, OpenJDK 21)
    es externo y no se toca.
  - Revisados `pc_input.cpp`/`custom_imports.cpp` (staging de resize, fullscreen,
    `HideMobileUi`/`HideEditorOverlays`, `UpdateChatInput`, cursor, `NoteGameplayUpdate`,
    `ReadNameSafe`/`IsReadable`): sin bucle/espera sin cota ni acceso no validado nuevo; no
    se aplicó cambio especulativo para T6. Se recomienda probar el build final sin overlays
    Vulkan de terceros y, si reaparece, guardar `Player.log` + carpeta `Crashes` nuevos
    (con hora) para diagnóstico post-T5.
- **Estado de verificación (honesto)**: T1–T6 compilados/enlazados OK
  (`logs/build_lac_t1.log`…`logs/build_lac_t5.log`, build final
  `logs/build_lac_final.log`); DLL final 165.413.376 B SHA1
  `05cc23e803e6f844cc3dcd532809e61b576c7112` (mismo código que T5
  `a4152940e61a99accc3afcd997aa2794e1bb1eff`, reenlazado). **Sin prueba en vivo de
  T1–T5** por la instrucción de no ejecutar pruebas interactivas en la PC del usuario; las
  pruebas históricas citadas en §20 corresponden a builds anteriores (pre-T1) y no validan
  estos cambios. La auditoría de T6 es evidencia de builds anteriores, no del build final.
  `libnms`/`libpglarmor` no se revirtieron.
- **Entrega T7 (2026-12-19)**: `dist/LosAngelesCrimes-PC/` actualizado con el DLL/PDB final
  (`.pdb` SHA1 `bdec9d47ff883bb06f0c0fd753f2733c0712a404`), limpio de `userdata/` y logs;
  `dist/LosAngelesCrimes-PC.zip` regenerado desde esa carpeta: 1.208.743.139 B, 708 entradas,
  SHA1 `5ff92ba542c7fbbde0f75c6f921f2922a540d734`, SHA256
  `2116ac93888f5da762ffe80cb76d7ae80b489917e34c4d52983e13e36af16857`, `unzip -tq` sin
  errores y sin entradas de `userdata/` ni logs. `dist/LosAngelesCrimes-PC-native/` no se
  incluye (perfil `nativeInput` opt-in: añadir `"nativeInput": true` a una copia de
  `PCSettings.json` para probarlo). `globalgamemanagers` original conservado (SHA1
  `bfc5a7327d240d301671ef9ea622abc778950f89`). Scripts temporales `logs/_*` eliminados.

## 22. Eliminación completa de anuncios en la versión PC (2026-12-19)

- **Motivo**: el reporte de T8 dejó como última línea del `Player.log`
  `[GameManager][Ad] played long enough to show ads.` seguida de dos
  `Curl error 6: Could not resolve host: cdp.cloud.unity3d.com`, sin `Crash!!!` ni dump.
  A petición del usuario se eliminó toda la funcionalidad de anuncios **solo del port de
  PC**; el APK original (`com.MA.lac/base.apk`, SHA1
  `a26c73b2185462519141fba553051a85e1b42789`) no se modificó.
- **Código del juego (C#/il2cpp)**: se neutralizaron 624 métodos de las clases de anuncios
  (`AdManager`, `Yodo1AdsManager`, `TemplateNativeAd`, `Yodo1AdsTest`, todo `Yodo1.MAS.*`,
  componentes de ejemplo Banner/RewardedAd/AppOpenAd/InterstitialAtBreaks/
  InterstitialAtButton/AppOpenSampleAds, etc.):
  - `recomp/winbuild/ad_removal.cpp`: `ad_removal_void` (no-op) y `ad_removal_zero`
    (`c.x[0]=0; c.v[0].u64[0]=c.v[0].u64[1]=0;`), 502 y 122 métodos respectivamente.
  - `jogos/LAC/pc_hooks.json`: mapa método→símbolo (624 entradas).
  - `tools/dur.py`: `translate()` lee `jogos/GAME/pc_hooks.json`, llama a
    `actualizar.resolve_hooks()`, falla si queda algún método sin resolver y pasa
    `--override 0xaddr=símbolo` a `arm64_recomp.py`; imprime
    `pc_hooks: 624 native overrides/hooks`.
  - Traducción: `logs/translate_lac_ads.log` (168.234 funciones, 624 cuerpos
    `(native override)`). Build: `logs/build_lac_ads.log` (96 de 97 TUs de `recomp_gen`
    recompiladas, 9.535 s, 0 fallos; enlace 13 s).
  - Seguridad revisada: `MenuCommunity/<StartDownloadQueue>d__93::MoveNext` comprueba
    `AdManager.Instance` con `Object::op_Implicit` y salta el bloque de anuncios si es null;
    los demás llamadores aparentes eran código inalcanzable tras `return;` o el helper
    genérico de anuncios. `Awake`/`get_Instance`/`.ctor` también se pueden stubear sin
    romper el menú.
- **Java (solo pipeline LAC, opt-in `pipeline.json` → `"strip_ad_sdks": true`)**:
  - `tools/java_runtime.py` (`AD_FILTER_VERSION = 2`) filtra las clases de los SDKs
    publicitarios de los 14 JARs de `java/apk-android`: 58.043 clases eliminadas, 26.350
    conservadas; se mantienen las dos clases de frontera
    `p/haeg/w/zk$$ExternalSyntheticBackport0` y
    `com/google/android/gms/internal/ads/zzdr$$ExternalSyntheticBackport0` (usadas por
    código no publicitario) y se elimina `AdsDivLinearLayoutManager`. Verificado: 0
    referencias colgantes de clases conservadas hacia clases eliminadas.
  - `write_app_json()` filtra `meta` (12), permisos (6), componentes (105) y actividades
    (87) publicitarios. Quedan 11 meta, 16 permisos, 3 actividades
    (`UnityPlayerActivity`, `HsdpShimActivity`, `GoogleApiActivity`) y 17 componentes
    (solo `androidx.startup.InitializationProvider` como provider, más work/room/
    profileinstaller no publicitarios).
  - `install_native_libs()` omite y borra los 6 `.so` de anuncios
    (`libapplovin-native-crash-reporter`, `libapminsighta/b`, `libtt_ugen_layout`,
    `libtacrashclone`, `libtacrashclone_dumper`); quedan 9 (`libil2cpp`, `libunity`,
    `libmain`, `libburst_generated`, `libunitycoherencenative`, `libbuffer_pgl`,
    `libfile_lock_pgl`, `libnms`, `libpglarmor`). `libnms`/`libpglarmor` no se revierten.
  - `app.apk` del host: se quitan los `classes*.dex` (14), los `.so` de anuncios y los
    assets/META-INF de SDKs (`assets/com.moloco.*`, `assets/mbridge_*`,
    `META-INF/com/applovin|fyber|yandex|io.appmetrica|io.bidmachine`, `com/applovin/`,
    `explorestack/`): 99.246.563 → 63.250.466 B, 2.311 entradas, `resources.arsc` y
    recursos del juego intactos, 0 dex, 0 `.so` de anuncios. El `AndroidManifest.xml`
    embebido no lo lee el host (los componentes salen de `java/app.json`); queda un
    `res/color/mbridge_*` inerte porque no se reescribe `resources.arsc`. `java/apk/`
    (dex2jar crudo, 101 MB) ya no se copia a `dist/`.
- **Entrega**: DLL 164.847.616 B SHA1 `8ae453b22f49937f3f89e902b4d45abd27b5c800`, PDB
  SHA1 `4b2aefe571745bb5c3f1f5b76a27613aec9ea271`; `dist/LosAngelesCrimes-PC/` limpio
  (sin `userdata/`, logs ni `java/apk/`); ZIP 1.022.924.528 B, 688 entradas, SHA1
  `32b91691e17f140658b3afb2a0e302fbe34c2277`, SHA256
  `07e796f3748e544350593a9c94ab20cd4c29d42abec066ddc46ad9935ba167cd`; `unzip -tq` sin
  errores. Verificación estática con `verify_ads_removal.py`: 0 errores.
- **Límites**: no se ejecutó el juego (instrucción del usuario), así que la eliminación de
  anuncios no está validada en vivo; si el cuelgue de T8 reaparece, el problema no era (solo)
  la publicidad. Para acelerar una recompilación puntual existe
  `DUR_RECOMP_FAST_MISSING=1` (compila los `.obj` ausentes con `/Od`), pero no se usó porque
  degrada el rendimiento del código traducido.

## 23. Diagnóstico de cuelgues (T8, 2026-12-19)

- **Reprueba tras quitar anuncios**: partida del usuario a las 17:57 del 2026-12-19 sobre
  el build sin publicidad (`GameAssembly.dll` SHA1 `8ae453b2…`). Al girar la cámara
  "extremadamente rápido" la ventana quedó en "No Responde" y el usuario terminó el
  proceso. `Player.log` (LocalLow) acaba en `[PlayerControl] MRHRSA Respawned.` sin
  `Crash!!!`, sin carpeta `Crash_*` nueva, sin `.dmp` nuevo en `CrashDumps` y sin evento
  Application Hang/Error; `unityrecomp_recomp.log` termina tras el icall `Random.Range`
  (solo 81 icalls únicos, por debajo del límite de 400: no se llegó a
  `ReflectionProbe::RenderProbe`, descartado como disparador en esta repro).
  `Player.log` muestra `Vulkan renderer=[Intel(R) HD Graphics 620] id=[5916]`; el driver
  `igvk64.dll` ya causó 11/13 de los crashes de T6. Ocurre sin anuncios y reproduce el
  patrón pre-T1 de T6 → no es la publicidad; el fallo es un bloqueo nativo (driver/hook/
  espera) o una función traducida a la que no se llega a ver.
- **Scripts de diagnóstico** (`_stack_dump.py`, `_watch_hang.py`, `watch_hang.cmd`):
  - Corregido el parseo de `GameAssembly.map` (usaba `p[3]`, que es el tipo `f`, en vez
    de `p[1]`); ahora resuelve `f_<rva>` y lo traduce a la firma C# con `methods.json`
    (p. ej. `GameAssembly!f_14b5540+0x54 (PlayerOrbitCamera::LateUpdate())`). El
    `hang_stack_8392.txt` antiguo mostraba `GameAssembly!f+0x54`: el nombre era erróneo.
  - `_stack_dump.py` acepta `[pid] [--samples N] [--interval-ms M] [--raw]`; toma varias
    muestras del hilo principal, imprime el módulo real del RIP aunque no sea
    `GameAssembly`, la pila con StackWalk64 y (solo primera muestra) un escaneo de pila.
    Cachea los nombres en `logs/recomp_names.json`.
  - `_watch_hang.py --launch [LAC.exe] [args…]` lanza el juego, busca la ventana
    `UnityWndClass` (PID de `LACGame.exe`), espera 8 s de `IsHungAppWindow` y guarda
    `logs/hang_stack_<pid>_<hora>.txt` con 10 muestras cada 150 ms; puede volver a volcar
    a los 30 s si sigue colgado. `watch_hang.cmd` invoca `--launch` sobre
    `dist/LosAngelesCrimes-PC/LAC.exe`.
  - Prueba sin juego: `LAC window not found` / `ventana de LAC no encontrada`, y
    resolución de símbolo verificada con Python de Windows (`GameAssembly!f_14b5540+0x54
    (PlayerOrbitCamera::LateUpdate())`).
  - **StackWalk64 corregido y validado (2026-12-19)**: `StackWalker.walk()` escribía
    `STACKFRAME64` con offsets erróneos (`rbp` en 16, `rsp` en 24, sin modos). Ahora usa
    el layout x64 real (`AddrPC` en 0x00, `AddrFrame` en 0x20, `AddrStack` en 0x30; cada
    `ADDRESS64` 16 B con `Mode=AddrModeFlat(3)` en +0x0c), inicializa dbghelp con
    `RUN;BUILD` (`SymInitializeW(..., TRUE)` y fallback `FALSE`), usa
    `SymFunctionTableAccess64`/`SymGetModuleBase64` (en vez de los nombres sin `Sym`) y lee
    el retorno en `sf+0x10`. Validado con un proceso Python auxiliar de prueba (pila
    completa `ntdll` → `KERNELBASE` → `python.exe` → `KERNEL32` → `ntdll`, 9 frames; sin
    lanzar el juego). Hay que repetir el volcado en vivo para obtener la cadena real.
- **Volcado en vivo 18:12 (pid 17940, `logs/hang_stack_17940_20261219_181231.txt`)**: el
  usuario ejecutó `watch_hang.cmd` y reprodujo el cuelgue (`hung=True`, 10 muestras
  idénticas cada ~150 ms). El RIP del hilo principal es siempre `win32u.dll+0x5fa4`
  (VA `0x7ffcc1d25fa4`), dentro de
  `NtGdiDdDDIWaitForSynchronizationObjectFromCpu` (export RVA `0x5f90`, syscall
  `rax=0x1268`), con ` [rsp+0x0]=igvk64.dll+0x5ef195` (VA `0x7ffc2d86f195`) → bloqueo en
  espera de fence GPU (`D3DKMTWaitForSynchronizationObjectFromCpu`) llamado desde el
  driver Vulkan Intel `igvk64.dll` 31.0.101.2134. Es la misma zona del driver que los
  crashes de T6 (`+0x5ea642`, 2/13) y el mismo driver de 9/13 crashes en `+0x5d65f6`.
  El escaneo de pila muestra además `UnityPlayer.dll` y `ResizeWindowProc`/`USER32` pero
  son valores de pila sin desenrollar (no concluyentes). No hay `Crash_*`, `.dmp` ni
  evento WER/TDR nuevos; `Player.log` vuelve a acabar en `[PlayerControl] MRHRSA
  Respawned.`. Conclusión: T8 es un cuelgue en el driver Vulkan Intel, no publicidad ni
  código traducido del juego; siguiente paso: nueva repro con el dumper corregido para
  obtener la cadena exacta (present/swapchain, resize/WndProc o submit normal), probar
  sin overlays Vulkan de terceros y, si se confirma driver, actualizar driver Intel o
  usar SwiftShader solo como diagnóstico (`VK_LOADER_DRIVERS_DISABLE=igvk64.json`).
- **Volcado 18:46 con dumper corregido (pid 11152,
  `logs/hang_stack_11152_20261219_184626.txt`)**: 10/10 muestras idénticas con la cadena
  completa del hilo principal:
  `win32u` `NtGdiDdDDIWaitForSynchronizationObjectFromCpu` (`rax=0x1268`) ←
  `igvk64.dll+0x5ef195` ← `igvk64.dll+0x54ea4c` (driver Intel 31.0.101.2134) ←
  `UnityPlayer.dll+0x8dc141` (`GfxDeviceVK::WaitForPresentationImpl+0x301`) ← … ←
  `MainMessageLoop`/`UnityMain` ← `LACGame.exe+0x11f6`. Sin `GameAssembly` en la pila y sin
  `Crash!!!`. Análisis estático: `WaitForPresentationImpl` (RVA `0x8dbe40`) llama a
  `vkWaitForFences` (IAT `0x18219e958`) con `waitAll=1` y timeout `UINT64_MAX`; la fence de
  presentación nunca se señaliza y el hilo principal queda bloqueado dentro del driver
  Vulkan Intel. No es código traducido del juego ni publicidad.
- **Threading del renderer (análisis estático de `UnityPlayer.dll`)**:
  - `CalculateGfxDeviceThreadingMode` (`0x700d10`) solo reconoce en
    `gfx-threading-mode` los valores `native`→4, `legacy`→3, `split`→6, `off`→2; las claves
    de fuerza válidas son `force-gfx-direct=1`→0 (Direct), `force-gfx-st=1`→1
    (NonThreaded) y `force-gfx-mt=1`→2 (Threaded). Por tanto las líneas heredadas del APK
    `gfx-disable-mt-rendering=1` (no consumida) y `gfx-threading-mode=4` (valor no válido)
    no hacían nada; se dejan como estaban y se añade la clave de fuerza.
  - `AdjustThreadingModeForAPI` (`0x700fb0`) se llama desde `0x1807011f0` al inicializar el
    renderer; no interviene en el parser ni impide que `force-gfx-direct=1` devuelva 0.
  - Parser de `wait-for-present` (`0x180701662–0x1807016dc`): `end-of-frame`→0,
    `after-script-update`→1, `after-script-late-update`→2, `wait-for-present`→3; escribe
    `+0x2654` (getter `0xf9600`, setter `0xf9620`), no el campo `+0x2658` de
    `GraphicsDeviceSettings_Get_Custom_PropWaitForPresentSyncPoint` (`0xf95c0`,
    setter `0xf95e0`). Se deja como alternativa si `force-gfx-direct=1` no basta.
  - `gfx-disable-mt-rendering=1`/`gfx-threading-mode=4` ya estaban en el `boot.config`
    original del APK; no tocar `UnityRecomp/jogos/LAC/apk/assets/bin/Data/boot.config`.
  - Diagnósticos descartados/limitados: `-force-gles` aborta (~1,3 s, código
    `3221226356`); `-force-d3d11/-d3d12/-glcore` no están construidos en este player;
    SwiftShader (`VK_LOADER_DRIVERS_DISABLE=igvk64.json`) sirve solo como diagnóstico
    (~2,75 FPS).
- **Mitigación T8 aplicada (2026-12-19)**: añadida la clave `force-gfx-direct=1` a
  `dist/LosAngelesCrimes-PC/LACGame_Data/boot.config` (SHA1
  `897daaf7893113b11bad3e2d591ad19576e1ff2d`) y a
  `UnityRecomp/run/LAC/LAC_Data/boot.config` (SHA1
  `5c651a135c49c907ef13d537f06e3caeeac69e2d`). Direct (0) elimina el hilo de render
  separado y la espera `WaitForPresentation` contra su fence, que es donde se bloqueaba
  el driver Intel en el volcado 18:46. **No hay prueba en vivo** (instrucción del usuario):
  T8 queda mitigado a falta de que el usuario confirme que ya no aparece "No Responde".
  - **Instrucciones de prueba T8**: cerrar OBS/TikTok LIVE/RTSS y cualquier overlay Vulkan
    de terceros; ejecutar `dist/LosAngelesCrimes-PC/LAC.exe` (o `LAC.exe -console`),
    entrar en partida, girar la cámara rápido y cargar el mapa varias veces. Si volviera a
    quedarse "No Responde", ejecutar antes `watch_hang.cmd` para capturar la pila nueva.
  - **Alternativas si T8 persistiera** (probar una cada vez en
    `LACGame_Data/boot.config`): sustituir `force-gfx-direct=1` por `force-gfx-st=1`;
    o añadir `wait-for-present=after-script-late-update`; actualizar el driver Intel
    (31.0.101.2134 actual → 31.0.101.2145 o posterior); usar SwiftShader solo para
    diagnóstico.

## 24. Controles del helicóptero (T9, 2026-12-19)

- **Requisito**: Espacio/Shift = subir, WASD = mover, Ctrl = bajar, en ambos perfiles de
  entrada (`stock/custom` y `nativeInput`).
- **Código del juego (`Assembly-CSharp`)**:
  - `HelicopterControl::Update` (`f_15dddb8`) ejecuta `SlowUpdate` → `Controls` → `Logic`
    → `NetworkControl`. `SlowUpdate` toma `[+0x108]` = `PlayersManager::GetPlayer` del
    nombre `[+0x100]` y fija `[+0x118]` = `NetworkBehaviour::isLocalPlayer` de ese
    `PlayerControl` (0 si no hay jugador); `[+0x110]` es otro transform.
  - `Controls` (`f_15de6e4`) solo actúa si `[+0x118]!=0`, `[+0x108]` con `[+0x3a8]`
    válido, y `[+0xa8]`/`[+0xed]`/`[+0x208]` a 0.
  - Rama móvil (stock/custom: `Application.get_platform()` devuelve 11 Android salvo en
    `PlayerKillFeed.Update` o con la rueda de armas pulsada): `GetButton("W")` → colectivo
    +1, si no `GetButton("S")` → -1; más `GetAxis("Horizontal")`→`[+0xd0]` y
    `GetAxis("Vertical")`→`[+0xd4]`. Antes W/S subían/bajaban y no había tecla de
    descenso separada; Espacio no hacía nada en helicóptero.
  - Rama escritorio (`isMobilePlatform=false`: `nativeInput`, o mientras la rueda de armas
    cambia la plataforma a 2): `Input.GetKey(LeftShift=304/0x130)` → +1, si no
    `Input.GetKey(LeftCtrl=306/0x132)` → -1, más los mismos ejes. Antes Espacio no
    subía y `RightShift`/`RightCtrl` no se aceptaban.
  - Ejes: `CnInputManager::GetAxis` usa `UnityEngine.Input`; en stock/custom
    `EvalAxisName("horizontal"/"vertical")` ya los alimenta de las acciones
    `moveLeft/moveRight/moveForward/moveBack` (WASD por defecto). En `nativeInput`,
    `NativeMappedAxis` lee WASD/flechas físicas. No se tocaron.
- **Cambios en `UnityRecomp/recomp/winbuild/pc_input.cpp`**:
  - `LacState`: campos `void* heliObject`, `int lastHeliUpdateFrame`, `bool heliLogged`.
  - `NoteGameplayUpdate`: al ejecutarse `HelicopterControl::Update`, lee `object+0x118`
    con `IsReadable`; si es local guarda objeto y frame, si deja de serlo limpia el
    objeto y registra el cambio con `TraceInput`.
  - `HelicopterActive()`: exige objeto helicóptero local refrescado en los últimos 5
    frames, fuera del editor, memoria legible y `[+0x118]!=0`. De este modo coches,
    motos e infantería (que también leen `GetButton("W"/"S")` en la rama móvil) no se ven
    afectados.
  - `EvalButtonName` (stock/custom): con `HelicopterActive()`, `GetButton("w")` devuelve
    el estado sostenido/bajada/subida de Espacio, Shift izquierdo o Shift derecho;
    `GetButton("s")` el de Ctrl izquierdo o derecho. Los ejes `GetAxis` siguen con WASD.
  - `EvalKeyCode` (stock/custom): en la rama escritorio, `LeftShift`/`RightShift` usan
    el mismo estado de subida (Espacio/Shift) y `LeftCtrl`/`RightCtrl` el de bajada.
  - `NativeKey` (`nativeInput`): para `Input.GetKey(LeftShift=304)` acepta además
    `RightShift` (303) o `Espacio` (32) en el mismo modo (sostenido/bajada/subida);
    para `LeftCtrl=306` acepta además `RightCtrl` (305). Los ejes WASD nativos no cambian.
  - Efecto: en el helicóptero local, Espacio o Shift suben, Ctrl baja y WASD mueve en
    cíclico; en tierra/coches/motos todo sigue igual (Espacio salto/freno de mano,
    Shift sprint, Ctrl agacharse, W/S acelerar/frenar).
- **Verificación**: compilado con `run.cmd build LAC` (`logs/build_lac_t8t9_final.log`,
  `pc_input.obj` recompilado en 6 s y enlace en 7 s; 0 fallos). **Sin prueba en vivo**
  (instrucción del usuario).
- **Entrega**: `GameAssembly.dll` 164.850.176 B SHA1
  `9b431f35adcab98b83bccb49ad0b52cd91fbbaa9`, `GameAssembly.pdb` SHA1
  `bdf060f42117e46424fe81522ca513e9f86a854a`, copiados a `dist/LosAngelesCrimes-PC/` y
  `UnityRecomp/run/LAC/`; `dist/LosAngelesCrimes-PC.zip` 1.007.065.523 B, 688 entradas,
  SHA1 `dc83a8c4dc45f6f297c64c3719931aa7ef61f45f`, SHA256
  `00eb3c5f4dd3df81c340b3912f6e12d5f2b0d4f9d603fe5faa96e4e9f9e258f5`; `unzip -tq` sin
  errores; sin `userdata/`, logs ni `Crash_*`; `globalgamemanagers` original SHA1
  `bfc5a7327d240d301671ef9ea622abc778950f89`; `java/app.apk` SHA1
  `8e988de79997051742a4ad518fbd599766bfa56e`; APK original `com.MA.lac/base.apk` SHA1
  `a26c73b2185462519141fba553051a85e1b42789` sin tocar. Logs `logs/zip_t8t9_final.log` y
  `logs/unzip_t8t9_final.log`.
  - **Instrucciones de prueba T9**: con el perfil por defecto (`PCSettings.json` sin
    `nativeInput`) entrar en un helicóptero como piloto local y comprobar: Espacio y
    Shift suben, Ctrl baja, W/S avanzan/retroceden, A/D giran/ladean; después salir y
    comprobar a pie (WASD mover, Espacio saltar, Shift correr, Ctrl agacharse), en coche
    (W/S acelerar/frenar, Espacio freno de mano) y en moto. Opcionalmente copiar la
    carpeta y añadir `"nativeInput": true` a `PCSettings.json` para repetir la prueba en
    el perfil `nativeInput`.

## Configuración fuera de UnityRecomp

- `C:\Users\Admin\Documents\proyectos\port_lac_pc\env.cmd`: además de NDK y MSYS2, define `DUR_JDK` apuntando al JDK 21
  de `Z:\programas\android crear aplicaciones\jdk\jdk-21.0.13.1+2` y añade su
  `bin` al PATH (necesario para que `build` incluya la capa AndroidJNI y para
  `jvm`).
- `C:\Users\Admin\Documents\proyectos\port_lac_pc\run.cmd`, `C:\Users\Admin\Documents\proyectos\port_lac_pc\build_stub.cmd`: wrappers `env.cmd` + `dur.bat`.
- `C:\Users\Admin\Documents\proyectos\port_lac_pc\soporte_vulkan\`: lanzador,
  parche de `UnityPlayer.dll`, icono, avisos de licencias y `README.md` con el
  procedimiento para regenerar la build distribuible.

## Pendientes de documentar aquí

- Cualquier adaptación adicional que aparezca al ejecutar `LAC.exe` (plugins,
  shaders, JNI, datos) se irá añadiendo a medida que se pruebe.

## 25. Fix de ventana/WndProc: recursión `PlayerLoop`, resize, maximizar y minimizar (T8/T11, 2026-12-19 noche)

- **Evidencia nueva (`bugs/19-12` + `logs/hang_stack_*` + `Crash_2026-12-20_*`)**:
  - 4/5 volcados de `watch_hang.cmd` (pids 4396 resize, 16308, 17308 en servidor
    público con mapa editor, 16700 tras 10 s de mapa): 10/10 muestras en
    `win32u!NtGdiDdDDIWaitForSynchronizationObjectFromCpu` ← `igvk64.dll+0x5ef195`
    ← `igvk64.dll+0x54ea4c` ← `UnityPlayer.dll+0x8dc141`
    (`GfxDeviceVK::WaitForPresentationImpl+0x301`) ← … ← `MainMessageLoop`/`UnityMain`.
    Fence de presentación nunca señalizada en el driver Intel 31.0.101.2134.
  - El volcado de la ventana redimensionada (pid 4396) muestra además la pila anidada
    `ResizeWindowProc+0x55d` (epílogo de `CallWindowProcW` original, `pc_input.cpp`)
    → `USER32`/`OPENGL32` → WndProc original de Unity (`0x1807fcf84`) →
    `DefWindowProcW` → `uxtheme` (`OpenThemeData`/`GetThemeStream`) → `SendMessageW`
    → `ResizeWindowProc` de nuevo, hasta llegar al render/`igvk64`.
  - 1/5 (pid 14584, minimizar y reabrir): 10/10 muestras en `ntdll` ← `ig9icd64.dll`
    ← `USER32` ← `UnityPlayer+0x7fe0a8`/`0x800d80`/`0x800fcb` ← `LACGame.exe+0x11f6`,
    espera en el driver Intel durante la restauración de la ventana; `ResizeWindowProc`
    interceptaba `SC_RESTORE`/`SC_MAXIMIZE` aunque la ventana estuviera icónica.
  - `Crash_2026-12-20_004451744` (arranque, 959 avisos) y `_004641614` (carga
    `NewTerrainRamps`, `[PlayerControl] Respawned.`, swapchain `1920x1001` maximizado
    staged, 1166 avisos): `An abnormal situation has occurred: the PlayerLoop internal
    function has been called recursively.` con la pila
    `ResizeWindowProc` (`pc_input.cpp:1037`) → `CallWindowProcW` → WndProc original
    (`DefWindowProcW`) → `uxtheme` → `SendMessageW` → `ResizeWindowProc` repetida y
    render/swapchain dentro del WndProc.
  - `Crash_2026-12-20_004824164` (un solo aviso de recursión, sin `ResizeWindowProc`
    ni `DefWindowProcW`/`uxtheme` en la pila): crash en `igvk64+0x565f6`/`+0x5a651`/
    `+0x5cc51b` durante render; mismo patrón de driver/overlays que T6/T8.
  - Módulos de terceros cargados en los crashes: OBS `graphics-hook64.dll`, TikTok
    `game_detour_64.dll`, RTSS `RTSSVKLayer64.dll`; driver Intel `igvk64`/`ig9icd64`
    31.0.101.2134.
- **Causa raíz del port**: `ResizeWindowProc` reenviaba cada mensaje a Unity con
  `CallWindowProcW`; el WndProc original llama a `DefWindowProcW`, y uxtheme/el sistema
  envían notificaciones síncronas (p. ej. `WM_THEMECHANGED`, `WM_SETTINGCHANGE`) de
  vuelta al HWND. Esa reentrada volvía a entrar en el WndProc de Unity desde dentro del
  WndProc, ejecutando render/`InitializeOrResetSwapChain`/`PlayerLoop` recursivo y
  llegando a la espera de fence en `igvk64`. Además `ResizeWindowProc` llamaba icalls
  gestionadas `Screen.get_width()/get_height()` dentro del WndProc y cada
  `WM_WINDOWPOSCHANGING` disparaba un `SetResolution` (tormenta de swapchain al
  arrastrar el borde); al minimizar seguía aplicando resolución con la ventana icónica.
- **Cambios en `UnityRecomp/recomp/winbuild/pc_input.cpp`**:
  - `thread_local int g_resizeWndProcDepth`: `ResizeWindowProc` detecta llamadas
    anidadas (`depth > 0`). En anidadas no llama a `CallWindowProcW` original: responde
    `DefWindowProcW` solo a `WM_GETMINMAXINFO`/`WM_NCHITTEST`/`WM_NCCALCSIZE`/
    `WM_NCACTIVATE`, rastrea `WM_SIZE` con `NoteWindowSizeMessage` y devuelve 0 en el
    resto (log con `TraceInput`), cortando la recursión `PlayerLoop`.
  - `NoteWindowSizeMessage` (usado en `WM_SIZE` de nivel superior y anidado): registra
    `SIZE_MINIMIZED`, `SIZE_RESTORED`, `SIZE_MAXIMIZED`; al restaurar desde minimizada,
    si el cliente difiere del tamaño del motor, encola `g_resizeTargetClientW/H` +
    `g_resizePending` para resincronizar en el hilo de update.
  - `CacheEngineSize()`: consulta `Screen.get_width/height` una vez por frame fuera del
    WndProc y guarda `engineW/engineH` en `LacState`; `WM_WINDOWPOSCHANGING` lee solo
    esos campos.
  - `WM_ENTERSIZEMOVE`/`WM_EXITSIZEMOVE`: durante un arrastre de borde interactivo la
    ventana queda congelada (se guarda el último tamaño cliente pedido) y al soltar se
    encola un único `SetResolution` diferido; `WM_WINDOWPOSCHANGING` ya no recrea el
    swapchain en cada movimiento del ratón.
  - `ApplyPendingWindowResize()`: retorno inmediato si `IsIconic(hwnd)` o
    `st.minimized` (no ejecuta `SetResolution`/`ShowWindow` en estado icónico); debounce
    de 2 frames para resize programático (`st.resizeRequestFrame`) que reencola si llega
    antes; se mantiene el staging `g_resizeAllowNext`/`SetResolution`→`ShowWindow
    (SW_MAXIMIZE)` existente.
  - `SC_MAXIMIZE`/`SC_RESTORE`/doble clic ya no se interceptan con `IsIconic(hwnd)`;
    `SC_MINIMIZE` marca `minimizing` y se reenvía a `DefWindowProc`.
- **Verificación**: `run.cmd build LAC` OK (`logs/build_lac_t8t13.log`, `pc_input.obj`
  recompilado y enlace en 18 s, 0 fallos). **Sin prueba en vivo** en la PC del usuario
  (instrucción vigente).

## 26. Editor de mapas: `InEditor()` basado en `LACEditor.editing` real (T13, 2026-12-19)

- **Causa**: `InEditor()` devolvía true si `LACEditor::Update` corría en los últimos
  60 frames. En mapas de modo editor, `LACEditor` existe y su `Update`/`SlowUpdate`
  corre para todos los jugadores (no solo el creador/host), así que el port trataba a
  cualquier jugador como si estuviera editando: `HideEditorOverlays` colapsaba todo el
  HUD (Canvas, barra de vida, mensajes, chat, minimapa, etc.), `GameplayActive()`
  devolvía false y el ratón quedaba libre/desbloqueado en partida.
- **Estado real**: `LACEditor.editing` es un `bool` en `+0x68` de la instancia de
  `LACEditor` (confirmado en `ToggleEditing` y en las lecturas de `Update`/`SlowUpdate`:
  `ldrb [this+0x68]`). `LACEditor::Update` corre siempre en mapas editor, pero solo
  con `editing=true` el juego está en modo creador (cámara/UI de edición).
- **Cambios en `UnityRecomp/recomp/winbuild/pc_input.cpp`**:
  - `LacState` guarda `editorObject`, `editorEditing`, `editorEditingFrame`;
    `NoteGameplayUpdate` captura `LACEditor::Update` y `LACEditor::SlowUpdate`, lee
    `object+0x68` con `IsReadable` y registra la transición
    `PC input LAC: editor editing=0/1`.
  - Nueva `InEditorScene()` = `LACEditor` actualizándose en los últimos 60 frames;
    `InEditor()` = `editorEditing && refresco <= 60 frames`.
  - Con `editing=false` en mapa editor: HUD normal visible (`HideMobileUi` en vez de
    `HideEditorOverlays`), cursor bloqueado como gameplay, cámara/controles activos,
    `TouchAllowed()` en stock/custom sigue limitado a `InEditor()` (edición real).
    `HideMobileUi` no colapsa el botón/objeto `LACEditor` mientras `InEditorScene()`
    para que el creador pueda pulsarlo; F3 (stock/custom y `nativeInput`) permite
    liberar el cursor en escena de editor y activar la edición.
  - Con `editing=true`: comportamiento de editor existente (cursor libre,
    `HideEditorOverlays`, teclas/ratón de editor y `TouchAllowed()`), `HelicopterActive()`
    sigue fuera del editor y T9 no cambia en gameplay normal.
- **Nota**: `TouchAllowed()` en `nativeInput` no cambia (siempre true y se filtra por
  `NativeMouseBlocked`); en stock/custom sigue devolviendo false fuera de edición para
  no generar toques fantasma en gameplay.

## 27. Crash del mapa de las rampas y errores de log (T14, 2026-12-19)

- `Crash_2026-12-20_004641614` (carga de `NewTerrainRamps` → swapchain `1920x1001` →
  1166 avisos de `PlayerLoop` recursivo) tiene exactamente la pila de reentrada
  `ResizeWindowProc`/`CallWindowProcW`/`DefWindowProcW`/uxtheme corregida en §25.
- `Crash_2026-12-20_004824164` no muestra `ResizeWindowProc` ni uxtheme en la pila:
  es un crash dentro de `igvk64.dll` durante render (`+0x565f6`/`+0x5a651`/`+0x5cc51b`)
  con OBS/TikTok/RTSS cargados; no hay corrección de código del juego para ese caso
  más allá de reducir recreaciones de swapchain (T8/T11) y las recomendaciones de T12
  (cerrar overlays, actualizar driver Intel, monitorizar con `-console`/`watch_hang.cmd`).
- `AndroidJavaException: ... _AndroidJNIHelper.GetFieldID` en `Player.log`: el player
  Windows no tiene VM Java (`AndroidJNI` devuelve null); es una excepción capturada por
  el juego (no aborta la partida) y no está relacionada con el crash de `igvk64`.
- `ArgumentException: Path cannot be the empty string...` en `Directory.CreateDirectory`
  (`Player-prev.log`, mapa `LacEditor`): el propio editor del juego llama a
  `CreateDirectory("")` en algunos ítems del mapa; son excepciones capturadas y repetidas,
  no fatales; se dejan sin tocar para no alterar el comportamiento del editor.

## 28. Cierre de sesión T8/T11–T15 (2026-12-19 noche)

- **Build**: `run.cmd build LAC` OK (`logs/build_lac_t8t13.log`); `GameAssembly.dll`
  164.853.248 B SHA1 `da220c07f687002e212efeaa03fb3142dd90ba87`; PDB SHA1
  `a64396c38f514feef467c18094a5142157f45ba5`.
- **Entrega**: copiado a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`;
  `dist/LosAngelesCrimes-PC.zip` regenerado sin `userdata/`, logs ni archivos de prueba:
  1.007.258.715 B, 688 archivos, SHA1 `672b92b2906150c90b722f475a8c74b84a5dd646`, SHA256 `1a05e5374defbba49314481dc4dc00f25bb09dc913e2ca5dea3582b215f6841a`; `unzip -tq` sin errores (`logs/zip_t8t13.log`, `logs/unzip_t8t13.log`); sin `userdata/`, `CONSOLA.bat` ni logs de partida.
- **Pruebas en vivo pendientes del usuario** (no ejecutadas por el agente): (1) cerrar
  OBS/TikTok/RTSS y probar resize arrastrando bordes, maximizar/restaurar, minimizar y
  abrir de nuevo, y carga repetida de mapas; (2) entrar al mapa de las rampas; (3) en
  un mapa de modo editor (incluido servidor público) comprobar HUD/barra de vida/
  mensajes visibles y ratón bloqueado; con F3 liberar el cursor y pulsar `LACEditor` para
  entrar a editar, y comprobar que al salir de editar vuelve el HUD; (4) helicóptero
  (T9). Enviar `logs/hang_stack_*` / `Player.log` si algo falla.

## 29. Host de ventana en Rust + timeout finito en `vkWaitForFences` (T16–T19, 2026-12-20)

> Nota: el timeout de 100 ms y el `UnityPlayer.dll` SHA1 `3e2946ab...` de esta sección
> quedaron sustituidos por el timeout de 2000 ms y SHA1 `0b2f7331...` en §30/T20.

- **Reporte del usuario (2026-12-20)**: ventana colgada con botones minimizar/maximizar/cerrar
  muertos (Win+Arriba sí maximizaba), F11 no lograba pantalla completa real (seguían la
  barra de tareas y el título), y un crash con destello breve de estilo Windows 7 durante
  partida normal. Petición explícita: reconstruir en Rust las partes críticas (gráficos/
  ventana) que provocan cuelgues/crashes, ganar estabilidad y rendimiento, con objetivo de
  RAM 1.5–2 GB.
- **Evidencia**: `Player.log` del último run (20/12 16:08) termina tras
  `[PlayerControl] MRHRSA Respawned.` → `[GameManager][Ad] ...` → `InitializeOrResetSwapChain
  1920x1001 ...` sin `Crash!!!` ni dump nuevo (últimas carpetas `Crash_2026-12-20_0048...` son
  del 19/12). Se confirmó por desensamblado de `dist/LosAngelesCrimes-PC/UnityPlayer.dll` que
  `GfxDeviceVK::WaitForPresentationImpl` llama `vkWaitForFences` con timeout infinito y **no
  comprueba el retorno**: RVA `0x8dc12f` `48 c7 44 24 20 ff ff ff ff`
  (`mov QWORD PTR [rsp+0x20], -1`), `call [rip+...]` a `vkWaitForFences` en `0x8dc13b`
  (retorno `0x8dc141`), offset de archivo `0x8db52f`. Si la fence de presentación no se
  señaliza (driver Intel `igvk64`/`ig9icd64` 31.0.101.2134), el hilo principal queda en
  `win32u!NtGdiDdDDIWaitForSynchronizationObjectFromCpu` para siempre. El renderizado real
  es `UnityPlayer.dll` + `igvk64.dll`, no reescribible en Rust sin sustituir el motor; lo
  reescribible y causante de los fallos es la capa de ventana/WndProc y la espera de
  presentación.
- **Nuevo crate Rust `UnityRecomp/recomp/windowing_rs`** (`Cargo.toml`, `src/lib.rs`,
  `cdylib` sin dependencias externas, `profiles.release` `opt-level="s"`, `lto=true`,
  `panic="abort"`): genera `lac_windowing.dll` (106.496 B, SHA1
  `797cbde02eab08ab10d969e2544e579e28ca1615`). Exporta ABI C:
  `lac_window_configure`, `lac_window_start`, `lac_window_tick`,
  `lac_window_toggle_fullscreen`, `lac_window_client_size`, `lac_window_is_fullscreen`.
  - `wndproc` propio (subclase `GWLP_WNDPROC` instalada en la ventana `UnityWndClass` del
    PID): guarda `thread_local` de profundidad; en mensajes anidados (uxtheme/DWM/
    `DefWindowProcW`) no reenvía nunca al WndProc de Unity (responde `DefWindowProcW` a
    `WM_GETMINMAXINFO`/`WM_NCHITTEST`/`WM_NCCALCSIZE`/`WM_NCACTIVATE`/pintura, rastrea
    `WM_SIZE` y devuelve 0 al resto), eliminando la recursión `PlayerLoop`.
  - Ningún callback gestionado (`Screen.SetResolution`/`get_width/get_height`) se invoca
    desde un WndProc: `tick()` (llamado una vez por frame desde `pc_input.cpp`) consulta los
    callbacks, aplica el tamaño inicial, resuelve cambios con debounce de 2 frames y
    `SetResolution(..., 3 Windowed)` fuera de todo mensaje de ventana.
  - Minimizar/maximizar/restaurar/doble clic de título: `WM_SYSCOMMAND` `SC_MINIMIZE/
    SC_MAXIMIZE/SC_RESTORE` y `WM_NCLBUTTONDBLCLK` van a `DefWindowProcW` (comportamiento
    nativo de Windows; `SC_CLOSE` sigue yendo a Unity para su salida normal). `WM_SIZE`
    rastrea minimizado/restaurado/maximizado; mientras `IsIconic` o minimizado no se llama a
    `SetResolution`; al restaurar se encola una resincronización diferida.
  - Redimensionar: `WM_ENTERSIZEMOVE`/`WM_EXITSIZEMOVE` con `IN_SIZING`; el borde se
    redimensiona de forma nativa durante el arrastre y al soltar se pide un único
    `SetResolution` (sin tormenta de swapchain). `WM_WINDOWPOSCHANGING` solo llama a
    `DefWindowProcW` (nunca a Unity) cuando el tamaño cliente cambia; los no-op se reenvían
    a Unity. Tamaño mínimo 640x480 (`WM_GETMINMAXINFO`) y estilo redimensionable
    (`WS_THICKFRAME|WS_MAXIMIZEBOX|WS_MINIMIZEBOX`) al arrancar.
  - F11/pantalla completa real: `enter_fullscreen` guarda estilo/exstyle/rect/estado
    maximizado (`GetWindowPlacement`), aplica `WS_POPUP|WS_VISIBLE` sin borde al rect
    exacto del monitor (`rcMonitor`, cubre la barra de tareas), `HWND_TOPMOST` mientras la
    ventana está activa (se libera en `WM_ACTIVATE` inactivo) y pide
    `SetResolution(monitorW, monitorH, 3)`. `exit_fullscreen` restaura estilo/exstyle/rect
    exactos y, si estaba maximizada, `SetWindowPos` normal + `ShowWindow(SW_MAXIMIZE)` para
    que el estado maximizado siga siendo real; luego resincroniza el motor.
- **Cambios en `UnityRecomp/recomp/winbuild/pc_input.cpp`**:
  - Eliminados el bloque C++ de ventana `g_resize*`/`ResizeWindowProc`, `LacState` de ventana
    (`resizableWindow`, `subclassedWindow`, `engineW/H`, `minimized`, `wantMaximize/Restore`,
    fullscreen guardado, etc.), `EnterFullscreen`/`ExitFullscreen`/`ToggleFullscreenLac`,
    `EnsureResizableWindow`, `CacheEngineSize` y `ApplyPendingWindowResize`.
  - Añadido cargador `LacWin()` con `LoadLibraryW` de `lac_windowing.dll` (junto al ejecutable
    o `GameAssembly.dll`) y callbacks `LacWinSetResolution` (invoca el icall
    `Screen.SetResolution_Injected`), `LacWinEngineWidth/Height` (`Screen.get_width/height`)
    y `LacWinLogSink` (log del port con prefijo `window host:`).
  - `ApplySettings` (perfil LAC) llama a `LacWindowStart(cfg.width, cfg.height,
    cfg.fullScreen)`; el proceso normal no cambia (`SetUnityResolution`/`ToggleFullscreen`
    quedan para perfiles custom sin LAC). `TickNativeInput` y `TickLac` llaman a
    `LacWindowTick()`; `ToggleFullscreenLac()` llama a Rust y actualiza `borderless`.
    `KeepGameResolution` consulta `lac_window_client_size` (modo 3 Windowed) y cae al
    `GetClientRect`/`GetFullScreenMode` anterior si el host no está disponible.
- **Parche de `UnityPlayer.dll`** (`soporte_vulkan/patch_unityplayer.py`): además de la tabla
  Vulkan `{2,1,3,0}→{2,1,3,4}` (`0x1f6be20`), parchea el inmediato del timeout en
  `0x8db52f` de `-1` a `100.000.000` ns = 100 ms (`0x05F5E100`), validando los bytes y el
  `call` siguiente; `--check` informa del estado de ambos parches. (Timeout de 100 ms
  **sustituido por 2000 ms en §30/T20** por corromper texturas/frames.) Aplicado a
  `dist/LosAngelesCrimes-PC/UnityPlayer.dll` y `UnityRecomp/run/LAC/UnityPlayer.dll`:
  36.529.064 B, SHA1 `3e2946ab2ca45ea658781007ed8bcd208af91df8`. Peor caso: hitch acotado
  de 100 ms en vez de cuelgue infinito.
- **Build y entrega**: `run.cmd build LAC` OK (`logs/build_lac_rust.log`; 1 TU de glue
  recompilada 7 s, enlace 28 s, 0 fallos). `GameAssembly.dll` 164.846.080 B SHA1
  `4c35bd3e68dce52f8de26ab80a389b6aed703d0c`; PDB SHA1
  `73a2eb898e40cef7d0b1a95091aea0883ae494e8`; `lac_windowing.dll` copiada a
  `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC/`
  limpiado (`userdata/`, `unityrecomp_recomp.log`, `unityrecomp_stderr.log` eliminados de
  dist). `dist/LosAngelesCrimes-PC.zip` regenerado: 1.023.004.046 B, 689 archivos, SHA1 75e9c69a94e274245da31f0671ca5dbc0bb7b76b, SHA256 de4b78bdfdddb84dcd93ee968a638ab64b81dd2eec05d6554d6b67c11195347e; `unzip -tq` sin errores
  (`logs/zip_20261220.log`, `logs/unzip_20261220.log`); sin `userdata/`, logs ni
  `Crash_*`.
- **Rendimiento/RAM**: el renderizado sigue en el `UnityPlayer.dll` nativo + `igvk64`; la
  capa de ventana crítica pasa a Rust (106 KB) y desaparece el staging que multiplicaba
  `SetResolution`/recreaciones de swapchain. No se tocaron `PCSettings.json`
  (`dist`: perfil LAC stock/custom 1280x720, `fullscreen:false`, `fpsLimit:60`;
  `run/LAC`: `nativeInput:true`) ni `boot.config` (`force-gfx-direct=1`, `force-vulkan=1`,
  `gfx-disable-mt-rendering=1`, `gfx-threading-mode=4`, `hdr-display-enabled=0`,
  `androidStartInFullscreen=1`). La RAM/FPS reales quedan por medir en vivo; no se ejecutó
  el juego en la PC del usuario.

## 30. Parpadeo/corrupción de texturas: timeout de presentación 100 ms → 2000 ms (T20, 2026-12-20)

- **Reporte del usuario (2026-12-20, prueba del build T16–T19)**: al entrar al juego la
  imagen empezó a parpadear y corromperse. 1er intento: pantalla negra con ruido blanco y
  personaje blanco. 2º intento: el audio funcionaba pero quedó congelada la vista anterior.
  3er intento: cargó bien y a mitad de partida empezó a parpadear con texturas corruptas
  (checkerboard/ruido), cielo blanco y barra de tareas visible.
- **Evidencia**: capturas del usuario (`prompt-media/b653aba1...png` y `46a5c594...png`)
  con ruido/checkerboard en texturas; `unityrecomp_recomp.log` de la prueba (16:50) solo
  muestra la inicialización del host (`window host: configured`, `subclass installed`,
  `initial window client already 1280x720`) y `screen: game asks SetResolution 1280x720
  FullScreenMode 1; keeping window 1280x720 mode 3`, sin actividad de ventana posterior al
  arranque; `Player.log`/`Player-prev.log` sin `Crash!!!` ni carpeta `Crashes` nueva (el
  `Player-prev.log` tiene la `AndroidJavaException` capturada de `_AndroidJNIHelper.GetFieldID`
  ya conocida y termina en `[PlayerControl] MRHRSA Respawned.`).
- **Causa**: el parche de T18 fijaba el timeout de `vkWaitForFences` en
  `GfxDeviceVK::WaitForPresentationImpl` a 100 ms (`0x05F5E100`). Si la fence de
  presentación tarda más que eso (hitches de carga/compilación de shaders en la HD 620 con
  `igvk64` 31.0.101.2134), `vkWaitForFences` devuelve `VK_TIMEOUT`, pero
  `WaitForPresentationImpl` ignora el retorno (`0x8dc141`) y sigue adelante: Unity reutiliza
  el swapchain/recursos del frame aún en vuelo en la GPU → frames corruptos, ruido,
  checkerboard y parpadeo. Con `-1` el mismo caso era el cuelgue eterno de T18.
- **Corrección**: `soporte_vulkan/patch_unityplayer.py` fija el timeout en
  **2.000.000.000 ns = 2000 ms (`0x77359400`)**, el mayor valor positivo que cabe en el
  inmediato con signo de `mov QWORD PTR [rsp+0x20], imm32`; solo debe vencer ante un
  cuelgue real del driver, no en hitches normales. El script acepta como estados previos
  `-1` (original) y 100 ms (obsoleto, marcado como corrupto por `--check`), valida el
  `call` a `vkWaitForFences` siguiente y se niega a tocar valores inesperados. Aplicado a
  `dist/LosAngelesCrimes-PC/UnityPlayer.dll` y `UnityRecomp/run/LAC/UnityPlayer.dll`
  (36.529.064 B, SHA1 `0b2f733133a8fbb9f5cd0a5a6454c487f03c31ff`) y verificado con
  `--check` (exit 0).
- **Descartado como causa**: el host Rust (`lac_windowing.dll`) no recibe mensajes de
  ventana tras el arranque según el log de la partida; sus manejadores anidados
  `WM_PAINT`/`WM_ERASEBKGND` no participan en el fallo, y `Screen.SetResolution` solo se
  ejecuta desde `tick()`. No se cambió código Rust ni `pc_input.cpp` (no hizo falta rebuild).
- **Entrega**: `dist/LosAngelesCrimes-PC/` limpiado de `userdata/`, `unityrecomp_recomp.log`
  y `unityrecomp_stderr.log`; `dist/LosAngelesCrimes-PC.zip` regenerado: 1.028.824.990 B,
  689 entradas, SHA1 `d2a073619350848e684f8588374768a4ed0123c1`, SHA256
  `1257dec9a3e9e1d5591a9ce7725ad01a11e754f5721df178b47dcd390180b899`; `unzip -tq` sin
  errores (`logs/zip_t20.log`, `logs/unzip_t20.log`); `UnityPlayer.dll` dentro del ZIP con
  SHA1 `0b2f733133a8fbb9f5cd0a5a6454c487f03c31ff`.
- **Prueba en vivo (2026-12-20 22:23–22:29, autorizada por el usuario: «prueba
  únicamente que abra el juego»; en `dist/LosAngelesCrimes-PC/`)**:
  - `LACGame.exe -force-gles` (y `-force-gles20/30/31/32`,
    `-force-desktop-glcontext`): crea el contexto (ES 3.2/3.1/3.0 o GL 4.5),
    pasa física/input y **crashea a los ~1,8–2,0 s** en el primer dibujado
    (`glDrawElements` → `ig9icd64` → `OpenCompiler9`/`OpenOGLCompiler` → `igc64`,
    fallo de acceso `C0000005` en `igc64+0x1314C21` visto con `dbg_launch.exe`,
    salida `0xC0000374`), sin `InitializeOrResetSwapChain`; confirma el fallo de la
    prueba antigua con el build actual (`logs/backend_gles*.log`).
  - `-force-d3d11 -force-gfx-without-build`: abre ventana y dispositivo D3D11
    (Intel HD 620), queda vivo, pero todos los shaders fallan
    (`Desired shader compiler platform 4 is not available in shader blob`) y la
    captura es magenta; no jugable (`logs/backend_d3d11_pw.log`).
  - `-force-d3d12 -force-gfx-without-build`: `d3d12: failed to create D3D12
    device (0x887e0003)` y cae a Vulkan (`logs/backend_d3d12_pw.log`).
  - `-force-glcore -force-gfx-without-build`: crea OpenGL 4.5 pero sin shaders
    (plataforma 15 ausente); no jugable (`logs/backend_glcore.log`).
  - `LAC.exe -force-vulkan` (Vulkan + flags T21): abre ventana, splash y llega a
    la partida (`InitializeOrResetSwapChain 1280x720`, `ThreadLog initialized`,
    `NewTerrainRamps`, `[ServerGameManager] Waiting to spawn..`,
    `[PlayerControl] MehmarAktir Respawned.`), vivo >28 s. El usuario confirmó
    «Ya abre correctamente».
- **Decisión final T22**: se mantiene el selector `graphicsApi`/`LAC_GRAPHICS_API` y
  el lanzador T22, pero **`PCSettings.json` vuelve a `"graphicsApi": "vulkan"`** en
  `dist/LosAngelesCrimes-PC/`, `UnityRecomp/run/LAC/` y
  `UnityRecomp/profiles/lac/` para que `LAC.exe` sin argumentos pida `-force-vulkan` +
  flags T21 (la única API que abre el juego en esta GPU). `boot.config` sigue con
  `force-vulkan=1`. `LAC.exe` no cambia (174.592 B SHA1
  `08710815af2b777b0a75159b98dd57ac40c89c13`). Sin rebuild de Rust,
  `GameAssembly.dll` ni `UnityPlayer.dll`.
- **Entrega final**: `dist/LosAngelesCrimes-PC/` limpiado y
  `dist/LosAngelesCrimes-PC.zip` regenerado con `graphicsApi: "vulkan"`; tamaño,
  entradas y hashes en `docs/BITACORA.md` sesión 15 (cierre). *(Nota posterior,
  22:33: el usuario volvió a sufrir un crash con Vulkan+flags T21 desde `dist`;
  ver §33.)*

## 33. Menú gráfico al iniciar el juego (T23, 2026-12-20)

Al abrir `LAC.exe` sin argumentos aparece ahora una ventana Win32 propia
(`Los Angeles Crimes - Configuración`, clase `LacLauncherMenu`, 620x636 de
cliente, fuente Segoe UI 9 pt escalada por DPI) antes de lanzar `LACGame.exe`.
Objetivo: que el usuario pueda cambiar todo lo habitual sin editar
`PCSettings.json` a mano.

### Archivos y compilación

- **Nuevos** en `soporte_vulkan/`:
  - `launcher_config.h`/`launcher_config.c` (`LacConfig`): valores por defecto
    (Vulkan, modo auto, 1280x720, 60 FPS, volumen 1.0, sensibilidad 1.0, Y
    normal, 21 acciones originales), parser JSON propio para `PCSettings.json`
    (claves planas, `resolution` y `actions`) compatible con lo que lee
    `pc_input.cpp`, y guardado atómico (`PCSettings.json.tmp` →
    `MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`). Escribe
    `profile: "lac"` y todas las `actions`; no escribe `nativeInput`.
  - `launcher_ui.h`/`launcher_ui.c` (`LacShowLauncherMenu`): interfaz Win32
    clásica (combos, edits, checkbox, lista de acciones, botones) sin
    dependencias externas; se enlaza `gdi32`.
- **Modificados**: `launcher.c` (incluye el menú antes de resolver la API y
  lanzar; `ShouldShowMenu()` decide si se muestra; `LAC.exe` sin configuración
  usa Vulkan por defecto) y `build_launcher.cmd` (compila los tres `.c`).
- `LAC.exe`: 207.872 B, SHA1 `139b7c68bf0075accbb203835df6846f2c5b9f28`
  (`logs/launcher_ui.o`, `logs/launcher_config.o`, `logs/launcher.o`).

### Ajustes que ofrece

- **Gráficos**: API (`Vulkan (recomendado)`, `OpenGL ES 3 (experimental)`,
  `Direct3D 11/12 (experimental, sin shaders)`, `OpenGL Core (experimental)`,
  `Auto (boot.config)`); modo Vulkan (`automático`, `solo GPU`, `solo CPU
  SwiftShader`); resolución con preajustes 800x600, 1024x576, 1280x720,
  1366x768, 1600x900, 1920x1080, 2560x1440, 3840x2160 o ancho/alto
  personalizados (640–7680 × 360–4320; al editar pasa a «Personalizada»);
  pantalla completa al iniciar; límite FPS (30/60/90/120/144/240/sin límite);
  volumen (0.0–1.0, acepta coma o punto decimal).
- **Controles**: lista de 21 acciones con sus teclas/botones actuales;
  «Cambiar tecla...» (o doble clic en la acción) captura la siguiente tecla o
  botón del ratón (0–4) y Esc cancela; «Restablecer este control» y
  «Restablecer todos» (pide confirmación y restablece solo las acciones);
  sensibilidad (0.05–10) e invertir eje Y. Avisa si una tecla/botón queda
  duplicado entre acciones.
- **Jugar**: valida rangos, guarda `PCSettings.json` y continúa el arranque
  normal con el flag de API correspondiente (`vulkan` → `-force-vulkan` +
  flags T21; `gles` → `-force-gles`; `d3d11`/`d3d12`/`glcore` →
  `-force-gfx-without-build`; `auto` → sin flag). **Salir** cierra sin lanzar.
- **Omisión del menú**: `-console`, `-no-menu`, `-direct`,
  `-force-gfx-without-build` o cualquier flag de API por argv
  (`-force-vulkan`, `-force-gles*`, `-force-d3d11/12`, `-force-glcore`) lanzan
  directamente como antes.

### Verificación (sandbox, sin lanzar el juego real)

- `logs/config_test.c` + `launcher_config.c`: carga `PCSettings.json` de
  `dist`, modifica todos los campos y guarda; salida `ALL OK` y JSON validado
  con Python (`gles`, `gpu`, 1600x900, fullscreen, 144 FPS, volumen 0.5,
  sensibilidad 2.5, invertY, 21 acciones; antes fallaba porque `BufAppend`
  pasaba `NULL` a `HeapReAlloc` y ahora usa `HeapAlloc` en el primer bloque).
- Captura `UnityRecomp/tools/capture.ps1 -WindowClass LacLauncherMenu`:
  `logs/ui_test/menu.png` (775x795, 70 colores, sin solapes ni cortes).
- Pruebas con stub `LACGame.exe` que guarda `GetCommandLineW` y cwd
  (`logs/ui_test/`, `logs/ui_test2/`, `logs/ui_test3/`):
  - preset 1920x1080 → edits 1920/1080; editar a 1600x900 → preset
    «Personalizada»;
  - API `d3d11` + `gpu` → `LACGame.exe -force-d3d11 -force-gfx-without-build`;
  - API `vulkan` + `auto` → `-force-vulkan -vulkan-disable-secondary-commandbuffers
    -disable-vulkan-command-buffer-recycling`;
  - volumen `0,75` → `0.75`, sensibilidad `1,5` → `1.5`, invertir Y y pantalla
    completa se guardan;
  - captura de teclas: `Z` en `moveForward`, `J` en `moveBack` y botón izquierdo
    (`Mouse0`) en `melee`, con Esc cancelando una captura previa; «Restablecer
    este control» devolvió `moveBack` a `S`; «Restablecer todos» (confirmación
    Sí) devolvió las 21 acciones a sus valores por defecto sin tocar el resto de
    ajustes (el intento con `renderer: swiftshader` sin `vk_swiftshader_icd.json`
    en el sandbox mostró el error esperado y no lanzó el juego);
  - «Salir» cerró `LAC.exe` sin crear `stub_launch.txt`; `-no-menu` y
    `-force-vulkan` omitieron el menú y lanzaron el stub directamente.
- Compilación individual con `-Wall -Wextra` sin warnings (corregido un
  parámetro sin usar en `FocusControl`). Sin rebuild de Rust ni cambios en
  `pc_input.cpp`, `GameAssembly.dll` o `UnityPlayer.dll`.

### Pendiente / aviso honesto

- **Prueba del usuario en `dist` pendiente**: el menú solo se probó en sandbox;
  no se lanzó el juego real con él.
- **Crash de Vulkan sin resolver**: a las 22:33:16 el usuario ejecutó el ZIP T22
  desde `dist` (Vulkan + flags T21) y el juego **volvió a crashear** tras
  `[PlayerControl] MehmarAktir Respawned.`; el log no contiene pila ni hay
  diagnóstico definitivo. El menú T23 permite cambiar de API, pero en la Intel
  HD 620 solo Vulkan abre el juego (GLES crashea en `igc64`; D3D11/D3D12/GL
  Core no tienen shaders), así que el crash de Vulkan sigue abierto y debe
  tratarse con logs/`Crash_*` nuevos.

### Entrega T23

- `dist/LosAngelesCrimes-PC/` limpio (sin `userdata/` ni logs) con el `LAC.exe`
  nuevo (207.872 B, SHA1 `139b7c68bf0075accbb203835df6846f2c5b9f28`, igual en
  `UnityRecomp/run/LAC/LAC.exe`) y `PCSettings.json` con
  `"graphicsApi": "vulkan"` (SHA1 `22ca982dde4c9a16aadececd4b65b1ef0fa9d85e`).
- `dist/LosAngelesCrimes-PC.zip` regenerado al cerrar T23: 1.023.021.056 B, 689 archivos,
  SHA1 `4c0076f6aeb2ae9ab6c9db25bfdc5f2be1074e64`, SHA256
  `0c5cb2614c573307d2174c0a8b3a1b23b168a963b5bf8a89aa869310348cd169`;
  `unzip -tq` sin errores (`logs/unzip_t23.log`, `logs/zip_t23_list.txt`), sin
  `userdata/` ni `*.log`, `LAC.exe` dentro del ZIP con SHA1
  `139b7c68bf0075accbb203835df6846f2c5b9f28`.
- **Instrucción posterior del usuario (2026-12-20)**: no volver a comprimir la
  dist hasta que el usuario determine una versión estable; dejar solo la
  carpeta `dist/LosAngelesCrimes-PC/` con el ejecutable. El ZIP T23 se eliminó
  para que no quede un paquete obsoleto; el ZIP solo se regenerará cuando el
  usuario lo autorice con una versión estable.

## 34. GLES 3.0 con Mesa 26.3.2 sobre D3D12 y mitigación de capas Vulkan (T24, 2026-12-20)

**Petición del usuario (2026-12-20 ~23:26)**: «Con directx12 se crashea al
cargar el mapa, con directx11 apenas abrir el juego se pone en pantalla morada y
no hace nada, con opengles3/core ni abre, con swiftshader: vulkan, corre sin
crashes, pero a unos 3 fps en promedio, con directx 11/12 mas de lo mismo, 3 fps
en promedio. Debes arreglar los crasheos con vulkan, o buscar otro motor grafico
con mejor rendimiento.» Se investigaron las causas ya conocidas y soluciones
alternativas, y se integró un camino GLES por hardware que no usa el driver
Vulkan ni el compilador OpenGL de Intel.

### Diagnóstico resumido

- **D3D12 nativo (`-force-d3d12`)**: el juego no encontraba
  `D3D12\D3D12Core.dll`. `LACGame.exe` exporta `D3D12SDKPath = ".\D3D12\"` y
  `D3D12SDKVersion = 618`; sin ese archivo, cualquier llamada D3D12 devuelve
  `0x887e0003` (`D3D12_ERROR_INVALID_REDIST`) y Unity cae a Vulkan/SwiftShader
  (de ahí los ~3 fps). El log del usuario (`logs/Player_user_2326.log`) muestra
  `Forcing GfxDevice: Direct3D 12`, `d3d12: failed to create D3D12 device
  (0x887e0003)`, `Forced GfxDevice 'Direct3D 12' was not built from editor,
  shaders will not be available` y el fallback a `SwiftShader Device (Subzero)`.
  Añadir `D3D12Core.dll` 1.618.5 arregla el dispositivo, pero **no** los
  shaders: los datos del juego solo traen plataformas `GLES3Plus` (66/66
  shaders) y `Vulkan` (66/66); D3D11, D3D12 y GL Core no tienen shaders
  compilados (pantalla magenta / «sin shaders»).
- **GLES nativo de Intel (`-force-gles`/variantes 20/30/31/32)**: usa el
  `opengl32.dll` del sistema y el compilador de shaders de Intel (`igc64`), que
  crashea a los ~1,8–2,0 s tras `glDrawElements` antes de crear el swapchain.
- **Vulkan**: los crashes de `igvk64` (`+0x5BC9E3` ← `+0x56A9D7`, tras
  `vkCmdExecuteCommands`) ocurrían con capas Vulkan implícitas de terceros
  cargadas (OBS `graphics-hook64.dll`, TikTok LIVE `game_detour_64.dll`, MSI
  Afterburner/RTSS `RTSSVkLayer64.dll`). Con SwiftShader (CPU) no crashea pero
  rinde ~3 fps.

### Solución aplicada: GLES 3.0 → Mesa 26.3.2 → D3D12 hardware

- **Mesa 26.3.2** (`opengl32.dll` WGL, 16.779.264 B, SHA1
  `096b7a18d11ab78e64107540914a41f1d1dc836e`, build `mesa-d3d12`) implementa
  OpenGL ES sobre el backend Gallium **D3D12** (`GALLIUM_DRIVER=d3d12`), usando
  la GPU Intel HD 620 vía Direct3D 12 y puenteando tanto el driver Vulkan
  `igvk64` como el compilador OpenGL `igc64` de Intel. No requiere copias de
  `libEGL`/`libGLESv2` para WGL.
- **Agility SDK 1.618.5**: `D3D12\D3D12Core.dll` (4.821.064 B, SHA1
  `36460c41a26295bfef1e72ee99c337ba9c30903c`). Por los exports de
  `LACGame.exe`, basta `D3D12\D3D12Core.dll` junto a `LAC.exe`; una copia solo
  en la raíz sin la carpeta `D3D12/` falla (`ChoosePixelFormat=0`, error 126).
  Layout validado en sandbox (`mesa_layout_a` funciona; `mesa_layout_b` falla).
- **Contexto ES 3.0**: Mesa WGL expone ES 3.0 (no ES 3.2/3.1; `8341`/`203`);
  por eso `GFX_GLES` añade **`-force-gles30`** (antes `-force-gles`, que pide
  ES 3.2 y falla con Mesa). **Limitación pendiente**: `resources.assets` tiene
  28 cadenas `#version 300 es` y 4 `#version 310 es`; si algún shader exige
  ES 3.1 (`310 es`), Mesa WGL ES 3.0 podría rechazarlo (solo verificable en
  vivo).
- **Sondas sandbox** (`mesa_probe/probe*.c` en
  `C:\Users\Admin\AppData\Local\Temp\opencode\mesa_probe`):
  - `probe.exe`: contexto ES 3.0, renderer `D3D12 (Intel(R) HD Graphics 620)`.
  - `probe_render.exe` con `GALLIUM_DRIVER=d3d12`: compila/enlaza shaders GLSL
    ES 3.00, dibuja triángulo, `glReadPixels` = `(128,128,64,255)`, 240 frames
    en ~0,61 s (~390 fps triviales), `glError=0x0`. 118 extensiones,
    `maxTex=16384`, `maxSamples=16`, `texFloatLinear=1`, `texHalfLinear=1`,
    `srgb=1`, `astc=1`, S3TC/DXT1/5 y BPTC/RGTC/BPTC sí.
  - `probe_etc.exe` (nueva): 51 formatos comprimidos consultados con
    `GL_NUM_COMPRESSED_TEXTURE_FORMATS`/`GL_COMPRESSED_TEXTURE_FORMATS`
    (`0x86A2`/`0x86A3`), incluidos `0x8D64` (ETC1), `0x9274`
    (ETC2_RGB8), `0x9278` (ETC2_RGBA8/EAC), EAC, DXT/S3TC, BPTC, ASTC. Subida
    (`glCompressedTexImage2D`), dibujo y lectura sin error (`0x0`) y píxel
    correcto para `ETC2_RGBA8_EAC`, `ETC2_RGB8` y `ETC1_RGB8_OES`:
    `pixel=(255,2,2)` (bloque rojo) frente a `RGBA32` `(255,0,0)`. Por tanto
    las texturas DXT/ETC del juego (recuento en `texture_decode_compat.cpp`:
    formatos 1/3/4/7/10/12/13/34/47) son aceptadas y muestreadas por Mesa D3D12.
  - `probe_versions.c`: exporta `D3D12SDKVersion=618` y `D3D12SDKPath=".\D3D12\"`
    como `LACGame.exe`.
  - No se lanzó el juego real con Mesa; la prueba en vivo queda para el usuario.

### Cambios en el lanzador (`soporte_vulkan/launcher.c`, `launcher_ui.c`)

- `GraphicsApiArgs(GFX_GLES)` devuelve `-force-gles30`; etiqueta
  `OpenGL ES 3.0 (Mesa/D3D12)`; alias aceptados en `TryParseGraphicsApi`:
  `gles`, `opengles`, `opengl-es`, `gl`, `gles30`, `gles-mesa`, `gles-d3d12`,
  `mesa`.
- Con `graphicsApi: "gles"` (y sin flag de API del usuario en argv):
  - se exige `opengl32.dll` y `D3D12\D3D12Core.dll` junto a `LAC.exe`; si
    faltan, `MessageBox` explicativo y no se lanza el juego;
  - se define `GALLIUM_DRIVER=d3d12` solo si el usuario no lo definió;
  - no se añaden `-force-vulkan` ni los flags T21 de Vulkan.
- **Decoupling del `renderer` Vulkan**: el modo de ICD
  (`VK_DRIVER_FILES`/`VK_ADD_DRIVER_FILES`/`VK_ICD_FILENAMES`) se configura
  **solo** cuando la API efectiva puede usar Vulkan (`vulkan`/`auto` de
  configuración o flag `-force-vulkan` en argv). Antes se hacía antes de
  resolver la API y `renderer: "swiftshader"` contaminaba GLES/D3D11/D3D12/GL
  Core. Con `gles` no se toca ninguna variable de ICD.
- **Capas Vulkan implícitas**: por defecto se define
  `VK_LOADER_LAYERS_DISABLE=~all~` (si el usuario no definió ya esa variable y
  `LAC_KEEP_VK_LAYERS` no es 1/true/yes/on), para que OBS, TikTok LIVE,
  RTSS/Afterburner y similares no se inyecten en `igvk64`; `LAC_KEEP_VK_LAYERS=1`
  lo anula y una variable propia del usuario se respeta.
- **Menú (T23)**: etiqueta `GLES 3.0 (Mesa/D3D12, experimental)`, textos de
  ayuda («GLES = Mesa/D3D12; D3D11/D3D12/GL Core no tienen shaders»), combo
  «Modo Vulkan (ICD)» deshabilitado cuando la API elegida no es Vulkan/Auto y
  se guarda `renderer: "auto"` en ese caso; el handler de API muestra avisos
  coherentes.
- Compilación `build_launcher.cmd` OK (`logs/build_launcher_t24.log`); prueba
  previa `-Wall -Wextra` sin warnings (`logs/build_launcher_t24_warn.log`).
  `LAC.exe` 209.408 B SHA1 `faa337e332519983187123b4cb62f09d5fb7a697`, copiado
  a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`.

### Verificación sandbox del lanzador

- Stub `LACGame.exe` propio (`C:\Users\Admin\AppData\Local\Temp\opencode\launcher_t24`)
  que vuelca `GetCommandLineW` y variables de entorno a `stub_out.txt`, con
  `opengl32.dll`, `D3D12\D3D12Core.dll` y `vk_swiftshader_icd.json` simulados
  (JSON `{}`); comandos lanzados con `cmd.exe` para fijar/limpiar entorno
  (`/tmp/opencode/launcher_t24_test.py`, resultado en
  `logs/launcher_test_t24.log`, **36/36 OK, FAILS 0**):
  - `gles` + `renderer: swiftshader` en JSON → `-force-gles30`, sin flags
    Vulkan/T21, `GALLIUM_DRIVER=d3d12`, `VK_LOADER_LAYERS_DISABLE=~all~`, sin
    `VK_DRIVER_FILES`/`VK_ADD_DRIVER_FILES`;
  - `vulkan` + `swiftshader` → `-force-vulkan` + T21, `VK_DRIVER_FILES` al ICD
    local, sin `VK_ADD_DRIVER_FILES`, capas desactivadas;
  - `vulkan` + `auto` → T21 + `VK_ADD_DRIVER_FILES` al ICD local;
  - `d3d12` + `swiftshader` → `-force-d3d12 -force-gfx-without-build`, sin
    variables Vulkan ni `GALLIUM_DRIVER`;
  - `auto` + `gpu` → solo T21, sin ICD;
  - entorno del usuario (`VK_LOADER_LAYERS_DISABLE=~implicit~`,
    `GALLIUM_DRIVER=llvmpipe`) se respeta; `LAC_KEEP_VK_LAYERS=1` deja
    `VK_LOADER_LAYERS_DISABLE` sin definir;
  - `LAC_GRAPHICS_API=vulkan` anula `graphicsApi: gles` del JSON (T21 + ICD
    auto, sin `GALLIUM_DRIVER`);
  - `-force-gles` manual no se duplica, no añade flags Vulkan/T21 ni variables
    de ICD; `-force-vulkan` manual recibe T21 y no `GALLIUM_DRIVER`;
  - alias `gles-mesa` funciona.
- Nota: al lanzar `LAC.exe` directamente desde WSL (`env ... ./LAC.exe`) las
  variables no llegan al proceso Windows; por eso las pruebas usan `cmd.exe`.
- No se capturó de nuevo el menú (cambio solo de textos/estado del combo); la
  lógica de guardado y el resto de pruebas T23 siguen cubiertos por
  `launcher_test_t24.log`.

### Entrega T24 (sin ZIP)

- `dist/LosAngelesCrimes-PC/opengl32.dll` (Mesa 26.3.2, 16.779.264 B, SHA1
  `096b7a18d11ab78e64107540914a41f1d1dc836e`).
- `dist/LosAngelesCrimes-PC/D3D12/D3D12Core.dll` (Agility SDK 1.618.5,
  4.821.064 B, SHA1 `36460c41a26295bfef1e72ee99c337ba9c30903c`).
- `dist/LosAngelesCrimes-PC/LAC.exe` (209.408 B, SHA1
  `faa337e332519983187123b4cb62f09d5fb7a697`).
- `dist/LosAngelesCrimes-PC/PCSettings.json`: `"renderer": "auto"`,
  `"graphicsApi": "gles"` (SHA1 `52393b88cff204139cf4ef30f6f10aa3721d97e0`)
  para que la prueba por defecto use GLES-Mesa/D3D12; desde el menú puede
  volver a Vulkan.
- `dist/LosAngelesCrimes-PC/licenses/`:
  `Mesa-LICENSE.txt` (MIT + SGI-B-2.0),
  `Microsoft-DirectX-AgilitySDK-LICENSE.txt` (cláusula DISTRIBUTABLE CODE),
  `Microsoft-DirectX-AgilitySDK-LICENSE-CODE.txt` (MIT).
- `soporte_vulkan/AVISOS-TERCEROS-cabecera.txt` actualizado y
  `dist/LosAngelesCrimes-PC/LICENCIAS-TERCEROS.txt` regenerado (Mesa,
  Agility SDK, SwiftShader, Vulkan Loader + Apache 2.0; 13.310 B, SHA1
  `1303447dfd07efb831f22f4549b309ae626f27d3`).
- **Sin ZIP**: se respeta la instrucción del usuario de no comprimir
  `dist/LosAngelesCrimes-PC.zip` hasta que declare una versión estable. El
  repo de publicación solo lleva fuentes/docs (los binarios Mesa/D3D12 están
  en `.gitignore` por `*.dll`).

## 35. Snapshot T24 y botones de la barra de título (T25, 2026-12-21)

**Contexto**: el usuario confirmó el 2026-12-21 (~00:13) que GLES 3.0 con
Mesa/D3D12 funciona correctamente en el juego real: «Ahora en GLES 3.0
(MESA/D3D12, experimental) correctamente». Pidió crear una snapshot de esa
versión en una ubicación fuera del árbol de trabajo y reportó un bug nuevo:
«la UI de la ventana (minimizar, agrandar y cerrar la ventana) les doy click y
no hacen nada, literalmente están totalmente bug».

### Snapshot T24 (pre-T25)

- Ruta: `C:\Users\Admin\Documents\proyectos\lac_snapshot_2026-12-21_T24_GLES_Mesa_D3D12\`
  (2,2 GB, fuera de `port_lac_pc`).
- Contenido:
  - `LosAngelesCrimes-PC/`: copia completa de `dist/LosAngelesCrimes-PC/`
    con la configuración GLES confirmada (`graphicsApi: "gles"`,
    `renderer: "auto"`, 752 B SHA1
    `52393b88cff204139cf4ef30f6f10aa3721d97e0`), `opengl32.dll` (SHA1
    `096b7a18d11ab78e64107540914a41f1d1dc836e`), `D3D12\D3D12Core.dll`
    (SHA1 `36460c41a26295bfef1e72ee99c337ba9c30903c`), `LAC.exe` (SHA1
    `faa337e332519983187123b4cb62f09d5fb7a697`), `lac_windowing.dll`
    anterior a T25 (SHA1 `797cbde02eab08ab10d969e2544e579e28ca1615`),
    `licenses/`, `userdata/` y los logs de la última ejecución GLES.
  - `fuentes/`: `soporte_vulkan/`, `docs/` y
    `UnityRecomp/recomp/windowing_rs/` (con `src/lib.rs` pre-T25) de la
    versión T24 (repo en commit `a6794dd`).
  - `README-SNAPSHOT.txt` con el estado y los hashes.
- La copia inicial tomó un `PCSettings.json` intermedio con `d3d11` mientras
  el usuario probaba opciones; se sustituyó por el `gles`/`auto` confirmado
  y se actualizaron los logs de la snapshot con los de la última ejecución
  GLES.

### Botones minimizar / maximizar / cerrar (T25)

- **Síntoma**: pulsar los botones de la barra de título (minimizar,
  maximizar/restaurar, cerrar) no hacía nada. El resto del host de ventana
  (F11, resize diferido) no estaba afectado por este fallo.
- **Causa raíz**: `UnityRecomp/recomp/windowing_rs/src/lib.rs`,
  `handle_message()`. Al pulsar un botón de no-cliente, el WndProc original
  de Unity llama a `DefWindowProcW`, que responde **dentro de la misma pila**
  (con `DEPTH > 0`) enviando a la ventana un `WM_SYSCOMMAND` anidado:
  - `SC_MINIMIZE` (`0xF020`), `SC_MAXIMIZE` (`0xF030`), `SC_CLOSE` (`0xF060`);
  - doble clic en la barra de título: `0xF032` (maximizar) / `0xF122`
    (restaurar);
  - `SC_CLOSE` deriva además en un `WM_CLOSE` anidado.
  La rama `if nested` solo contemplaba `WM_SIZE`, `WM_GETMINMAXINFO` y
  mensajes de pintura/posición; todo lo demás caía en `_ => 0`, por lo que
  esos `WM_SYSCOMMAND`/`WM_CLOSE` se descartaban y Windows nunca minimizaba,
  maximizaba ni cerraba la ventana. Es la misma clase de reentrada anidada
  que el host evita para no volver a entrar en `PlayerLoop`.
- **Corrección** (`windowing_rs/src/lib.rs`):
  - Nueva constante `WM_CLOSE = 0x0010` e import de `PostMessageW`.
  - En la rama `nested`, nuevo brazo `WM_SYSCOMMAND | WM_CLOSE`: registra
    `nested WM_SYSCOMMAND 0x... deferred` o `nested WM_CLOSE deferred` y
    reenvía el mensaje con `PostMessageW(hwnd, msg, wparam, lparam)`,
    devolviendo 0. Así no se llama a Unity desde dentro del WndProc original.
  - El mensaje reenviado se procesa después en el bucle de mensajes con
    `DEPTH == 0` y sigue el camino normal ya existente: `SC_MINIMIZE`,
    `SC_MAXIMIZE`, `SC_RESTORE` → `DefWindowProcW` nativo (el `WM_SIZE`
    resultante actualiza `MINIMIZED` y agenda el `SetResolution` diferido vía
    `tick()`); `SC_CLOSE` → `CallWindowProcW` al WndProc original de Unity
    (salida ordenada); `WM_CLOSE` a profundidad 0 → WndProc de Unity.
- **Compilación**: `cd UnityRecomp/recomp/windowing_rs && cargo build --release`
  OK (`logs/build_windowing_t25.log`). `lac_windowing.dll` 107.008 B SHA1
  `85fca7b9fb8985064dde0dbc4570d426c3a7328e`, copiada a
  `UnityRecomp/run/LAC/lac_windowing.dll` y
  `dist/LosAngelesCrimes-PC/lac_windowing.dll`. La snapshot T24 conserva la
  DLL anterior (`797cbde0…`).
- **Pruebas sandbox** (`logs/windowing_t25_test.log`, arnés Win32 en
  `%TEMP%\opencode\win_click_test`; no se lanzó el juego real):
  - clics reales `SendInput` sobre ventana activa con subclase T25:
    `WM_NCLBUTTONDOWN` 8/9/20 → `nested WM_SYSCOMMAND 0xf020/0xf030/0xf060
    deferred` → minimizar `iconic=1` y restaurar, maximizar `zoomed=1` y
    restaurar, cerrar `nested WM_CLOSE deferred` → `close_seen=1 valid=0`;
  - test determinista: `WM_SYSCOMMAND` a profundidad 0
    minimizar/maximizar/restaurar/cerrar; doble clic de título
    (`0xF032`/`0xF122`) maximiza y restaura; `SC_CLOSE` a profundidad 0
    cierra por el WndProc original;
  - en la primera ejecución de clics reales con la ventana aún sin foco el
    primer clic solo activó la ventana; repetido con la ventana activa pasó
    3/3. Es comportamiento normal de Windows, no del port.
- **Entrega**: `dist/LosAngelesCrimes-PC/lac_windowing.dll` actualizado;
  `PCSettings.json` sigue con `graphicsApi: "gles"` y `renderer: "auto"`.
  **Sin ZIP** (se mantiene la regla de no comprimir hasta que el usuario
  declare versión estable). Pendiente la prueba en vivo del usuario desde
  `dist/LosAngelesCrimes-PC/`.

## 36. Ventana T26: minimizar/restaurar desde la barra de tareas, maximizar y cierre con X (2026-12-21)

- **Petición del usuario**: «cuando lo minimizo, y cuando lo intento volver a
  abrir, simplemente le doy al icono en la barra de tareas y no abre, no hace
  nada, esta bug el minimizar y despues volver a abrir, y la opcion de
  maximizar no está disponible. Usa tú mi computadora Y ASEGURATE DE QUE SI
  FUNCIONE BIEN EL MINIMIZAR, MAXIMIZAR Y CERRAR LA VENTANA». En la misma
  tanda pidió optimizar el rendimiento de la build (GLES/Mesa-D3D12 iba a
  28–30 fps en su partida; Vulkan iba a 60 pero crasheaba).
- **Causas raíz (ventana)** en `UnityRecomp/recomp/windowing_rs/src/lib.rs`:
  1. La rama `nested` de `handle_message()` terminaba en `_ => 0`: cualquier
     mensaje reentrante que no estuviera en la lista (en particular los que
     Windows envía al restaurar desde la barra de tareas o al cambiar de
     estado) se descartaba. Ahora el brazo por defecto es
     `_ => DefWindowProcW(hwnd, msg, wparam, lparam)`, manteniendo los casos
     explícitos (`WM_GETMINMAXINFO` con clamp de tamaño mínimo, `WM_SIZE` con
     `note_size`, y `WM_SYSCOMMAND`/`WM_CLOSE` diferidos con `PostMessageW`).
  2. Al maximizar, Unity llama a `SetResolution_Injected`, que aplica un
     placement diferido/asíncrono: quita `WS_MAXIMIZE`, redimensiona la
     ventana y resetea el estilo a `0x14ca0000` (no redimensionable). Por eso
     el botón de maximizar parecía no estar disponible o se deshacía solo.
- **Corrección (ventana)**:
  - Estado nuevo `WANT_ZOOMED` + rect normal guardado `ZOOM_L/T/R/B`,
    `ZOOM_HOLD_UNTIL`, `ZOOM_STABLE_SIZE`, `ZOOM_STABLE_FRAMES` y `RESTORING`.
  - `save_normal_placement()` guarda `rcNormalPosition` en
    `SC_MAXIMIZE`, doble clic en el título (`WM_NCLBUTTONDBLCLK` con
    `HTCAPTION`) y `WM_SIZE(SIZE_MAXIMIZED)`.
  - `send_sync()` (cuando el tamaño del cliente cambia y hay que llamar a
    `SetResolution`) recuerda si la ventana estaba maximizada, guarda el rect
    normal, marca `WANT_ZOOMED` y `ZOOM_HOLD_UNTIL = frame + 4`.
  - `maybe_rezoom(hwnd)` se ejecuta en `lac_window_tick()` (fuera de todo
    WndProc): cuando el cliente y el motor llevan 3 frames estables del mismo
    tamaño, aplica `SetWindowPlacement(SW_SHOWMAXIMIZED)` con el rect normal
    guardado y con la guarda `RESTORING` para no reentrar en `send_sync`.
  - `restore_window()` usa `WPF_RESTORETOMAXIMIZED || WANT_ZOOMED` y el rect
    `ZOOM_*`, de modo que restaurar desde la barra de tareas una ventana que
    estaba maximizada la devuelve maximizada.
  - Limpieza de `WANT_ZOOMED` en `SC_RESTORE` no-iconic, doble clic sobre
    maximizada, `WM_SIZE(SIZE_RESTORED)` y `WM_EXITSIZEMOVE`.
  - **Cierre con X**: la ventana se destruía pero el proceso quedaba colgado
    porque el `WM_DESTROY` reentrante (rama `nested`) nunca llegaba al bucle
    de Unity. Ahora la rama `nested` de `WM_DESTROY` (y la de nivel superior)
    llama a `PostQuitMessage(0)` (import de `PostQuitMessage` de `user32`), se
    añadió `WM_DESTROY` a los mensajes trazados y ramas explícitas
    `WM_CLOSE`/`WM_DESTROY`/`WM_NCDESTROY` en el WndProc de nivel superior
    (`WM_NCDESTROY` limpia `HWND`, `ORIG_PROC` y `SUBCLASSED`). El bucle
    `PeekMessageW` de Unity sale y el proceso termina en ~2–4 s.
  - Diagnóstico opcional: `LAC_WINDOW_TRACE=1` activa la traza de mensajes
    (antes siempre activa); `LAC_FPS_LOG=1` activa `track_fps()` en
    `lac_window_tick()`, que cada 120 frames escribe
    `window host: fps: N (120 frames in X ms, avg Y ms)` en
    `unityrecomp_recomp.log`.
- **Compilación**: `cargo build --release` OK;
  `lac_windowing.dll` 130.560 B SHA1
  `5805bc8bb153671789b49ef6fc3f71f4bce00a45`, copiada a
  `dist/LosAngelesCrimes-PC/` y (al cierre) a `UnityRecomp/run/LAC/`. No se
  recompiló `GameAssembly.dll` ni se tocó `UnityPlayer.dll`/`opengl32.dll`.
- **Pruebas en vivo en la PC del usuario** (clics reales con
  `win_live.exe`, DPI-aware, ventana normal en (311,156) 1298x767):
  - maximizar (1510,171) → `zoomed=1`, rect (-9,-9) 1938x1048, cliente
    1920x1001, estilo `0x15cf0000`; restaurar (1832,15) → normal (311,156)
    1298x767;
  - minimizar (1455,171) → `iconic=1`, `showCmd=2`, rect normal guardado;
    clic en el icono de LAC en la barra de tareas (la posición varía con el
    orden de iconos: 853,1052 en la prueba de menú y 912,1052 en la de
    partida) → restaura normal con foco (`fg=1`);
  - maximizada → minimizar (1779,15) → clic en el icono → vuelve maximizada;
  - doble clic en el título maximiza; doble clic sobre maximizada restaura;
  - cierre con X (1571,172) en menú: traza `nested WM_SYSCOMMAND 0xf060
    deferred` → `top WM_SYSCOMMAND cmd 0xf060` → `nested WM_CLOSE deferred` →
    `top WM_CLOSE -> orig` → `nested WM_DESTROY -> PostQuitMessage(0)` → el
    proceso sale en ~2 s; `Player.log` termina con `Input System module state
    changed to: Shutdown` y `Input polling thread exited`;
  - cierre con X maximizada (1885,15) → sale en ~4 s;
  - nota: si la ventana no tiene foco (`fg=0`), el primer clic solo la activa
    (comportamiento normal de Windows).
  - En partida (tras F3, con Vulkan por defecto) se validó el ciclo completo
    con la DLL final: maximizar (1510,171) → `zoomed=1`; minimizar (1779,15) →
    `iconic=1`; clic en el icono de la barra de tareas (912,1052) → vuelve
    maximizada con foco (`zoomed=1 fg=1`, `window restored (kind maximized,
    client 1920x1001)`); cierre con X (1885,15) → `PostQuitMessage(0)` y
    proceso fuera en 2 s, sin `LACGame.exe`/`UnityCrashHandler64.exe`
    residuales.
- **Rendimiento (mismo día, escena controlada `perf3.sh`: menú → LAN → PLAY,
  media de los 7 últimos bloques `fps:` del host)**:
  - GLES 3.0 Mesa 26.3.2/D3D12 (configuración actual): **43,1 fps**
    (42,4–44,1). El hilo principal pasa ~41 % de las muestras bloqueado en
    `win32u!NtGdiDdDDIWaitForSynchronizationObjectFromCpu` dentro de
    `D3D12Core.dll` ← `OPENGL32.dll` (ruta `Present` de Mesa WGL); GPU 3D ~32 %.
  - Opciones Mesa probadas sin mejora: `wgl_frame_latency=1` 39,3; `=3` 42,2;
    `=4` 42,9; `wgl_swap_interval=0` 34,4 (steady 38,4–39,0);
    `mesa_glthread=true` 39,4. Prioridad High manual: 44,7 (+1,6).
  - Build Mesa con zink (`/tmp/opencode/mesa/zink/opengl32.dll`): no usable
    con WGL (`ChoosePixelFormat` falla; con `ZINK_DEBUG=all` crashea
    `0xC0000005` en validación) y Unity cae al Vulkan nativo; descartado.
  - Vulkan nativo (`-force-vulkan`, con `VK_LOADER_LAYERS_DISABLE=~all~` de
    T24 y los flags T21): **51,7 fps** de media en la misma escena (47,4–53,3)
    y sesión continua de **12 min** en partida sin crash (45–57 fps, últimos
    minutos 53–56 fps, sin `Crash_*` nuevos). Las capas implícitas que se
    desactivan son TikTok LIVE, Steam overlay, Steam Fossilize, RTSS y OBS (6
    entradas en el registro); el crash de Vulkan reportado en T22 (22:33) fue
    anterior a T24, cuando aún se cargaban.
  - Prioridad High en el lanzador (`SetPriorityClass(..., HIGH_PRIORITY_CLASS)`,
    escape `LAC_NO_HIGH_PRIORITY=1`) + Vulkan: **57,4 fps** de media
    (56,0–58,2), +5,7 fps sobre Vulkan sin prioridad y +33 % sobre GLES.
    `LAC.exe` 209.920 B SHA1 `91eb341cef67a7c84c67365df930aede3e30e220`.
- **Entrega**: `dist/LosAngelesCrimes-PC/lac_windowing.dll` actualizado
  (130.560 B SHA1 `5805bc8bb153671789b49ef6fc3f71f4bce00a45`), `LAC.exe`
  209.920 B SHA1 `91eb341cef67a7c84c67365df930aede3e30e220` y
  `PCSettings.json` con `"graphicsApi": "vulkan"` + `"renderer": "auto"`
  (752 B SHA1 `7c4a7bc47655230be4c9084034e6be6910562b74`); GLES-Mesa/D3D12
  queda como alternativa en el menú. **Nota T27 (posterior)**: el usuario
  confirmó que GLES 3.0 (Mesa/D3D12) funciona perfecto y pidió ponerla como
  recomendada y las demás como inestables/experimentales con crasheos; desde
  T27 el lanzador usa GLES por defecto y `dist/LosAngelesCrimes-PC/PCSettings.json`
  está en `"graphicsApi": "gles"` (SHA1
  `52393b88cff204139cf4ef30f6f10aa3721d97e0`, cambio hecho por el usuario desde
  el menú). **Sin ZIP** (regla vigente). Detalle de rendimiento y decisión de
  API en `docs/AGENT_HANDOFF.md` §4s.

## 37. Lanzador T27: GLES 3.0 recomendada por defecto, aviso de APIs inestables y UI multiidioma (es/en/pt) (2026-12-21)

- **Petición del usuario**: «Asi como está, en GLES 3.0 (MESA/D3D12) FUNCIONA
  PERFECTO, coloca esa como recomendada, y despues las despues como inestable,
  que son experimentales y que tienen muchos crasheos. Pon una opción para
  cambiar de idioma, traduce la UI de las configuraciones a: Ingles, portugues
  (y español que ya está)».
- **APIs y orden** (`soporte_vulkan/launcher_ui.c`):
  - `kApiValues` pasa a `{"gles", "vulkan", "d3d11", "d3d12", "glcore", "auto"}`;
    la primera opción (y por defecto) es **GLES 3.0 (Mesa/D3D12) —
    recomendada**.
  - Resto de etiquetas: «Vulkan (GPU) — inestable, experimental»,
    «Direct3D 11/12 — inestable, experimental (sin shaders)», «OpenGL Core —
    inestable, experimental (sin shaders)», «Auto (boot.config) — inestable».
  - Aviso bajo el combo: «GLES 3.0 (Mesa/D3D12): recomendada (estable). Las
    demás APIs son inestables/experimentales y tienen muchos crasheos.».
  - Mensajes de estado al cambiar API actualizados (GLES recomendada; Vulkan
    inestable/experimental y puede crashear; D3D11/12/GL Core sin shaders).
  - `launcher_config.c` (`LacConfigDefaults`, fallback de `LacConfigSave`) y
    `launcher.c` (`LoadGraphicsApi`, fallback y `GraphicsApiName`) usan `gles`
    por defecto si falta `PCSettings.json` o la clave; el MessageBox de archivos
    Mesa ausentes ya no sugiere Vulkan.
- **Multiidioma (español / English / Português)**:
  - Combo «Idioma:» arriba a la izquierda (cliente 620x676, antes 620x636);
    `UiLang` = `LANG_ES`/`LANG_EN`/`LANG_PT`; tabla `kStrings[3]` con todos los
    textos (título, grupos, etiquetas, botones, checkboxes, etiquetas de
    API/ICD, preajustes, «Sin límite», 21 acciones, 29 nombres de tecla/ratón,
    estados, avisos y validaciones) y `kKeyLabels[3][29]`.
  - `ApplyLanguage()` traduce la ventana en caliente sin cerrarla: conserva
    selección de API/ICD/resolución/FPS/acción y reconstruye los combos con las
    etiquetas del idioma elegido; `LoadIntoControls()`/`WM_CREATE` crean los
    controles ya en el idioma cargado.
  - `LacConfig` añade `char language[16]`; se lee/escribe `"language"` en
    `PCSettings.json` (`"es"` por defecto, `"en"`, `"pt"`); `pc_input.cpp`
    ignora la clave (JSON con claves desconocidas). Al pulsar «Jugar» se guarda
    el idioma seleccionado junto al resto de ajustes.
- **Compilación**: `soporte_vulkan/build_launcher.cmd` OK;
  `soporte_vulkan/LAC.exe` 227.840 B SHA1
  `5b0d83eff2d24bb55544aab311ce0493e3eba0df`; copiado a
  `dist/LosAngelesCrimes-PC/LAC.exe` y `UnityRecomp/run/LAC/LAC.exe`. Sin
  rebuild de Rust/`GameAssembly.dll`/`UnityPlayer.dll`/`opengl32.dll`.
- **Pruebas**:
  - En vivo en la PC del usuario con `LAC.exe` T27 en carpeta de prueba
    (`Temp/opencode/launcher_test`): capturas reales de la UI en español,
    English y Português (cambio con clic real en el combo), sin solapes;
    combo de API abierto mostrando GLES recomendada primera y el resto
    inestables/experimentales; al elegir Vulkan aparece el aviso
    correspondiente y se habilita «Modo Vulkan (ICD)».
  - Harness `test_config.exe` (sandbox, `launcher_config.c`): defaults
    `language=es`/`graphicsApi=gles`; guardar/cargar `pt`/`vulkan`/`gpu` y
    `en`/`gles` conservando resolución/FPS/acciones.
  - `dist/LosAngelesCrimes-PC/PCSettings.json` sigue con `"graphicsApi":
    "gles"` (SHA1 `52393b88cff204139cf4ef30f6f10aa3721d97e0`, cambiado por el
    usuario desde el menú T26; aún sin `"language"`, que se añadirá al pulsar
    «Jugar»). No se tocó el ZIP. La partida en curso del usuario no se cerró
    durante estas pruebas.

## 38. Regla de entorno: para TODOS los comandos usar WSL (2026-12-21)

- **Instrucción del usuario**: «En este proyecto se estaba trabajando con wsl,
  para TODOS LOS COMANDOS usa WSL. Deja claro en la documentación».
- **Regla**: todos los comandos del proyecto (desarrollo, compilación,
  pruebas, diagnóstico, empaquetado y git) se ejecutan desde **WSL (Ubuntu
  24.04, bash)**; no se ejecutan comandos directamente en PowerShell/CMD de
  Windows. La raíz del port es
  `C:\Users\Admin\Documents\proyectos\port_lac_pc` =
  `/mnt/c/Users/Admin/Documents/proyectos/port_lac_pc` en WSL. Las rutas de
  Windows se usan como `/mnt/c/...`; los scripts y ejecutables de Windows
  (`.cmd`, `.exe` como `LAC.exe`, `python.exe`, `git.exe`) se invocan desde WSL
  con su ruta `/mnt/c/...` o mediante `cmd.exe /c ...` cuando haga falta el
  entorno Windows (p. ej. `run.cmd`, `env.cmd`, `build_launcher.cmd`).
- **Documentado en**: `docs/AGENT_HANDOFF.md` (cabecera y §3/§4u),
  `docs/TODO_BUGS_2026-12-19.md`, `docs/COORDINACION.md`,
  `soporte_vulkan/README.md`, `README.md` del repo y esta sección.
- **Sin cambios de código, binarios, `dist/` ni ZIP.** Regla vigente para
  todas las sesiones posteriores.

## 39. Disparo desde vehículo con el clic izquierdo (T28, 2026-12-21)

- **Petición**: «Haz los cambios en la carpeta dist, pero todavía no armes el zip, solo la carpeta con el control para disparar en el vehiculo como te lo pedi». Entregable: solo `dist/LosAngelesCrimes-PC/`, sin regenerar ZIP.
- **Causa**: en ambos perfiles (`stock/custom` y `nativeInput`) los controles de vehículo leen `PS4_R2`/`PS4_L2` como acelerador/freno, y los gates de `DrivingActive()` anulaban esos ejes/alias también dentro de `PlayerWeapon::Update`, que es quien ejecuta el disparo/apuntado real (`PS4_R2`/`PS4_L2`, y en el arma de asiento `GetButton("Q")` táctil). Resultado: dentro del vehículo el clic izquierdo no disparaba y el derecho no apuntaba.
- **Cambios (`UnityRecomp/recomp/winbuild/pc_input.cpp`)**:
  - Pila `g_methodFrames` (`PushCurrentMethod`/`PopCurrentMethod` en `pc::OnUpdate`/`AfterUpdate` para todos los métodos gestionados) con `InPlayerWeaponUpdate()` (`klass=="PlayerWeapon"`, `method=="Update"`). En stock `OnUpdate` apila y `AfterUpdate` desapila y limpia el flag de killfeed.
  - `EvalAxisName`/`EvalButtonName` (stock) y `NativeMappedAxis`/`NativeMappedButton`/`NativeAxisInjected|Unmanaged`/`NativeButtonInjected|Unmanaged` (nativeInput): los gates de `DrivingActive()` se exceptúan cuando `InPlayerWeaponUpdate()`. Así `PS4_R2`/`PS4_L2` (clic izquierdo/derecho) alimentan el disparo/apuntado real de `PlayerWeapon::Update` también dentro del vehículo, mientras `CarControl`/`MotorcycleControl`/`HelicopterControl` siguen sin recibir clics como acelerador/freno.
  - Botón táctil `"Q"` (arma de asiento): solo dentro de `PlayerWeapon::Update` se mapea a clic izquierdo/fuego (`LFire || LMelee` en stock; `NativeAliasMouseButton(mode,0) || PhysicalKey(mode,'q')` en nativeInput); fuera de ese método `Q` conserva su comportamiento.
  - `PhoneOpen()`, `StockCursorFree()`/`NativeInputOverrideActive()` mantienen prioridad (teléfono, F3 y rueda de armas siguen bloqueando disparo).
- **Build y entrega**: rebuild mínimo `cmd.exe /c 'dur.bat build LAC'` OK (`logs/build_lac_vehicle_fire.log`: glue 35 fuentes, 1 compilada, 0 fallos, 15 s; enlazado 19 s). `GameAssembly.dll` 164.848.128 B SHA1 `69dd9568fa03f6d143057bc319da1861dcb8deb4`, PDB 82.972.672 B SHA1 `d85efb2a774db4d4973649568159e6dca383f76e`; copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC/PCSettings.json` 772 B SHA1 `68be337d3c8663d4fd1c069b32151e0ce3cda0f4` (perfil stock GLES; sin cambios). `dist/LosAngelesCrimes-PC.zip` ausente, no se creó ni regeneró.
- **Validación**: 2026-12-21 ~16:00 el usuario probó en vivo y confirmó: «Listo, ya se puede disparar desde el auto. Ya lo hiciste, bien». No se completó la prueba automática en carpeta aislada stock (`IN_CAR True t=106.7`, sin verificación final de disparo; el usuario interrumpió y pidió no seguir probando); la carpeta aislada `nativeInput` quedó preparada pero no se probó en vivo; los procesos de la prueba aislada quedaron cerrados (sin `LACGame.exe`/`LAC.exe`/`UnityCrashHandler64.exe` residuales). **Instrucción del usuario para adelante**: «para la próxima no lo pruebes tú, dime para probarlo, y te digo si funcionó o no»: no lanzar el juego en pruebas propias (ni en copia aislada); entregar y pedir al usuario que pruebe y reporte.

## 40. Clic izquierdo sin apuntar: apuntar y disparar en vez de recargar (T29, 2026-12-21)

- **Petición**: «en LAC, con un arma en mano y el ratón bloqueado, el clic izquierdo sin apuntar debe disparar (apuntar y disparar al instante) en vez de recargar; con el ratón desbloqueado el clic no debe hacer nada». Mantener el apuntado manual con clic derecho y no romper el disparo en vehículo de T28.
- **Causa raíz**: en `PlayerWeapon::Update` (recompilado en `1695600`–`1696e8c`) la rama de recarga `1695c2c` llama a `ReloadIt()` cuando `GetButton("Q")` es verdadero, el jugador no está apuntando (`player+0x260==0`) y `!InVehicleSeat()`; en vehículo no recarga por `InVehicleSeat()`. El mapeo global de T28 hacía que `GetButton("Q")` dentro de `PlayerWeapon::Update` respondiera al clic izquierdo/melee en cualquier situación, así que a pie y sin apuntar el clic izquierdo entraba en la recarga en vez de disparar. El bloque de disparo `16956f4` exige `[x19+0x69]` (disparo: `PS4_R2`, `Q` o `GetKey(Q)`) y `[x19+0x6a]` (inicializado a 1), y el apuntado (`player+0x260=1`) lo activa `GetAxis("PS4_L2")>0`.
- **Cambios (`UnityRecomp/recomp/winbuild/pc_input.cpp`)**:
  - El mapeo de `GetButton("Q")` al clic izquierdo/fuego dentro de `PlayerWeapon::Update` queda restringido a `DrivingActive()` (vehículo) tanto en `EvalButtonName` (stock) como en `NativeMappedButton` (`nativeInput`); a pie `Q` conserva su binding físico/melee y el clic izquierdo ya no dispara la recarga.
  - Apuntado instantáneo al disparar sin apuntar: `FireAimAssist()` permite que, a pie y dentro de `PlayerWeapon::Update`, el eje `PS4_L2` (apuntar) devuelva 1 mientras se mantiene el fuego (`LFire`), de modo que el mismo `Update` fija `player+0x260=1` y dispara. Aplicado en `EvalAxisName` (stock) y en el alias de ejes `nativeInput` (`NativeAxisInjectedImpl`/`NativeAxisUnmanagedImpl`). El clic derecho sigue apuntando manualmente y en vehículo se conserva el comportamiento T28.
  - `PlayerWeaponInputInert()` unifica el bloqueo con el puntero libre: F3/`StockCursorFree`, teléfono, rueda de armas, editor de mapas, pausa/menús/pre-spawn y el override de `nativeInput`. Con el ratón desbloqueado `PS4_R2`/`PS4_L2`, `LFire`/`LAim`/`LMelee` y los alias de botón devuelven 0/false en stock y `nativeInput`; con el ratón capturado en partida el clic izquierdo apunta+dispara y el derecho apunta.
- **Build y entrega**: rebuild mínimo `cmd.exe /c 'dur.bat build LAC'` OK (`logs/build_lac_t29.log`: glue 35 fuentes, 1 compilada, 0 fallos, 14 s; enlazado 13 s). `GameAssembly.dll` 164.848.128 B SHA1 `845c18c809915f9c5a42a1e9a2fcc7304949971a`, PDB 82.972.672 B SHA1 `5aad8e64841ad41ed7f5699248c23592d937cb6f`; copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC/PCSettings.json` sin cambios (SHA1 `68be337d3c8663d4fd1c069b32151e0ce3cda0f4`, perfil stock GLES). **Sin ZIP** (no existe `dist/LosAngelesCrimes-PC.zip`). La partida en curso del usuario seguía usando la DLL anterior bloqueada; quedó `dist/LosAngelesCrimes-PC/GameAssembly.dll.old` (DLL antigua de la sesión abierta) y el nuevo `GameAssembly.dll` ya está en su sitio: hay que cerrar la partida actual y abrir `LAC.exe` de nuevo para cargar T29; el `.old` se puede borrar cuando el proceso antiguo haya cerrado.
- **Validación**: **pendiente de prueba en vivo del usuario**. Siguiendo su instrucción no se lanzó el juego en pruebas propias (ni en copia aislada). Qué probar: (1) a pie con arma en mano, ratón bloqueado, clic izquierdo sin apuntar → debe apuntar y disparar al instante (no recargar); (2) clic derecho mantenido → apuntado manual; (3) F3/ratón desbloqueado (y teléfono/rueda de armas/editor) → clic izquierdo/derecho no debe disparar ni apuntar; (4) en vehículo el clic izquierdo debe seguir disparando como en T28. Reportar resultado.

## 41. Optimización de rendimiento GLES 3.0 / Intel HD 620 (T30, 2026-12-21)

- **Petición**: en mundo LAN solo con GLES 3.0 (Mesa 26.3.2/D3D12, Intel HD 620, i5-7300U 2C/4T): ~50–60 fps en rampas, 30–45 fps en ciudad, 20–30 fps con 1000 objetos y 10–15 fps con 3000 objetos; optimizar sin causar crashes.
- **Causa principal**: `globalgamemanagers` fija `m_CurrentQuality: 3` (`Good`: `pixelLightCount=3`, `shadows=2` duras+suaves, `shadowResolution=1`, 2 cascadas, `shadowDistance=70`, `realtimeReflectionProbes=true`, `softVegetation=true`, `lodBias=2.0`, `particleRaycastBudget=256`). Con 1000–3000 objetos en GLES/Mesa-D3D12 eso multiplica los pases de sombras, luces por píxel y detalle LOD. Además, scripts del juego (`SettingsControl`, `GtaMenuControl`, `DayCycleLightsManager`, `PlanarRealtimeReflection`, `PlayerKillFeed`, `AdaptiveLOD`) reaplican `shadowDistance`, `shadowResolution`, `pixelLightCount` y `lodBias` tras el arranque.
- **Cambios (`UnityRecomp/recomp/winbuild/pc_input.cpp`)**:
  - **Calidad efectiva `QualitySettings`** (`"quality"` en `PCSettings.json`, parseo JSON seguro comprobando `JsonValueType::String`): `simple` (nivel 2, por defecto: 1 luz por píxel, sombras duras bajas, 1 cascada, `shadowDistance<=20`, sin reflection probes ni soft vegetation, `lodBias<=0.7`), `fast` (nivel 1: 0 luces por píxel, sombras duras bajas, `shadowDistance<=20`, `lodBias<=0.4`), `fastest` (nivel 0: 0 luces, **sin sombras**, `shadowDistance<=15`, `lodBias<=0.3`, `globalTextureMipmapLimit>=1`, `skinWeights<=1`) u `original` (`-1`, sin override).
  - `QualityApply()` (invocado desde `ApplySettings`) aplica `SetQualityLevel(lim->level, true)`, los topes individuales disponibles (fallback seguro si falta alguna icall) y `ApplyFrameSettings()` (`vSyncCount=0`, `targetFrameRate`).
  - Interceptores `pc::Icall` (`QsSetQualityLevel`, `QsSetShadowDistance`, `QsSetPixelLightCount`, `QsSetLodBias`, `QsSetShadows`, `QsSetShadowResolution`, `QsSetAntiAliasing`, `QsSetAnisotropicFiltering`, `QsSetGlobalTextureMipmapLimit`, `QsSetSkinWeights`) con tipos ABI exactos (`int32_t`, `bool`, `float`). Impiden que el juego vuelva a subir esos ajustes y reaplican `vSyncCount=0`/`targetFrameRate` tras `SetQualityLevel`. Si `"quality": "original"`, no se intercepta ningún setter.
  - **Pila fija `g_methodFrames`** (`kMethodFrameCap = 256` por hilo en vez de `std::vector`), evitando reservas/realocaciones en cada `il2cpp_runtime_invoke` (`OnUpdate`/`AfterUpdate`); `T28` y `T29` intactos.
- **Cambios en lanzador (`soporte_vulkan/launcher_config.h`, `launcher_config.c`, `launcher_ui.c`)**:
  - Añadida `char quality[16]` en `LacConfig` (`"simple"` por defecto, lectura/escritura atómica de `"quality"` en `PCSettings.json`; claves ausentes caen a `"simple"`).
  - Nuevo selector **Calidad gráfica** (`IDC_QUALITY`) en la UI multiidioma (**Español / English / Português**): `Simple (recomendada — equilibrada)`, `Rápida (más FPS, luces simples)`, `Mínima (máx. FPS, sin sombras)` y `Original del juego (Good — más pesada)`; cambio de idioma en caliente conserva la selección. Altura cliente `620x708`, `gfxGroup` `240` px.
  - No se tocó `boot.config` (`force-gfx-direct=1`) ni se activó `mesa_glthread`/`GALLIUM_THREAD` por defecto (no probado en vivo; riesgo de crash/regresión).
- **Nota de toolchain**: `Z:\` estaba desconectado, por lo que `dur.bat build LAC` inicialmente avisó `sem JDK 17+` (`glue: 25 sources`, sin desplegar). Se ejecutó `tools/jdk.py --ensure` (OpenJDK 21 oficial de Microsoft en `UnityRecomp/ext/jdk-21.0.13.1+2`) y se recompiló con `run.cmd build LAC` (`logs/build_lac_t30.log`: `glue: 35 sources, 35 compiled, 0 failed, 105s`, enlace `164.9 MB, 9s`, sin avisos).
- **Build y entrega**:
  - `GameAssembly.dll`: `164.857.856 B`, SHA1 `1a035bc9c1ee1f8d9be95b087f6bc3c547718eeb`.
  - `GameAssembly.pdb`: `82.997.248 B`, SHA1 `7b836abfc6cfeb81f2807b685fbf9d112228a629`.
  - `LAC.exe`: `230.400 B`, SHA1 `9c78725f54797f4065ed91bc1199562b77281412` (compilado con `build_launcher.cmd`; `-Wall -Wextra` sin warnings; `test_cfg.exe` `ALL CONFIG TESTS OK`).
  - Copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `dist/LosAngelesCrimes-PC/PCSettings.json` actualizado añadiendo `"quality": "simple"` (SHA1 `ab0c48fb60e2cd79a7d461ed3a5f5796db60c6d1`). `lac_windowing.dll`, `UnityPlayer.dll` y `opengl32.dll` sin cambios. **Sin ZIP** (no se creó `dist/LosAngelesCrimes-PC.zip`).
- **Validación**: **pendiente de prueba en vivo del usuario** (regla vigente: no lanzar el juego en pruebas propias). Probar cerrando la partida antigua, abriendo `dist/LosAngelesCrimes-PC/LAC.exe` y comparando FPS en rampas, ciudad y LAN (1000 y 3000 objetos) con `Simple` (defecto), `Rápida` y `Mínima` (sin sombras), y confirmar también T29. Reportar FPS, calidad visual y estabilidad.

## 42. Lista de servidores: quitar límite de ping (>300 ms / X) para el botón JOIN (T31, 2026-12-21)

- **Petición**: «Quita el límite que tiene la lista de servidores, que si tengo más de 300 de ping no sale el botón de conectarse, y algunos simplemente no muestran el botón de conexión, haz que TODOS sean accesibles, asi tenga una X o ping alto».
- **Causa raíz**:
  1. `MenuCommunity::ShowServerPing` (`f_153ac28`, `recomp_003.cpp`, `153ae60`/`153ae64`): ejecutaba `cmp w8, #0x12d; cset w1, lo` (`(uint32_t)ping < 301`) para `GameObject::SetActive` del botón `JOIN`, ocultándolo si el ping era `> 300 ms` o `< 0` (`X`).
  2. `MenuCommunity/<GetServers>d__78::MoveNext` (`f_153f5f4`, `recomp_000.cpp`, `15407b4`): inicializaba el botón `JOIN` con `SetActive(false)` en cada servidor normal (misma versión, no lleno, sin contraseña) hasta recibir un ping `<= 300`, dejando sin botón a los servidores que no respondían al ping (`X`).
- **Solución reproducible (`UnityRecomp/tools/patch_server_list.py`)**: parche idempotente (con `--check`) sobre `UnityRecomp/build/LAC/recomp_gen/recomp_003.cpp` y `recomp_000.cpp` que fija `c.x[1] = uint32_t(1u);` en ambos puntos. Se conservan los colores/textos del ping (`X` / `ms`), la caja `Password..` para servidores con contraseña, el botón `UPDATE` para versiones distintas (`v1.9.9`) y el bloqueo de servidores llenos.
- **Build y entrega**: `run.cmd build LAC` OK (`logs/build_lac_t31.log`: `glue: 35 sources, 1 compiled, 9s`, `recomp-recomp_gen: 97 sources, 2 compiled, 112s`, enlace `164.9 MB, 18s`). `GameAssembly.dll` SHA1 `6eb3b0107657bdc888a038a22f5e59307c8b6073`; `GameAssembly.pdb` SHA1 `0457591b98aaacfd1b77c57e2471fb8a2658b26d`; copiados a `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. Como el juego seguía abierto, la DLL anterior bloqueada se renombró a `dist/LosAngelesCrimes-PC/GameAssembly.dll.old_t31`. `LAC.exe` y `PCSettings.json` del usuario sin modificar. **Sin ZIP**.
- **Validación**: **pendiente de prueba en vivo del usuario** (regla vigente: no lanzar el juego en pruebas propias). Cerrar la partida abierta, abrir `dist/LosAngelesCrimes-PC/LAC.exe` → `COMMUNITY` → `SERVERS` y comprobar que servidores con ping `> 300 ms` o `X` (como `Atari-PvP` o `EXTREMORP_PVPLIVRE`) muestran `JOIN` y permiten conectarse.

## 43. Casilla de modo desarrollador (`-console`) en el lanzador (T32, 2026-12-21)

- **Petición**: «Quiero que le añadas una función a la UI de configuración que se abre al iniciar (LAC.exe) una casilla para activar el modo desarrollador (iniciar usando -console)».
- **Cambios (`soporte_vulkan/`)**:
  - `launcher_config.h`/`launcher_config.c`: añadido `int devMode` a `LacConfig` (`0` por defecto), leído/escrito atómicamente como `"devMode": true|false` en `PCSettings.json` (si falta la clave cae a `false`).
  - `launcher_ui.c`: nueva casilla `IDC_DEV_MODE` (`devModeCheck`) a la derecha de «Pantalla completa al iniciar», traducida en los tres idiomas (`Modo desarrollador (-console)` / `Developer mode (-console)` / `Modo desenvolvedor (-console)`); `ApplyLanguage()` y `LoadIntoControls()`/`ValidateAndSave()` conservan y guardan su estado.
  - `launcher.c`: añadido `ReadJsonBool()`/`LoadDevMode()`; tras cerrar el menú (o con `-no-menu`/`-direct`), si no se pasó `-console` por argv y `"devMode": true` en `PCSettings.json`, se activa `consoleMode = TRUE` (misma consola en tiempo real con `[unity]`/`[port]`/`[stderr]`/`[estado]`).
  - Sin cambios en `GameAssembly.dll`, `lac_windowing.dll` ni `UnityPlayer.dll` (`pc_input.cpp` ignora `"devMode"`).
- **Build y entrega**: `-Wall -Wextra` sin warnings; `test_cfg.exe` `ALL T32 CONFIG TESTS OK` (`logs/build_launcher_t32.log`). `LAC.exe` `231.936 B`, SHA1 `ed97fc650e226ee079a2e77cdf7e4aa6cf3bedec`, desplegado en `soporte_vulkan/`, `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. No se modificó `PCSettings.json` del usuario ni se tocó/regeneró `dist/LosAngelesCrimes-PC.zip` (ya existente de 19:12).
- **Validación**: **confirmado en vivo por el usuario** (abrió `-console` con la casilla T32 y reportó el log que motivó T33).

## 44. Consola de desarrollador útil: filtrado de ruido, chat, servidores y red/recursos (T33, 2026-12-21)

- **Petición**: limpiar la inundación de texto interno de traducción en la consola de desarrollador (`icall abi:`, `ui: isActiveAndEnabled`, `PLT imports bound`, extensiones GLES, warnings `Unable to find method`, telemetría Curl de Unity, etc.) y mostrar información útil: historial persistente de chat, conexiones HTTP/OpenURL (origen de recursos como skins/mapas/noticias/thumbnails) e IP:puerto de los servidores a los que se conecta.
- **Cambios en `soporte_vulkan/launcher.c`**:
  - Al abrir `-console`, exporta `LAC_DEV_CONSOLE=1` al proceso hijo (`LACGame.exe`) y muestra la ruta de `userdata\chat_history.log`.
  - Filtrado de consola (los logs completos en disco `unityrecomp_recomp.log` y `Player.log` **no** se recortan; `LAC_CONSOLE_VERBOSE=1` desactiva el filtro y muestra todo):
    - Oculta en `[port]` prefijos de ruido de arranque/traducción (`icall abi: `, `ui: isActiveAndEnabled(`, `PLT imports bound: `, `ELF DT_NEEDED: `, `unresolved ELF strong data `, `code/metadata registration: `, `il2cpp_defaults of the image: `, `Windows ClassLibraryPAL: `, `P/Invoke: `, `texture decode: `, `LAC: game image at `, `registered with libil2cpp`, `input: the game ...`, `window host: ...` de inicialización/resize, `PC input: keyboard/XInput enabled`, `PC input LAC: persistentDataPath ->`, `PC input LAC: Rust window host started`, `screen: game asks SetResolution `).
    - Oculta en `[unity]` ruido de arranque/GLES/telemetría (`Unable to find method `, `[Physics::Module] `, `Input System module state changed to: `, `Initialize engine version: `, `[Subsystems] Discovering subsystems`, `Forcing GfxDevice: `, `GfxDevice: creating device client`, `Renderer:/Vendor:/Version:/GLES:`, líneas de extensiones GLES, `OPENGL LOG: `, `Microsoft Media Foundation`, `<RI> ...`, `UnloadTime: `, `Unloading `, `Total: `, `ThreadLog initialized.`, `Curl error 6` de `config.uca.cloud.unity3d.com` y `cdp.cloud.unity3d.com`).
    - Re-etiqueta `[port] [chat] `, `[server] `, `[net] ` y `[recurso] ` como `[chat]`, `[server]`, `[net]` y `[recurso]`. Mantiene errores, excepciones, crashes, `Curl error` no-telemetría, `[NetworkManager]`, `[PlayerControl]`, `[DownloadNews]`, `[CharacterSkinManager]` y mensajes de calidad/FPS.
- **Cambios en `UnityRecomp/recomp/winbuild/pc_input.cpp` (`namespace devlog`)**:
  - `DevConsoleEnabled()` comprueba `LAC_DEV_CONSOLE=1` (cacheado).
  - En `pc::WrapNativeInputIcall()` (antes de `if (!NativeInput())`, activo en ambos perfiles):
    - `UnityEngine.Networking.UnityWebRequest::SetUrl_Injected` → `[recurso] <url>` (si extensión/ruta de skins, mapas, noticias, imágenes, JSON, bundles, audio, etc.) o `[net] HTTP -> <url>`.
    - `UnityEngine.Application::OpenURL_Injected` → `[net] OpenURL -> <url>`.
  - `extern "C" lac_devlog_chat(kind, il2cppStr)`: lee `Il2CppString` de forma segura (`IsReadable`), limpia etiquetas rich-text de Unity (`<color=...>`, `<b>`, `<i>`, etc.), registra `[chat] [IN|OUT] <texto>` y guarda `[YYYY-MM-DD HH:MM:SS] [IN|OUT] <texto>` en `<root>/userdata/chat_history.log` (`std::ios::app`, protegido con `std::mutex` y `flush`).
  - `extern "C" lac_devlog_connect(proto, il2cppStr, port)`: registra `[server] Conexión [JOIN|KCP] -> <addr>:<port>`.
- **Parche reproducible (`UnityRecomp/tools/patch_devlog.py`)**: idempotente (`--check` OK), sin tocar `recomp_bridge.h` (evita recompilar las 96 TUs):
  - `recomp_001.cpp` (`PlayerKillFeed::ShowChat`, `f_1678f0c`) → `lac_devlog_chat("IN", c.x[1])`
  - `recomp_047.cpp` (`PlayerKillFeed::SendChat`, `f_1679dac`) → `lac_devlog_chat("OUT", c.x[1])`
  - `recomp_088.cpp` (`kcp2k.KcpClient::Connect`, `f_247b994`) → `lac_devlog_connect("KCP", c.x[1], uint32_t(c.x[2]))`
  - `recomp_093.cpp` (`MenuCommunity::JoinServer`, `f_153b0c8`) → `lac_devlog_connect("JOIN", c.x[1], uint32_t(c.x[2]))`
  - Verificado `patch_server_list.py --check` sigue intacto (T31).
- **Build y entrega**:
  - `LAC.exe`: `-Wall -Wextra` sin warnings (`logs/build_launcher_t33.log`), `235.008 B`, SHA1 `3ca84206ee1f69838f23e0c762dfa13d84934f14`.
  - `GameAssembly.dll`: `run.cmd build LAC` OK (`logs/build_lac_t33.log`: `glue: 35 sources, 1 compiled, 0 failed, 19s`, `recomp-recomp_gen: 97 sources, 4 compiled, 0 failed, 293s`, enlace `164.9 MB, 48s`), `164.869.120 B`, SHA1 `7f45a05299e5c521c09c1afafb2937a8f48f5dec`.
  - `GameAssembly.pdb`: `83.054.592 B`, SHA1 `9658ac07cc8ffb2ac942475527dc44ae2d9b2216`.
  - Desplegados en `dist/LosAngelesCrimes-PC/` y `UnityRecomp/run/LAC/`. `PCSettings.json` y `dist/LosAngelesCrimes-PC.zip` (19:12) intactos.
- **Validación**: **pendiente de prueba en vivo del usuario** (regla vigente: no lanzar el juego en pruebas propias). Abrir `dist/LosAngelesCrimes-PC/LAC.exe` con «Modo desarrollador (-console)» activado y comprobar: (1) arranque limpio sin spam de `icall abi:`/`ui:`/extensiones GLES/warnings; (2) líneas `[recurso]`/`[net]` al cargar skins/noticias/servidores/mapas; (3) `[server] Conexión [JOIN|KCP] -> ip:puerto` al unirse a un servidor; (4) `[chat] [IN|OUT]` en vivo y persistencia en `dist/LosAngelesCrimes-PC/userdata/chat_history.log`; (5) con `LAC_CONSOLE_VERBOSE=1` se vuelve a ver todo sin filtrar.




