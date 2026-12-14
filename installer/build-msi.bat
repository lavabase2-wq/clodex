@echo off
rem Construit dist\Clodex-<version>-x64.msi à partir de Clodex.exe (lancez build.bat avant).
rem Prérequis : WiX Toolset 3.14 (winget install WiXToolset.WiXToolset).
setlocal
cd /d "%~dp0"
set VERSION=1.0.0
set REPO=https://github.com/%CLODEX_REPO%
if "%CLODEX_REPO%"=="" set REPO=https://github.com
if not exist "..\Clodex.exe" ( echo Clodex.exe introuvable : lancez build.bat d'abord. & exit /b 1 )
set WIX=%WIX%
if "%WIX%"=="" set WIX=%ProgramFiles(x86)%\WiX Toolset v3.14\
if not exist "%WIX%bin\candle.exe" ( echo WiX Toolset 3.14 introuvable. & exit /b 1 )
if not exist "..\dist" mkdir "..\dist"
"%WIX%bin\candle.exe" -nologo -arch x64 -dRepoUrl=%REPO% -ext WixUIExtension -ext WixUtilExtension -out "..\build\Clodex.wixobj" Clodex.wxs || exit /b 1
"%WIX%bin\light.exe" -nologo -ext WixUIExtension -ext WixUtilExtension -cultures:fr-FR -sice:ICE91 -out "..\dist\Clodex-%VERSION%-x64.msi" "..\build\Clodex.wixobj" || exit /b 1
echo OK : dist\Clodex-%VERSION%-x64.msi
