@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0..\.." || exit /b 1
set "M2_TEST_SDK=%USERPROFILE%\AppData\Local\Android\Sdk"
echo Prueba de terreno continuo de Metin2 Android 0.9
echo Usa un personaje temporal propio y confirma su posicion con otro login.
echo Deja el telefono conectado, autorizado, desbloqueado y la app visible.
if not exist "%M2_TEST_SDK%\platform-tools\adb.exe" goto failed
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-streaming --timeout 60 --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
echo Prueba y limpieza terminadas. Informes en proyecto-multiplataforma\build.
goto done
:failed
echo Conserva los informes para revisar el error o recuperar la cuenta QA.
echo Consulta proyecto-multiplataforma\HITO-09.md.
:done
popd
pause
