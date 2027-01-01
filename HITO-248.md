# Hito 248 · Preparación gráfica de la escena en Android

[APK 1.0.208, código 310](build/qa248/1.0.208.apk). SHA-256 `79d58d1db0e039af2194d0643f815737393708e4c02e09c8249b07443963f12c`. Pasaron las [firmas v2 y v3](build/qa248/apk-verify.log) y la [verificación del ZIP y las bibliotecas x86_64 y ARM64](build/qa248/package.txt).

## Cambio

El tiempo atribuido a sombras en el [hito 247](HITO-247.md) incluía consultar al controlador el estado de OpenGL ES. Al entrar en el mundo, el juego controla toda la superficie EGL. Ahora establece un estado inicial conocido con las dimensiones de la superficie. Los efectos anidados conservan la restauración de estado. La interfaz posterior enlaza su propio programa, sus texturas y sus vértices.

El registro M2Frame separa la preparación gráfica de las sombras. Para comparar con registros anteriores, [el analizador](herramientas/android_frame_times.py) calcula la mediana de la suma por fotograma en setup_and_shadows. Rechaza capturas que mezclen los dos formatos.

## Prueba controlada

El [programa de prueba](herramientas/android_qa/world_state_bench.cpp) usa DynamicShadowView con una cámara fija, un triángulo y una máscara de 512 × 512 en una superficie EGL de 800 × 450. Se ejecutó en Android 14 x86_64 con el emulador 37.3.10 y la GPU del equipo. Alterna ambas rutas, verifica los píxeles en cuatro fotogramas de calentamiento y mide 20 muestras por ruta con sincronización final de GPU.

| Ronda | Preparación anterior | Preparación actual | Preparación y sombra anteriores | Preparación y sombra actuales |
| --- | ---: | ---: | ---: | ---: |
| [Primera](build/qa248/bench.log) | 60,458 ms | 0,032 ms | 81,996 ms | 19,232 ms |
| [Segunda](build/qa248/repeat.log) | 48,903 ms | 0,027 ms | 63,337 ms | 14,116 ms |

La máscara coincidió píxel por píxel en ambas rondas. Las cifras son medianas de una escena sintética. El coste de las consultas depende del controlador y puede ser muy diferente en teléfono.

## Validación y límites

Pasaron [435 pruebas Python](build/qa248/python.log), [cuatro pruebas nativas de combate](build/qa248/native-android.json), la [prueba de interfaz a 1280 × 720](build/qa248/smoke.json) y el [ajuste del teclado](build/qa248/pan.json). Se conservan las ventanas de los combos.

El motor de Docker no respondió. Quedan pendientes la caminata, la comprobación visual de la escena completa y los combos con servidor en esta APK. Los últimos resultados en vivo corresponden al hito 247. También falta probar en ARM64 físico.

[Avance estimado del port](AVANCE-PORT.md) **62 %**, sin cambio. La medición aislada no acredita rendimiento sostenido.
