# Hito 237 · Acceso Android y movimiento en el servidor local

## Presentación

La ilustración de acceso incluye el título. La animación independiente se desvanece antes de mostrar esa ilustración. Se retiró la segunda capa del formulario y de la transición de carga. El teclado sigue desplazando el formulario. La prueba de Android calcula el SHA-256 del APK en bloques de 1 MiB para evitar reservar otra copia completa del instalador en memoria.

## Prueba de mundo con Windows

El primer intento simultáneo de compilación y prueba agotó la memoria disponible. Tras volver a iniciar el núcleo 1 del canal 1, se ejecutó la [recuperación de la cuenta temporal](build/qa237/recovery.json). Se confirmó la limpieza antes de repetir la prueba. Los núcleos 2 y 3 no participaron en la repetición.

La [prueba de movimiento](build/qa237/host-movement.json) pasó con el cliente de pruebas de Windows y el servidor local. Se autenticó una cuenta temporal, se creó un personaje, se entró al mundo y se enviaron diez paquetes de movimiento y uno de parada. Una conexión nueva devolvió la posición (459939, 954155) en el primer intento, sin desviación. Se confirmó la retirada de la cuenta, el personaje y sus índices. Se cerró el servidor con el procedimiento de guardado del proyecto.

Para repetir con el servidor local en marcha desde la raíz del proyecto, usar `python herramientas/world_live_smoke.py --verify-movement`. Para evitar otra interrupción en este equipo, terminar la compilación antes de iniciar el servidor.

## Android 1.0.196 (298)

[APK de prueba](entregas/Metin2-Base-Android.apk) para arm64-v8a y x86_64. Se comprobaron la firma v2/v3, la integridad del ZIP y la igualdad de ambas bibliotecas con sus compilaciones. SHA-256 `c9ea3a2ace15aad2e6a0e7676e3b9f7418cf7af523093741c9197a71f7329611`.

| Prueba | Resultado |
| --- | --- |
| [Windows Release](build/qa237/native.xml) | 102 de 102 |
| [Python](build/qa237/python.log) | 420 de 420 antes del ajuste de espera. Se repitieron las dos pruebas nuevas tras el ajuste. |
| [Android 14 x86_64, 1280 × 720](build/qa237/resultado-android-dispositivo.json) | Acceso, teclado, Atrás, reanudación, salida y reapertura correctos. 15 paquetes y 248 recursos. |
| [Recreación de actividad](build/qa237/resultado-actividad-recreada.json) | Tres recreaciones en el mismo proceso, diez comprobaciones correctas en cada una. |

La primera sesión del emulador dejó de responder. Tras reiniciar, el arranque en frío excedió la espera de seis segundos. Se amplió el límite del script a veinte segundos y pasó la secuencia completa. Se comprobó un solo título [sin teclado](build/qa237/acceso-python.png) y [con teclado](build/qa237/teclado.png). El formulario cubre parcialmente el borde inferior del título al subir, con ambos botones visibles.

Quedan pendientes la comprobación visual de la carga al mundo en esta versión, la sesión en línea desde Android y las pruebas de combate y rendimiento en un dispositivo ARM64 físico. Los archivos resultado-world-live*.json de la carpeta qa237 son respaldos anteriores. El resultado de esta prueba es host-movement.json.
