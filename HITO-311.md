# Hito 311 · Pared, visibilidad y combos

[APK candidata 1.0.269](entregas/candidata-1.0.269/Metin2-Base-Android.apk) · código 371 · [SHA-256](entregas/candidata-1.0.269/Metin2-Base-Android.apk.sha256). Se mantiene la [entrega 1.0.268](entregas/Metin2-Base-Android.apk) por la variación en memoria y fluidez. Avance **87 %**.

## Movimiento y combate a 1080 × 2280

El joystick descarta el desplazamiento residual de un eje inferior al 1,5 % del otro al buscar una salida lateral ante una colisión. El movimiento libre conserva la dirección original. El motor consulta solo resultados pendientes de visibilidad y espera dos vistas consecutivas iguales para pedir nuevas consultas. Al mover la cámara sigue dibujando los objetos cuya ocultación no puede confirmar.

La [referencia 1.0.268](build/qa311/wall.json) registró 21 contactos sin bloqueo completo. Con el mismo criterio la [1.0.269](build/qa311/wall269.json) se detuvo a 39,8 unidades de la pared 3995624896, recorrió 116 en paralelo y retrocedió 193. La referencia terminó antes del deslizamiento. Las trazas completas tienen distinta duración.

| Prueba | Ataques enviados | Paquetes de daño al objetivo | Muertes enemigas | Reentrada |
|---|---:|---:|---:|---|
| [Pulsaciones](build/qa311/combo269.json) | 4 | 3 | 1 | Sí |
| [Ataque mantenido](build/qa311/hold269.json) | 4 | 2 | 2 | Sí |

[Análisis de los fotogramas registrados](build/qa311/actions.json). En pulsaciones, 11 de 2858 intervalos superaron 50 ms y ninguno superó 100 ms. En ataque mantenido fueron 7 de 2471 y ninguno. Los registros abarcan las escenas de la prueba, incluida la preparación. La referencia de combate se ejecutó mientras se compilaba la candidata. La carga del PC no se controló.

## Media hora en A1

| Medida de la sesión completa | 1.0.268 | 1.0.269 |
|---|---:|---:|
| Dibujos del personaje por segundo | 59,15 | 58,11 |
| Ventanas por debajo de 50 de 59 | 0 | 3 |
| Intervalos superiores a 50 ms | 62 | 103 |
| Intervalos superiores a 100 ms | 5 | 4 |
| Pico en ms | 161,6 | 119,6 |
| PSS mediana en MiB | 206,43 | 216,20 |

[Comparación](build/qa311/performance.json) y [serie](build/qa311/emu269-world.jsonl). Los totales incluyen los dos intervalos de más de 50 ms anteriores a la primera muestra, uno superior a 100 ms. [SurfaceFlinger](build/qa311/present.log) registró 59,7 FPS en la capa principal. La [sesión](build/qa311/emu269.json) completó seis comprobaciones del menú sin reinicios ni errores de sombras. [Cinco pruebas nativas](build/qa311/tests.log) aprobadas.

Queda repetir los minutos 5 a 7 bajo carga comparable, revisar la memoria y contrastar en el Samsung. La medición de A1 es independiente de las pruebas breves de combate.
