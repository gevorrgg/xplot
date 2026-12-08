@echo off
rem Builds the Windows installer: installs the build tools if needed, compiles
rem the app and writes build\packages\Graphing Calculator-<version>-Windows.exe.
rem Double-click it, or run it from a terminal. See package.ps1 for details.

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0package.ps1" %*
set "exit_code=%ERRORLEVEL%"

rem Keep the window open when started by double-click.
echo %cmdcmdline% | find /i "%~0" >nul && pause
exit /b %exit_code%
