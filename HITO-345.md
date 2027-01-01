# Hito 345 · Revisión de la sincronización

[Comparación de fotogramas](build/qa347/informe.html) · [Pruebas](build/qa345/ctest.log) · [Siguiente revisión](HITO-346.md)

La sincronización por señal de pantalla de Jade 1.0.301 redujo la frecuencia de presentación. Jade 1.0.302 ensayó una fecha de presentación para cada imagen y dejó libre el hilo de dibujo. El emulador notificó un periodo de 16.666.666 ns. La espera fija tampoco dio el resultado buscado.

| Mapa | Versión | FPS presentados | Intervalo p95 | Más de 25 ms |
|---|---|---:|---:|---:|
| Bahía Arena Negra | 1.0.300 | 59,44 | 30,98 ms | 119 de 734 |
| Bahía Arena Negra | 1.0.301 | 56,10 | 31,26 ms | 147 de 679 |
| Bahía Arena Negra | 1.0.302 | 54,30 | 31,86 ms | 154 de 657 |
| Monte Trueno | 1.0.300 | 59,50 | 31,06 ms | 126 de 718 |
| Monte Trueno | 1.0.301 | 55,79 | 31,27 ms | 145 de 674 |
| Monte Trueno | 1.0.302 | 54,77 | 31,73 ms | 147 de 665 |

En las ventanas de la 1.0.302 hubo 786 y 790 registros de dibujo en el cliente frente a 657 y 665 intervalos de presentación en Android. Las series usan el reloj monotónico del dispositivo y miden fases diferentes. El [comparador](herramientas/compare_frame_pacing.py) conserva ambas. Comparar solo los registros internos sobreestimaría la fluidez.

Se comprobó además el comportamiento de un temporizador de 60 Hz en el emulador sin renderizar con el [programa de diagnóstico](build/qa344/clock.cpp). En 240 ciclos se observaron [25 intervalos superiores a 25 ms](build/qa344/deadlines.txt). El entorno también introduce variación. Se desconoce qué parte de los saltos observados en el juego corresponde al dispositivo virtual.

**Avance del port · 96 % (+0).** La 1.0.302 se descartó como entrega final.
