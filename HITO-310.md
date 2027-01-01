# Hito 310 · Resolución completa y gritos

[APK 1.0.268](entregas/Metin2-Base-Android.apk) · código 370 · [SHA-256](entregas/Metin2-Base-Android.apk.sha256) · [Avance](AVANCE-PORT.md) **87 %** (+0).

## Media hora en A1 a 1080 × 2280

El terreno reutiliza una muestra si coinciden los cuatro materiales. Los bordes conservan la mezcla original. Se descarta la profundidad al terminar cada pase y la inspección de sombras de QA usa una lectura diferida en GPU. Se registraron 856 lecturas y 852 cambios de máscara sin errores.

| Métrica | 1.0.267 | 1.0.268 |
|---|---:|---:|
| Dibujos del personaje por segundo | 53,63 | 59,15 |
| Peor ventana de unos 30 s | 24,33 | 54,10 |
| Ventanas por debajo de 50 de un total de 59 | 13 | 0 |
| Intervalos superiores a 50 ms | 1438 | 62 |
| Intervalos superiores a 100 ms | 138 | 5 |
| Pico en ms | 355,1 | 161,6 |
| PSS mediana en MiB | 207,63 | 206,43 |

[Comparación](build/qa310/performance.json) calculada con analyze de herramientas/check_render_intervals.py para qa309/emu267 y qa310/emu268. [Serie](build/qa310/emu268-world.jsonl) y [prueba](build/qa310/emu268.json) con seis comprobaciones de menú, nueve celdas y 1334 formas de colisión. El contador del personaje mide dibujos internos. [SurfaceFlinger](build/qa310/present.log) registró 60,925 FPS en la capa principal durante un periodo que también incluye carga y salida. La carga del PC pudo variar entre sesiones.

Quedan cinco pausas en los intervalos 968–999 s, 1090–1120 s y 1545–1576 s. Falta reproducirlas en movimiento y bajo carga de combate, repetir en el Samsung y contrastar con PC.

## Chat y gremio

Escribe `!Hola` en el chat del mapa para gritar. El cliente exige al menos nivel 3 y espera 15 segundos entre gritos. El servidor puede exigir nivel 15 según la configuración. La [prueba con dos personajes](build/qa310/guild-success.json) confirmó los canales 6 y 4 y el cambio de rango. [Captura](build/qa310/shout.png) y [cuatro pruebas nativas](build/qa310/tests.log). Queda verificar el alcance entre mapas.
