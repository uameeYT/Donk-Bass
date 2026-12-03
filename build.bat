@echo off
rem Installing into C:\Program Files needs administrator rights: ask for them once.
net session >nul 2>&1
if errorlevel 1 (
  echo Requesting administrator rights to install into Program Files...
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
cd /d "%~dp0"
cmake -S . -B build -A x64
if errorlevel 1 goto :fail
cmake --build build --config Release
if errorlevel 1 goto :fail
echo.
echo Done. Installed to C:\Program Files\Common Files\VST3\Donk Bass.vst3
echo (a copy is also in %~dp0build\DonkBass_artefacts\Release\VST3)
pause
exit /b 0
:fail
echo.
echo Build failed - see messages above.
pause
exit /b 1
