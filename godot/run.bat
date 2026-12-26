@echo off
rem Starts the Godot version. Set GODOT to your Godot 4.8 executable, or keep the default path.
rem   run.bat              title screen, fullscreen
rem   run.bat 3            start at sector 3
rem   run.bat window [3]   in a window instead of fullscreen
rem   run.bat test         run the tests headless
rem   run.bat edit         open the project in the editor
setlocal
if "%GODOT%"=="" set "GODOT=D:\godot\4.8\Godot_v4.8-stable_win64.exe"
if not exist "%GODOT%" (
	echo Godot niet gevonden: %GODOT%
	echo Zet GODOT op het pad van Godot 4.8, bijvoorbeeld: set GODOT=C:\Godot\Godot_v4.8-stable_win64.exe
	exit /b 1
)
set "CONSOLE=%GODOT:.exe=_console.exe%"
if not exist "%CONSOLE%" set "CONSOLE=%GODOT%"
cd /d "%~dp0"

if /i "%~1"=="test" (
	"%CONSOLE%" --headless --path . --script res://tests/test_rules.gd || exit /b 1
	"%CONSOLE%" --headless --path . --script res://tests/test_game.gd || exit /b 1
	exit /b 0
)
if /i "%~1"=="edit" (
	start "" "%GODOT%" --editor --path .
	exit /b 0
)
set "MODE="
if /i "%~1"=="window" (
	set "MODE=--windowed"
	shift
)
if not exist ".godot" "%CONSOLE%" --headless --path . --import >nul 2>&1
if "%~1"=="" (
	start "" "%GODOT%" --path . %MODE%
) else (
	start "" "%GODOT%" --path . %MODE% -- --level %~1
)
