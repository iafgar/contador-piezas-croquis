@echo off
setlocal EnableExtensions

set "APP_BUILD_DIR=.\BUILD.out"

set "APP_FREETYPE=no"
set "APP_SOURCE=tests\base_test.cpp"
set "APP_OUTPUT=base_test.exe"
call "code\big-dog-fw\build.bat" /silent /no-cls
if errorlevel 1 exit /b %ERRORLEVEL%

set "APP_FREETYPE=yes"
set "APP_SOURCE=tests\font_test.cpp"
set "APP_OUTPUT=font_test.exe"
call "code\big-dog-fw\build.bat" /silent /no-cls
if errorlevel 1 exit /b %ERRORLEVEL%

set "APP_FREETYPE=no"
set "APP_SOURCE=tests\json_test.cpp"
set "APP_OUTPUT=json_test.exe"
call "code\big-dog-fw\build.bat" /silent /no-cls
if errorlevel 1 exit /b %ERRORLEVEL%

set "APP_FREETYPE=no"
set "APP_SOURCE=tests\contador_test.cpp"
set "APP_OUTPUT=contador_test.exe"
call "code\big-dog-fw\build.bat" /silent /no-cls
if errorlevel 1 exit /b %ERRORLEVEL%

%APP_BUILD_DIR%\base_test.exe
if errorlevel 1 exit /b %ERRORLEVEL%

%APP_BUILD_DIR%\font_test.exe
if errorlevel 1 exit /b %ERRORLEVEL%

%APP_BUILD_DIR%\json_test.exe
if errorlevel 1 exit /b %ERRORLEVEL%

%APP_BUILD_DIR%\contador_test.exe
exit /b %ERRORLEVEL%
