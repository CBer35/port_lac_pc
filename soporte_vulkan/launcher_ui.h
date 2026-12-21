// Menú gráfico sencillo del lanzador (Win32 puro, sin dependencias extra).
#pragma once

#include <windows.h>

// Muestra el menú de configuración. Devuelve 1 si el usuario pulsó "Jugar"
// (PCSettings.json ya guardado) o 0 si cerró/salió.
int LacShowLauncherMenu(HINSTANCE instance, const wchar_t *folder);
