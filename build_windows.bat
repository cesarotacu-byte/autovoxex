@echo off
setlocal
chcp 65001 >nul
title Compilando AutoVoxEx (VST3 para Windows)

echo ============================================================
echo   AutoVoxEx - compilacion del VST3 para Windows (64 bits)
echo ============================================================
echo.

where cmake >nul 2>nul
if errorlevel 1 (
    echo [ERROR] No encuentro CMake. Instalalo desde https://cmake.org/download/
    echo         ^(marca "Add CMake to the system PATH" durante la instalacion^).
    pause & exit /b 1
)
where git >nul 2>nul
if errorlevel 1 (
    echo [ERROR] No encuentro Git. Instalalo desde https://git-scm.com/download/win
    pause & exit /b 1
)

echo [1/3] Configurando proyecto (la primera vez descarga JUCE, tarda unos minutos)...
cmake -S "%~dp0." -B "%~dp0build" -A x64
if errorlevel 1 (
    echo.
    echo [ERROR] Fallo al configurar. Necesitas Visual Studio 2022 o posterior ^(o las "Build Tools"^)
    echo         con la carga de trabajo "Desarrollo para el escritorio con C++".
    pause & exit /b 1
)

echo.
echo [2/3] Compilando en modo Release...
cmake --build "%~dp0build" --config Release --target AutoVoxEx_VST3
if errorlevel 1 (
    echo [ERROR] Fallo al compilar. Copia el mensaje de error y mandamelo.
    pause & exit /b 1
)

set "OUT=%~dp0build\AutoVoxEx_artefacts\Release\VST3\AutoVoxEx.vst3"
if not exist "%OUT%" (
    echo [ERROR] No se genero el archivo. Revisa los mensajes de arriba.
    pause & exit /b 1
)

echo.
echo [3/3] Listo. Tu plugin esta en:
echo     %OUT%
echo.

set "DEST=%CommonProgramFiles%\VST3"
choice /M "Quieres instalarlo ahora en %DEST% (pide permisos de administrador)"
if errorlevel 2 goto :end

powershell -NoProfile -Command "Start-Process cmd -Verb RunAs -Wait -ArgumentList '/c xcopy /E /I /Y \"%OUT%\" \"%DEST%\AutoVoxEx.vst3\" && echo Instalado.'"
echo.
echo Ahora abre FL Studio: Options ^> Manage plugins ^> "Find installed plugins".

:end
echo.
pause
endlocal
