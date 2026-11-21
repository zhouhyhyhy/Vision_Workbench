@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set "QT_PREFIX=D:\qt\Qt5.14.2\5.14.2\msvc2017_64"
if not exist "%QT_PREFIX%\lib\cmake\Qt5\Qt5Config.cmake" (
    echo [error] Qt 5.14.2 not found: %QT_PREFIX%
    exit /b 1
)

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "CMAKE_EXE=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE_EXE%" if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -find "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"`) do set "CMAKE_EXE=%%i"
)
if not exist "%CMAKE_EXE%" (
    where cmake >nul 2>&1
    if errorlevel 1 (
        echo [error] cmake.exe not found.
        exit /b 1
    )
    set "CMAKE_EXE=cmake"
)

set "GENERATOR=Visual Studio 18 2026"
set "BUILD_DIR=%~dp0build"

if exist "%BUILD_DIR%\CMakeCache.txt" (
    findstr /C:"CMAKE_GENERATOR:INTERNAL=%GENERATOR%" "%BUILD_DIR%\CMakeCache.txt" >nul
    if errorlevel 1 (
        echo [info] Previous build dir is not a VS solution. Recreating...
        rmdir /s /q "%BUILD_DIR%"
    )
)

echo [info] Qt:        %QT_PREFIX%
echo [info] CMake:     %CMAKE_EXE%
echo [info] Generator: %GENERATOR% x64

"%CMAKE_EXE%" -S "%~dp0." -B "%BUILD_DIR%" -G "%GENERATOR%" -A x64 -DCMAKE_PREFIX_PATH="%QT_PREFIX%"
if errorlevel 1 exit /b 1

set "SLN="
if exist "%BUILD_DIR%\vision-workbench.sln" set "SLN=%BUILD_DIR%\vision-workbench.sln"
if exist "%BUILD_DIR%\vision-workbench.slnx" set "SLN=%BUILD_DIR%\vision-workbench.slnx"
if not defined SLN (
    echo [error] Visual Studio solution was not generated in %BUILD_DIR%
    exit /b 1
)

echo [ok] %SLN%
exit /b 0
