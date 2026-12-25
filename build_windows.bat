@echo off
setlocal
rem Timeless (NINE HANDS | DSP) - compilation locale Windows
rem Prerequis : Visual Studio 2022 ("Developpement Desktop en C++"), CMake 3.22+.
rem JUCE 8.0.15 : dossier JUCE\ a cote de ce fichier, sinon telecharge automatiquement (zip, sans git).
rem Usage : build_windows.bat          -> dist\Timeless.vst3
rem         build_windows.bat install  -> copie aussi dans C:\Program Files\Common Files\VST3 (admin)
cd /d "%~dp0"
set "HERE=%~dp0"
if not "%HERE:~120%"=="" echo ATTENTION : chemin long, la limite Windows de 260 caracteres peut faire echouer la compilation. Placez le dossier plus pres de la racine du disque.
if exist "build\_deps\juce-subbuild" rmdir /s /q "build\_deps\juce-subbuild"
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :err
cmake --build build --config Release --parallel || goto :err
if exist dist rmdir /s /q dist
mkdir dist
xcopy /e /i /q /y "build\Timeless_artefacts\Release\VST3\Timeless.vst3" "dist\Timeless.vst3" >nul || goto :err
echo.
echo Plugin compile : %~dp0dist\Timeless.vst3
if /i "%1"=="install" (
  xcopy /e /i /q /y "dist\Timeless.vst3" "C:\Program Files\Common Files\VST3\Timeless.vst3" >nul && echo Installe dans C:\Program Files\Common Files\VST3 || echo Installation impossible : relancez en administrateur
) else (
  echo Copiez ce dossier dans C:\Program Files\Common Files\VST3, ou lancez : build_windows.bat install
)
pause
exit /b 0
:err
echo ECHEC de la compilation
pause
exit /b 1
