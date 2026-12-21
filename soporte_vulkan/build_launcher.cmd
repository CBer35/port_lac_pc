@echo off
rem Compila el lanzador LAC.exe para la build distribuible (Windows x64).
rem Requiere MSYS2 UCRT64 (x86_64-w64-mingw32-gcc). El icono es opcional:
rem si existe LAC.ico en esta carpeta se incrusta con windres.
setlocal
set "ROOT=%~dp0"
set "PATH=C:\msys64\ucrt64\bin;%PATH%"
cd /d "%ROOT%"
if exist LAC.ico (
  > launcher.rc echo IDI_ICON1 ICON "LAC.ico"
  windres launcher.rc -O coff -o launcher.res || exit /b 1
  x86_64-w64-mingw32-gcc -O2 -s -mwindows launcher.c launcher_ui.c launcher_config.c launcher.res -o LAC.exe -lgdi32 || exit /b 1
) else (
  x86_64-w64-mingw32-gcc -O2 -s -mwindows launcher.c launcher_ui.c launcher_config.c -o LAC.exe -lgdi32 || exit /b 1
)
echo Lanzador creado: %ROOT%LAC.exe
