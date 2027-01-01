# Hito 330 · Jade 1.0.284 · Interfaz y dos emuladores

[APK de la LAN](entregas/Jade-1.0.284/Metin2-Base-Android.apk) · [Evolución de los dos clientes](build/qa330/pair.html) · [Auditoría](build/qa330/pair.json) · [Avance](AVANCE-PORT.md)

## Trabajo de la interfaz

El [renderizador](../port-android/prototipo/src/d3d9lite.cpp) agrupa triángulos consecutivos de la interfaz cuando coinciden ambas texturas. Convierte los rectángulos de cuatro vértices en dos triángulos con la misma diagonal y conserva el orden de las transparencias. Un cambio de estado, de formato de vértice o de textura interrumpe la agrupación. Se mantiene el límite de 256 KiB. [GameResources](plataformas/android/GameResources.cpp) reutiliza el texto decodificado para medirlo y dibujarlo.

En la [prueba de Android](build/qa330/ui.log), 80 solicitudes se resolvieron con 28 llamadas de dibujo. En una segunda escena con cambios de textura y un búfer que se llena, 2.000 solicitudes se resolvieron con 6 llamadas. Coincidieron los 32.768 píxeles comparados con el dibujo inmediato. El [ensayo de Windows](build/qa330/host.log) completó 95 comprobaciones.

## Mediciones en A1 a 2280 × 1080

La [comparación](build/qa330/compare.json) utiliza los segundos 10 a 300 de cada partida en un mismo emulador. La 1.0.284 registró 874.692 solicitudes de dibujo para el panel de juego y ejecutó 656.019 llamadas. El promedio bajó de 52 solicitudes a 39 llamadas por fotograma, un 25 % menos. Estos contadores corresponden al panel, no al conjunto de la escena.

| Partida | Fotogramas del perfil | Tiempo de interfaz mediano / p95 | Intervalos de más de 50 ms en el perfil |
| --- | ---: | ---: | ---: |
| [1.0.283](build/qa330a/summary.json) | 17.213 | 0,863 / 1,717 ms | 0 |
| [1.0.284](build/qa330b/summary.json) | 16.821 | 0,979 / 1,979 ms | 28 |

El tiempo de la interfaz aumentó en la segunda partida. También variaron los tiempos de actores, objetos y árboles. La carga del equipo cambió entre sesiones, incluida la compilación y el empaquetado durante parte de la referencia. Queda pendiente aislar la causa de los tirones. La reducción de llamadas no garantiza más FPS.

## Sesión compartida

Dos emuladores Android 14 x86_64 con tres núcleos y 2 GiB de RAM cada uno usaron la misma APK, cuentas distintas y el mismo canal de prueba. Se mantuvieron quietos en A1, con apertura y cierre del menú por toque cada cinco minutos. El [controlador](herramientas/stability_live_smoke.py) usa el [reloj del equipo](herramientas/pair_clock.py) para sincronizar las sesiones. La [auditoría](herramientas/check_pair_stability.py) calcula la intersección real de las muestras, comprueba los personajes y procesos, el tráfico de red, la geometría, la superficie y la limpieza.

Antes de medir se corrigió un tiempo de espera del controlador que excedía los 60 segundos permitidos. En el primer intento compartido, [A](build/qa330e/world.jsonl) y [B](build/qa330f/world.jsonl) perdieron la conexión tras unos 16 minutos y tres ciclos del menú. Ambos últimos registros válidos estaban cerca de 975 s. El servidor guardó ambos personajes. Desde entonces el controlador conserva el código de fallo y el número de respuestas a los mensajes de comprobación de conexión antes de limpiar las cuentas. La causa de la desconexión sigue sin aislarse. Los tiempos de intentos distintos se mantienen separados.


### Repetición verificada

La [segunda sesión](build/qa330/qa330g.log) alcanzó **7.219,797 segundos de solapamiento** entre las primeras y las últimas muestras de ambos clientes. Los dos conservaron el proceso original, vieron al otro personaje en las 235 muestras y salieron por el menú. Se retiraron las cuentas temporales y se restauró la configuración de red.

| Medida | [Cliente A](build/qa330g/world.jsonl) | [Cliente B](build/qa330h/world.jsonl) |
| --- | ---: | ---: |
| Ciclos de abrir el menú y continuar | 24 | 24 |
| Paquetes adicionales | 112.954 | 112.649 |
| FPS medianos en ventanas de presentación | 59,54 | 59,54 |
| Dibujos del personaje por segundo durante la sesión | 51,95 | 50,73 |
| Tramos medidos con menos de 50 dibujos por segundo | 37 | 44 |
| Pausas de más de un segundo | 0 | 6 |
| Memoria PSS mediana después de la primera muestra | 230,29 MiB | 230,03 MiB |
| Reintentos de lectura | 3 | 2 |

El cliente B llegó a detener el dibujo durante 1,65 s. En una medición durante el primer tramo de la sesión, la CPU del equipo alcanzó el 100 %. Las ventanas de presentación cubren instantes concretos. La mediana de esas ventanas no representa la fluidez de las dos horas completas. La prueba confirma una partida simultánea prolongada con dos personajes quietos. Quedan por probar el combate continuo y la estabilidad en un dispositivo físico.

[Gráfica interactiva](build/qa330/pair.html) · [Resumen y comprobaciones de continuidad](build/qa330/pair.json) · [Perfiles iniciales de los dos emuladores](build/qa330/paired-frames.json)

## Reproducción de los informes

```powershell
python -B -m unittest discover -s herramientas -p tests_pair_stability.py
python -B -m unittest discover -s herramientas -p tests_full_resolution.py
python -B herramientas/compare_terrain_frames.py build/qa330a build/qa330b
python -B herramientas/check_pair_stability.py build/qa330/Metin2-Base-Android.apk build/qa330g build/qa330h --seconds 7200
python -B herramientas/pair_timeline.py build/qa330/pair.json build/qa330g build/qa330h
```

[Empaquetado](build/qa330/package.log) · [Comprobaciones de los analizadores](build/qa330/tests.log)

La versión 1.0.284, código 386, incluye ARM64 y x86_64, firma de depuración v2 y v3 y los 12.985 recursos del paquete anterior. La entrega usa la dirección habitual 192.168.0.8 y las pruebas emplearon el servidor temporal 192.168.0.3.

| Paquete | SHA-256 |
| --- | --- |
| Entrega | `281e4f0004d587c0c8d7b3f7e2f76def81a3c4854a74c3fa02111e0f320c79aa` |
| Pruebas | `aeaa0969510c3d3212050af08692bfcae15107d06e5a6f4734d17279d770e400` |

**Avance estimado del port 93 % (+0).** Rendimiento, estabilidad y distribución conserva 3 de 4 puntos. Faltan la estabilidad prolongada en el teléfono, el contraste con PC y aislar los fallos intermitentes.
