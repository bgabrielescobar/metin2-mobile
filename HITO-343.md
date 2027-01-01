# Hito 343 · Jade 1.0.300 · Carga de mapas y multijugador

[APK para LAN](entregas/Jade-1.0.300-LAN-PC/Metin2-Base-Android.apk) · [Comparación de recorridos](build/qa343/loads.json) · [Avance general](AVANCE-PORT.md)

## Entrada al mundo

| Portal | 1.0.299 | 1.0.300 | Reducción observada |
|---|---:|---:|---:|
| Cabo Dragón → Bahía Arena Negra | 5,94 s | 3,06 s | 48,4 % |
| Bosque de la Niebla → Monte Trueno | 10,49 s | 4,38 s | 58,3 % |

Una pasada por ruta y versión en el mismo emulador Android 14 x86-64, con GPU del PC, 1280 × 720 en horizontal y servidor local de pruebas. Los tiempos van desde la primera muestra de transferencia hasta el primer estado de mundo con el terreno cargado. ADB muestreó aproximadamente cada cuarto de segundo. El orden de ejecución, la caché y la carga del PC pueden influir. Las cifras describen estos dos recorridos.

El temporizador interno de instalación de recursos bajó de 4,45 a 1,48 s en Bahía y de 8,25 a 2,18 s en Monte Trueno. Mide el tiempo acumulado que el hilo de renderizado dedica a publicar los recursos. El [comparador](herramientas/compare_portal_loads.py) verifica el origen, el destino, la entrada al mundo, la limpieza de las cuentas, la geometría y texturas de árboles, el cielo y la niebla. La comparación de contadores no sustituye una inspección visual frente al PC.

[MapGpuUpload.h](plataformas/android/MapGpuUpload.h) guarda solo los enlaces de OpenGL que cambia cada operación y sube en una sola llamada las texturas que caben en el bloque. Las grandes conservan la subida por filas. [GameResources.cpp](plataformas/android/GameResources.cpp) permite hasta dos lotes adicionales de geometría pequeña al entrar, con un máximo de 12 mallas y 2 MiB compartidos. Antes de abrir otro lote comprueba la pausa y si ya han transcurrido 4 ms. Una llamada al controlador puede superar ese tiempo. La recuperación del contexto conserva el límite anterior.

En las ventanas de unos seis segundos en reposo, la 1.0.300 presentó 59,69 y 59,86 FPS sin intervalos superiores a 100 ms. El percentil 95 empeoró de 18,08 a 31,14 ms y de 17,99 a 30,90 ms. Falta repetir las mediciones con carga controlada y en el Samsung para aislar la causa.

## Recepción multijugador

[GameClient.cpp](compartido/src/GameClient.cpp) limita cada lectura al espacio libre del búfer de 64 KiB. Los paquetes del mundo se consumen en orden sin copiar cada uno a un vector temporal ni desplazar toda la cola en cada mensaje. Los datos parciales esperan a la lectura siguiente.

La [prueba de capacidad](compartido/tests/game_client_test.cpp) fragmenta 5.460 actualizaciones de posición y envía inmediatamente un reemplazo de personaje. El cliente anterior terminó con [BUFFER_LIMIT](build/qa343/red.log). Con el parche se verifican el número de actualizaciones, la posición final, el reemplazo y la liberación de espacio al salir un personaje.

La [prueba de chat](build/qa343b/crosschat/result.json) conectó el emulador en A1 y un cliente de prueba de PC en A3. Pasaron los gritos en ambos sentidos, el tiempo de espera antes de repetirlos, el aislamiento del chat local, cinco mensajes privados, la separación de borradores, la restauración del aviso y la limpieza del historial. Se ejecutó sin salida de audio.

## Verificación y entrega

- Pasaron [10 pruebas de C++](build/qa343/ctest.log) y [8 adicionales](build/qa343/extra.log), incluidas habilidades, combate, arco remoto y acciones del mundo. Pasaron [298 pruebas de Python](build/qa343/suite-final.log) y [7 del comparador](build/qa343/metrics.log).
- La [comparación de APK](build/qa343/comparison.json) confirmó 13.008 entradas comunes y el mismo código para ARM64 y x86-64. Ambas llevan versión interna 402 y firmas de depuración v2 y v3. La [red local](build/qa343/lan.log) coincide en 192.168.0.6.
- Se retiraron los accesos de prueba, los reenvíos de puertos y el emulador temporal. El contenedor aislado quedó apagado con cero cuentas y personajes de prueba antes del cierre. Se restauraron los archivos del servidor habitual.

**Avance total estimado del port · 96 % (+0).** Quedan la comparación gráfica y de audio con PC en el Samsung, el marcador de guerra y la estabilidad prolongada en el teléfono. Esta sesión cubrió dos rutas y dos clientes conectados durante una prueba breve.
