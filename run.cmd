@echo off
rem Pipeline wrapper (build/translate/etc). Runs at BelowNormal priority so
rem background compilers leave headroom for Proton VPN and foreground apps
rem without starving the build (Idle would slow it down too much).
call "%~dp0env.cmd"
start "" /belownormal /b /wait /d "%~dp0UnityRecomp" cmd /c "call dur.bat %*"
exit /b %ERRORLEVEL%
