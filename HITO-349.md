# Hito 349 · Jade 1.0.306 · Movimiento y memoria

[APK de la LAN](entregas/Jade-1.0.306-LAN-PC/Metin2-Base-Android.apk) · [Gráficas interactivas](build/qa349/informe.html) · [Datos](build/qa349/comparativa.json) · [Avance](AVANCE-PORT.md)

**Avance estimado · 96 % (+0).** Pruebas en un emulador de Android 14 x86-64 con la GPU del PC. Faltan la validación física de estas mejoras y las pruebas de varias horas de la nueva versión.

## Qué cambia

El [reloj visual](plataformas/android/WorldFrameGate.h) promedia los ocho intervalos más recientes en una ventana de memoria fija. Compensa los pares de pasos cortos y largos de la cámara y de las animaciones que siguen el reloj de escena. El retraso está limitado a 20 ms. Al entrar a un mapa o superar 50 ms entre muestras se reinicia el filtro. El juego conserva el tiempo real para la red, el movimiento y los impactos.

La [gestión de modelos](plataformas/android/ActorView.cpp) registra los modelos solicitados o dibujados. Pasados 60 segundos de inactividad, el juego puede retirar un modelo cada dos segundos entre personajes cargados por demanda, equipo remoto y objetos del suelo. Se aplaza mientras haya cargas en curso. Los avisos de Android permiten retirar modelos que ya no se usan sin cancelar la partida. La devolución de páginas libres durante un aviso se programa fuera del hilo de dibujo. La recreación del contexto vuelve a liberar las páginas temporales de la carga. En Android 14 y posteriores se solicita la purga completa durante la destrucción de los recursos gráficos.

## Intervalos entre fotogramas

Mediciones en reposo a 1280 × 720 y durante diez giros de cámara por mapa a 2340 × 1080. Se usaron los mismos portales y se comprobó que coincidieran el entorno, las sombras, los modelos de árboles y el color de la niebla. La columna de paso visual corresponde a la animación del cliente. Las demás proceden de las imágenes presentadas por Android. El p95 es el tiempo que no supera el 95 % de los intervalos.

| Mapa | Versión | Paso visual p95 | Pantalla p95 en reposo | FPS al girar | Pantalla p95 al girar |
|---|---|---:|---:|---:|---:|
| Bahía Arena Negra | 1.0.305 | 17,30 ms | 17,99 ms | 59,99 | 18,16 ms |
| Bahía Arena Negra | 1.0.306 | 16,88 ms | 18,14 ms | 60,00 | 19,00 ms |
| Monte Trueno | 1.0.305 | 17,47 ms | 18,32 ms | 59,99 | 17,93 ms |
| Monte Trueno | 1.0.306 | 18,23 ms | 31,65 ms | 59,12 | 31,10 ms |

La mejora al suavizar el movimiento no elimina la irregularidad de la pantalla. En Monte Trueno la pasada completa fue peor que la referencia. Una pasada anterior de la misma 1.0.306 dio 60,01 FPS y un p95 de 18,37 ms al girar, antes de que se interrumpiera su prueba de memoria. El [hito anterior](HITO-348.md) también registró variaciones entre pasadas de una misma versión. No se puede dar por resuelto el problema de presentación.

En las [trazas con tirones de la sesión anterior](build/qa349/replay.json) se procesaron los mismos 1.472 intervalos con el algoritmo anterior y el nuevo [reproductor de tiempos](herramientas/android_qa/frame_clock_replay.cpp). Los pasos visuales por encima de 25 ms bajaron de 115 a 8, un 93 % menos. Es una comparación de los dos cálculos con entradas comunes. Los registros originales de animación contenían 117 pasos largos. La diferencia se debe a que en la reproducción se usa la separación entre inicios de fotograma y se reinician ambos relojes al principio de cada ventana. Esta reducción no equivale a un 93 % menos de tirones en pantalla.

## Memoria y estabilidad

Tras volver a Bahía dos veces, la memoria proporcional PSS evolucionó de 200,6 a 207,0 y 224,1 MiB con la 1.0.305. En la 1.0.306 pasó de 200,6 a 212,0 y 210,1 MiB. La última lectura fue 14 MiB menor. Es una comparación de una pasada por versión.

En Monte Trueno la 1.0.305 registró 207,6 → 208,9 → 210,3 MiB. La 1.0.306 registró 209,2 → 222,4 → 210,6 MiB. La segunda vuelta de la versión nueva incluye una sesión de 15 minutos entre las dos recargas. Las dos últimas lecturas de cada versión no permiten concluir que el ahorro de Bahía se repita en todos los mapas.

La prueba continua de la 1.0.306 duró 900,69 segundos a 2340 × 1080. Se enviaron 180 gestos y se comprobaron 60 cambios de ángulo entre 61 muestras. Se recibieron 8.602 paquetes adicionales en el mismo proceso y se procesaron los dos avisos de memoria. No hubo cambios de mapa, reinicios ni huecos en la traza. La sesión no necesitó retirar modelos por inactividad, por lo que la regla de caducidad sigue pendiente de una prueba de campo con más personajes.

| Memoria en MiB | Inicio | Mediana del primer minuto | Mediana del último minuto | Pico | Final |
|---|---:|---:|---:|---:|---:|
| PSS | 210,09 | 215,37 | 214,79 | 216,04 | 214,76 |
| Heap nativo privado | 158,92 | 164,38 | 163,76 | 165,06 | 163,73 |

Durante el calentamiento subió la memoria. Después se estabilizó. Las medianas de PSS y memoria nativa bajaron 0,58 y 0,62 MiB respectivamente. Una sesión de quince minutos en una ubicación no descarta fugas lentas.

Android presentó 53.709 intervalos a 59,64 FPS de media. El p95 fue 30,96 ms, el peor intervalo duró 48,65 ms y 8.374 superaron 25 ms. En los [53.710 registros internos](build/qa349/session-frame-times.json), el p95 entre dibujos fue de 31,08 ms y el p95 del paso visual de 18,35 ms. Hubo 405 pasos visuales superiores a 25 ms.

Se registraron dos intentos incompletos antes de la pasada final. Android rechazó un aviso de nivel bajo después del crítico. En el siguiente intento, una recarga del terreno y el cambio de posición reiniciaron el contador de dibujo. Se corrigió el orden de los avisos y el análisis del contador. La recarga no volvió a ocurrir en la sesión completa. Los intentos anteriores no se suman al tiempo ni a las métricas de la pasada final.

[Mediciones de la sesión](build/qa349e/route-302-10104/soak.json) · [Muestras de Android](build/qa349e/route-302-10104/soak.jsonl) · [Verificador independiente](herramientas/android_session_metrics.py)

## Validación

Pasaron [12 pruebas de Windows](build/qa349/ctest.log), [328 pruebas de Python](build/qa349/suite-complete.log) y [8 comprobaciones del analizador de sesiones](build/qa349/session-tests.log). La [prueba nativa](plataformas/android/tests/world_frame_gate_test.cpp) incluye cuatro horas simuladas de uso de caché, avisos mientras hay cargas, cambios de frecuencia y 432.000 intervalos alternos. El tiempo simulado se contabiliza aparte.

Versión interna 408, con ARM64 y x86-64. Las dos APK de depuración tienen firmas v2 y v3 y se [comprobó](build/qa349/comparison.json) que contienen el mismo código y 13.008 entradas comunes. La [configuración de la LAN](build/qa349/lan.log) conserva 192.168.0.6. Se retiraron las cuentas, los personajes y el emulador temporal. Se cerraron los servidores de prueba y se restauró la configuración previa.
