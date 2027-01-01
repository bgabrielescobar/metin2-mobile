# Hito 336 · Jade 1.0.292 · Marcador de guerra y partidas por puntos

[APK para la LAN del PC](entregas/Jade-1.0.292-LAN-PC/Metin2-Base-Android.apk) · [Huella SHA-256](entregas/Jade-1.0.292-LAN-PC/Metin2-Base-Android.apk.sha256) · [Avance](AVANCE-PORT.md)

## Cambios en Android

El marcador indica la meta habitual de esta LAN, 100 bajas en batalla o 10 capturas en bandera. El primer número es el de tu gremio. La diferencia con el rival figura entre paréntesis y conserva el signo aunque lleves la bandera. El texto se ajusta al ancho disponible en la brújula. La interfaz reutiliza los textos mientras se mantengan el modo, los puntos y la posesión de la bandera.

A un punto de terminar aparecen avisos de ataque, defensa o punto decisivo. Si llevas la bandera, tiene prioridad «Vuelve a tu base». La decisión de victoria depende del servidor. Las metas se tomaron de las [reglas normales del servidor de PC](build/qa336/pc.json). Una configuración personalizada o de servidor de pruebas con otros valores requeriría ajustar las metas visibles.

## Verificación

- Pasaron las [dos pruebas nativas de Windows](build/qa336/tests.log) del HUD y del cliente de red. Se compiló el segundo cliente que participa en la batalla.
- Pasaron [50 pruebas locales](build/qa336/arena.log) de recursos, controles, bandera y combate. Incluyen una simulación completa y casos de retirada, cierre incompleto, puntos repetidos, identidad incorrecta, datos incompletos y marcador fuera de pantalla.
- Compilación 394 para ARM64 y x86-64. [Firma de depuración v2 y v3](build/qa336/package.log) y [comparación de código y recursos](build/qa336/comparison.json) entre la APK de pruebas y la de distribución LAN. Hay 12.988 entradas comunes equivalentes. El destino de conexión cambia.
- En el emulador x86-64 con Android 14 se probó la APK de pruebas. Se verificaron arranque, recursos decodificados frente a PC, Python, teclado, navegación con Atrás, salida y reapertura. Se eliminó el emulador temporal al terminar.

| Resolución | Reanudaciones en el mismo proceso | PSS en la pantalla de acceso, KiB |
| --- | --- | --- |
| [2340 × 1080](build/qa336/fullhd/resultado-android-dispositivo.json) | [3 de 3](build/qa336/fullhd/login/cycles.json) | 149899, 149735, 149812 |
| [1280 × 720](build/qa336/hd/resultado-android-dispositivo.json) | [3 de 3](build/qa336/hd/login/cycles.json) | 150244, 149452, 149897 |

La primera ejecución midió la recreación gráfica después de pulsar Salir, cuando el contador de la actividad ya se había reiniciado. Se conservó el informe original. Se corrigió el momento de lectura en [android_smoke.py](herramientas/android_smoke.py). La segunda ejecución registró el paso de uno a dos contextos gráficos con una sola inicialización de Python. Las medidas corresponden al acceso y no estiman el rendimiento dentro del mundo.

## Partida pendiente en el entorno aislado

[El ejecutor](herramientas/field_suite.py) admite los casos `fight` y `counter` de tres bajas, `full` a 100 puntos, `hud` de una bandera y `guarded` de diez capturas con defensa. Para el entorno de prueba se requieren la base desechable m2qa269 en memoria, el canal 99 además del 1, el segundo cliente recompilado y la APK de pruebas. El lanzador anterior de duelos limitado a 520 segundos carece del canal 99 y de tiempo suficiente. En una sesión por USB se necesitan los puertos 11000, 11011 y 11991.

En `full` el rival solicita revivir en el sitio tras confirmarse cada muerte y espera a que termine la protección de reaparición. Tras la baja 100 espera al cierre del servidor. El [verificador](herramientas/battle_audit.py) contrasta las rondas, el informe de Android, el regreso al mapa, la limpieza de cuentas y la línea CheckScore del canal 99. El ejecutor solo escribe audit.json si también se validan las muestras del marcador en 0, 1, 9, 50 y 99 puntos. Una retirada tras tres bajas no da por superada esta prueba.

Windows reconoció el Samsung S25 FE por USB, pero ADB siguió sin detectar su interfaz de depuración. No se modificó el teléfono. El motor de Docker estaba detenido. No se inició una partida en esta ronda ni se modificó la red del servidor. La APK LAN apunta al PC en 192.168.0.6 y el servidor habitual conserva 192.168.0.8. La conexión Wi-Fi directa queda pendiente de alinear esas dos direcciones.

**Avance estimado del port del 96 % (+0)**. Faltan comprobar el marcador en combate, la defensa de bandera sostenida y la batalla completa en una partida real. Las simulaciones no se suman como partidas jugadas.
