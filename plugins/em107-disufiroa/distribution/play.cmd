@echo off
setlocal
for %%D in ("%~dp0..") do set "MHGU_HOME=%%~fD"
set "MHGU_MODS_DIR=%~dp0profile"
if not exist "%MHGU_HOME%\mhgurecomp.exe" (
    echo Place 21-em107-disufiroa next to the mods folder in your game directory.
    pause
    exit /b 1
)
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0prepare-profile.ps1"
if errorlevel 1 (
    pause
    exit /b 1
)
if /i "%~1"=="-CheckOnly" exit /b 0
cd /d "%MHGU_HOME%" || exit /b 1
"%MHGU_HOME%\mhgurecomp.exe"
exit /b %errorlevel%
