@echo off
rem Builds romfs_ext\GameData\Reliance.bin.ips in this folder from YOUR OWN game file (recruitment requirements -80%%).
rem Double-click it, or drag your Reliance.bin onto it. Uses the Python that comes with the Eshmel Weave / Crest package.
setlocal
set "PY=%~dp0..\..\tools\python\python.exe"
if not exist "%PY%" set "PY=python"
"%PY%" -I "%~dp0build_patch.py" %*
if errorlevel 1 goto failed
echo Done. The mod is ready: start the game, no Set up needed.
goto end
:failed
echo The patch was not built. See the message above.
:end
pause
