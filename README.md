# Port nativo Windows x64 de Los Angeles Crimes (`port_lac_pc`)

Repositorio de desarrollo y documentación del port nativo Windows x64 de
*Los Angeles Crimes* (Unity 6000.3.18f1 / IL2CPP Android → Windows).
**No contiene el juego, assets, binarios propietarios ni datos de usuario**:
solo código del port, parches reproducibles, scripts y documentación para que
otra persona pueda continuar el trabajo.

## Estado actual (2026-12-20)

- El renderizado real lo hace `UnityPlayer.dll` + el driver gráfico de la GPU
  (probado en Intel HD 620 con Vulkan `igvk64.dll` 31.0.101.2134; desde T22 se
  pide OpenGL ES 3 sobre WGL por defecto). El port no reescribe el motor gráfico:
  aporta el host de ventana/entrada, la capa de compatibilidad y parches
  documentados sobre `UnityPlayer.dll`.
- **Resuelto y empaquetado**: host de ventana/WndProc en Rust
  (`UnityRecomp/recomp/windowing_rs` → `lac_windowing.dll`), resize diferido,
  F11 a pantalla completa real, minimizar/maximizar/restaurar/cerrar, entrada
  teclado/ratón, controles de helicóptero, HUD/editor de mapas, ventana sin
  recrear swapchain en tormenta.
- **Aplicado (T22, pendiente de prueba en vivo)**: el renderizador por defecto pasa a
  ser **OpenGL ES 3 sobre WGL (`-force-gles`), sin Vulkan**, seleccionable con
  `"graphicsApi"` en `PCSettings.json` o `LAC_GRAPHICS_API` (`gles` por defecto,
  `vulkan`, y `d3d11`/`d3d12`/`glcore` experimentales; `auto` deja mandar a
  `boot.config`). Los 66 shaders del juego tienen variantes `GLES3Plus` y `Vulkan`;
  D3D11/D3D12/GL Core no tienen shaders y el player los rechaza como «not built from
  editor». La prueba antigua de `-force-gles` (18-dic, build previo a
  `force-gfx-direct=1` y al host Rust) abortaba a los 1,3 s con `0xC0000409` antes de
  `InitializeOrResetSwapChain`; queda confirmar en vivo si el build actual pasa de ahí.
  Si no, `"graphicsApi": "vulkan"` (o `LAC_GRAPHICS_API=vulkan`) restaura Vulkan.
- **T21 (solo con Vulkan/auto, pendiente de prueba en vivo)**: parpadeo/alternancia
  entre el fotograma anterior y el actual con audio funcionando, bugs gráficos
  persistentes y `Crash!!!` en `igvk64.dll` (`+0x5BC9E3`, ejecutando command buffers
  secundarios desde Unity). El timeout de presentación de 2 s (T20) no resolvió el
  fallo. Con API Vulkan/auto, `LAC.exe` (`soporte_vulkan/launcher.c`) añade a la línea
  de comandos de `LACGame.exe` `-vulkan-disable-secondary-commandbuffers` y
  `-disable-vulkan-command-buffer-recycling` (Unity solo los lee de `argv`, no de
  `boot.config`). Con GLES esos flags no se añaden. Ver
  `docs/TODO_BUGS_2026-12-19.md` (T20–T22), `docs/PATCHES.md` §30–§32 y
  `soporte_vulkan/README.md`.
- **Pendiente de prueba en vivo del usuario** tras cada cambio; este repo se
  mantiene sin ejecutar el juego en la PC de desarrollo.

## Contenido

| Ruta | Contenido |
| --- | --- |
| `docs/` | Bitácora, handoff, parches, TODO de bugs e investigación. Empezar por `docs/AGENT_HANDOFF.md` y `docs/TODO_BUGS_2026-12-19.md`. |
| `soporte_vulkan/` | Lanzador `launcher.c` (`LAC.exe`), parche reproducible `patch_unityplayer.py` y notas de soporte Vulkan/SwiftShader. |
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
  binarios del juego y **no** debe subirse a GitHub).

`UnityRecomp/.gitignore` y el `.gitignore` raíz excluyen binarios, datos de
juego, logs, `userdata/`, credenciales y artefactos de compilación. Antes de
hacer commit, comprobar que no se cuela nada propietario ni datos personales.

## Cómo continuar

1. Leer `docs/AGENT_HANDOFF.md` (estado y decisiones), `docs/TODO_BUGS_2026-12-19.md`
   (tareas abiertas) y `docs/PATCHES.md` (detalle técnico por cambio).
2. Reconstruir el entorno local según `docs/AGENT_HANDOFF.md` y
   `UnityRecomp/docs/SETUP.md`; copiar este repo sobre la copia de trabajo si
   se parte de cero.
3. Para el host de ventana Rust:
   ```bat
   cd UnityRecomp\recomp\windowing_rs
   cargo build --release
   ```
4. Para el glue/enlace de `GameAssembly.dll` (evitar rebuilds largos si no se
   tocó el código traducido):
   ```bat
   run.cmd build LAC
   ```
5. Tras tocar `UnityPlayer.dll` o copiarlo de la plantilla, reaplicar:
   ```bat
   python soporte_vulkan\patch_unityplayer.py <ruta>\UnityPlayer.dll
   python soporte_vulkan\patch_unityplayer.py --check <ruta>\UnityPlayer.dll
   ```
6. No publicar binarios del juego ni assets. Las pruebas en vivo se coordinan
   con el usuario; en desarrollo solo se analiza código/logs, se compila y se
   empaqueta.

## Licencias de terceros

El código base de UnityRecomp y sus licencias están en
`UnityRecomp/THIRD_PARTY_NOTICES.md` y `UnityRecomp/licenses/`; el lanzador y
las notas de componentes de terceros están en `soporte_vulkan/`.
