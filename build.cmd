@echo off
setlocal
cd /d "%~dp0"
if not "%VSCMD_ARG_TGT_ARCH%"=="x86" (
  for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
  if not defined VSROOT if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars32.bat" set "VSROOT=%ProgramFiles(x86)%\Microsoft Visual Studio\2019\BuildTools"
  if not defined VSROOT exit /b 1
)
if defined VSROOT call "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat" >nul
if not "%VSCMD_ARG_TGT_ARCH%"=="x86" exit /b 1
if not exist build mkdir build
pushd build
set "LIBS=user32.lib gdi32.lib comctl32.lib bcrypt.lib dxguid.lib uuid.lib"
cl /nologo /std:c++17 /O2 /MT /GS /W4 /utf-8 /EHsc /LD ../src/compat.cpp /Fe:ddraw.dll /link /DEF:../src/ddraw.def /DYNAMICBASE /NXCOMPAT /Brepro %LIBS%
if errorlevel 1 exit /b 1
if /I "%1"=="test" (
  cl /nologo /std:c++17 /W4 /MT /EHsc /utf-8 ../tests/check.cpp /Fe:check.exe /link %LIBS%
  if errorlevel 1 exit /b 1
  check.exe
  if errorlevel 1 exit /b 1
  if not exist fixture mkdir fixture
  if not exist fixture\GAMEDATA.DAT echo Synthetic test marker>fixture\GAMEDATA.DAT
  cl /nologo /std:c++17 /W4 /MT /EHsc /utf-8 ../tests/display.cpp /Fe:fixture\Hwanse2.exe /link %LIBS%
  if errorlevel 1 exit /b 1
  fixture\Hwanse2.exe
)
set "RES=%ERRORLEVEL%"
popd
exit /b %RES%
