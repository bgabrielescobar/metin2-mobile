@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0..\.." || exit /b 1
set "M2_TEST_SDK=%USERPROFILE%\AppData\Local\Android\Sdk"
set "M2_TEST_RESULT=0"
echo Prueba de seleccion de objetivos de Metin2 Android 0.11
echo Evidencia de la version: proyecto-multiplataforma\verificacion\hito-11.json
echo Usa dos personajes temporales propios junto a NPC y enemigos del mapa.
echo Comprueba tocar, nombre, vida real del enemigo, X y Volver.
echo Al terminar elimina los personajes, sus caches, cuentas e indices QA.
echo Deja el telefono conectado, autorizado, desbloqueado y la app visible.
if not exist "%M2_TEST_SDK%\platform-tools\adb.exe" goto failed
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-target --timeout 60 --sdk "%M2_TEST_SDK%"
if errorlevel 1 goto failed
echo Prueba de objetivos y limpieza terminadas. Informes en proyecto-multiplataforma\build.
goto done
:failed
set "M2_TEST_RESULT=1"
echo Conserva los informes para revisar el error o recuperar las cuentas QA.
echo Consulta proyecto-multiplataforma\HITO-11.md.
:done
popd
pause
endlocal & exit /b %M2_TEST_RESULT%
