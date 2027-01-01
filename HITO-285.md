# Hito 285 · Duelos y revancha en Android 1.0.242

[APK](build/qa285/1.0.242.apk) · [Instalación](build/qa285/package.txt) · [Firma](build/qa285/apk-verify.log) · [Avance estimado](AVANCE-PORT.md) **79 %**

Código 344. SHA-256 a4d626555db1ee4762fd87725e3fde031eb50fb92cba9ac3c104dc6f63d23196

## Corrección

La primera sesión falló al volver a seleccionar al mismo jugador tras la muerte. El cliente había olvidado la selección y el servidor podía conservarla. El cliente [recuerda si tenía objetivo](compartido/src/GameClient.cpp) y [libera la selección al confirmar la reanimación](compartido/src/WorldActionsClient.inc) si no hay una nueva. La prueba de regresión comprueba la liberación y la respuesta posterior del servidor para el mismo identificador.

## Dos sesiones independientes

Se usaron dos guerreros temporales de nivel 40 sin gremio por sesión, cada uno con espada 19. Un cliente se controló desde Android 14 x86_64 en un emulador de 1 GB a 800 × 450 y el otro desde el [cliente nativo de pruebas](compartido/tests/game_probe.cpp). Ambos se conectaron al servidor local de juego.

- [Desafío recibido](build/qa285/challenge/live.json). Android [aceptó el duelo](build/qa285/challenge/party-duel-challenge.png), recibió un golpe de 187 y derrotó al rival.
- [Desafío enviado y revancha](build/qa285/rematch/live.json). Android recibió cinco golpes, [cayó](build/qa285/rematch/party-duel-death.png) y revivió con 50 de vida. Seleccionó al mismo rival, pulsó [Venganza](build/qa285/rematch/party-duel-revenge.png) y ganó el [segundo combate](build/qa285/rematch/party-duel-rematch.png).

En los dos casos, una vez reanimado el rival, el cliente nativo rechazó el intento de ataque y el contador de Android permaneció en seis tras otra pulsación. Las pruebas cubren combate cuerpo a cuerpo de guerreros en un área sin monstruos cercanos.

[Prueba automatizada](herramientas/duel_live_smoke.py) · [Tres pruebas nativas](build/qa285/tests.log) · [490 pruebas de herramientas](build/qa285/regression.log) · [Limpieza](build/qa285/cleanup.txt)

PvP permanece en 3 de 4. Siguen pendientes batalla y bandera, comparación con PC y teléfono físico ARM64. La APK incluye ambas arquitecturas.
