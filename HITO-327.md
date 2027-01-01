# Hito 327 · Cuatro rondas contra enemigos móviles en el Samsung

[Avance del port](AVANCE-PORT.md) **92 %** (+0). [Versión y optimizaciones de la 1.0.280](HITO-326.md).

Se actualizó por Wi-Fi el [Samsung SM-S731B](build/qa327/device.json) de la 1.0.272 a la 1.0.280, código 382, conservando los datos. La versión instalada usa el servidor de prueba 192.168.0.3. Se mantuvo la misma [APK firmada](build/qa326/Metin2-Base-Android.apk) y su [SHA-256](build/qa326/Metin2-Base-Android.apk.sha256). Este hito cambia las herramientas y la cobertura de pruebas. No se generó otra versión del juego.

## Partida verificada

[Cuatro rondas](build/qa327/four-b.json) en [una sesión](build/qa327b/result.json) de 125,438 segundos. Un Samsung ARM64 y cuatro clientes de prueba de Windows conectados al mismo servidor local. El teléfono lanzó un ataque táctil automatizado al principio. Cada 35 segundos los cuatro clientes de Windows atacaron a cuatro monstruos distintos. Se usaron personajes temporales con una reserva de 32 000 de vida y 1 200 de maná para resistir la sesión. No se añadieron piedras ni se modificaron los monstruos del mapa.

| Ronda | Tiempo (s) | Impactos remotos acumulados | Fotogramas con estela acumulados | PSS (KiB) | Desplazamiento durante el lanzamiento |
|---|---:|---:|---:|---:|---:|
| [1](build/qa327b/shots.json) | 20,188 | 4 | 37 | 527 601 | 0 |
| [2](build/qa327b/shots-2.json) | 54,969 | 8 | 70 | 472 993 | 247 |
| [3](build/qa327b/shots-3.json) | 89,813 | 12 | 91 | 473 293 | 252 |
| [4](build/qa327b/shots-4.json) | 124,844 | 16 | 138 | 473 268 | 175 |

Hubo cuatro proyectiles simultáneos en cada ronda y 16 liberaciones. Se registraron eventos de daño positivo en los 16 objetivos seleccionados y en el ataque local. Otros cuatro eventos sobre objetivos cercanos se contabilizaron aparte. En tres de los dieciséis disparos se observó desplazamiento entre el inicio del ataque y la salida del proyectil. No se exige que todos los monstruos corran todo el tiempo. Android siguió dibujando después de que salieran los demás clientes.

[Mediciones del motor](build/qa327/rendering.json). Entre los segundos 0,891 y 124,656, el contador del personaje avanzó a 59,65 dibujos por segundo. Hubo entre 77 y 94 actores visibles y la mediana fue un grupo de dibujo por muestra. Fueron 133 muestras, con una pausa de 14,97 s mientras se preparaba el ataque inicial. La cifra no mide los FPS presentados en pantalla ni descarta caídas breves. [La memoria PSS](build/qa327b/stability.json) varió 275 KiB entre la segunda y la última medición. Quedan pendientes las pruebas de varias horas en el teléfono.

## Cobertura adicional y límites

[Verificación de nueve habilidades sobre la misma APK](build/qa327/coverage.json). Al perfil clásico de cuatro rondas se sumaron dos partidas de una ronda sin reserva extra, con [magia](build/qa327c/combat.json) y [veneno y garra](build/qa327d/combat.json). En total se registraron 24 impactos remotos, 24 liberaciones y 27 eventos de daño positivo contando los tres ataques táctiles. La aplicación envió a dibujar el vuelo, la estela y el impacto de las nueve habilidades. Las máscaras son acumulativas por sesión. No se compara cada píxel con la versión de PC.

[Primer intento](build/qa327a/result.json). Se detuvo a los 75,969 s tras dos rondas. El contador de compañeros visibles pasó de cuatro a tres. También se registraron acciones adicionales de aprendizaje de habilidades en esa sesión. No se estableció la causa de la pérdida de visibilidad. Las cuatro sesiones retiraron sus accesos de prueba y cuentas, incluida la fallida. [Cierre del servidor temporal y restauración de la configuración](build/qa327/cleanup.log).

[El cliente de pruebas](compartido/tests/game_probe.cpp) utiliza la opción `--roaming` de [la herramienta de Android](herramientas/volley_live_smoke.py) para seleccionar monstruos, dar preferencia a enemigos móviles y reducir la competencia por impactos en grupos densos. Para cada ataque separa los eventos del objetivo de los recibidos por otros monstruos. Exige daño positivo sobre el objetivo seleccionado. El [servidor](../server-src/src/game/char_skill.cpp) aplica un límite de impactos en las áreas de efecto. El [paquete de daño](../server-src/src/game/char_battle.cpp) identifica al objetivo sin indicar al atacante. Estos datos no prueban la causa de todos los fallos del hito anterior.

[El verificador](herramientas/verify_volley.py) también rechaza una prueba de movilidad sin desplazamiento medido o sin daño directo. [Catorce pruebas unitarias](build/qa327/unittests.log). Para auditar la partida se puede ejecutar `python -B herramientas/verify_volley.py --rounds 4 build/qa326/Metin2-Base-Android.apk.sha256 build/qa327b`. La ejecución en la LAN utilizó `--touch --measure --verify-layers --wide --roaming --rounds 4 --stress-reserve --preset classic`.

## Comparación pendiente con PC

El [cliente de PC](../client-src/src/UserInterface/PythonNetworkStreamPhaseGame.cpp) conserva el objeto como destino cuando puede resolver su identificador. [La comprobación de contacto](../client-src/src/GameLib/FlyingInstance.cpp) usa la [posición actual del objetivo](../client-src/src/GameLib/FlyTarget.cpp). Si el objeto no existe al recibir el paquete, PC puede usar una posición del terreno. En [Android](plataformas/android/DarkStrikeEffects.inc) la Garra del relámpago remota fija la posición al salir. En la [partida con garra](build/qa327d/shots.json) el objetivo de esta habilidad no se desplazó durante el lanzamiento. Sigue pendiente contrastar ambos clientes frente a un desplazamiento lateral en la misma escena antes de subir la puntuación.
