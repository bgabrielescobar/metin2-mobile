# Hito 254 · Carga de recursos durante el movimiento y el combate

[Android 1.0.213, código 315](build/qa254/1.0.213.apk). SHA-256 `f623bddfe7c5ee1a436b6f941a5c62a7f28467496d68d2228351dee628a39f5d`. Verificación de [firmas v2 y v3](build/qa254/apk-verify.log), [ZIP y bibliotecas ARM64 y x86_64](build/qa254/package.txt).

## Cambios

El [cliente](plataformas/android/GameResources.cpp) prepara el estado de OpenGL antes de actualizar los recursos del mundo. Las cargas parciales de terreno, agua y objetos del suelo reutilizan los valores conocidos para transferir datos sin consultar al controlador en cada bloque. Fuera de ese contexto se conservan y restauran los valores previos. Se mantienen la resolución y los límites de carga por fotograma.

El [analizador](herramientas/android_frame_times.py) separa cámara, recopilación de objetos, actualización de recursos y pose local. La configuración de OpenGL se contabiliza aparte. La [prueba gráfica](build/qa254/bench.log) verificó la restauración de los parámetros de transferencia y el búfer de píxeles, y obtuvo sombras idénticas. Pasaron las [444 pruebas automatizadas](build/qa254/python.log).

## Mediciones

Emulador Android 14 x86_64 con GPU del equipo, 800 × 450 y servidor local. Cada par compara el [hito 253](HITO-253.md) con esta versión. El percentil 95 indica el tiempo que no superó el 95 % de los fotogramas.

| Prueba | Intervalos | FPS medios | Percentil 95 (ms) | Máximo (ms) |
| --- | ---: | ---: | ---: | ---: |
| [Caminata](build/qa254/walk.json) | 434 → 490 | 57,10 → 56,62 | 29,17 → 29,73 | 66,91 → 54,75 |
| [Cruce de celdas](build/qa254/seam.json) | 610 → 620 | 56,46 → 56,38 | 29,14 → 29,92 | 190,86 → 75,28 |
| [Mantenido](build/qa254/combo3.json) | 109 → 89 | 54,97 → 45,33 | 31,16 → 44,42 | 138,84 → 94,76 |
| [Toques](build/qa254/combo4.json) | 111 → 95 | 56,63 → 48,76 | 31,75 → 42,86 | 43,19 → 59,01 |

Los recorridos de [caminata](build/qa254/walk-world.json) y [cruce](build/qa254/seam-world.json) pasaron sin intervalos de más de 100 ms. En los peores fotogramas la actualización de recursos ocupó 48,35 y 65,69 ms respectivamente. El promedio y el percentil 95 empeoraron ligeramente. Una sesión por recorrido no permite establecer una mejora sostenida. [Captura del cruce](build/qa254/seam.png).

## Combate

Se midieron los intervalos entre marcas de ataque con el mismo método que en la [versión anterior](build/qa253/combat.json). En la [segunda pulsación mantenida](build/qa254/combo5.json) se registraron 97 intervalos, 49,33 FPS, percentil 95 de 35,13 ms y máximo de 47,06 ms. Las [tres sesiones completas](build/qa254/combat.json) terminaron sin marcas de impacto tardías ni rechazos. Bajaron los FPS medios de combate. El peor intervalo por toques dedicó solo 0,20 ms a actualizar recursos.

Pasaron ambas pruebas de pulsación mantenida y una de tres por toques. La [segunda por toques](build/qa254/combo6.json) terminó con el personaje muerto. La [tercera](build/qa254/combo8.json) agotó el tiempo de espera sin confirmar daño al objetivo. En ambas se enviaron cuatro ataques y se registraron las cuatro etapas de animación y sincronización, pero el contador de daño al objetivo quedó en cero. Conviene registrar el identificador del objetivo al pulsar, al impactar y al procesar el daño para distinguir cambios de objetivo de impactos sin confirmar.

Se verificó la limpieza de las siete sesiones con servidor. Pasaron las pruebas de [interfaz y reanudación](build/qa254/smoke.json) y [teclado](build/qa254/pan.json) a 1280 × 720. Se cerraron el servidor y el emulador.

[Avance total estimado](AVANCE-PORT.md) **62 %**. Combos baja de 3 a 2 por los fallos de la modalidad por toques. Rendimiento conserva 3 puntos. Quedan pendientes las sesiones prolongadas y la validación en teléfono ARM64.
