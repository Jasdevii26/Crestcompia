@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem Builds gift_info.dll on Windows with LLVM's clang-cl (the compiler Set up uses) from a Visual Studio developer prompt:
rem   mods\gift-info\build.cmd [output folder, default mods\gift-info\out]
setlocal
set "HERE=%~dp0"
set "REPO=%HERE%..\.."
set "OUT=%~1"
if "%OUT%"=="" set "OUT=%HERE%out"
if not exist "%OUT%\gift-info\exefs" mkdir "%OUT%\gift-info\exefs"
clang-cl /nologo /O2 /MT /LD /W3 /D_CRT_SECURE_NO_WARNINGS /imsvc "%REPO%\runtime\include" /imsvc "%REPO%\recomp\include" ^
    "%HERE%gift_info.c" /Fo"%OUT%\\" /Fe"%OUT%\gift-info\exefs\gift_info.dll" /link /NOIMPLIB /NOEXP || exit /b 1
echo built %OUT%\gift-info\exefs\gift_info.dll
