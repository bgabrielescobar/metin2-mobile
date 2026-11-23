# Hito 107 · Detener el acercamiento al botín

Cuando el personaje se acerca a un objeto, el HUD muestra su nombre y la distancia en línea recta. **Recoger** cambia a **Detener**. Puedes tocarlo, pulsar **Atrás** o usar **Z** para detener el movimiento y recuperar el control.

Al llegar a distancia de recogida, el cliente envía la solicitud al servidor y el botón indica **Recogiendo...** mientras espera la confirmación. Si el personaje llega entre el inicio y el final de un toque en **Detener**, el toque se descarta.

Las pruebas locales cubrieron la distancia mostrada, la cancelación antes de solicitar el objeto y el toque que termina después de haber enviado la solicitud. Pasaron dos pruebas del núcleo y 421 de Python con una omitida. Se verificaron la firma, la versión, el SHA-256 y las bibliotecas ARM64 y x86-64. La prueba en el Samsung queda pendiente.

[APK de Android 1.0.7](entregas/Metin2-Base-Android.apk)
