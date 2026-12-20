@echo off
rem Lanza LosAngelesCrimes-PC\LAC.exe y vigila cuelgues.
rem Si la ventana queda sin responder 8 s seguidos, guarda
rem logs\hang_stack_<pid>_<hora>.txt con 10 muestras de la pila del hilo principal
rem (RIP, modulo, funcion C# si esta en GameAssembly.map).
setlocal
cd /d "%~dp0"
"UnityRecomp\.venv\Scripts\python.exe" -I _watch_hang.py --launch "%~dp0dist\LosAngelesCrimes-PC\LAC.exe"
echo.
pause
