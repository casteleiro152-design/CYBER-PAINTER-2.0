@echo off
echo ============================================
echo   Compilando CYBER PAINTER VST3 (x64)
echo ============================================
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
if %errorlevel% neq 0 exit /b %errorlevel%

cmake --build build --config Release --target CyberPainter_VST3 --parallel
if %errorlevel% neq 0 exit /b %errorlevel%

echo.
echo Compilacion terminada. Tu plugin esta en:
echo build\CyberPainter_artefacts\Release\VST3\CYBER PAINTER.vst3
pause
