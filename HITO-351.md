# Hito 351 · Rendimiento físico en POCO M5

**96 % estimado (+0)** · Jade 1.0.306 LAN, Android 14 ARM64, 2408 × 1080. [Gráficas por segundo](build/qa350/informe.html).

| Ruta | FPS fijos | FPS con giros | p95 con giros | Mayor intervalo con giros | PSS final | Regreso |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| [Bahía Arena Negra](build/qa350d/route-301-10101/motion.json) | 59,38 | 57,98 | 16,87 ms | 49,98 ms | 375,4 MiB | Control de regreso no disponible |
| [Monte Trueno](build/qa350d/route-302-10104/motion.json) | 59,90 | 59,56 | 16,79 ms | 33,60 ms | 416,3 MiB | Correcto |
| [Bahía, repetición](build/qa350e/route-301-10101/motion.json) | 59,76 | 59,68 | 16,78 ms | 49,86 ms | 357,7 MiB | Correcto |

Cada sesión incluyó unos 15 segundos de cámara fija y 12 deslizamientos alternos en unos 20 segundos. Se comprobaron los ángulos de cámara y se recalcularon los intervalos de presentación con las marcas de SurfaceFlinger. Las seis muestras sumaron unos 106 segundos, sin huecos ni intervalos superiores a 100 ms. La memoria corresponde al final de cada serie de giros.

El primer regreso en Bahía produjo PORTAL_CONTROL_NOT_READY_WORLD_BACK. La repetición pasó sin cambiar el cliente. El fallo queda abierto como intermitente. Faltan pruebas prolongadas en el dispositivo y con más jugadores.

La regla temporal para el teléfono se retiró. La regla LAN previa conserva 192.168.0.7, mientras que el servidor de prueba usa 192.168.0.6. Para futuras pruebas desde el móvil hay que volver a habilitar el acceso o actualizar la configuración con autorización. Se retiraron las cuentas y personajes de prueba.
