# Hito 236 · Pruebas de Android 1.0.195

Se probó el APK 297 del hito 235 sin modificar el cliente. El catálogo contiene las 46 habilidades. La campaña valida el arranque y las pruebas automatizadas, con el juego en línea aún pendiente.

| Prueba | Resultado |
| --- | --- |
| CTest de Windows en Release | [102 de 102](build/qa236/final236.xml) |
| Pruebas Python | [418 de 418, sin omisiones](build/qa236/final236-python.log) |
| Android 14 x86_64 con SwiftShader, 1280 × 720 | [Acceso, teclado, Atrás, segundo plano, limpieza de contraseña, salida y reapertura correctos](build/qa236/resultado-android-dispositivo.json) |
| Lectura de recursos | 15 paquetes y 248 recursos contrastados con el APK y el lector de PC |
| Recreación de la actividad | [Tres recreaciones en el mismo proceso](build/qa236/resultado-actividad-recreada.json) |

## Cambios en las pruebas

La prueba de terreno comprueba que se leen una sola vez los cuatro recursos de cada una de las tres celdas entrantes. El atlas y la configuración permanecen en caché. Se verificó tanto con los datos de prueba como con los mapas originales.

Se actualizaron las comprobaciones de sombras, iluminación y oclusión para seguir la carga por etapas. Tres aserciones duplicadas sobre una versión fija se consolidaron en una prueba de versión mínima. Esto explica el paso de 420 a 418 pruebas. Se regeneraron los actores del hito 10 para ejecutar las siete pruebas que se omitían. La prueba de Android espera que la actividad pierda el foco al pulsar Salir y lo recupere al relanzarla, con límite de 20 segundos.

## Hallazgo visual y límites

El logotipo aparece dos veces en [el acceso](build/qa236/acceso-python.png) y [con el teclado abierto](build/qa236/teclado.png). El fondo ya contiene el título y el cliente dibuja otra capa mediante DrawLoginTitle. Queda pendiente ajustar la presentación.

La sesión de pausa y reanudación registró una sola inicialización del contexto EGL. No se verificó la supervivencia de Python ante una pérdida real de ese contexto. No se conectó una cuenta a un servidor de juego. Siguen pendientes la entrada al mundo y la validación de combate, efectos y rendimiento en ARM64 físico.

## Entorno reproducible

Se instaló la imagen Android 34 default x86_64 en el SDK del equipo. Se conservó el emulador anterior. La versión de prueba está en build/qa-sdk/emulator y el dispositivo M2_QA236 en build/avd236. Para repetir la prueba desde la raíz del proyecto con el SDK local y el dispositivo de prueba apagado, usar PowerShell.

```powershell
$env:ANDROID_HOME = Join-Path $env:LOCALAPPDATA 'Android/Sdk'
$env:ANDROID_AVD_HOME = (Resolve-Path build/avd236).Path
Start-Process -WindowStyle Hidden -FilePath (Resolve-Path build/qa-sdk/emulator/emulator.exe).Path -ArgumentList '-avd M2_QA236 -no-window -no-audio -no-snapshot -gpu swiftshader -feature -Vulkan -memory 3072 -cores 3 -port 5584 -no-boot-anim'
$adb = Join-Path $env:ANDROID_HOME 'platform-tools/adb.exe'
$deadline = (Get-Date).AddMinutes(4)
while ((& $adb -s emulator-5584 shell getprop sys.boot_completed 2>$null) -ne '1') {
    if ((Get-Date) -gt $deadline) { throw 'Android no terminó de arrancar' }
    Start-Sleep -Seconds 2
}
python herramientas/android_smoke.py --serial emulator-5584 --install --exercise
python herramientas/activity_recreate_smoke.py --serial emulator-5584
& $adb -s emulator-5584 emu kill
```
