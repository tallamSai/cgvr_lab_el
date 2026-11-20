@echo off
setlocal
cd /d "%~dp0"
set "config=%~1"
if "%config%"=="" set "config=Release"
if /i not "%config%"=="Release" if /i not "%config%"=="Debug" exit /b 2
if not exist "build\tmp" mkdir "build\tmp"
set "TEMP=%CD%\build\tmp"
set "TMP=%TEMP%"
set "PYTHONDONTWRITEBYTECODE=1"
for /f "delims=" %%I in ('call "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "vsdir=%%I"
if not defined vsdir exit /b 1
call "%vsdir%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "cmake=%vsdir%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "ninja=%vsdir%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if not defined REALITY_PYTHON set "REALITY_PYTHON=%LocalAppData%\Microsoft\WindowsApps\PythonSoftwareFoundation.Python.3.12_qbz5n2kfra8p0\python.exe"
"%REALITY_PYTHON%" -B -c "import sys, jinja2; assert sys.version_info[:2] == (3,12)" || exit /b 1
"%cmake%" -S "." -B "build" -G "Ninja Multi-Config" "-DCMAKE_MAKE_PROGRAM=%ninja%" "-DPython3_EXECUTABLE=%REALITY_PYTHON%" "-DCMAKE_CONFIGURATION_TYPES=Debug;Release" || exit /b 1
"%cmake%" --build "build" --config "%config%" --parallel 6
exit /b %errorlevel%
