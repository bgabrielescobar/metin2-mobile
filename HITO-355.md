# Hito 355 · Arranque de Jade 1.0.307 y contraste con PC

[Galería interactiva](build/qa355/comparacion.html) · [APK LAN](entregas/Jade-1.0.307-LAN-PC/Metin2-Base-Android.apk) · [Estado de acceso](build/qa355/phone.json)

## POCO M5

Actualización en el dispositivo conservando los datos. Se verificó el archivo transferido mediante SHA-256. La primera instalación fue cancelada y el segundo intento terminó correctamente. Android confirmó la versión 1.0.307, código 409, y 1.477 ms de arranque en frío de la actividad. Se verificó después la pantalla de acceso, recursos cargados a 2408 × 1080, diez comprobaciones del entorno y el [inicio de música](build/qa355/audio.log). La escucha confirmada por el usuario corresponde al acceso previo a la actualización. No se inició sesión, no se habilitó el firewall y se cerró el puente temporal.

## Escenas

Se usó el cliente de PC compilado localmente con una copia aislada de los recursos, un controlador de cámara sin conexión y una función de lectura del búfer Direct3D 9. Se capturaron dos encuadres por mapa en las coordenadas de llegada de las cinco rutas. El primer proceso de captura terminó con error al salir. Tras liberar el mapa antes del cierre se repitieron las diez capturas y el proceso terminó con código cero. Se conservaron los dos lotes. El cliente habitual no se modificó.

Las imágenes móviles son de la 1.0.306 con los recursos gráficos compartidos por la 1.0.307. La perspectiva, la relación de aspecto, las colisiones de cámara y la ausencia del personaje en la referencia impiden evaluar por igualdad de píxeles. El efecto rojo de los portales de Cabo Dragón y el Bosque de la Niebla aparece en las vistas bajas de PC y no se ve en las capturas móviles. En Monte Trueno, PC no cargó dos instancias de la propiedad 3883176848. Quedan pendientes la comparación del agua en movimiento, los efectos de combate y la sesión prolongada.

**Avance estimado del port · 97 %**. La escucha del acceso y el arranque no validan el sonido de combate ni la estabilidad dentro del mundo.
