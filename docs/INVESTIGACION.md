# Investigación previa — port de Los Angeles Crimes (LAC) a Windows x64

Fecha: 2026-12-16. Todo lo de abajo se verificó en repos públicos, catálogos de
Unity y en el APK/OBB reales del juego, no de memoria.

## 1. ¿Existe ya un port de LAC para PC?

- No se encontró ningún port nativo de LAC para Windows x64.
- Lo que existe oficialmente es:
  - **Servidor dedicado Linux x86_64** de LAC (zips hasta v2.0.1 en la web oficial
    de Los Angeles Crimes / RAIN CITY STUDIO): es el servidor, no el cliente.
  - **Google Play Games on PC**: ejecuta la versión Android de LAC dentro de un
    runtime Android de Google en Windows (capa de emulación/contenedor), no es un
    binario Windows nativo y no cumple el requisito.
- No hay ports de fans de LAC publicados como proyecto open-source.

## 2. Herramientas/repos open-source evaluados

| Repo / herramienta | URL | Qué aporta | Veredicto |
| --- | --- | --- | --- |
| UnityRecomp | https://github.com/UnityRecomp/UnityRecomp | Pipeline completo Android ARM64 Unity IL2CPP → C++ → `GameAssembly.dll` x64 usando el player oficial de Unity de la misma versión; runtime libil2cpp nativo; capa JNI/JVM; conversión de datos/shaders/texturas; glue/bridges. | **Elegido como base**. Evidencia pública de ejecución real hasta 2022.3; Unity 6 (6000.x) tiene perfiles y comprobaciones de layout/componentes, ejecución Android→Windows aún no validada por el proyecto. |
| MarbleKnightsRecompiled | https://github.com/YuutaTsubasa/MarbleKnightsRecompiled | Port de referencia de un juego Unity IL2CPP ARM64 a Windows con recompilación estática; documentación de diseño (`docs/design.md`). | **Referencia de diseño** para validar el enfoque. |
| UnityRecomp-Mobile | https://github.com/UnityRecomp/UnityRecomp-Mobile | Variante/experimentos móviles del proyecto. | Referencia. |
| disunity | https://github.com/ata4/disunity | Inspección/extracción de assets Unity. | Útil para diff/actualizaciones. |
| il2cpp-dumper-rs | https://github.com/... (Rust IL2CPP dumper) | Volcado de tipos/métodos desde `global-metadata.dat` + `libil2cpp.so`. | Apoyo para nombres y diff de versiones. |
| AssetRipper | https://github.com/AssetRipper/AssetRipper | Extracción/conversión de assets Unity. | Apoyo para auditar bundles/texturas/shaders. |
| androidrecomp / AndroidRecomp | repos de recompilación Android | Enfoques de recompilación estática ARM64→x64. | Consulta conceptual. |
| UnityKit / il2csharp | utilidades IL2CPP/C# | Inspección de metadata/código gestionado. | Consulta. |
| portmaster-unity | herramientas de ports Unity | Recetas de ports comunitarios. | Consulta. |

### Descompiladores con IA (HELIOS, LLM4Decompile, CodeInverter, DecompilerAI,
### Aletheia, etc.)

Se evaluaron como posible atajo para reconstruir C# o C++. Conclusión:
- No son adecuados como ruta principal: no producen un proyecto IL2CPP/Unity
  enlazable con el player oficial ni garantizan fidelidad de ABI/semántica a
  escala de 173k funciones.
- Pueden servir más adelante para **editar/entender funciones concretas** una
  vez el juego funcione (apoyo a la mantenibilidad).

## 3. Análisis del APK/OBB de LAC

- Paquete: `com.MA.LAC` (Los Angeles Crimes, RAIN CITY STUDIO), versión instalada
  en el teléfono del usuario.
- Unity: **6000.3.18f1**, changeset `5ebeb53e4c07`.
- Backend: **IL2CPP**, ABIs incluidas ARM64-v8a y ARMv7 (no hay x86/x86_64).
- `global-metadata.dat`: 6.865.384 bytes, firma `0xFAB11BAF`, versión **39**
  (Unity 6000.3–6000.4), sin cifrar.
- `libil2cpp.so`: 50,8 MB; sección `il2cpp` de 25,7 MB; 173.708 funciones
  detectadas (49.611 en `.text` + 124.097 en `il2cpp`).
- Librerías nativas extra (anuncios/protección): `libapminsighta/b`,
  `libapplovin-native-crash-reporter`, `libbuffer_pgl`, `libfile_lock_pgl`,
  `libnms`, `libpglarmor`, `libtacrashclone(_dumper)`, `libtt_ugen_layout`,
  `libunitycoherencenative`, `lib_burst_generated`.
- `AndroidManifest.xml`: SDKs de anuncios (AppLovin, Yandex, Vungle, Pangle,
  Bigo, Fyber, InMobi, Moloco, MBridge, Unity Ads, BidMachine, Yodo1, AppMetrica).
- OBB: `main.64.com.MA.LAC.obb` (402 MB) con `assets/bin/Data/data.unity3d`
  (346 MB, UnityFS v8, engine 6000.3.18f1), `resources.resource` (28 MB),
  `sharedassets*.resource`, `UnityServicesProjectConfiguration.json` y
  `unity_obb_guid`. El APK solo trae un stub de 2,3 MB de `data.unity3d`.

## 4. Riesgos conocidos del enfoque

- UnityRecomp no tiene evidencia pública de ejecución Android→Windows en Unity 6;
  este port es parcialmente territorio inexplorado.
- Unity 6 Windows player no soporta OpenGL ES; los shaders Android (GLES/Vulkan)
  pueden necesitar Vulkan (`-force-vulkan`) o conversión.
- Plugins Android/SDK de anuncios y JNI: habrá que stubear/aislar lo que no
  aplique en Windows sin tocar mecanismos de protección/anti-cheat.
- `libnms` / `libpglarmor` son librerías de protección; no se revierten ni se
  desactivan; si bloquean, se documenta.
- Metadatos v39 de Unity 6000.3 usan serialización de filas con índices de ancho
  variable y cabecera de secciones `{offset, size, count}`; el código de
  UnityRecomp para v24/v31 no los leía y se está adaptando (ver
  `docs/PATCHES.md`).

## 5. Estrategia de actualización futura

- Mantener en control de versiones/parches:
  - parches a UnityRecomp (`docs/PATCHES.md` / carpeta `patches/`),
  - `jogos/LAC/pipeline.json`, `runtime_names.json`, `manual_names.json`,
    `supplemental_functions.json`, `imports_excluded.txt`,
  - overrides de shaders/plugins/texturas.
- Recompilación incremental: `dur.bat translate`/`build` solo reescriben y
  recompilan lo que cambia (el runtime lo soporta con caché por archivo).
- Para una actualización del juego: extraer nuevo APK/OBB, volver a correr
  `novo`/`localizar`, comparar `functions.json`/`methods.json` con la versión
  anterior (direcciones/nombres cambiados), reutilizar overrides y recompilar
  solo lo afectado. Documentar el flujo en un script `actualizar.ps1` cuando el
  port base funcione.
