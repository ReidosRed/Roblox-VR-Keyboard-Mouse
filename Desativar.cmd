@echo off
setlocal
if not defined STEAMVR_PATH set "STEAMVR_PATH=%ProgramFiles(x86)%\Steam\steamapps\common\SteamVR"
for %%I in ("%~dp0.") do set "driver=%%~fI"
"%STEAMVR_PATH%\bin\win64\vrpathreg.exe" removedriver "%driver%"
set "result=%errorlevel%"
if "%result%"=="0" echo Driver desativado. Reinicie o SteamVR.
if not "%result%"=="0" echo Falha ao desativar. Confira a pasta do SteamVR e o complemento jobmouse.
exit /b %result%
