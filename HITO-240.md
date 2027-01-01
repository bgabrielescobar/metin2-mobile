# Hito 240 · Rendimiento de dibujo y movimiento

[APK 1.0.200, código 302](build/qa240/1.0.200.apk). Se verificaron la firma v2 y v3, el contenido del ZIP, el catálogo de objetos, el paquete de iconos y las bibliotecas de ARM64 y x86_64. SHA-256 `63c6f6efe2c3577fa2fc2ae492ff2461e050d5ef7def24994871b40ca86072d5`.

## Medición

Android 14 x86_64 emulado a 800 × 450, con la GPU del equipo y el servidor local del canal 1. Se usó la misma prueba de caminata en metin2_map_a1 con personajes temporales distintos. Los puntos de aparición varían. Se comparó una compilación de diagnóstico del código anterior con la versión 1.0.200. No se hizo una medición en teléfono físico.

| Mediana en milisegundos | [Antes, 38 intervalos](build/qa240/before.json) | [Después, 53 intervalos](build/qa240/after.json) |
| --- | ---: | ---: |
| Fotograma completo | 913,9 | 302,9 |
| Cielo, objetos del suelo y actores | 377,3 | 21,1 |
| Efectos finales e interfaz | 249,1 | 45,3 |
| Árboles | 41,1 | 2,3 |
| Sombras | 54,1 | 52,1 |
| Terreno | 57,2 | 56,5 |

El tiempo mediano bajó un 66,9 %. Los tiempos corresponden al hilo de renderizado e incluyen posibles esperas del controlador. No son medidas de tiempo exclusivo de GPU. Las medianas por etapa no se suman para calcular la mediana total. El medidor solo escribe en el registro durante las pruebas de mundo. Para repetir el análisis con una sola visita, guardar las líneas de M2Frame de ese proceso y ejecutar `python herramientas/android_frame_times.py archivo.log`. Se descartan los cuatro primeros fotogramas y el último sin intervalo posterior.

## Cambios

Los actores ordinarios consecutivos reutilizan la configuración de dibujo. Se restaura antes de los efectos de jugadores y de disipación. Edificios, árboles y cielo comparten la lectura del estado inicial de OpenGL. Los textos, fondos repetidos y paneles de nueve partes agrupan hasta 32 rectángulos de la misma textura por envío, en el orden original. El contacto de combate conserva sus límites de tiempo.

## Verificación

Pasaron [427 pruebas Python](build/qa240/python.log) y las dos sesiones de movimiento, [antes](build/qa240/before-world.json) y [después](build/qa240/after-world.json). El cliente nuevo caminó de (459877, 953915) a (460229, 953915), envió 17 paquetes de movimiento y uno de parada. La lectura al reconectar coincidió exactamente. Se verificó la limpieza de las cuentas. [Captura anterior](build/qa240/before.png) y [captura actual](build/qa240/after.png).

En la [tienda](build/qa240/shop.png) se cargaron los 26 artículos con sus iconos y se confirmó el cierre. La [prueba de combate](build/qa240/battle.json) falló con BATTLE_REAL_DAMAGE_NOT_OBSERVED. El cliente registró el inicio del ataque sin enviar un golpe. Se eliminaron las dos cuentas temporales y se retiró el acceso de pruebas.
