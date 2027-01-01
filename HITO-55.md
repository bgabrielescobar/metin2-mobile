# Android 0.55.0 — Rutas de misión por el portal de Shinsoo

Desde **Personaje → Misiones → Objetivos**, **Ir al objetivo** puede seguir un recorrido entre Shinsoo y Jayang. El cliente sigue los puntos del servidor hasta el portal. Tras entrar al mapa de destino, pide al servidor que calcule el tramo restante para la misma misión y objetivo. **Detener** cancela el recorrido, incluso durante la carga. Si el servidor rechaza la ruta, Android muestra el motivo.

La prueba con dos canales cifrados confirmó que se descartan los puntos y actores anteriores, se reintenta cuando la misión todavía está cargando y se sigue el nuevo recorrido cuando llega. También comprobó la cancelación durante el traslado.

En las primeras pruebas, el personaje salió de Jayang por el portal real y llegó a Shinsoo en `(450300, 905000)`. El servidor recibió la solicitud de reanudación y contestó que no encontró camino desde esa salida para el Biólogo ni para la Competición de pesca. En esas pruebas anteriores, ambos recorridos se detuvieron al llegar a Shinsoo. Las cuentas y los personajes de las pruebas se retiraron. La prueba táctil en Samsung queda pendiente.

## Comandos

Desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B -m unittest discover -s herramientas -p 'test*_*.py'
python -B herramientas/quest_journal_live_smoke.py --portal-route --timeout 60
python -B herramientas/quest_journal_live_smoke.py --fishing-portal --timeout 60
```

Las pruebas LAN registran el cruce y la reanudación del recorrido. Los resultados completos se escriben en `build/hito55-portal-route-live.json` y `build/hito55-fishing-portal-live.json`.

La [APK vigente](entregas/Metin2-Base-Android.apk) y el [informe de verificación](verificacion/hito-55.json) corresponden a esta versión.

Compilaron PC y Android para ARM64 y x86_64. Pasaron 70 pruebas del núcleo y 416 de Python, con una omitida. Se verificaron la firma de la APK, 116 bibliotecas Android y 2020 entradas de recursos.

## Corrección del servidor

El servidor usa celdas de 400 unidades para buscar los recorridos largos y comprueba el tramo completo antes de aceptar un enlace. La búsqueda fina de 100 unidades sigue disponible para pasos estrechos y desvíos por obstáculos. Ningún punto de la ruta larga queda a más de 600 unidades del siguiente. La comprobación con los atributos originales de Shinsoo cubrió los recorridos largos, un pasillo estrecho y el rechazo de cruces a través de muros y esquinas.

El parche quedó activo en los cinco procesos de juego y autenticación. Tras cruzar el portal real, el servidor entregó **212 puntos para el Biólogo** y **78 para la Competición de pesca**. La prueba de una misión dentro de Shinsoo también pasó y comprobó la posición que guardó el servidor. Se limpiaron las tres cuentas temporales. La prueba táctil en Samsung sigue pendiente.

Para reproducir la comprobación del mapa y compilar el servidor desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/quest_nav_regression.py
& 'C:/BuildTools2022/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe' --build ../server-src/build --config Release --target game
python -B herramientas/quest_journal_live_smoke.py --portal-route --timeout 60
python -B herramientas/quest_journal_live_smoke.py --fishing-portal --timeout 60
python -B herramientas/quest_journal_live_smoke.py --route --timeout 60
```

El gestor `manage-local.py` carga `server/share/bin/game.exe` al iniciar los canales. La copia comprobada del ejecutable anterior está en `build/quest-nav-regression/game.before.exe`.

## Llegada al NPC de pesca en la LAN

Un personaje temporal cruzó el portal real de Jayang a Shinsoo y recorrió los 78 puntos de la Competición de pesca. El servidor confirmó la selección del NPC y, al volver a conectar, devolvió la posición final `(445050, 928450)`. El punto es transitable en el terreno original. Se retiraron la cuenta y el personaje temporales. La prueba usó el cliente compartido para Windows. Falta comprobar el recorrido con los controles táctiles del Samsung.

Repetir desde `proyecto-multiplataforma`.

```powershell
python -B herramientas/quest_journal_live_smoke.py --fishing-arrival --timeout 60
```

El resultado completo queda en `build/hito55-fishing-arrival-live.json`.
