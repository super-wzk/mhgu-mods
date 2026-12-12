@echo off
setlocal
set "PSModulePath=%SystemRoot%\System32\WindowsPowerShell\v1.0\Modules;%PSModulePath%"
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0launch.ps1" %*
set "launch_exit=%ERRORLEVEL%"
if "%launch_exit%"=="0" exit /b 0
if /i "%~1"=="-CheckOnly" exit /b %launch_exit%
if /i "%~2"=="-CheckOnly" exit /b %launch_exit%
pause
exit /b %launch_exit%
