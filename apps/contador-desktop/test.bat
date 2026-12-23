@echo off
setlocal EnableExtensions

where cl >nul 2>&1
if not errorlevel 1 goto :have_cl

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :no_cl

set "VSDIR="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto :no_cl
if not exist "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" goto :no_cl
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
goto :have_cl

:no_cl
echo Could not find cl.exe nor vcvars64.bat.
exit /b 1

:have_cl
set BUILD_DIR=.\BUILD.out
if not exist %BUILD_DIR% mkdir %BUILD_DIR%

cl /nologo /std:c++17 /W4 /wd4505 /wd4456 /D_CRT_SECURE_NO_WARNINGS /utf-8 /FC /Zi /Od /INCREMENTAL:no /Fd:%BUILD_DIR%\base_test.pdb /Fo:%BUILD_DIR%\ /Fe:%BUILD_DIR%\base_test.exe tests\base_test.cpp
set "BUILD_EXIT=%ERRORLEVEL%"
if %BUILD_EXIT% neq 0 (
    echo base_test build failed... exiting
    exit /b %BUILD_EXIT%
)

%BUILD_DIR%\base_test.exe
set "BASE_TEST_EXIT=%ERRORLEVEL%"

cl /nologo /std:c++17 /W4 /wd4505 /wd4456 /D_CRT_SECURE_NO_WARNINGS /utf-8 /FC /Zi /Od /INCREMENTAL:no /Fd:%BUILD_DIR%\contador_test.pdb /Fo:%BUILD_DIR%\ /Fe:%BUILD_DIR%\contador_test.exe tests\contador_test.cpp
set "BUILD_EXIT=%ERRORLEVEL%"
if %BUILD_EXIT% neq 0 (
    echo contador_test build failed... exiting
    exit /b %BUILD_EXIT%
)

%BUILD_DIR%\contador_test.exe
set "CONTADOR_TEST_EXIT=%ERRORLEVEL%"

if not "%BASE_TEST_EXIT%"=="0" exit /b %BASE_TEST_EXIT%
exit /b %CONTADOR_TEST_EXIT%
