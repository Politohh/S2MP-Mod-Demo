@echo off
setlocal
cd /d "%~dp0.."
if defined VSCMD_VER goto build
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "S2MP_VS=%%I"
if not defined S2MP_VS exit /b 1
call "%S2MP_VS%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
:build
if not exist obj mkdir obj
if not exist bin\Release mkdir bin\Release
cl /nologo /utf-8 /EHsc /std:c++20 /O2 /MT /I src launcher\GamePassLauncher.cpp /Fo:obj\GamePassLauncher.obj /Fe:bin\Release\S2MP-GamePass.exe /link /SUBSYSTEM:WINDOWS user32.lib shell32.lib
exit /b %errorlevel%
