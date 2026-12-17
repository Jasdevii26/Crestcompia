@echo off
rem Builds romfs_ext\GameData\Reliance.bin.ips in this folder from YOUR OWN game file (recruitment requirements -80%%).
rem Double-click it, or drag your Reliance.bin onto it. Uses the Python that comes with the Eshmel Weave / Crest package.
setlocal
rem (mods\ in another game folder: no package Python next to it, so the Python launcher "py", then "python" on PATH)
set "PY=%~dp0..\..\tools\python\python.exe"
set "PYARG="
if exist "%PY%" goto run
where py >nul 2>nul && (set "PY=py" & set "PYARG=-3") && goto run
set "PY=python"
:run
"%PY%" %PYARG% -I "%~dp0build_patch.py" %*
if errorlevel 1 goto failed
echo Done. The mod is ready: start the game, no Set up needed.
goto end
:failed
echo The patch was not built. See the message above.
:end
pause
