# Hito 348 · Jade 1.0.305 · Interfaz y estabilidad al volver a Android

[APK LAN](entregas/Jade-1.0.305-LAN-PC/Metin2-Base-Android.apk) · [Comparación interactiva](build/qa348/informe.html) · [Mediciones](build/qa348/comparativa.json) · [Avance](AVANCE-PORT.md)

**Avance estimado del port · 96 % (+0).** El dibujo de la interfaz requiere menos envíos a la GPU. Sigue pendiente la regularidad de los fotogramas en pantalla y la validación en el Samsung.

## Qué cambia para el jugador

El [motor de dibujo](../port-android/prototipo/src/d3d9lite.cpp) admite hasta ocho texturas en un grupo de triángulos de la interfaz. Respeta el orden de las transparencias, separa los cambios de estado y usa una copia de los vértices. [GameResources](plataformas/android/GameResources.cpp) lo activa en el HUD del mundo. En ambos mapas, los mismos 52 elementos pasaron de 39 grupos a 1. Las regiones de los botones de acción y del menú inferior coincidieron píxel por píxel en las capturas de 720p. El cielo, la niebla, los modelos de árboles y las sombras del terreno se comprobaron con los registros de escena.

Cuando Android notifica dos veces la misma pausa, se evita repetir la cancelación si la sesión ya terminó y no hay conexión ni autenticación pendientes. Al volver, se inicia sesión de nuevo. No se conserva la contraseña.

## Rendimiento observado

Emulador temporal de Android 14 x86-64 con GPU del PC. Se cruzaron los portales de Cabo Dragón a Bahía Arena Negra y de Bosque de la Niebla a Monte Trueno. Se midieron unos doce segundos en reposo por mapa a 1280 × 720 tras el calentamiento. El p95 es el tiempo que no supera el 95 % de los intervalos de presentación de Android.

| Mapa | Versión y pasada | FPS | p95 | Media de interfaz | Intervalos >25 ms |
|---|---|---:|---:|---:|---:|
| Bahía | 1.0.304 inicial | 60,00 | 18,05 ms | 877 µs | 0 de 760 |
| Bahía | 1.0.305 completa | 59,54 | 31,15 ms | 720 µs | 154 de 756 |
| Bahía | 1.0.304 control final | 59,69 | 30,96 ms | 807 µs | 134 de 756 |
| Monte | 1.0.304 inicial | 60,00 | 18,03 ms | 910 µs | 0 de 764 |
| Monte | 1.0.305 completa | 59,83 | 30,98 ms | 787 µs | 131 de 716 |
| Monte | 1.0.304 control final | 59,53 | 30,74 ms | 873 µs | 133 de 759 |

En la pasada completa de la 1.0.305, el tiempo medio de las etapas de interfaz bajó un 17,9 % en Bahía y un 13,5 % en Monte respecto a la primera referencia. Al repetir la versión anterior al final, el ahorro de la nueva fue del 10,8 % y el 9,8 % respectivamente. Los intervalos de presentación p95 de la nueva fueron 0,20 y 0,25 ms más altos que los del control final. No se demostró una subida sostenida de FPS. La variación entre pasadas de la propia 1.0.304 supera la diferencia entre ambas versiones al final.

En 277 de los 285 intervalos superiores a 25 ms hubo un intervalo vecino inferior a 10 ms. Esto explica cómo se puede observar un tirón con una media cercana a 60 FPS. La suma de las etapas instrumentadas del juego nunca superó 4,68 ms en esas dos ventanas. El [analizador](herramientas/compare_frame_pacing.py) cuenta cada etapa una sola vez. La GPU, la espera al presentar y el sistema operativo requieren medición aparte. No hay evidencia suficiente para asignar el problema a uno de ellos.

El primer intento de la 1.0.305 registró 59,53 y 59,87 FPS antes de fallar la automatización al regresar a la aplicación. En Bahía se comprobó la carga de recursos demasiado pronto. En Monte, el [control de reintentos](herramientas/qa_read_retry.py) trató una orden de cambio de resolución sin salida de texto como si fuera una consulta fallida. Se corrigieron ambas comprobaciones y se repitieron los recorridos completos. El informe conserva las mediciones iniciales.

## Giros de cámara y regreso al mundo

| Mapa a 1920 × 1080 | Giros | FPS | p95 | Peor intervalo | PSS antes y tras ambos regresos |
|---|---:|---:|---:|---:|---|
| Bahía Arena Negra | 10 | 59,54 | 28,64 ms | 45,60 ms | 202,0 → 209,6 → 221,2 MiB |
| Monte Trueno | 10 | 59,68 | 30,59 ms | 34,47 ms | 209,6 → 217,5 → 216,9 MiB |

Cada ruta incluyó dos salidas al inicio de Android y dos regresos al mapa en el mismo proceso. Se comprobó la desconexión de la sesión anterior, la contraseña vacía, la nueva conexión segura, el personaje y la carga del terreno. [Bahía](build/qa348c/route-301-10101/resume.json) y [Monte](build/qa348c/route-302-10104/resume.json) registran el consumo PSS a 720p. Se cambió de resolución entre la primera y segunda vuelta. Las mediciones de memoria son breves y pueden incluir cachés. Hace falta repetir el ciclo durante más tiempo para comprobar si el consumo se estabiliza.

Los [giros en Bahía](build/qa348c/route-301-10101/full.json) y [giros en Monte](build/qa348c/route-302-10104/full.json) duraron 9,44 y 8,98 segundos. El emulador limitó la superficie a 1920 × 1080. Quedan pendientes el panel de 2340 × 1080 del teléfono, las sesiones de varias horas, el audio, la revisión gráfica y el marcador de guerra en el Samsung.

## Validación de la entrega

Pasaron [175 comprobaciones gráficas](build/qa348/host.log), [12 pruebas de Windows](build/qa348/ctest.log) y [328 pruebas de Python](build/qa348/suite-complete.log). La [comparación de los paquetes](build/qa348/comparison.json) verificó 13.008 entradas comunes y el mismo código. Versión interna 407 con ARM64 y x86-64, firmas de depuración v2 y v3. La APK de entrega usa la [LAN 192.168.0.6](build/qa348/lan.log). Se retiraron las cuentas y personajes de prueba, se restauró la configuración de red y se cerraron el servidor aislado y el emulador temporal.
