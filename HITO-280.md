# Hito 280 · Combos a pie y jugadores remotos

[APK 1.0.237](build/qa280/1.0.237.apk) · [Avance total](AVANCE-PORT.md) **75 %** · [Resumen verificado](build/qa280/resumen.json)

La puntuación pasa de 73 a 75 con los mismos 25 apartados. Combos y jugadores remotos pasan de 2 a 3 por recorridos completos en Android con servidor. Se usó el emulador x86_64 de 1 GB y la misma APK del hito 279. Los cambios de este hito afectan a las herramientas de validación.

## Combos cuerpo a cuerpo

Cada sesión utilizó un personaje nuevo con espada 15 y armadura 11205 del cofre inicial. Se seleccionó por pantalla un jabalí con el 100 % de vida. En ambos casos se verificaron las cuatro etapas, la sincronización del cuerpo con el arma y el reingreso con equipo persistente y sin ataques activos.

| Entrada | Contactos con el objetivo | Otros contactos | Paquetes de daño al objetivo | Reingreso |
| --- | ---: | ---: | ---: | --- |
| [Cuatro toques](build/qa280/toques4.json) | 4 | 0 | 4 | [Sí](build/qa280/toques4/npc-combo-reentrada.png) |
| [Pulsación mantenida](build/qa280/mantener1.json) | 4 | 0 | 4 | [Sí](build/qa280/mantener1/npc-combo-reentrada.png) |

Los tres primeros intentos se detuvieron antes del combate. El [diagnóstico](build/qa280/toques3.log) mostró que la segunda validación ya no recibía el tamaño del catálogo. [El validador](herramientas/world_live_smoke.py) conserva ahora el número verificado de modelos del mapa, separado del número de modelos residentes. Se añadió una prueba que sigue rechazando un catálogo incorrecto. Queda medir la fiabilidad en series largas y en zonas con varios enemigos.

## Otros jugadores y efectos remotos

En una [sesión de dos ninjas](build/qa280/remoto1.json) el móvil dibujó las tres fases del [ataque remoto](build/qa280/remoto1/party-mounted-remote.png) con dagas, además de las tres fases locales. Se contabilizaron 1202 dibujos del jinete remoto y 2304 de equipo montado remoto, sin fallos de equipo. Esta sesión prueba animación en red, no daño PvP.

En [otra sesión](build/qa280/salida.json), un segundo jinete con caballo 20104 apareció [junto al jugador](build/qa280/salida/party-rider-pair.png). Tras su [desconexión](build/qa280/salida/party-rider-solo.png) el contador de actores retirados aumentó de 0 a 1. Durante 1,5 segundos, los contadores de jinete y equipo remotos quedaron en 217 y 174, mientras el local pasó de 236 a 330. [La prueba](herramientas/rider_live_smoke.py) rechaza desconexiones de la sesión local, imágenes congeladas y equipo residual. Véase también el [hito 271](HITO-271.md) para las otras armas.

Pasaron [486 pruebas de herramientas](build/qa280/regression.log). Se comprobó la [limpieza](build/qa280/cleanup.txt) de cuentas, personajes y objetos. Faltan la comparación con PC, los efectos de más habilidades en grupos y la prueba en teléfono físico. La Torre sigue pendiente del traslado al piso 8.
