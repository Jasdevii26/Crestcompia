@echo off
rem Builds romfs_ext\GameData\Reliance.bin.ips in this folder from YOUR OWN game file (recruitment requirements -80%%).
rem Double-click it, or drag your Reliance.bin onto it. Uses the Python that comes with the Eshmel Weave / Crest package.
setlocal
set "HERE=%~dp0"
set "PY=%HERE%..\..\tools\python\python.exe"
if not exist "%PY%" set "PY=python"
set "SRC=%~1"
if "%SRC%"=="" set "SRC=%HERE%..\..\nup_dump\base\romfs\GameData\Reliance.bin"
if not exist "%SRC%" (
  echo Reliance.bin was not found at:
  echo   %SRC%
  echo Drag your game's romfs\GameData\Reliance.bin onto make_ips.cmd ^(the RomFS folder set in Crest.ini, [fs] romfs^).
  pause
  exit /b 1
)
"%PY%" "%HERE%make_ips.py" "%SRC%"
if errorlevel 1 (
  echo The patch was not built. See the message above.
) else (
  echo Done. The mod is ready: start the game ^(no Set up needed^).
)
pause
