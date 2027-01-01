# Hito 353 · Contraste de entornos y audio en POCO M5

**97 % estimado (+0)** · Jade 1.0.306 LAN. [Galería y gráficas](build/qa353/informe.html) · [Auditoría de recursos](build/qa353/extended.json)

## Comparación con PC

Se contrastaron los archivos de PC convertidos con la APK. Coincidieron 355 comprobaciones de entorno en 67 de 69 mapas y las 30 texturas de agua. El mapa 101 tiene terreno reconstruido y al 103 le falta el entorno original. Las cinco llegadas de referencia coinciden en alturas, atributos, minimapas, sombras y datos de agua. En Bahía la conversión cambia 64.343 índices de suelo y envía 13 valores no nulos al índice cero. La salida coincide con esa transformación. Hay que revisar esos 13 valores.

Los cinco perfiles de niebla coinciden con la telemetría del POCO. Para Monte Trueno se usó la ruta completa del hito 351 como referencia adicional. Las vistas no mostraron agua y no se capturó la misma cámara en el cliente de PC. No se acredita equivalencia visual total.

## Audio

El [manifiesto](build/qa353/audio-audit.json) coincide con 196 archivos, incluidas cinco pistas. Dos guiones del ninja señalan muestras ausentes en PC, combo7.wav de doble daga y attack1.wav de arco. [Android registró](build/qa353/playback.log) 199 efectos preparados sin fallos y reproducción de música. Son recuentos de alcance distinto. No se confirmó sonido de impacto en los ataques sin objetivo. Solo se verificó por software.

## Estabilidad

El primer lanzador omitió la duración y se reinició la lista de cinco rutas dentro del plazo. Cuatro completaron la salida. Monte Trueno dio 59,12 FPS en reposo y 59,60 FPS en giros breves. La [sesión parcial](build/qa353/partial.json) registró 19 giros durante 545,88 segundos con 59,35 FPS en 60,39 segundos de muestras. La memoria PSS osciló entre 404,67 y 433,16 MiB. La temperatura máxima de batería fue de 33 °C.

La comprobación SOAK_WORLD agrupaba entrada al mundo, conexión segura, terreno, mapa y estado de muerte. No identifica qué condición falló. El evento KILL_AND_GO del servidor por sí solo no confirma muerte del personaje ni desconexión. Queda pendiente una sesión completa. La cuenta de prueba se retiró, el contenedor se detuvo, la regla temporal dejó de estar activa y se cerró el puente ADB.
