@echo off
rem Start the Keychron Q6 Claude status light in the background.
rem Uses the real Python launcher, not the WindowsApps "pyw" alias (that alias
rem did not start the script at logon after a reboot on 2026-12-10).
start "" "%LOCALAPPDATA%\Programs\Python\Launcher\pyw.exe" -I "%~dp0q6_status.py"
