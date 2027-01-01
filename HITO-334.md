# Hito 334 · Jade 1.0.289 · Canales de chat y avisos privados

[APK instalada](entregas/Jade-1.0.289-LAN-PC/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.289-LAN-PC/Metin2-Base-Android.apk.sha256) · [Avance](AVANCE-PORT.md)

## Uso

Abre el chat y toca **Mapa** junto al campo de escritura para cambiar a **Grito**. Vuelve a tocarlo para recuperar el borrador del mapa. El chat de grupo sigue separado. También puedes escribir `!Hola` desde Mapa. El servidor exige nivel 3 o 15 según su configuración.

El botón **Gritar** muestra los segundos que quedan para el siguiente envío. Pulsarlo durante la espera de 15 segundos conserva el texto sin ponerlo en cola. El contador usa el mismo reloj que el cliente de red. Cerrar el chat devuelve el selector a Mapa. Al salir del personaje se borran los borradores.

En **Privados**, toca el botón del título para alternar entre **Sonido sí** y **Sonido no**. La opción se guarda en el dispositivo. El volumen de música, el de efectos y el del sistema mantienen sus valores. El aviso solo se solicita al llegar un mensaje de otro jugador. Varios mensajes del mismo lote producen un solo aviso.

## Contraste con PC

[Comprobación local](herramientas/chat_pc_check.py) · [Resultado](build/qa334/pc-check.json). El código de [PC](../client-src/src/UserInterface/Packet.h) y el cliente móvil coinciden en los canales local (0), grupo (3), gremio (4) y grito (6), y en las cabeceras para enviar y recibir mensajes públicos y privados. La [interfaz de PC](../client/assets/root/uichat.py) y el [servidor](../server-src/src/game/input_main.cpp) usan la misma espera de 15 segundos.

Se contrastaron las rutas de audio de [PC](../client/assets/root/game.py) y [Android](plataformas/android/GameAudioUi.inc), la selección de pista del servidor, el volumen independiente de música y efectos y los nombres de las pistas de acceso, selección y respaldo. La comprobación revisa que Android tenga acceso sin descompresión a esas tres pistas y al aviso 999. El interruptor de avisos es una adaptación móvil.

[Dos pruebas nativas en Windows](build/qa334/tests.log) y [dos pruebas de recursos de sonido](build/qa334/audio-tests.log) aprobadas. El contraste de fuentes y recursos no mide la calidad del sonido que sale por los altavoces.

## Prueba de dos mapas en el Samsung SM-S731B

[Galería de la 1.0.288](build/qa334/galeria.html) · [Resultados](build/qa334a/crosschat/result.json) · [Prueba automatizada](herramientas/cross_chat_live_smoke.py) · [Audio de Android](build/qa334/audio-device.log)

Dos personajes temporales de nivel 40 del mismo reino usaron el canal 1 del servidor aislado. El Samsung entró en A1 por USB y el cliente de prueba de Windows en A3. Se usaron el teclado de Android y los botones del juego.

| Comprobación | Resultado |
| --- | --- |
| Cambiar de canal | Se escribieron dos borradores de longitudes distintas. Al alternar los canales se recuperó cada uno y se enviaron al destino correcto. |
| Alcance | Cada jugador vio su propio mensaje local. Ninguno recibió el local del otro mapa. Ambos recibieron los dos gritos. |
| Espera | El informe registró 14 segundos restantes después de la respuesta remota. El segundo intento quedó en el borrador. Al terminar el intervalo volvió a aparecer el botón Gritar. |
| Privados | Tres envíos y dos respuestas. Ningún privado apareció en el chat público. Se vació el historial al salir. |
| Avisos | Con sonido se solicitó un aviso y Android registró el inicio del efecto 999. Con el sonido desactivado llegó la respuesta sin aumentar el contador de avisos. La opción volvió al valor original. |
| Música | Android registró el inicio de las pistas de acceso, selección de personaje y mundo. |

La base temporal quedó con cero cuentas y cero personajes. Se retiraron los accesos de pruebas y los reenvíos de USB, y se restauraron los archivos del servidor. El ensayo cubre dos mapas dentro de un mismo reino y canal. No se comprobó el alcance entre reinos o canales distintos.

## Paquetes y corrección de interfaz

La [comparación de los tres paquetes 1.0.288](build/qa334x/comparison.json) verificó 12.988 entradas comunes, con los mismos hashes para el código y el manifiesto. [Registro de compilación y firma](build/qa334x/package.log).

En las capturas de la 1.0.288 se ven dos signos de interrogación en la cabecera de Privados. Las flechas estaban fuera de los caracteres del atlas de fuente del juego. La **1.0.289** sustituye esas etiquetas por **Ant.** y **Sig.**. Se comprobaron ambas bibliotecas nativas y los caracteres de la interfaz. [Verificación de las etiquetas](build/qa334/labels.json) · [Contrato de la versión final](build/qa334/pc-check-289.json) · [Firma y alineación](build/qa334x/labels.log). El recorrido táctil corresponde a la 1.0.288. Queda revisar visualmente las dos etiquetas de la 1.0.289.

La versión LAN del teléfono apunta al PC actual en `192.168.0.6`. El servidor habitual sigue detenido con la dirección anterior `192.168.0.8`. Para jugar directamente por Wi-Fi, la dirección anunciada por el servidor debe coincidir con la del PC y la APK. No se modificó la configuración permanente de red.

## Avance estimado

**96 % (+0)**. Chat y audio conservan 3 de 4 puntos. La prueba cubrió el alcance entre mapas y el contraste con PC. Los registros de reproducción no confirman que se oyera el aviso en el altavoz del Samsung. Esa comprobación sigue pendiente.
