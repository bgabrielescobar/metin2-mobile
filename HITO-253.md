# Hito 253 · Pausas durante el combate

[APK 1.0.212, código 314](build/qa253/1.0.212.apk). SHA-256 `f6127af2c1ba4b977bf66547cdc9265339e5c2d58c959b982b75a0ba28430cf4`. Se verificaron las [firmas v2 y v3](build/qa253/apk-verify.log), el [ZIP y las bibliotecas ARM64 y x86_64](build/qa253/package.txt).

## Cambios

El [cliente](plataformas/android/GameResources.cpp) pospone la búsqueda de puntos de prueba para caminar y cruzar celdas durante ataques de espada, arco o pulsación mantenida. Descarta los puntos fuera de pantalla, cubiertos por controles o sobre personajes antes de calcular la ruta. El movimiento iniciado por el jugador conserva las comprobaciones originales.

Los marcadores del suelo y los [efectos de experiencia](plataformas/android/DamageUi.inc) agrupan los envíos de vértices. Las transiciones de mezcla conservan el orden de los halos, núcleos y destellos. El [analizador](herramientas/android_frame_times.py) separa los tiempos de cada etapa, calcula sus máximos e identifica la distribución del fotograma más lento. Los máximos pueden corresponder a fotogramas diferentes.

## Resultados

Emulador Android 14 x86_64 con GPU del equipo, 800 × 450 y servidor local. Se comparan los dos combos completos del [hito 252](HITO-252.md) con una sesión por modalidad en esta APK. [Datos anteriores](build/qa253/before.json) y [actuales](build/qa253/combat.json).

| Métrica | Mantenido 1.0.211 | Mantenido 1.0.212 | Toques 1.0.211 | Toques 1.0.212 |
| --- | ---: | ---: | ---: | ---: |
| FPS medios durante el ataque | 44,38 | 54,97 | 46,55 | 56,63 |
| Intervalos | 87 | 109 | 91 | 111 |
| Percentil 95 en ms | 33,82 | 31,16 | 37,14 | 31,75 |
| Peor intervalo en ms | 121,47 | 138,84 | 63,74 | 43,19 |
| Máximo de marcadores y comprobaciones en ms | 111,59 | 5,65 | 22,07 | 4,13 |
| Máximo de efectos finales en ms | 38,70 | 18,80 | 57,48 | 3,53 |

El [botón mantenido](build/qa253/combo3.json) y los [toques separados](build/qa253/combo4.json) completaron cuatro movimientos sincronizados y cuatro ataques enviados. Ambos recibieron dos paquetes de daño al objetivo, una muerte y confirmación de reingreso. No se registraron contactos tardíos ni rechazos. [Captura del botón mantenido](build/qa253/combo3.png) y [captura por toques](build/qa253/combo4.png).

El [registro del botón mantenido](build/qa253/combo3-frames.log) muestra una pausa entre el tercer y cuarto golpe. De los 138,84 ms, 122,29 ms corresponden a preparación. En ese fotograma empezó a dibujarse botín. Para determinar la causa hay que medir por separado la preparación de cámara, actores y carga de modelos. Las dos muestras son cortas y la carga varía.

La [caminata](build/qa253/walk-world.json) alcanzó [57,10 FPS en 434 intervalos](build/qa253/walk.json), frente a 58,37 FPS en la versión anterior. El percentil 95 pasó de 19,92 a 29,17 ms. [Captura de llegada](build/qa253/walk.png).

El [cruce de celdas](build/qa253/seam-world.json) pasó con [56,46 FPS en 610 intervalos](build/qa253/seam.json). La preparación consumió 178,71 ms de los 190,86 ms del peor intervalo. Se confirmó la retirada de cuentas y accesos temporales en las cuatro sesiones.

Pasaron las [443 pruebas de Python](build/qa253/python.log), la [comparación gráfica de 80 dibujos](build/qa253/bench.log), la [prueba de interfaz y reanudación](build/qa253/smoke.json) y la [comprobación del teclado](build/qa253/pan.json).

[Avance total estimado](AVANCE-PORT.md) **63 %**. Las mejoras corresponden a funciones ya verificadas. Quedan la estabilidad prolongada y las pruebas en un teléfono ARM64.
