@echo off
rem Usage: run.bat [build|assets|test|play|editor]   (default: build, then play)
setlocal
rem The Epic Games Launcher installs in Program Files by default, but can also use the user folder.
if "%UE_ROOT%"=="" if exist "%ProgramFiles%\Epic Games\UE_5.9\Engine" set "UE_ROOT=%ProgramFiles%\Epic Games\UE_5.9"
if "%UE_ROOT%"=="" if exist "%USERPROFILE%\Epic Games\UE_5.9\Engine" set "UE_ROOT=%USERPROFILE%\Epic Games\UE_5.9"
if "%UE_ROOT%"=="" set "UE_ROOT=%ProgramFiles%\Epic Games\UE_5.9"
set "DIR=%~dp0"
set "PROJECT=%DIR%TunnelRescue.uproject"
set "EDITOR=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
set "CMD_EXE=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "ACTION=%~1"
if "%ACTION%"=="" set "ACTION=play"

if not exist "%EDITOR%" (
	echo Unreal Engine niet gevonden in "%UE_ROOT%". Zet UE_ROOT op de map van UE_5.9.
	exit /b 1
)

if /i "%ACTION%"=="assets" goto assets
if /i not "%ACTION%"=="build" if /i not "%ACTION%"=="test" if /i not "%ACTION%"=="play" if /i not "%ACTION%"=="editor" goto usage

rem Always build: it takes only seconds when nothing changed, for example after a git pull.
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" TunnelRescueEditor Win64 Development -project="%PROJECT%" -waitmutex
if errorlevel 1 exit /b 1

if /i "%ACTION%"=="build" exit /b 0
if /i "%ACTION%"=="test" goto test
if /i "%ACTION%"=="editor" goto editor

start "" "%EDITOR%" "%PROJECT%" -game -windowed -ResX=1280 -ResY=720 -nosplash
exit /b 0

:editor
start "" "%EDITOR%" "%PROJECT%"
exit /b 0

:test
"%CMD_EXE%" "%PROJECT%" -ExecCmds="Automation RunTests TunnelRescue; Quit" -unattended -nullrhi -nosplash -stdout
exit /b %errorlevel%

:assets
rem Only needed after changing the textures or materials; requires Python 3.
python "%DIR%Scripts\make_textures.py"
if errorlevel 1 exit /b 1
"%CMD_EXE%" "%PROJECT%" -run=pythonscript -script="%DIR%Scripts\make_assets.py" -AllowCommandletRendering -unattended -nosplash
exit /b %errorlevel%

:usage
echo Usage: run.bat [build^|assets^|test^|play^|editor]
exit /b 1
