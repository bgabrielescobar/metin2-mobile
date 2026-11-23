@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0..\.." || exit /b 1
set "M2_TEST_SDK=%USERPROFILE%\AppData\Local\Android\Sdk"
echo Prueba de actores originales de Metin2 Android 0.10
echo Usa dos personajes temporales propios junto a NPC y enemigos del mapa.
echo Solo ajusta su posicion inicial antes de entrar y elimina sus datos al terminar.
echo Deja el telefono conectado, autorizado, desbloqueado y la app visible.
if not exist "%M2_TEST_SDK%\platform-tools\adb.exe" goto failed
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-actors --timeout 60 --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
echo Prueba y limpieza terminadas. Informes en proyecto-multiplataforma\build.
goto done
:failed
echo Conserva los informes para revisar el error o recuperar las cuentas QA.
echo Consulta proyecto-multiplataforma\HITO-10.md.
:done
popd
pause
