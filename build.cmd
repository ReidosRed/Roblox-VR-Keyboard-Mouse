@echo off
setlocal
cd /d "%~dp0"
where cl >nul 2>nul || (echo Abra o x64 Native Tools Command Prompt for Visual Studio. & exit /b 1)
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (echo Abra o terminal Visual Studio x64. & exit /b 1)
if not exist "build\obj" mkdir "build\obj" || exit /b 1
if not exist "build\dist\JobMouseVR\bin\win64" mkdir "build\dist\JobMouseVR\bin\win64" || exit /b 1
if not exist "build\dist\JobMouseVR\resources\settings" mkdir "build\dist\JobMouseVR\resources\settings" || exit /b 1
if not exist "build\dist\RobloxVR" mkdir "build\dist\RobloxVR" || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT /LD driver.cpp /Fo:build\obj\driver.obj /Fe:build\dist\JobMouseVR\bin\win64\driver_jobmouse.dll /link user32.lib /IMPLIB:build\obj\driver.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /MT launcher.cpp /Fo:build\obj\launcher.obj /Fe:build\dist\RobloxVR\JogarRobloxVR.exe /link shell32.lib user32.lib
if errorlevel 1 exit /b 1
for %%F in (driver.vrdrivermanifest Desativar.cmd LICENSE-OpenVR.txt) do (copy /y "%%F" "build\dist\JobMouseVR\" >nul || exit /b 1)
copy /y "default.vrsettings" "build\dist\JobMouseVR\resources\settings\" >nul || exit /b 1
for %%F in (JogarNormal.cmd ModoRoblox.ps1) do (copy /y "%%F" "build\dist\RobloxVR\" >nul || exit /b 1)
echo Compilacao concluida em build\dist
