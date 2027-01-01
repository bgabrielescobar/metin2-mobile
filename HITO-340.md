# Hito 340 · Jade 1.0.297 · Escenarios y conexión LAN

[APK para la LAN del PC](entregas/Jade-1.0.297-LAN-PC/Metin2-Base-Android.apk) · [Pruebas de cámara](build/qa340/rendimiento.html) · [Avance general](AVANCE-PORT.md)

## Visibilidad y carga de la GPU

[SceneViewKey](plataformas/android/SceneViewKey.h) comprueba la matriz de cámara, la resolución y cada celda de la ventana de terreno. Los árboles añaden la posición del observador para conservar el nivel de detalle. La caché se invalida al publicar otras instancias y se omite si la ventana supera las nueve celdas previstas.

[TreeView](plataformas/android/TreeView.cpp) agrupa las posiciones visibles en un búfer contiguo. Si cambia la vista se hace como máximo una transferencia para todos los grupos. Se siguen actualizando por fotograma el viento, las hojas y las estadísticas de dibujo. [ObjectView](plataformas/android/ObjectView.cpp) comparte las listas de edificios y el orden de profundidad entre las pasadas opaca y transparente. Las consultas de oclusión se resuelven en cada pasada opaca y se descartan si cambia la ventana del mapa o la resolución.

## Mediciones en Android 14 x86-64 a 1280 × 720

Se midió la presentación de fotogramas con SurfaceFlinger tras estabilizar la cámara. Después de cada muestra se giró la cámara con dos gestos táctiles y se verificó que los cálculos se reanudaran durante los giros y se detuvieran al quedar quieta. Los intervalos incluyen unos 22 segundos por mapa y excluyen la carga, el portal y los giros.

| Destino | Renderizador del emulador | FPS medios | P95 por fotograma | Peor intervalo | Pausas superiores a 100 ms |
| --- | --- | ---: | ---: | ---: | ---: |
| [Monte Trueno](build/android-qa340b-route-302-10104.png) | SwiftShader | 27,37 | 52,49 ms | 63,80 ms | 0 |
| [Bosque Rojo](build/android-qa340b-warp-10028.png) | SwiftShader | 42,24 | 35,03 ms | 41,72 ms | 0 |
| [Bahía Arena Negra](build/android-qa340d-route-301-10101.png) | GPU del PC, RTX 3060 Laptop | 59,99 | 19,01 ms | 22,52 ms | 0 |

Con la cámara quieta en Monte Trueno y Bosque Rojo, los [contadores del motor](build/qa340/performance.json) registraron 1.544 fotogramas, 3.088 reutilizaciones de las listas de objetos y 5.562 grupos de árboles dibujados sin volver a enviar sus posiciones. La 1.0.296 enviaba las posiciones una vez por grupo. Se contrastaron los conteos de objetos, índices, niveles de detalle, llamadas de dibujo por fotograma y memoria de geometría y texturas. Coincidieron en las dos escenas comparadas.

La muestra de referencia obtuvo [553 fotogramas del motor en 22,078 s](build/qa340a/route-302-10104/sample.json) y [640 en 22,078 s](build/qa340a/warp-10028/sample.json). Con la 1.0.297 se observaron 614 en 22,391 s y 930 en 22,157 s. El filtro inicial encontró varias capas de Android y las cargas de compilación en el PC variaban entre rondas. Estos recuentos no permiten atribuir un porcentaje de mejora de FPS a la optimización.

## Estabilidad pendiente

En Bahía Arena Negra, el proceso del emulador dejó de estar disponible después de llegar al mapa en [dos intentos](build/qa340b/route-301-10101/scene.json) con [SwiftShader](build/qa340c/route-301-10101/scene.json). Cambiar el puerto de ADB no evitó la segunda interrupción. El servidor eliminó las cuentas y personajes temporales. Se reiniciaron los datos de la aplicación de pruebas en el emulador tras verificar el paquete. [El tercer intento](build/qa340d/route-301-10101/sample.json) se completó con la GPU del PC y la misma APK. No se ha aislado la causa de los cierres. El cambio de GPU impide comparar ese resultado con los otros dos mapas.

Los tres recorridos válidos suman 2.916 fotogramas del motor en las ventanas de medición de cámara quieta. La animación del viento siguió activa. Las tres sesiones terminaron con la retirada del modo de prueba, cero cuentas y personajes temporales. Se detuvo el contenedor de pruebas y se retiró el emulador temporal Jade340. No se probó el Samsung.

## Validación y distribución

Pasaron [siete pruebas de CTest](build/qa340/ctest.log), incluida la [prueba de la caché](plataformas/android/tests/scene_view_test.cpp), y [286 pruebas de herramientas](build/qa340/suite.log). Se generaron dos APK de depuración con versión 399 y se verificaron las firmas v2 y v3. Los ejecutables de las versiones LAN y local son idénticos para ARM64 y x86-64 y se comprobaron [13.008 entradas comunes](build/qa340/comparison.json). La prueba de emulador usó 127.0.0.1 y una base temporal en memoria. Las dos variantes conservan los 13.003 recursos de la entrega anterior.

## LAN y copia de seguridad

[Sincronizar LAN](herramientas/sincronizar_lan.py) se ejecutó con el servidor detenido. La APK, network.json, BIND_IP y el cliente de PC usan 192.168.0.6. Se actualizó también la línea del servidor en la nota local de acceso. El lector del proyecto comprobó que serverinfo.py dentro de root.pck coincide con el archivo de origen antes y después del cambio. Se conservaron las entradas ADMINPAGE_IP. No se modificaron el firewall, los permisos ni la base habitual. El servidor quedó detenido como al inicio. Falta probar la conexión desde el teléfono.

[Resultado de la verificación](build/qa340/lan.json) · [Comprobar LAN](entregas/Jade-1.0.297-LAN-PC/Comprobar%20LAN.cmd)

La copia local está en `.local/lan-192.168.0.8-a-192.168.0.6`. Para probar su restauración sin escribir archivos se puede ejecutar desde la raíz del proyecto el siguiente comando. Solo con `--aplicar` se restaura la dirección anterior y se impide sobrescribir configuraciones modificadas posteriormente.

```powershell
python -B herramientas/sincronizar_lan.py entregas/Jade-1.0.297-LAN-PC/Metin2-Base-Android.apk --origen 192.168.0.8 --destino 192.168.0.6 --restaurar
```

**Avance total estimado del port · 96 % (+0).** Siguen en 3 de 4 puntos el entorno gráfico, chat y audio, PvP y guerras y estabilidad. El cuarto punto requiere contraste con PC y validación en teléfono físico sin regresiones conocidas.
