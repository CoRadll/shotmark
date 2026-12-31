@echo off
rem ---------------------------------------------------------------------------
rem package.bat - build Release, run tests, and assemble the distribution zip.
rem
rem Output: dist\shotmark-v<version>-win64.zip
rem   containing shotmark\shotmark.exe and shotmark\README.md.
rem The exe links the C runtime statically (see CMakeLists.txt), so the zip
rem needs no VC redistributable. Run it from any terminal: vcvars is called here.
rem ---------------------------------------------------------------------------
setlocal

set VERSION=0.1.0

call "D:\Visual studio\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
    echo [ERROR] vcvars64.bat not found or failed
    goto :fail
)

rem Go to the directory containing this script, so package.bat works from anywhere.
cd /d "%~dp0"

echo [1/4] configure release...
cmake --preset release
if errorlevel 1 goto :fail

echo [2/4] build release...
cmake --build --preset release
if errorlevel 1 goto :fail

echo [3/4] run tests...
build\release\shotmark_tests.exe
if errorlevel 1 goto :fail

echo [4/4] stage files and zip...
set STAGE=build\release\package\shotmark
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%" || goto :fail
copy /y "build\release\shotmark.exe" "%STAGE%\shotmark.exe" >nul || goto :fail
copy /y "README.md" "%STAGE%\README.md" >nul || goto :fail

if not exist dist mkdir dist
powershell -NoProfile -Command "Compress-Archive -Path '%STAGE%' -DestinationPath 'dist\shotmark-v%VERSION%-win64.zip' -Force"
if errorlevel 1 goto :fail

echo.
echo [OK] package created: dist\shotmark-v%VERSION%-win64.zip
exit /b 0

:fail
echo [ERROR] package failed
exit /b 1
