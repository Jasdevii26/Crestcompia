@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem Builds growth_info.dll on Windows with LLVM's clang-cl (the compiler Set up uses) from a Visual Studio developer prompt:
rem   mods\growth-info\build.cmd [output folder, default mods\growth-info\out]
setlocal
set "HERE=%~dp0"
set "REPO=%HERE%..\.."
set "OUT=%~1"
if "%OUT%"=="" set "OUT=%HERE%out"
if not exist "%OUT%\growth-info\exefs" mkdir "%OUT%\growth-info\exefs"
clang-cl /nologo /O2 /MT /LD /W3 /D_CRT_SECURE_NO_WARNINGS /imsvc "%REPO%\runtime\include" /imsvc "%REPO%\recomp\include" ^
    "%HERE%growth_info.c" /Fo"%OUT%\\" /Fe"%OUT%\growth-info\exefs\growth_info.dll" /link /NOIMPLIB /NOEXP || exit /b 1
copy /y "%HERE%growth_info.sites" "%OUT%\growth-info\exefs\growth_info.sites" >nul || exit /b 1
echo built %OUT%\growth-info\exefs\growth_info.dll (+ growth_info.sites)
