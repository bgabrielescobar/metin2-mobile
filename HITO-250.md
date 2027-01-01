# Hito 250 · Envío de vértices de la interfaz

[APK 1.0.209, código 311](build/qa250/1.0.209.apk). SHA-256 `a462daabf80e0e9cdd0aae001a18673473d2a3c612bfe6dfac6de3ea86d1f9b2`. Se comprobaron las [firmas v2 y v3](build/qa250/apk-verify.log), el [ZIP y las bibliotecas ARM64 y x86_64](build/qa250/package.txt).

## Dibujo

En la interfaz del mundo, el [renderizador](../port-android/prototipo/src/d3d9lite.cpp) copia los vértices y conserva las texturas y el tipo de primitiva de cada dibujo. Envía juntos hasta 256 KiB de vértices compatibles. Omite los enlaces de textura repetidos dentro de cada grupo. Mantiene el orden original, incluido el de las transparencias. Los cambios de estado, formato, tamaño de vértice o contenido de las texturas envían primero los dibujos pendientes. Las entradas mayores que el límite se envían directamente.

Las [95 comprobaciones con OpenGL simulado](build/qa250/ui-test.log) incluyen el límite del búfer y los cambios de textura. En Android, la [prueba gráfica](herramientas/android_qa/ui_batch_test.cpp) comparó el envío inmediato con el agrupado usando 80 dibujos superpuestos. [Coincidieron los 16.384 píxeles RGBA](build/qa250/bench.log). Pasaron [438 pruebas Python](build/qa250/python.log).

## Medición

M2Frame conserva el tiempo total de interfaz y efectos. El [analizador](herramientas/android_frame_times.py) también comprueba la suma de los tres tiempos parciales. `effects` abarca los efectos finales y la comprobación previa al HUD. `indicators` incluye la preparación de barras, daño y objetivo. `controls` incluye los controles y el envío al final del grupo, que puede contener vértices anteriores. Estos son tiempos del hilo de dibujo. Para comparar versiones se usa el total.

La [caminata con servidor local](build/qa250/walk-world.json) pasó en Android 14 x86_64 con el emulador 37.3.10 y GPU del equipo a 800 × 450. Se revisaron la [captura anterior](build/qa249/walk.png) y la [actual](build/qa250/walk.png). Los controles, textos y barras aparecen en ambas.

| Caminata | [1.0.208](build/qa249/walk.json) | [1.0.209](build/qa250/walk.json) |
| --- | ---: | ---: |
| Intervalos | 86 | 182 |
| FPS medios | 9,56 | 20,80 |
| Mediana por fotograma | 99,54 ms | 46,00 ms |
| Percentil 95 por fotograma | 131,75 ms | 56,93 ms |
| Intervalos de más de 100 ms | 39 | 0 |
| Mediana de interfaz y efectos | 49,61 ms | 1,35 ms |
| Mediana de preparación gráfica y sombras | 12,77 ms | 10,75 ms |
| Mediana de terreno | 22,15 ms | 19,56 ms |

Se omitieron cuatro fotogramas al principio y el último sin intervalo posterior. La carga de fondo y los actores visibles pueden variar. El [registro actual](build/qa250/walk.log) sitúa el terreno como la etapa más costosa de la caminata. Falta medir sesiones largas y hardware ARM64.

## Combate

El [combo por toques](build/qa250/combo1.json) completó cuatro pasos, cuatro ataques y el reingreso. La [media durante los ataques](build/qa250/combat.json) subió de 7,11 a 11,32 FPS con 22 intervalos en la nueva versión. [Captura](build/qa250/combo1.png).

La [pulsación mantenida](build/qa250/combo2.json) falló. El [registro](build/qa250/combo2.log) muestra dos primeros golpes independientes. El tiempo de animación pasó de 525,79 a 646,54 ms, saltando la ventana de continuación de 533,33 a 632,56 ms. Se verificó la limpieza de las dos sesiones. Al fallar una modalidad, la puntuación de combos baja temporalmente a 2 y el avance total estimado queda en **61 %** para 1.0.209.
