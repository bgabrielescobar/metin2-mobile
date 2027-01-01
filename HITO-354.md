# Hito 354 · Jade 1.0.307 para LAN

**97 % estimado (+0)** · [APK](entregas/Jade-1.0.307-LAN-PC/Metin2-Base-Android.apk) · [Comparación gráfica](build/qa354/terreno.html)

## Audio del ninja

El [empaquetador](herramientas/game_audio_assets.py) da prioridad al archivo solicitado por PC. Si falta, el séptimo ataque de daga doble del ninja 5 usa la voz de combo7 de espada de una mano a los 66 ms. El ataque con arco usa attack.wav del mismo arco a los 165 ms. Son sustituciones documentadas en el manifiesto. Se mantienen los tiempos del balanceo, preparación y disparo. La [verificación de la APK](build/qa354/verify.py) confirmó los dos eventos, las otras 209 secuencias y los 196 archivos anteriores. Una muestra ya estaba empaquetada y se reutilizó. La APK tiene firmas v2 y v3 y se verificó su SHA-256.

## Monte Trueno

El [control de la sesión de prueba](herramientas/soak_world_guard.py) distingue pérdida de sesión, cambio de pantalla o mapa, descarga del terreno, muerte y cambio de proceso. El lanzador de Monte Trueno exige duración y ruta explícitas. Se registran por separado faltas de avance de dibujo y de paquetes. Solo para el personaje temporal, ante muerte confirmada y vida cero, espera 22 segundos y solicita revivir en el lugar una sola vez por incidente. Exige confirmación del servidor y vida positiva. Se detiene si cambia el entorno o si agota tres recuperaciones.

El incidente de la 1.0.306 no dejó datos suficientes para atribuir la causa. La corrección se hizo en el diagnóstico y recuperación de las pruebas. El ejecutable nativo del juego no cambió. Falta repetir la sesión física.

## Terreno

Se contrastaron [115 celdas y 57 materiales](build/qa354/graphics.json) de cinco mapas con los datos de PC. Las 805 comparaciones de altura, atributos, índices, minimapa, agua y dos capas de sombras coincidieron tras la conversión. Los materiales coincidieron en coordenadas UV y contenido del nivel de textura usado en Android. En Bahía hay 68 posiciones con índice 3 sin definición. En Monte Trueno hay 1.555 posiciones con índices 12 a 14 y solo diez materiales declarados. El [lector de PC](../client-src/src/PRTerrainLib/TextureSet.cpp#L56) omite definiciones ausentes. El port convierte esos índices a cero. Queda comprobar su apariencia en imágenes equivalentes de ambos motores.

La galería usa minimapas de PC y capturas anteriores del POCO. La versión 1.0.307 conserva los recursos gráficos de la 1.0.306. Las 47 pruebas locales pasaron. El contraste visual directo, la salida de audio del teléfono y la estabilidad sostenida continúan pendientes.
