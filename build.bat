@echo off
rem Builds SceneDirector.asi. Needs Visual Studio or the free "Build Tools for Visual Studio" with "Desktop development with C++".
cd /d "%~dp0"
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" echo Visual Studio was not found & exit /b 2
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo The C++ tools of Visual Studio were not found & exit /b 2
call "%VS%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 2
if not exist build mkdir build
cl /nologo /std:c++17 /O2 /EHsc /W3 /MT /LD /D_CRT_SECURE_NO_WARNINGS src\plugin.cpp /Fo:build\ /Fe:build\SceneDirector.asi /link /MACHINE:X86 /Brepro d3d9.lib user32.lib || exit /b 1
echo Done: build\SceneDirector.asi
