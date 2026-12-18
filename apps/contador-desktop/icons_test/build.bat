@echo off
rem Build del test scratch de iconos (no forma parte de la app).
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo ERROR: no se pudo inicializar MSVC ^(vcvars64.bat^).
  exit /b 1
)
if not exist build mkdir build

cl /nologo /c /std:c++17 /EHsc /utf-8 /W3 /Zi /Od /MP ^
  /I..\code /I..\deps\imgui-master /I..\deps\imgui-master\backends /I..\deps\icons ^
  /Fobuild\ /Fdbuild\ ^
  ..\deps\imgui-master\imgui.cpp ^
  ..\deps\imgui-master\imgui_draw.cpp ^
  ..\deps\imgui-master\imgui_tables.cpp ^
  ..\deps\imgui-master\imgui_widgets.cpp ^
  ..\deps\imgui-master\backends\imgui_impl_win32.cpp ^
  ..\deps\imgui-master\backends\imgui_impl_dx11.cpp ^
  main.cpp
if errorlevel 1 exit /b 1

link /nologo /DEBUG /OUT:build\icons_test.exe /PDB:build\icons_test.pdb ^
  build\*.obj ^
  user32.lib gdi32.lib d3d11.lib dxgi.lib d3dcompiler.lib
if errorlevel 1 exit /b 1

copy /y ..\deps\icons\MaterialIcons-Regular.ttf build\ >nul
echo OK: icons_test\build\icons_test.exe
