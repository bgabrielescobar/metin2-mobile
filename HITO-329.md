# Hito 329 · Jade 1.0.283 · Terreno a resolución completa

[APK para la LAN](entregas/Jade-1.0.283/Metin2-Base-Android.apk) · [Paquete y firma](build/qa329e/package.log) · [Avance](AVANCE-PORT.md)

## Qué cambia al dibujar

[TerrainView](plataformas/android/TerrainView.cpp) calcula los límites de [32 bandas](compartido/include/m2/world/TerrainBands.h) por celda durante la carga. Usa los vértices definitivos, incluidas las correcciones del suelo de la mazmorra de arañas. El coste adicional son 768 bytes por celda para los límites, 6,75 KiB para nueve celdas.

Cada fotograma se comprueba qué bandas pueden verse desde la cámara. El motor descarta los extremos invisibles y conserva una secuencia continua de triángulos en su orden original, con margen para el redondeo de la proyección. Se omite la llamada de dibujo si toda la celda queda fuera. Las texturas, la distancia de visión, las colisiones y la resolución de la superficie se mantienen.

La primera revisión, 1.0.282, repetía la consulta de las bandas en cada fotograma. La 1.0.283 comprueba primero una caja que engloba toda la celda y guarda el resultado por celda mientras la matriz completa siga idéntica. El resultado se invalida al reconstruir la geometría. Cada celda añade la caja, una matriz de 16 valores, el intervalo de índices y una marca de validez.

## Verificación de imagen y coste

La [prueba nativa](herramientas/android_qa/terrain_bands_test.cpp) usa una malla sintética con la topología del terreno y 30 vistas a 2280 × 1080 en el emulador. En cada ejecución coincidieron los 73.872.000 píxeles con el recorte activado y desactivado. En esas vistas las llamadas pasaron de 270 a 78 y los índices de 26.542.080 a 4.251.648. Esta comparación cubre la geometría del ensayo, sin validar individualmente todos los mapas del juego.

En la 1.0.282 con sincronización de la GPU por vista, las medianas pasaron de 4,57 a 4,59 ms, de 4,04 a 4,28 ms y de 3,96 a 4,10 ms. Los barridos continuos dieron resultados mixtos. El ensayo aislado confirma menos trabajo enviado, sin una mejora de tiempo reproducible.

[Ensayo 1](build/qa329/terrain-1.log) · [2](build/qa329/terrain-2.log) · [3](build/qa329/terrain-3.log) · [Barrido 1](build/qa329/sweep-1.log) · [2](build/qa329/sweep-2.log) · [3](build/qa329/sweep-3.log)

En la 1.0.283 se comprobaron además mil posiciones de cámara contra el cálculo sin caché y la recarga de una celda con la cámara fija. La mediana de los tres ensayos de visibilidad para nueve celdas bajó de 5,47 a 0,19 µs con cámara fija y de 6,35 a 1,96 µs en movimiento. Los tres ensayos repitieron la comparación de píxeles sin diferencias. Con sincronización de GPU por vista los tiempos totales siguieron siendo mixtos.

[Ensayo con caché 1](build/qa329e/sweep-1.log) · [2](build/qa329e/sweep-2.log) · [3](build/qa329e/sweep-3.log)

## Comparación en el juego

Se utilizó el mismo perfil de emulador Android 14 x86_64 para todas las versiones con un personaje quieto en la zona inicial A1, nueve celdas y 1.334 formas de colisión. La referencia 1.0.281 completó 330,38 segundos y una apertura y cierre del menú. Dos intentos previos no alcanzaron una sesión medible. En el primero no se confirmó la entrada y en el segundo dejó de responder el lanzador de Android.

El [comparador](herramientas/compare_terrain_frames.py) toma los segundos 10 a 300 de cada registro del hilo de renderizado. El coste del terreno incluye el envío de las órdenes gráficas y las esperas del hilo. No mide la duración total del trabajo en la GPU.


| Versión | Fotogramas analizados | Terreno mediana / p95 | Intervalo mediana / p95 | Intervalos de más de 50 ms |
| --- | ---: | ---: | ---: | ---: |
| [1.0.281](build/qa329c/frames.log) | 17.098 | 73 / 140 µs | 15,76 / 30,91 ms | 2 |
| [1.0.282](build/qa329d/frames.log) | 16.784 | 85 / 149 µs | 15,68 / 31,00 ms | 7 |
| [1.0.283](build/qa329h/frames.log) | 17.399 | 32 / 64 µs | 16,66 / 19,30 ms | 0 |

[Mediciones por etapa](build/qa329/frames-comparison.json) · [Referencia de 330 segundos](build/qa329c/summary.json)

Las diez primeras muestras de presentación tras el arranque dieron medianas de 59,63, 57,89 y 60,03 FPS, respectivamente. La versión final se ejecutó en un emulador nuevo en C: con el mismo perfil y una posición inicial ligeramente distinta. La variación de carga del equipo y el cambio de unidad impiden atribuir toda la diferencia a la optimización.

## Estabilidad en Android

La [sesión de la 1.0.282](build/qa329d/world.jsonl) se interrumpió a los 2.833,47 segundos, con nueve comprobaciones del menú, al perder Windows el acceso a D:. No se sumó su duración a la siguiente. Tras comprobar el identificador del contenedor y que solo contenía la cuenta y el personaje temporales, se detuvo la caché de pruebas que había dejado de responder al apagado y se descartó esa base en memoria. Se verificaron de nuevo las huellas de las APK. El emulador y los procesos de prueba se trasladaron a una carpeta temporal de C:. Se corrigieron dos incidencias de preparación, una tabla de portales ausente en la copia y el juego en segundo plano, antes de empezar la medición final.


**La 1.0.283 completó 7.200,41 segundos seguidos** en A1 a 2280 × 1080. Las 237 muestras mantuvieron un único proceso, las nueve celdas, las 1.334 formas de colisión y cero errores de sombras. Se abrió y cerró el menú por toque 24 veces. Se registraron cuatro reintentos de lectura y un intervalo máximo de 35,82 segundos entre muestras. El personaje salió normalmente y el servidor temporal confirmó cero cuentas y cero personajes al terminar.

| Indicador durante las dos horas | Resultado |
| --- | ---: |
| Dibujos del personaje / paquetes recibidos desde la primera muestra | 405.584 / 118.078 |
| Índices enviados por pasada de terreno | 86.016 de 884.736 |
| Llamadas de dibujo por pasada de terreno | 3 de 9 |
| Mediana de FPS en 237 ventanas de presentación | 59,80 |
| Dibujos del personaje por segundo en el conjunto de la sesión | 56,33 |
| Tramos de al menos 20 s con menos de 50 dibujos por segundo | 28 |
| Peor tramo en dibujos por segundo | 20,19 |
| Intervalos del motor de más de 50 ms / de más de 100 ms | 1.963 / 212 |
| Intervalo máximo del motor / pausas superiores a un segundo | 649,6 ms / 0 |
| PSS mediana después de la primera muestra / PSS final | 205,22 / 207,15 MiB |

Las ventanas de presentación de Android abarcan 29.856 intervalos. Se analizaron por separado, sin unir las marcas de tiempo entre ventanas. Los contadores de dibujo y los de intervalos del motor cubren toda la sesión entre la primera y la última muestra. En los [tramos con tirones](build/qa329h/late30.log) subieron los tiempos de varias etapas, entre ellas la interfaz y la actualización del mundo. No se aisló una única causa.

Esta sesión confirma continuidad y respuesta del menú en una zona fija con un cliente. Quedan por comprobar el combate prolongado, el rendimiento del Samsung y el juego con dos emuladores.

[Resumen](build/qa329h/summary.json) · [Continuidad](build/qa329h/continuity.json) · [Muestras](build/qa329h/world.jsonl) · [Cierre y limpieza](build/qa329/qa329h.log)

## Reproducción y entrega

[Controlador de la sesión](herramientas/stability_live_smoke.py) · [Auditoría de resolución](herramientas/check_full_resolution.py) · [Auditoría de continuidad](herramientas/check_stability.py) · [Pruebas del analizador](build/qa329/tests.log)

Para volver a comprobar los datos desde la raíz del proyecto en PowerShell se pueden ejecutar estos comandos sin iniciar el servidor.

```powershell
python -B -m unittest discover -s herramientas -p tests_full_resolution.py
python -B herramientas/check_full_resolution.py build/qa328/Metin2-Base-Android.apk build/qa329c --seconds 330
python -B herramientas/check_full_resolution.py build/qa329e/Metin2-Base-Android.apk build/qa329h --seconds 7200 --optimized
python -B herramientas/compare_terrain_frames.py build/qa329c build/qa329d build/qa329h
```

La APK de entrega, código 385, apunta a 192.168.0.8. La de pruebas usó 192.168.0.3 para el servidor temporal. Ambas incluyen ARM64 y x86_64, firma de depuración v2 y v3 y los 12.985 recursos originales del paquete anterior.

| Paquete | SHA-256 |
| --- | --- |
| Entrega | `64b5cbcdf2d1134047badba61ae5658ac8258663233826da66e6cba0a3227a96` |
| Pruebas | `fb9149da8679ea22f05c8b859c5a416c239ccd9fa2acdca8ad5aa836a3141bcb` |

**Avance total estimado del port 93 % (+0).** Rendimiento, estabilidad y distribución permanece en 3 de 4. Siguen pendientes una sesión prolongada en el teléfono y resolver la desconexión al ejecutar dos emuladores a la vez.
