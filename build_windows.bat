@echo off
rem Timeless (NINE HANDS | DSP) - compilation locale Windows
rem Prerequis : Visual Studio 2022 (charge "Developpement Desktop en C++"), CMake 3.22+, Git, connexion Internet (JUCE 8.0.15 est telecharge au premier build)
cd /d "%~dp0"
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :err
cmake --build build --config Release --parallel || goto :err
echo.
echo Plugin compile : %~dp0build\Timeless_artefacts\Release\VST3\Timeless.vst3
echo Copiez ce dossier dans C:\Program Files\Common Files\VST3
pause
exit /b 0
:err
echo ECHEC de la compilation
pause
exit /b 1
