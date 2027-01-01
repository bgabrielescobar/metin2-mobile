# Hito 249 · Rendimiento durante la caminata y los combos

Se probó la misma [APK 1.0.208, código 310](build/qa248/1.0.208.apk) del [hito 248](HITO-248.md) con el servidor local, el emulador 37.3.10, Android 14 x86_64 y GPU del equipo a 800 × 450. El motor de Docker volvió a responder tras reiniciar la instancia bloqueada. El [primer intento](build/qa249/first-attempt.json) no confirmó la creación del personaje y retiró los datos temporales. La [caminata posterior](build/qa249/walk-world.json) pasó, incluida la limpieza. Se revisó la [captura del mundo](build/qa249/walk.png).

## Caminata con servidor

| Métrica | [1.0.207](build/qa249/before.json) | [1.0.208](build/qa249/walk.json) |
| --- | ---: | ---: |
| Intervalos medidos | 67 | 86 |
| FPS medios | 6,16 | 9,56 |
| Mediana del fotograma | 158,71 ms | 99,54 ms |
| Percentil 95 del fotograma | 192,76 ms | 131,75 ms |
| Fotogramas de más de 100 ms | 67 | 39 |
| Mediana de preparación gráfica y sombras | 64,88 ms | 12,77 ms |
| Mediana del terreno | 23,43 ms | 22,15 ms |
| Mediana de interfaz y efectos finales | 51,42 ms | 49,61 ms |

El [analizador](herramientas/android_frame_times.py) usa el número de intervalos dividido por su duración total para los FPS medios. Por eso el valor anterior difiere de los 6,3 FPS calculados con la mediana en el [hito 247](HITO-247.md). Ambos registros se procesaron con el mismo método. Se descartaron los cuatro fotogramas iniciales y el último sin intervalo posterior. [Registro anterior](build/qa247/final.log) y [registro actual](build/qa249/walk.log).

La mediana del fotograma bajó un 37,3 %. La carga del equipo y los actores visibles pueden variar entre sesiones. La etapa de interfaz y efectos finales por sí sola supera los 33,33 ms disponibles para un fotograma a 30 FPS. Conviene medir por separado los efectos, el texto y el resto de los controles antes de cambiar el dibujo.

## Combate

La opción `--strikes` filtra el registro por proceso, hilo e intervalo entre el primer y último evento del combo. Las medias de estos intervalos cortos sirven para detectar pausas durante el ataque. Se excluyen la tienda y la reconexión.

```powershell
python herramientas/android_frame_times.py build/qa249/combo1-frames.log --strikes build/qa249/combo1.log
```

| Modalidad | FPS medios 1.0.207 | FPS medios 1.0.208 | Intervalos antes y después | Entradas en espera en 1.0.208 |
| --- | ---: | ---: | ---: | ---: |
| [Cuatro toques](build/qa249/combo1.json) | 5,15 | 7,11 | 10 y 14 | 3 |
| [Una pulsación mantenida](build/qa249/combo2.json) | 5,15 | 7,17 | 10 y 15 | 0 |

En las [mediciones del ataque](build/qa249/combat.json) se comparan los hitos 247 y 249. Los registros de [toques](build/qa249/combo1.log) y [botón mantenido](build/qa249/combo2.log) mostraron cuatro impactos sin retrasos ni rechazos. Cada sesión sincronizó los cuatro pasos, envió cuatro ataques, recibió dos paquetes de daño al objetivo y confirmó una muerte y el reingreso. Se eliminaron las cuentas y los accesos temporales. [Captura del combate](build/qa249/combo1.png). Pasaron las [cinco pruebas del analizador](build/qa249/frame-tests.log).

El [avance total estimado](AVANCE-PORT.md) sigue en **62 %**. Se confirmó la mejora en el emulador, con una sesión por modalidad. Quedan el rendimiento sostenido y las pruebas en un teléfono ARM64.
