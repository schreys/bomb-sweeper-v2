@echo off
rem Usage: build.bat [build|run|test|debug|package|install|clean]   (default: build, then run)
setlocal enabledelayedexpansion
set "DIR=%~dp0"
set "OUT=%DIR%out"
set "GEN=%OUT%\gen"
set "ACTION=%~1"
if "%ACTION%"=="" set "ACTION=run"

if /i "%ACTION%"=="clean" (
	if exist "%OUT%" rmdir /s /q "%OUT%"
	exit /b 0
)
set "VALID="
for %%A in (build run test debug package install) do if /i "%ACTION%"=="%%A" set "VALID=1"
if not defined VALID (
	echo Usage: build.bat [build^|run^|test^|debug^|package^|install^|clean]
	exit /b 1
)

rem The GDK installer sets GameDKCoreLatest machine-wide; read it from the registry when this shell started earlier.
if "%GameDKCoreLatest%"=="" (
	for /f "skip=2 tokens=2,*" %%A in ('reg query "HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Environment" /v GameDKCoreLatest 2^>nul') do set "GameDKCoreLatest=%%B"
)
set "GDK=%GameDKCoreLatest%windows"
if not exist "%GDK%\include\XGameRuntime.h" (
	echo Microsoft GDK niet gevonden. Installeer hem met: winget install Microsoft.Gaming.GDK
	exit /b 1
)

rem Newest Visual Studio with the C++ tools.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%I"
if not exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" (
	echo Visual Studio met C++ niet gevonden.
	exit /b 1
)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1 || exit /b 1

if not exist "%GEN%" mkdir "%GEN%"
set "CFLAGS=/nologo /std:c++20 /EHsc /W4 /permissive- /MP /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /I"%GDK%\include" /I"%GEN%" /Fo"%GEN%/""
if /i "%ACTION%"=="debug" (
	set "CFLAGS=!CFLAGS! /Od /Zi /MDd /D_DEBUG"
) else (
	rem Static C++ runtime: the package then needs no Visual C++ runtime dependency.
	set "CFLAGS=!CFLAGS! /O2 /MT /DNDEBUG"
)

if /i "%ACTION%"=="test" (
	cl %CFLAGS% "%DIR%src\Rules.cpp" "%DIR%src\RulesTest.cpp" /Fe"%OUT%\RulesTest.exe" /link /SUBSYSTEM:CONSOLE >nul || exit /b 1
	"%OUT%\RulesTest.exe"
	exit /b !errorlevel!
)

rem Shaders are compiled to headers that the renderer includes.
dxc -nologo -T vs_6_0 -E VS -Fh "%GEN%\SceneVS.h" -Vn g_SceneVS "%DIR%shaders\Scene.hlsl" >nul || exit /b 1
dxc -nologo -T ps_6_0 -E PS -Fh "%GEN%\ScenePS.h" -Vn g_ScenePS "%DIR%shaders\Scene.hlsl" >nul || exit /b 1

cl %CFLAGS% "%DIR%src\Main.cpp" "%DIR%src\Game.cpp" "%DIR%src\Rules.cpp" "%DIR%src\Renderer.cpp" "%DIR%src\Draw.cpp" "%DIR%src\Input.cpp" "%DIR%src\Audio.cpp" ^
	/Fe"%OUT%\TunnelRescue.exe" /link /SUBSYSTEM:WINDOWS /LIBPATH:"%GDK%\lib\x64" ^
	xgameruntime.lib GameInput.lib xinput.lib d3d12.lib dxgi.lib user32.lib advapi32.lib ole32.lib xaudio2.lib || exit /b 1

rem Loose-file layout next to the executable, as the GDK expects it.
copy /y "%DIR%MicrosoftGame.config" "%OUT%\" >nul
copy /y "%DIR%assets\*.png" "%OUT%\" >nul

if /i "%ACTION%"=="build" exit /b 0
if /i "%ACTION%"=="run" goto run
if /i "%ACTION%"=="debug" goto run

rem Package as .msixvc for the Xbox PC app: a clean folder with only the game files, then makepkg.
set "MAKEPKG=%ProgramFiles(x86)%\Microsoft GDK\bin\makepkg.exe"
set "WDAPP=%ProgramFiles(x86)%\Microsoft GDK\bin\wdapp.exe"
set "LAYOUT=%OUT%\layout"
set "PACKAGE=%OUT%\package"
if exist "%LAYOUT%" rmdir /s /q "%LAYOUT%"
if exist "%PACKAGE%" rmdir /s /q "%PACKAGE%"
mkdir "%LAYOUT%" "%PACKAGE%"
copy /y "%OUT%\TunnelRescue.exe" "%LAYOUT%\" >nul
copy /y "%DIR%MicrosoftGame.config" "%LAYOUT%\" >nul
copy /y "%DIR%assets\*.png" "%LAYOUT%\" >nul
"%MAKEPKG%" genmap /f "%OUT%\layout.xml" /d "%LAYOUT%" || exit /b 1
rem Test encryption with the well-known key: fine on this PC, never share these packages.
"%MAKEPKG%" pack /f "%OUT%\layout.xml" /d "%LAYOUT%" /pc /pd "%PACKAGE%" || exit /b 1
set "MSIXVC="
for %%F in ("%PACKAGE%\*.msixvc") do set "MSIXVC=%%F"
if not defined MSIXVC (
	echo Geen .msixvc gemaakt.
	exit /b 1
)
echo Pakket: %MSIXVC%
if /i "%ACTION%"=="package" exit /b 0

rem Install it like the Xbox app would (needs Developer Mode); it then appears in the Start menu.
"%WDAPP%" install "%MSIXVC%"
exit /b %errorlevel%

:run
start "" "%OUT%\TunnelRescue.exe"
exit /b 0
