@echo off
rem Builds Runny.exe with MSVC. Usage: build.bat [x64^|x86]   (default x64)
setlocal
cd /d "%~dp0"
set ARCH=%1
if "%ARCH%"=="" set ARCH=x64

set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat
if not exist "%VCVARS%" set VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat
call "%VCVARS%" %ARCH% >nul 2>&1
where cl >nul 2>&1 || (echo cl.exe not found - install the MSVC Build Tools & exit /b 1)

set OUT=bin\%ARCH%
set OBJ=obj\%ARCH%
if not exist %OUT% mkdir %OUT%
if not exist %OBJ% mkdir %OBJ%

set CFLAGS=/nologo /std:c17 /utf-8 /O2 /Oi /GL /W4 /WX /MT /GS /sdl /guard:cf /Qspectre /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_DEPRECATE
set LFLAGS=/nologo /LTCG /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /GUARD:CF /OPT:REF /OPT:ICF /INCREMENTAL:NO
if "%ARCH%"=="x64" set LFLAGS=%LFLAGS% /HIGHENTROPYVA /CETCOMPAT
if "%ARCH%"=="x86" set LFLAGS=%LFLAGS% /SAFESEH
set LIBS=user32.lib gdi32.lib winmm.lib dwmapi.lib shell32.lib ole32.lib

rc /nologo /fo %OBJ%\runny.res res\runny.rc || exit /b 1
cl %CFLAGS% /Fo%OBJ%\ /c src\main.c src\game.c src\render.c src\ui.c src\art.c src\audio.c src\save.c src\input.c || exit /b 1
link %LFLAGS% /OUT:%OUT%\Runny.exe %OBJ%\*.obj %OBJ%\runny.res %LIBS% || exit /b 1
echo Built %OUT%\Runny.exe
