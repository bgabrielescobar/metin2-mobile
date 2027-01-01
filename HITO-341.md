# Hito 341 · Jade 1.0.298 · Edificios, profundidad y estabilidad

[APK para la LAN](entregas/Jade-1.0.298-LAN-PC/Metin2-Base-Android.apk) · [Comparador de capturas](build/qa341/escenarios.html) · [Resultados de los portales](build/qa341/performance.json) · [Avance del port](AVANCE-PORT.md)

## Cambios del cliente

[ObjectView](plataformas/android/ObjectView.cpp) usa el mismo búfer de matrices para las pasadas opaca y transparente. [La agrupación de modelos](plataformas/android/ObjectInstancePlan.h) conserva el orden de los objetos con igual profundidad. El índice de cada matriz permite dibujar las transparencias de atrás hacia delante. Al cambiar la vista, las celdas del terreno, la resolución, el mapa o un resultado de oclusión, se reconstruyen los grupos y se envían las matrices juntas.

Un programa gráfico específico dibuja las cajas de las consultas de profundidad sin muestrear texturas ni sobrescribir las matrices de edificios. Al agotar las consultas de una vista estable se detiene la búsqueda de nuevos candidatos. Los resultados pendientes continúan procesándose. [Los árboles](plataformas/android/TreeView.cpp) y los edificios solo reconfiguran el desplazamiento de los atributos cuando cambia dentro del búfer.

## Pruebas de Android

En el emulador Android 14 x86-64 a 1280 × 720 con la GPU del PC se midió la presentación durante unos 22 segundos después de cada llegada. Tras cada muestra se giró la cámara en ambos sentidos y se esperó a que volviera a estabilizarse. Los tiempos excluyen la carga y los giros. Los fotogramas del motor y los intervalos de pantalla se registran por separado.

| Destino | FPS medios | P95 | Peor intervalo | Fotogramas del motor | Grupos dibujados | Objetos al girar y volver |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| [Bahía Arena Negra](build/android-qa341b-route-301-10101.png) | 58,91 | 31,16 ms | 35,09 ms | 1.354 | 1.354 | 1 → 6 → 1 |
| [Monte Trueno](build/android-qa341b-route-302-10104.png) | 59,52 | 31,02 ms | 34,95 ms | 1.357 | 6.785 | 8 → 7 → 8 |
| [Bosque Rojo](build/android-qa341b-warp-10028.png) | 59,09 | 31,46 ms | 43,88 ms | 1.306 | 1.306 | 1 → 1 → 1 |

En las tres muestras se dibujaron 9.445 grupos en 4.017 fotogramas del motor con la cámara quieta. Hubo cero envíos adicionales de matrices de edificios y cero recorridos adicionales en busca de consultas de profundidad. La 1.0.297 enviaba las matrices una vez por grupo. El [verificador de escenas](herramientas/check_android_instances.py) comparó los objetos visibles, niveles de detalle, memoria de geometría y texturas, instancias y llamadas de dibujo por fotograma con los registros de la 1.0.297. También rechazó 45 muestras alteradas.

Las mediciones de Monte Trueno y Bosque Rojo de la 1.0.297 usaron SwiftShader. Las de la 1.0.298 usaron la GPU NVIDIA del PC. En Bahía Arena Negra la medición anterior con GPU fue de 59,99 FPS. Estas pruebas miden la reducción de trabajo repetido y no demuestran un aumento de FPS en el teléfono.

## Cierre del emulador en Bahía Arena Negra

La versión de referencia 1.0.296, anterior a la caché de visibilidad, también llegó al mapa y perdió el emulador usando SwiftShader. El [proceso del emulador](build/qa341/emulator-exit.txt) devolvió -1073741819 (0xC0000005). Se comprobó la eliminación de las cuentas temporales y se reiniciaron únicamente los datos de la aplicación dentro del emulador de pruebas. La 1.0.298 completó la ruta con la GPU del PC. El cierre con SwiftShader sigue abierto y se desconoce su causa exacta. La 1.0.298 no se evaluó con ese renderizador.

## Pruebas de regresión y entrega

- [Ocho pruebas nativas](build/qa341/ctest.log), incluidos [256 escenarios de agrupación](plataformas/android/tests/object_instance_test.cpp) con hasta 8.192 objetos, y [288 pruebas de herramientas](build/qa341/suite-final.log) más [39 de recursos y portales](build/qa341/extra.log).
- La [prueba gráfica de Android](herramientas/android_qa/object_instance_test.cpp) verificó por lectura de píxeles la ocultación de un objeto, su reaparición al mover la cámara, dos transparencias superpuestas, la sustitución de objetos y la descarga y recarga de celdas. Pasó [en la primera ejecución](build/qa341/egl.log) y [al repetirla](build/qa341/egl-repeat.log). El [ejecutor](herramientas/android_qa/run_object_instances.py) utiliza el NDK y las bibliotecas del cliente x86-64.
- La [comparación de los paquetes](build/qa341/comparison.json) verificó 13.008 entradas comunes, incluidas ambas arquitecturas y el código de la actividad. Las dos APK de depuración tienen versión interna 400 y firmas v2 y v3. La prueba se hizo con la variante local en 127.0.0.1. La variante LAN usa 192.168.0.6.
- Se restauró la configuración previa, se detuvo el contenedor de pruebas sin personajes ni cuentas y se retiró Jade341. El servidor habitual quedó detenido. No se usó el Samsung.

**Avance total estimado · 96 % (+0).** Quedan pendientes la comparación gráfica en el teléfono, la escucha de audio, las pruebas de guerras de gremios y la estabilidad prolongada en el Samsung.
