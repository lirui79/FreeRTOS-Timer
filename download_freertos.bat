@echo off
REM ============================================================================
REM download_freertos.bat - Download FreeRTOS-Kernel v11.3.0 (Windows)
REM ============================================================================

setlocal enabledelayedexpansion

set FREERTOS_DIR=FreeRTOS-Kernel
set FREERTOS_VERSION=V11.3.0
set FREERTOS_URL=https://github.com/FreeRTOS/FreeRTOS-Kernel.git

echo ============================================
echo  Downloading FreeRTOS-Kernel %FREERTOS_VERSION%
echo ============================================
echo.

if exist "%FREERTOS_DIR%" (
    echo [INFO] '%FREERTOS_DIR%' already exists.
    echo [INFO] Checking version...
    cd "%FREERTOS_DIR%"
    for /f "delims=" %%i in ('git describe --tags --exact-match 2^>nul') do set CURRENT_TAG=%%i
    if "!CURRENT_TAG!"=="%FREERTOS_VERSION%" (
        echo [OK] Already at version %FREERTOS_VERSION%.
        cd ..
        goto :done
    )
    echo [INFO] Updating to %FREERTOS_VERSION%...
    git fetch --tags
    git checkout "%FREERTOS_VERSION%"
    cd ..
    echo [OK] Updated to %FREERTOS_VERSION%.
    goto :done
)

echo [INFO] Cloning FreeRTOS-Kernel %FREERTOS_VERSION%...
git clone "%FREERTOS_URL%" --branch "%FREERTOS_VERSION%" --depth 1 "%FREERTOS_DIR%"

:done
echo.
echo ============================================
echo  FreeRTOS-Kernel %FREERTOS_VERSION% ready!
echo ============================================
echo.
echo Next steps:
echo   1. Install toolchain: aarch64-none-elf-gcc
echo   2. Build: make all
echo   3. Run: make run
echo.
endlocal
