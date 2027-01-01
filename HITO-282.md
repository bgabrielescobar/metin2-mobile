# Hito 282 · PvP y guerras de gremios en Android 1.0.240

[APK](build/qa282/1.0.240.apk) · [Firma](build/qa282/apk-verify.log) · [Versión instalada](build/qa282/package.txt) · [Avance](AVANCE-PORT.md) **78 %**

SHA-256 734ba48f84a3607d5b775b47d80e5c0ff0817ab2b6fa7a37276fceb7f48e2523

El cliente interpreta las listas de inicio y fin de guerra. Actualiza la relación al recibir datos de gremio y conserva por separado los duelos individuales. La arena tiene prioridad. El panel del rival indica «Guerra de gremios» y evita enviar un desafío redundante.

[Servidor simulado](compartido/tests/game_client_test.cpp) y [pruebas](compartido/tests/offensive_client_test.cpp) con dos sesiones. Se comprueban la llegada anticipada de la lista, el ataque básico, los permisos de las habilidades ofensivas, el cambio de gremio, el rechazo de una lista incompleta, el fin con identificadores invertidos y la continuidad de un duelo independiente.

Pasaron [490 pruebas de herramientas](build/qa282/regression.log), [10 nativas en Windows](build/qa282/native.log) y la [prueba de combate compilada para Android](build/qa282/offensive-android.log) en emulador x86_64. Se verificó [el arranque](build/qa282/launch.txt) hasta [el acceso](build/qa282/start.png). La APK incluye ARM64 y x86_64.

PvP queda en 2 de 4. Faltan el recorrido táctil con un segundo jugador y servidor de juego, la declaración de guerra, el marcador, el cierre y la prueba en teléfono ARM64.
