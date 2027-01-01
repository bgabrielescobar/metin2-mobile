# Hitos 357 y 358 · Agua, luces, portales y estabilidad en PC

**98 % estimado, sin cambio.** Los dos apartados pendientes mantienen 3/4. El nivel 4 requiere contraste con PC y validación en teléfono físico. El POCO conservaba la 1.0.308 durante la sesión del emulador. MIUI canceló la actualización y las pruebas continuaron en el PC por indicación del usuario. No se habilitó la regla de red del teléfono.

[APK LAN 1.0.310](entregas/Jade-1.0.310-LAN-PC/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.310-LAN-PC/Metin2-Base-Android.apk.sha256) · [Comparativa](build/qa358/review.html) · [Estabilidad](build/qa358c/town/estabilidad.html)

## Gráficos

La 1.0.309 interpola entre las 30 capas del agua, incluida la transición de la última a la primera. Conserva los fotogramas de referencia cada 70 ms, el ciclo de 2,1 s, la altura y el alfa de orilla. El terreno usa la iluminación y las sombras también en la ruta de textura de respaldo y evita extender la última fila de sombra fuera de su proyección. Se redujo la intensidad del centro del portal.

La primera captura del Bosque de la Niebla en el emulador mostró el arco vacío pese a 255 llamadas de dibujo. La 1.0.310 envía cuatro vértices explícitos a la GPU. La captura posterior mostró el halo rojo y el centro más oscuro. En el mismo recuadro del arco se pasó de 0 a 9249 píxeles rojos según [el control de color](build/qa358/pixels.py). El recuento comprueba visibilidad y no mide fidelidad de color. El efecto móvil es una aproximación. La perspectiva, el HUD y la composición de actores difieren del cliente de referencia.

En la [orilla de A1](build/qa358a/shore/waves.json) se registraron las 30 capas, 34 parches visibles en la muestra final y movimiento vertical. Las texturas ocuparon 10 485 720 bytes y la geometría 635 040 bytes. El cliente de PC se capturó en las mismas coordenadas. Las tres parejas de programas gráficos enlazaron en OpenGL ES 3. Se comprobaron las transiciones del agua con MSVC y las pruebas de recursos, luz, sombras, niebla y recuperación de sesión.

## Prueba de 30 minutos

Emulador Android 14 x86-64 a 2408 × 1080 con GPU del PC, APK 1.0.310 y servidor local. La prueba se hizo en la ciudad de A1 con giros de cámara. La 1.0.309 había dado un falso positivo al exigir paquetes en cuatro segundos de inactividad. Se corrigió la comprobación para permitir el intervalo del servidor de 180 s más una muestra de margen, manteniendo la validación del proceso, conexión segura, mapa y dibujo. Nueve pruebas del monitor pasaron.

[Datos](build/qa358c/town/metrics.json) · [Estado al terminar](build/qa358c/town/end.json)

- 1804,17 s en el mismo proceso, 61 giros, 698 paquetes adicionales y cero reapariciones.
- 58,71 FPS en 173,56 s muestreados. Ventana mínima de 50,28 FPS y máximo intervalo observado de 99,10 ms. No se midieron todos los fotogramas de la media hora.
- Memoria PSS del proceso de 210,91 a 211,11 MiB, con máximo de 211,29 MiB. No representa toda la memoria de la GPU del PC.
- Las tres pruebas terminaron sin errores. Cero cuentas y personajes temporales, acceso de pruebas retirado y ajustes de red sin cambios. El emulador temporal se eliminó tras guardar los informes.

Pendiente verificar el parche en un móvil, repetir una sesión de varias horas y comprobar Monte Trueno con desplazamiento para salir de la zona de ataque. Esta prueba de ciudad no cubre combate prolongado ni descarta tirones en otros mapas.


## Comprobación posterior en POCO M5

Tras vincular el teléfono por ADB inalámbrico se instaló la 1.0.310 sobre la 1.0.308 conservando datos. Android confirmó la versión y el arranque en frío de GameActivity en 1978 ms. A los cinco segundos, la página 2 informó de recursos cargados a 2408 × 1080 sin error. Esta comprobación se limitó al arranque, sin abrir el firewall ni entrar al mundo. Quedan pendientes el agua de A1, la iluminación y el portal del Bosque en el teléfono. El avance sigue en 98 %.
