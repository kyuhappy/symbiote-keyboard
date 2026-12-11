@echo off
rem Start the Keychron Q6 Claude status light in the background.
rem Runs pythonw.exe directly: the py launcher (pyw.exe) ties the script to its
rem own process. Started through WMI (launch.ps1) so it does not belong to the
rem program that ran this file: on 2026-12-11 06:00 a Claude app update closed
rem the status light that had been started from inside Claude.
set "PYW=%LOCALAPPDATA%\Python\pythoncore-3.14-64\pythonw.exe"
if not exist "%PYW%" set "PYW=%LOCALAPPDATA%\Programs\Python\Launcher\pyw.exe"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0launch.ps1" "%PYW%" "%~dp0q6_status.py" || start "" "%PYW%" -I "%~dp0q6_status.py"
