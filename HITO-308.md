# Hito 308 · Arranque, paredes y estabilidad

[APK 1.0.266](build/qa308/Metin2-Base-Android.apk) · código 368 · ARM64 y x86_64 · [Firma](build/qa308/apk-verify.log) · [SHA-256](build/qa308/Metin2-Base-Android.apk.sha256)

**Avance estimado del port 87 % (+0).** La versión nueva se probó en el emulador. Sigue pendiente validar el cambio en el Samsung.

## Memoria inicial

El cliente pide a Android 9 o posterior que libere páginas de memoria sin usar tras la carga inicial de la interfaz y al retirar los datos temporales del terreno. La llamada queda fuera del bucle de dibujo habitual.

[Medición](herramientas/launch_memory_smoke.py) de PSS por proceso desde el lanzamiento hasta la primera muestra dentro de A1. Dos arranques por versión en el mismo emulador Android 34 x86_64. Cada cifra es el máximo entre las muestras disponibles, que pueden omitir picos breves.

| Versión | Primer arranque | Segundo arranque | Media de máximos |
| --- | ---: | ---: | ---: |
| 1.0.265 | [243,5 MiB](build/qa308/emu265-launch.jsonl) | [232,3 MiB](build/qa308/emu265b-launch.jsonl) | 237,9 MiB |
| 1.0.266 | [225,5 MiB](build/qa308/emu266-launch.jsonl) | [226,9 MiB](build/qa308/emu266b-launch.jsonl) | 226,2 MiB |

La diferencia de 11,7 MiB equivale al 4,9 % observado en el emulador. Las dos repeticiones por versión no permiten extrapolar el resultado a otros equipos.

## Pared de A1

La [prueba nativa](compartido/tests/world_collision_test.cpp) reproduce el contacto contra la propiedad 3995624896 del modelo a1-038-wall-lin2.gr2. [Tres pruebas aprobadas](build/qa308/native-wall.log). El [recorrido táctil](herramientas/wall_phone_smoke.py) usa el joystick y verifica el identificador de la estructura y la liberación del control. En el [emulador](build/qa308/wall.json), el personaje se detuvo a 39,8 unidades del plano, se deslizó 114 unidades sin cambiar de lado y retrocedió 211 unidades.

## Estabilidad

La [sesión del emulador](build/qa308/emu266b-world.jsonl) duró 1800,36 segundos en A1 con 60 muestras, el mismo proceso, nueve celdas, 1334 formas de colisión y seis ciclos de menú. Terminó sin desconexión. La mediana de PSS después de diez segundos fue 210,4 MiB. Hubo caídas de dibujo entre los minutos 5 y 8. El peor intervalo promedió 10,3 dibujos del personaje por segundo. El origen queda por investigar. La prueba no mide los FPS de pantalla ni reproduce combate sostenido.

El [resumen](build/qa308/summary.json) se comprueba con `python herramientas/check_launch_memory.py`. El [cierre](build/qa308/cleanup.log) confirmó cero cuentas, personajes e índices de prueba.

## Samsung pendiente

En la 1.0.265 pasó la [primera referencia](build/qa308/baseline.json). La [segunda](build/qa308/baseline2.json) terminó con la sesión cancelada a los 73,95 segundos y se excluyó. ADB perdió acceso al teléfono antes de instalar la actualización. Queda restaurar el ajuste de pantalla por USB de 2 a su valor previo 0 si sigue en 2 y repetir la medición, la pared y la sesión prolongada en el dispositivo.
