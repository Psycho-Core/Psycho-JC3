@echo off
setlocal
set "SCRIPT=%~dp0tools\inspect-jc3-build.ps1"

if not exist "%SCRIPT%" (
  echo ERROR: Could not find tools\inspect-jc3-build.ps1 next to this launcher.
  pause
  exit /b 1
)

powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
set "RESULT=%ERRORLEVEL%"
echo.
pause
exit /b %RESULT%
