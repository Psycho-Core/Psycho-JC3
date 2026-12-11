@echo off
setlocal
cd /d "%~dp0"

if not exist "Server.exe" (
  echo Could not find Server.exe in:
  echo   %CD%
  echo Install the JC3:MP dedicated server with Steam, then copy this file there.
  pause
  exit /b 1
)

if not exist "config.json" (
  echo No config.json found. The server will create a default one on first launch.
  echo Stop it after the first launch, copy in your edited config, then start again.
  echo.
)

Server.exe
pause
endlocal
