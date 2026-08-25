@echo off
setlocal
cd /d "%~dp0"
set "DLL=build\Release\NppAlign.dll"
if not exist "%DLL%" (
  echo ERROR: %DLL% not found. Run build.bat first.
  exit /b 1
)

set "NPP_DIR=%~1"
if "%NPP_DIR%"=="" set "NPP_DIR=%ProgramFiles%\Notepad++"
if not exist "%NPP_DIR%\notepad++.exe" (
  echo ERROR: Notepad++ not found at:
  echo   %NPP_DIR%
  echo.
  echo Usage:
  echo   install.bat "C:\path\to\Notepad++"
  exit /b 1
)

set "DEST=%NPP_DIR%\plugins\NppAlign"
if not exist "%DEST%" mkdir "%DEST%"
if errorlevel 1 (
  echo ERROR: Cannot create %DEST%
  echo Run this script as Administrator if Notepad++ is under Program Files.
  exit /b 1
)
copy /Y "%DLL%" "%DEST%\NppAlign.dll" >nul
if errorlevel 1 exit /b 1

echo Installed:
echo   %DEST%\NppAlign.dll
echo Restart Notepad++ to load the plugin.
endlocal
