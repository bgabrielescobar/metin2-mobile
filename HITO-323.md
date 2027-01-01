# Hito 323 · Proyectiles vistos por otros jugadores

[Avance del port](AVANCE-PORT.md) **92 %** (+0). [Incidencias y pruebas anteriores](HITO-322.md).

## Jade 1.0.277 · código 379

- [APK probada en la LAN con 192.168.0.3](build/qa323/Metin2-Base-Android.apk) · [SHA-256](build/qa323/Metin2-Base-Android.apk.sha256).
- [APK para la configuración habitual 192.168.0.8](entregas/Jade-1.0.277/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.277/Metin2-Base-Android.apk.sha256). Esta dirección sigue sin prueba de conexión.

Se compilaron las bibliotecas de [ARM64](build/qa323/arm64-v8a.log) y [x86_64](build/qa323/x86_64.log). Se verificaron las [firmas, alineación y contenido](build/qa323/package.log) de las dos APK de desarrollo. La variante del emulador lleva la configuración de red del servidor temporal utilizado en esta sesión.

## Cambios visuales

En la [versión anterior](HITO-322.md), una pausa larga podía consumir todo el tiempo de vuelo en la primera actualización. [El cliente](plataformas/android/DarkStrikeEffects.inc) ahora limita a 50 ms el primer avance de un proyectil remoto. Cuando la simulación ya dio un paso, retoma el tiempo transcurrido desde el lanzamiento original. Los disparos a muy corta distancia todavía pueden llegar al objetivo en ese intervalo. La [prueba en Android](herramientas/android_qa/projectile_motion_test.cpp) cubre retrasos de 300, 560 y 1.000 ms en las nueve habilidades.

Garra del relámpago viaja en línea recta. En Android elegimos fijar el destino visual de la garra de **otro jugador** en la posición que tenía el objetivo al iniciar el vuelo. Si el objetivo se desplaza, el efecto termina en el punto anterior. Es una diferencia respecto a la comprobación de contacto del cliente de PC con un objeto móvil. La trayectoria no persigue al enemigo. Los lanzamientos propios y los saltos entre objetivos del servidor mantienen su comportamiento. La presentación de un impacto remoto es independiente de la decisión de daño.

## Validación

- [Pruebas de trayectoria](build/qa323/motion_test.log). Pasaron 27 lanzamientos con retraso y 144 combinaciones de trayectoria con objetivo fijo. Con desplazamiento lateral, el modelo físico de la garra recta puede fallar y un disparo dirigido corrige su rumbo.
- [Pruebas del verificador](build/qa323/audit-tests.log). Se comprueban los resultados válidos, habilidades ausentes, versiones distintas, impacto de garra ausente y daño incompleto.
- [Controlador de partidas](herramientas/volley_live_smoke.py). Cuatro clientes de Windows y un sura en Android. Los cuatro clientes eligen objetivos distintos. El sura aprende Golpe oscuro y ataca mediante toques automatizados. Cada cliente exige un evento de daño positivo. Android registra las habilidades para las que envió geometría de vuelo, estela e impacto a la GPU. Se comprueba que los efectos se retiren antes del límite de seguridad y que el cliente continúe activo al desconectarse los demás.

## Resultados de la 1.0.277

[Verificación de las tres partidas en la misma APK](build/qa323/coverage.json) · [Mediciones](build/qa323/draws.json) · [Código del verificador](herramientas/verify_volley.py).

| Grupo | Habilidades remotas | Impactos / retiradas | Atacantes con daño | Fotogramas con estela | Dibujos del personaje/s |
| --- | --- | --- | --- | ---: | ---: |
| [Veneno y rayo](build/qa323a/result.json) | [35, 50, 108 y 76](build/qa323a/combat.json) | 4 / 4 | 5 de 5 | 13 | 27,90 |
| [Magia](build/qa323b/result.json) | [80, 81, 66 y 106](build/qa323b/combat.json) | 4 / 4 | 5 de 5 | 8 | 23,85 |
| [Clásico](build/qa323c/result.json) | [76 y 91, dos de cada uno](build/qa323c/combat.json) | 4 / 4 | 5 de 5 | 5 | 36,03 |

Las tres partidas alcanzaron cuatro proyectiles remotos en vuelo a la vez. Se retiraron los doce efectos sin caducidad forzada, sin repeticiones y sin restos tras la salida de los jugadores. Se confirmó daño en 15 de 15 lanzamientos, contando tres ataques del sura de Android. El [cierre del entorno temporal](build/qa322/cleanup.log) comprobó que no quedaron cuentas, personajes, índices ni objetos y restauró la configuración.

El contador de dibujo se midió durante unos 2,7 segundos alrededor de cada descarga. Los valores proceden de una partida por grupo en un emulador Android 14 x86_64 a 2280 × 1080. No representan los FPS de pantalla ni demuestran una mejora sostenida del rendimiento. La carga gráfica del grupo de magia sigue siendo prioritaria. Quedan la comparación visual en PC, la validación física del Samsung y las sesiones prolongadas.

