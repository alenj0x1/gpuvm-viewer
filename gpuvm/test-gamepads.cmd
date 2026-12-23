@echo off
rem Builds and runs gpuvm\tests\gamepads_test.cpp with this repo's SDL and Qt.
setlocal
set "QT=C:\Qt\6.12.0\msvc2022_64"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set "VSROOT=%%i"
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
cd /d "%~dp0.."
set "OUT=build\test-gamepads"
if not exist %OUT% mkdir %OUT%
cl /nologo /std:c++17 /Zc:__cplusplus /permissive- /EHsc /MD /W3 /DSDL_MAIN_HANDLED /DUNICODE /Iapp /Ilibs\windows\include\x64 /Ilibs\windows\include\x64\SDL2 /I"%QT%\include" /I"%QT%\include\QtCore" ^
  /Fo%OUT%\ /Fe%OUT%\gamepads.exe gpuvm\tests\gamepads_test.cpp app\gpuvm\gamepads.cpp ^
  /link /LIBPATH:libs\windows\lib\x64 SDL2.lib "%QT%\lib\Qt6Core.lib" || exit /b 1
copy /y libs\windows\lib\x64\SDL*.dll %OUT% >nul
copy /y "%QT%\bin\Qt6Core.dll" %OUT% >nul
%OUT%\gamepads.exe
