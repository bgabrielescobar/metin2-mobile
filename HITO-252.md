# Hito 252 · Renderizado del mundo y fotogramas presentados

[APK 1.0.211, código 313](build/qa252/1.0.211.apk). SHA-256 `9c90a82564e7faa9ca4528f2041ca6ba35f89527d517b66429fbb6e29aac62b2`. Pasaron la [verificación de firmas v2 y v3](build/qa252/apk-verify.log) y la [comprobación del ZIP y de las bibliotecas ARM64 y x86_64](build/qa252/package.txt).

## Cambios

El [estado inicial de la escena](plataformas/android/EffectGlState.h) configura el framebuffer de la superficie EGL, los valores de borrado, la lectura de píxeles y las cinco unidades de textura antes de dibujar el mundo. Las pasadas de sombras, terreno, objetos, árboles y agua reutilizan esos valores. Las cargas de recursos y dibujos sin ese contexto conservan la lectura del estado de entrada. El [botín](plataformas/android/GroundItemsView.inc) usa la misma configuración que los personajes. No se redujeron la resolución, la distancia de dibujo ni el número de actores.

El [registro de tiempos](herramientas/android_frame_times.py) separa cielo, botín y personajes sin contar dos veces su suma. Los tiempos parciales miden el trabajo del hilo que envía los comandos. La GPU puede completarlos después. Por ello se contrastó el intervalo completo con las presentaciones registradas por Android.

## Caminata con servidor local

Android 14 x86_64 en el emulador 37.3.10 con GPU del equipo a 800 × 450. Se descartaron cuatro fotogramas iniciales y el último sin intervalo posterior. [Captura](build/qa252/walk.png), [registro](build/qa252/walk.log) y [verificación de movimiento](build/qa252/walk-world.json).

| Medición | [1.0.210](build/qa251/walk.json) | [1.0.211](build/qa252/walk.json) |
| --- | ---: | ---: |
| Intervalos | 198 | 460 |
| FPS medios | 21,41 | 58,37 |
| Mediana por fotograma | 44,81 ms | 16,82 ms |
| Percentil 95 | 57,28 ms | 19,92 ms |
| Intervalo más largo | 94,84 ms | 68,93 ms |

En una [segunda sesión](build/qa252/minute-world.json), tras la caminata, se mantuvo al personaje quieto. El [muestreo de SurfaceFlinger](herramientas/android_presentation.py) midió 3.608 intervalos en 60,133 s, con 60,00 FPS medios, percentil 95 de 18,24 ms y máximo de 23,17 ms. Se deduplicaron las marcas de presentación y se exigió solapamiento entre lecturas. El [registro del juego](build/qa252/minute.json) incluye la caminata y la espera, con 59,88 FPS medios en 4.066 intervalos.

Para repetir la medición en el servidor de prueba, usar `python herramientas/world_live_smoke.py --android-only --verify-movement --verify-presentation --serial emulator-5584 --timeout 60`.

## Combate

La [primera pulsación mantenida](build/qa252/combo3.json) y los [primeros toques](build/qa252/combo4.json) alcanzaron cuatro pasos sincronizados, tres ataques enviados y una muerte. El objetivo ya no estaba seleccionado al llegar el cuarto contacto. Se conservan los fallos de la comprobación de cuatro envíos. Las medias durante los ataques fueron 42,25 y 36,08 FPS respectivamente.

| Repetición | Intervalos durante el ataque | FPS medios | Percentil 95 | Máximo |
| --- | ---: | ---: | ---: | ---: |
| [Botón mantenido](build/qa252/combo5.json) | 87 | 44,38 | 33,82 ms | 121,47 ms |
| [Toques separados](build/qa252/combo6.json) | 91 | 46,55 | 37,14 ms | 63,74 ms |

Las dos repeticiones pasaron con cuatro ataques enviados, dos paquetes de daño al objetivo, una muerte y reingreso. Se verificó la retirada de cuentas y accesos temporales en las cuatro sesiones. [Tiempos durante el combate](build/qa252/combat.json), [captura del botón mantenido](build/qa252/combo5.png) y [captura por toques](build/qa252/combo6.png). Los ataques son muestras cortas. En el [registro del botón mantenido](build/qa252/combo5-frames.log), a las 23:49:52.777, la etapa de marcadores y comprobaciones de prueba ocupó 111,59 ms del intervalo de 121,47 ms. Conviene separar el coste de los marcadores del de los diagnósticos antes de optimizar esa etapa.

## Avance

Pasaron [442 pruebas Python](build/qa252/all-python.log), la [comparación de píxeles de sombra y estado gráfico](build/qa252/bench.log), la [prueba de interfaz a 1280 × 720](build/qa252/smoke.json) y el [ajuste del teclado](build/qa252/pan.json). Se cerraron el servidor de prueba y el emulador.

El [avance estimado](AVANCE-PORT.md) pasa del 62 % al **63 %**. Rendimiento, estabilidad y distribución sube de 2 a 3 por superar los 30 FPS medios en caminata y combate con servidor Android y comprobar la presentación durante un minuto en reposo. Combos se mantiene en 3. Faltan sesiones largas con carga, pruebas en un teléfono ARM64 y validación de la entrega.
