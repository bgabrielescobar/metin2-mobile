# Hito 283 · Declaraciones y marcador de gremios en Android 1.0.241

[APK](build/qa284/1.0.241.apk) · [Firma](build/qa283/apk-verify.log) · [Versión instalada](build/qa283/package.txt) · [Avance](AVANCE-PORT.md) **78 %**

SHA-256 66634083b04eca87fb55507fc896a6afe2a90b0c424be1e167e4f91b064215a7

## Uso

Como líder, abre el chat de mapa. Escribe /war Rival 1 para declarar una guerra de batalla o aceptar una declaración de ese modo. Sustituye Rival por el nombre exacto del gremio, de 2 a 12 letras ASCII o números. Usa 0 para campo, 1 para batalla y 2 para bandera. Para rechazar una declaración recibida, escribe /nowar Rival. Pulsa Enviar, revisa la acción y pulsa Confirmar antes de 12 segundos. La decisión final depende del servidor.

En Social → Gremio, el marcador pone primero los puntos propios. Toca de nuevo Gremio para cambiar de rival si hay varios. La lista de guerras activas del servidor sigue determinando los permisos de ataque.

## Verificación

[Prueba de protocolo](compartido/tests/game_client_test.cpp) con servidor simulado. Se probaron permisos, clasificación de las tres acciones, envío de aceptación, duplicados, marcador de 12 a 7, equipos invertidos, terceros, cierre y puntuación tardía. No se enviaron declaraciones a jugadores reales.

[490 pruebas de herramientas](build/qa283/regression.log) y [10 pruebas nativas](build/qa283/native.log) superadas. La primera prueba en Android chocó con el límite compartido de 1,2 segundos tras un mensaje privado. Se ajustó la espera del ensayo y [pasó en Android](build/qa283/game-android.log). En Windows hubo [una espera agotada](build/qa283/confirm.log) en la sesión de grupo, seguida de [tres repeticiones correctas](build/qa283/repeat.log). La causa de ese fallo aislado sigue abierta.

[Arranque](build/qa283/launch.txt) y [captura de acceso](build/qa283/start.png) en Android 14 x86_64. Queda por validar la interfaz táctil durante una guerra completa con dos gremios en el servidor de juego, un duelo entre jugadores y un teléfono ARM64. PvP sigue en 2 de 4.
