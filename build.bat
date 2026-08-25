@echo off
setlocal
cd /d "%~dp0"

echo === NppAlign v0.1.1-rc4 x64 build ===
where cmake >nul 2>nul
if errorlevel 1 (
  echo ERROR: cmake not found in PATH.
  exit /b 1
)

cmake -S . -B build -A x64 -DNPPALIGN_BUILD_TESTS=OFF
if errorlevel 1 exit /b 1

cmake --build build --config Release
if errorlevel 1 exit /b 1

echo.
echo Build complete.
echo DLL: build\Release\NppAlign.dll
endlocal
