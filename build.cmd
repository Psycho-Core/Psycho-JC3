@echo off
setlocal EnableExtensions EnableDelayedExpansion
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "CORE=%ROOT%\external\core"
set "OUT=%ROOT%\out"
set "OBJ=%OUT%\obj"
set "CB=%OBJ%\core"

if not exist "%CORE%\build.cmd" (
  echo [build] Missing external\core. Run: git submodule update --init --recursive
  goto :fail
)

call "%CORE%\tools\msvc.cmd" || goto :fail
call "%CORE%\build.cmd" "%CB%" || goto :fail

if not exist "%OBJ%\game" mkdir "%OBJ%\game"
del /q "%OBJ%\game\*.obj" 2>nul
set "INCS=/I"%ROOT%\src" /I"%CORE%\src" /I"%CORE%\include""
set "CXXFLAGS=%MC_CXXFLAGS% %INCS%"

cl %CXXFLAGS% /Fd"%OBJ%\game\vc.pdb" /Fo"%OBJ%\game\\" "%ROOT%\src\game\*.cpp"
if errorlevel 1 goto :fail
set "INFO="%OBJ%\game\game_info.obj""

link %MC_LDFLAGS% /DLL /OUT:"%OUT%\medicicoop.dll" /PDB:"%OUT%\medicicoop.pdb" /IMPLIB:"%OBJ%\medicicoop.lib" ^
  "%CB%\entry\dllmain.obj" "%OBJ%\game\module.obj" "%OBJ%\game\game_info.obj" "%CB%\mc_core.lib" %MC_SYSLIBS%
if errorlevel 1 goto :fail

link %MC_LDFLAGS% /SUBSYSTEM:WINDOWS /OUT:"%OUT%\MediciCoop.exe" /PDB:"%OUT%\MediciCoop-launcher.pdb" ^
  "%CB%\launcher\*.obj" %INFO% kernel32.lib user32.lib advapi32.lib shell32.lib
if errorlevel 1 goto :fail

link %MC_LDFLAGS% /DLL /DEF:"%CORE%\src\proxy\version.def" /OUT:"%OUT%\medicicoop_proxy.dll" ^
  /PDB:"%OUT%\medicicoop_proxy.pdb" /IMPLIB:"%OBJ%\medicicoop_proxy.lib" ^
  "%CB%\proxy\*.obj" %INFO% kernel32.lib
if errorlevel 1 goto :fail

echo [build] OK -^> %OUT%
endlocal
exit /b 0

:fail
echo [build] FAILED
endlocal
exit /b 1
