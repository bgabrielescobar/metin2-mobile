@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0..\.." || exit /b 1
set "M2_TEST_SDK=%USERPROFILE%\AppData\Local\Android\Sdk"
echo Prueba local de Metin2 Android 0.7
echo Instala nuestra app y prueba un personaje temporal propio de nivel 1.
echo El personaje y su cuenta se eliminan mediante el protocolo del juego.
echo Deja el telefono conectado, autorizado, desbloqueado y la app visible.
if not exist "%M2_TEST_SDK%\platform-tools\adb.exe" goto sdk_error
"%M2_TEST_SDK%\platform-tools\adb.exe" start-server
if errorlevel 1 goto failed
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-character --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
echo Prueba terminada. Los resultados estan en proyecto-multiplataforma\build.
goto done
:sdk_error
echo No se encontro el SDK Android de esta instalacion.
goto failed
:failed
echo La prueba no termino. Conserva los informes de build para revisar el error.
echo Si quedo una cuenta QA pendiente, usa la recuperacion documentada en HITO-07.md.
:done
popd
pause
