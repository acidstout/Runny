@echo off
rem Renders assets\audio from the Windows chip synthesizer. Needs the MSVC Build Tools and ffmpeg.
rem Run from the repository root: tools\render_audio.bat
setlocal
where cl >nul 2>&1 || for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
set T=%TEMP%\runny_audio
if not exist "%T%" mkdir "%T%"
cl /nologo /O2 /W4 /std:c17 /DUNICODE /D_UNICODE /I win32\src /Fe"%T%\render_audio.exe" /Fo"%T%\\" tools\render_audio.c winmm.lib user32.lib >nul || exit /b 1
"%T%\render_audio.exe" || exit /b 1
rem the loop as Ogg Vorbis (mono, 22.05 kHz) for flame_audio
ffmpeg -hide_banner -loglevel error -y -i pocket_parade.wav -c:a libvorbis -q:a 4 assets\audio\pocket_parade.ogg || exit /b 1
del pocket_parade.wav
echo done
