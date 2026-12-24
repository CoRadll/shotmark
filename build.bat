@echo off
rem ---------------------------------------------------------------------------
rem build.bat - configure and build this project with MSVC + Ninja.
rem
rem Kept as a script because vcvars64.bat must run in the same shell as cmake:
rem it puts cl.exe, link.exe and the Windows SDK on PATH. Without it, CMake
rem cannot find the compiler and linking fails with LNK1104 (cannot open
rem kernel32.lib).
rem
rem The path below is this machine's VS 2022 install. Change it on another box.
rem ---------------------------------------------------------------------------
setlocal

call "D:\Visual studio\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
    echo [ERROR] vcvars64.bat not found or failed
    goto :end
)

rem Go to the directory containing this script, so build.bat works from anywhere.
cd /d "%~dp0"

if /i "%~1"=="clean" (
    echo [clean] removing build directory...
    if exist build rmdir /s /q build
)

echo [1/2] configure...
cmake --preset debug
if errorlevel 1 (
    echo [ERROR] configure failed
    goto :end
)

echo [2/2] build...
cmake --build --preset debug
if errorlevel 1 (
    echo [ERROR] build failed
    goto :end
)

echo.
echo [OK] build complete

if /i "%~1"=="test" (
    echo.
    echo === running tests ===
    build\debug\shotmark_tests.exe
    if errorlevel 1 (
        echo [ERROR] tests failed
        goto :end
    )
)

:end
rem No "pause" here on purpose: pause waits for a keypress, which hangs every
rem non-interactive caller (CI, scripts, agents). Run it from an open terminal
rem if you want to read the output. exit /b propagates the error code upward.
exit /b %errorlevel%
