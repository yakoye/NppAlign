@echo off
setlocal
cd /d "%~dp0"

echo === NppAlign v0.1.1-rc4 tests ===
where cmake >nul 2>nul
if errorlevel 1 (
  echo ERROR: cmake not found in PATH.
  exit /b 1
)

cmake -S . -B build-test -A x64 -DNPPALIGN_BUILD_TESTS=ON
if errorlevel 1 exit /b 1

cmake --build build-test --config Release
if errorlevel 1 exit /b 1

ctest --test-dir build-test -C Release --output-on-failure
if errorlevel 1 exit /b 1

echo.
echo All NppAlign tests passed.
endlocal
