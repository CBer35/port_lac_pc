@echo off
rem UnityRecomp pipeline: dur.bat all GAME   (see tools\dur.py)
setlocal
set "ROOT=%~dp0"
call "%ROOT%tools\vsenv.cmd" || exit /b 1
set "PY=%ROOT%.venv\Scripts\python.exe"
if not exist "%PY%" set "PY=python"
"%PY%" -I "%ROOT%tools\dur.py" %*
