@echo off
rem Compile Clodex.exe (Release) avec MSVC + CMake + Ninja.
setlocal enabledelayedexpansion
set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
  for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
)
if not defined VCVARS (
  for %%r in ("%ProgramFiles%" "%ProgramFiles(x86)%") do (
    for /d %%y in ("%%~r\Microsoft Visual Studio\*") do (
      for /d %%e in ("%%~y\*") do (
        if exist "%%~e\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%~e\VC\Auxiliary\Build\vcvars64.bat"
      )
    )
  )
)
if not defined VCVARS (
  echo Visual Studio Build Tools introuvables : installez la charge de travail "Developpement Desktop en C++".
  exit /b 1
)
call "%VCVARS%" >nul || exit /b 1
cd /d "%~dp0"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build || exit /b 1
copy /y build\Clodex.exe Clodex.exe >nul
echo.
echo OK : %~dp0Clodex.exe
