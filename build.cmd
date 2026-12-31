@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if not exist vendor\lib mkdir vendor\lib
if not exist out mkdir out
set "opt="
set "target=PlayerQV"
if /I "%~1"=="test" (
  set "opt=/DPLAYERQV_TEST"
  set "target=PlayerQVTest"
)
powershell.exe -NoProfile -File embed.ps1 || exit /b 1
cl /nologo %opt% /c /EHsc /std:c++17 /utf-8 /O1 /Gy /MD /W3 /Foout\platform.obj platform.cpp || exit /b 1
lib /nologo /out:vendor\lib\platform.lib out\platform.obj || exit /b 1
set BLOOD_CPU=x86-64
blood check || exit /b 1
blood build --opt z -o out\%target%.exe || exit /b 1


rc /nologo /fo out\version.res version.rc || exit /b 1
cl /nologo /O1 /EHsc /std:c++17 /Foout\stamp.obj /Feout\stamp.exe stamp.cpp out\version.res gdiplus.lib ole32.lib || exit /b 1
out\stamp.exe out\%target%.exe || exit /b 1
