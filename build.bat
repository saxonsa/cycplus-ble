@echo off
setlocal

set QT=D:\qt\6.11.0\msvc2022_64
set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat

set BUILD_DIR=%~dp0build
set BIN_DIR=%~dp0bin
mkdir "%BUILD_DIR%" 2>nul
mkdir "%BIN_DIR%" 2>nul

call "%VCVARS%" x64
if errorlevel 1 (
    echo [FAIL] vcvarsall.bat not found
    exit /b 1
)

set PATH=%QT%\bin;%PATH%

cd /d "%BUILD_DIR%"
"%QT%\bin\qmake.exe" "%~dp0CycplusBLE.pro" CONFIG+=release
if errorlevel 1 (
    echo [FAIL] qmake failed
    exit /b 1
)

nmake release
if errorlevel 1 (
    echo [FAIL] nmake failed
    exit /b 1
)

echo.
echo [OK] Build succeeded: %BIN_DIR%\CycplusBLE.exe
endlocal
