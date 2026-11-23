@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0..\.." || exit /b 1
set "M2_TEST_SDK=%USERPROFILE%\AppData\Local\Android\Sdk"
echo Prueba local de Metin2 Android 0.8
echo Instala nuestra app y comprueba el movimiento de un personaje temporal.
echo Confirma la posicion al volver a entrar y elimina su cuenta al terminar.
echo Deja el telefono conectado, autorizado, desbloqueado y la app visible.
if not exist "%M2_TEST_SDK%\platform-tools\adb.exe" goto sdk_error
"%M2_TEST_SDK%\platform-tools\adb.exe" start-server
if errorlevel 1 goto failed
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-movement --timeout 60 --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
echo Prueba terminada. Los resultados estan en proyecto-multiplataforma\build.
goto done
:sdk_error
echo No se encontro el SDK Android de esta instalacion.
goto failed
:failed
echo La prueba no termino. Conserva los informes de build para revisar el error.
echo Si quedo una cuenta QA pendiente, usa la recuperacion de HITO-08.md.
:done
popd
pause
