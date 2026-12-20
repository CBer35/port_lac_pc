@echo off
call C:\Users\Admin\Documents\proyectos\port_lac_pc\env.cmd
cd /d C:\Users\Admin\Documents\proyectos\port_lac_pc\UnityRecomp
".venv\Scripts\python.exe" -I tools\run_test.py LAC --seconds 45 --args "-force-vulkan -screen-fullscreen 0 -screen-width 1280 -screen-height 720" --prints 5 --foreground > C:\Users\Admin\Documents\proyectos\port_lac_pc\logs\run_test.log 2>&1
exit /b %ERRORLEVEL%
