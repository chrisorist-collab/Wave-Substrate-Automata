@echo off
setlocal
cd /d "%~dp0"
if not "%~1"=="" set "GODOT4=%~1"
if not defined GODOT4 for %%G in (godot4.exe godot.exe) do if not "%%~$PATH:G"=="" set "GODOT4=%%~$PATH:G"
if not defined GODOT4 for %%G in ("D:\GameDev\Tools\Godot_v4.*-stable_win64.exe") do if exist "%%~fG" set "GODOT4=%%~fG"
if not exist "%GODOT4%" (
  echo Drop the Godot 4.4+ executable on Play.cmd or set GODOT4 to its absolute path.
  pause
  exit /b 1
)
if not exist ".godot\extension_list.cfg" (
  start "" /wait "%GODOT4%" --headless --path "%CD%" --import
  if errorlevel 1 exit /b 1
)
start "" "%GODOT4%" --path "%CD%"
