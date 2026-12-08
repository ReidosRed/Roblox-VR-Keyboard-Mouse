@echo off
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0ModoRoblox.ps1"
if errorlevel 1 exit /b 1
start "" "roblox:"
