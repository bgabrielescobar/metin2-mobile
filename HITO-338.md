# Hito 338 · Jade 1.0.294 · Batalla de gremios

[APK ARM64 y x86-64](entregas/Jade-1.0.294-LAN-PC/Metin2-Base-Android.apk) · [Galería de la partida](build/qa338/galeria.html) · [Comprobaciones](build/qa338d/full/audit.json) · [Avance del port](AVANCE-PORT.md)

## Resultado en Gremio

En PC, [OnRecvGuildWarPoint y OnEndGuildWar](../client/assets/root/interfacemodule.py) actualizan y retiran el marcador activo. En Android, el [cliente compartido](compartido/src/SocialClient.inc) conserva además el último tanteo de batalla o bandera al recibir el cierre. Así se puede consultar en [Gremio](plataformas/android/SocialUi.inc) al volver al mapa habitual. El resultado solo corresponde al personaje y al gremio de la sesión actual. Salir del gremio, iniciar la revancha contra el mismo rival o cerrar la sesión borra el dato. Una invitación sin combate y los puntos tardíos se ignoran. El servidor decide el ganador.

## Partida de prueba

Dos personajes de nivel 40, uno en el emulador Android 14 a 1280 × 720 y otro controlado por el cliente de prueba de Windows. El rival se acerca a la base y vuelve a levantarse tras cada derrota para medir la puntuación. Es una prueba de reglas y estabilidad con controles táctiles automatizados. No mide el equilibrio entre jugadores humanos.

**Victoria 100–0 por puntos en una sola partida.** Del inicio de la guerra al cierre transcurrieron 23 min 17 s. El [informe de auditoría](build/qa338d/full/audit.json) registra 600 ataques enviados por Android, 100 derrotas del rival y 99 reapariciones con vida recuperada. El [canal 99](build/qa338d/full/channel99.log) confirmó al ganador por puntuación en el mapa 110. Se registró una victoria de QaAmber y una derrota de QaAzure. El marcador se comprobó en 0, 1, 9, 50 y 99. Tras volver a A1 se comprobó el [resultado visible en Gremio](build/qa338d/full/party-full-history.png).

### Incidencias y recuperación

- En el primer intento, el rival revivió mientras terminaba el combo anterior. El [registro del servidor](build/qa338/early-revive.log) muestra que volvió a caer antes de que la prueba registrara la reaparición. Se descartó la partida en 95–0. El [rival automatizado](compartido/tests/game_probe.cpp) ahora espera 2,6 segundos antes de revivir y confirma la vida antes de iniciar la ronda siguiente. Queda por revisar el daño de un combo sostenido si otro jugador decide revivir inmediatamente. El ajuste solo afecta al ritmo de la prueba.
- En otro intento, la automatización leyó la pantalla de título demasiado pronto. Ahora espera hasta cinco segundos tras un único toque y comprueba que el proceso siga siendo el mismo.
- El emulador se cerró en el punto 37 de la siguiente partida. Se [retiró el permiso de pruebas](build/qa338/gate-recovery.txt) al reiniciar. Se desconoce la causa del cierre. La partida completa se hizo sin la medición continua de fotogramas, en una sesión nueva con la misma APK.
- Tras la prueba final se retiraron las cuentas y permisos temporales, se desactivaron las redirecciones ADB y se detuvieron los servicios aislados. Los 14 personajes de relleno de los gremios residían en la base temporal en memoria. El contenedor quedó detenido y se eliminó el emulador temporal Jade338.

## Rendimiento

En el primer intento se midieron [12 intervalos de la misma partida](build/qa338/perf-summary.json), entre los puntos 0 y 81. Se contaron 12.329 fotogramas en 724,761 segundos. La media fue 17,01 FPS. Se registraron 32 intervalos superiores a 100 ms (0,26 %), con un máximo de 136,148 ms. El proceso pasó de 195,52 a 223,34 MiB de PSS. Desde el punto 5, todas las muestras quedaron entre 222,93 y 223,39 MiB. Estas cifras corresponden al emulador.

## Verificación del paquete y red

La versión 1.0.294 (396) pasó las comprobaciones de alineación y firma v2/v3. Se [compararon las dos APK](build/qa338/comparison.json) con 12.988 entradas comunes y las mismas huellas SHA-256 del código nativo, el DEX y el manifiesto. Pasaron las [tres pruebas nativas](build/qa338/tests-more.log) y las [156 pruebas de herramientas](build/qa338/suite.log). Las pruebas nativas incluyen el último tanteo 100–7 seguido de un paquete tardío 99, la revancha y una derrota 0–10 en bandera.

La APK de pruebas utiliza la conexión local del emulador. La [APK LAN](entregas/Jade-1.0.294-LAN-PC/Metin2-Base-Android.apk) apunta a **192.168.0.6**. Al cerrar las pruebas, la configuración habitual del servidor y el cliente PC quedó en **192.168.0.8**. Es necesario alinear las direcciones antes de jugar por LAN. [Comprobar LAN.cmd](entregas/Jade-1.0.294-LAN-PC/Comprobar%20LAN.cmd) compara la APK, la dirección local, network.json, BIND_IP y el archivo fuente del cliente de PC. Es una comprobación de solo lectura que debe ejecutarse desde esta copia del proyecto. Si el PC sigue en 192.168.0.6, el [configurador existente](../configurar-lan.py) admite esa IP como argumento. Ejecutarlo detendría y arrancaría el servidor habitual, empaquetaría el cliente de PC y modificaría la configuración de administración en la base de datos. No se ejecutó durante esta prueba.

**Avance estimado del port · 96 % (+0).** PvP permanece en 3 de 4 hasta comprobar la guerra y el marcador en el teléfono físico. ADB solo detectó el emulador durante la prueba. También quedan pendientes las comprobaciones de efectos visuales, escucha del audio y rendimiento prolongado en el dispositivo.
