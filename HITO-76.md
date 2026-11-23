# Android 0.76.0 — Daño, experiencia y chat del mapa

- **Daño.** Los números aparecen sobre el objetivo a partir de los avisos del servidor. El crítico es dorado, aproximadamente 45 % más grande y dura un poco más. Los golpes simultáneos tienen cifras separadas y estas se desvanecen al subir.
- **Experiencia.** Las cuatro esferas del HUD se llenan con una transición breve al recibir los puntos del servidor. La ganancia confirmada aparece como `+N EXP` junto al medidor.
- **Chat.** El botón **Chat** abre el canal del mapa. Se puede escribir con el teclado Android, enviar desde el panel o el teclado y recorrer los mensajes recibidos. El panel muestra el texto confirmado por el servidor. El chat de mapa envía conversación normal. Los susurros y los canales de grupo y gremio quedan para sus propios hitos.

El servidor de esta versión emite el aviso de daño también para monstruos que reciben un golpe sin estar seleccionados. Los clientes que usen un servidor anterior seguirán recibiendo avisos en los casos previstos por ese servidor.

## Verificación

La prueba cifrada cubre el envío y la recepción de texto con acentos, la separación del daño normal y crítico, el llenado parcial de la segunda esfera y el reinicio de los datos al desconectar.

Pasaron los 72 contratos C++ y 421 pruebas Python, con una omitida. Se verificaron la firma y la integridad del APK para ARM64 y x86_64. El nuevo `game.exe` quedó en `server/share/bin` para el próximo arranque y el ejecutable anterior se guardó en `backups/game-previo-hito-76.exe`. Queda la prueba en partida en el Samsung.

[APK de Android](entregas/Metin2-Base-Android.apk)
