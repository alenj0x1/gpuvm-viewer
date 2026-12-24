@echo off
rem GpuVM viewer build: sets up MSVC (Build Tools included) and Qt, then runs upstream's build script.
setlocal
set "QT_BIN=C:\Qt\6.12.0\msvc2022_64\bin"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set "VSROOT=%%i"
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
set "PATH=%QT_BIN%;%PATH%"
cd /d "%~dp0.."
rem The compiler and the linker write the path of the sources and of the .pdb into the programs, the user's folder
rem included: cut it to the part inside this repo.
set "CL=/d1trimfile:%CD%\"
set "_LINK_=/PDBALTPATH:%%_PDB%%"
call scripts\build-arch.bat %1
