# Hito 335 · Jade 1.0.291 · Desafíos y revanchas

[Galería de duelos](build/qa335/galeria.html) · [Resultados](build/qa335/results.json) · [APK para el PC actual](entregas/Jade-1.0.291-LAN-PC/Metin2-Base-Android.apk) · [Avance](AVANCE-PORT.md)

## Uso

1. Si otro jugador te desafía, toca **Ver desafío** en la parte superior. El aviso muestra el nombre del rival y abre su ficha. Para empezar la pelea, pulsa **Aceptar duelo**.
2. Si quieres iniciar tú el duelo, selecciona al rival y pulsa **Duelo**. Mientras esperas y durante la pelea, la ficha muestra el estado en lugar de ofrecer otra solicitud.
3. Tras una derrota, revive y pulsa **Ver revancha**. Elige **Venganza** para volver a luchar. El servidor decide cuándo están permitidos los ataques.

Cuando coinciden varios rivales, se priorizan los desafíos recibidos y después el más cercano dentro de cada categoría. Se comprueban la identidad, la aparición y el estado del rival al levantar el dedo. El aviso no aparece en una arena ni sustituye el marcador de guerra. La vida del otro jugador permanece oculta en la interfaz.

En batalla y bandera, la diferencia de puntos del gremio se muestra con signo. El marcador usa verde para la ventaja y naranja para la desventaja. Al portar la bandera se mantiene el aviso de entrega. Los puntos los envía el servidor.

## Verificación

El [comparador de PC](herramientas/pvp_pc_check.py) revisa las fuentes suministradas de [red](../client-src/src/UserInterface/PythonNetworkStreamPhaseGame.cpp), [ficha de objetivo](../client/assets/root/uitarget.py) y [reglas de guerra](../server-src/src/game/war_map.cpp). Coinciden el paquete de 13 bytes, sus cuatro estados, la dirección del desafío y la revancha, la orden de duelo y el tratamiento de los puntos de cada gremio. [Resultado](build/qa335/pc.json).

En Windows pasaron [las dos suites nativas](build/qa335/tests.log). Se comprobó la aparición y retirada de avisos, la selección al reaparecer un jugador, los ataques de guerrero, sura y arquero y el bloqueo de acciones sin acuerdo. El ejecutable de Windows que participa en los duelos es el cliente de pruebas del proyecto.

La [prueba táctil](herramientas/duel_live_smoke.py) usa los controles publicados por la interfaz para localizar al rival y mantener pulsado el ataque. Antes dependía de coordenadas fijas de 800 × 450. Cada recorrido emplea dos personajes temporales de nivel 40, con espada 19, sin gremio y en el mismo mapa A1. Las vidas del rival que aparecen en el informe proceden del segundo cliente.

En la 1.0.290, con el emulador a 1280 × 720, la ficha de objetivo [tapaba la brújula](build/qa335a/duel/party-duel-challenge.png) al aparecer la barra del sistema. La 1.0.291 reserva el espacio desde el borde seguro de la pantalla.

## Resultados del servidor local

| Versión y equipo | Recorrido | Vida inicial y tras el golpe | Vida al revivir | Ataques enviados antes y después del bloqueo |
| --- | --- | --- | --- | --- |
| 1.0.290 · Emulador · 1280 × 720 | [Desafío recibido](build/qa335a/duel/result.json) | 760 → 573 | — | 6 → 6 |
| 1.0.290 · Emulador · 1280 × 720 | [Derrota y revancha](build/qa335a/rematch/result.json) | 760 → 571 | 50 | 6 → 6 |
| 1.0.291 · Samsung · 2340 × 1080 | [Desafío recibido](build/qa335b/duel/result.json) | 760 → 593 | — | 6 → 6 |
| 1.0.291 · Samsung · 2340 × 1080 | [Derrota y revancha](build/qa335b/rematch/result.json) | 760 → 571 | 50 | 6 → 6 |

En los cuatro recorridos, el rival del cliente de Windows terminó con 0 de vida. Después de su reaparición se volvió a pulsar ataque y no salió ningún golpe adicional. En la [captura del Samsung](build/qa335b/duel/party-duel-challenge.png) se distinguen la brújula, el nombre del rival y la acción de aceptación. Se retiraron las autorizaciones de prueba, las cuentas y los personajes. Se eliminó el emulador temporal.

## Qué falta

La validación cubre duelos de guerreros en A1 y el regreso al combate tras revivir. En el área de guerras pasaron [11 pruebas locales de batalla](build/qa335/arena-tests.log) y [15 de bandera](build/qa335/flag-tests.log). Estas pruebas revisan los controles, los recursos y los criterios de validación. La prueba de batalla usa la posición real del botón de ataque y evita tocar un NPC por error. Queda comprobar los nuevos indicadores del marcador en una partida de gremios, la defensa sostenida de bandera y una batalla completa a 100 puntos. La regla de este servidor concede un punto por baja en batalla. Una victoria por retirada se contabiliza por separado.

**Avance estimado del port del 96 % (+0)**. PvP, duelos y guerras conserva 3 de 4 puntos. Las pruebas de duelos en el teléfono cierran el pendiente de combate individual. Los modos de gremio siguen pendientes de validación física completa.

## Distribución

La [versión LAN 1.0.291](entregas/Jade-1.0.291-LAN-PC/Metin2-Base-Android.apk), código 393, incluye ARM64 y x86-64. [Firma de depuración v2 y v3](build/qa335y/package.log) · [SHA-256](entregas/Jade-1.0.291-LAN-PC/Metin2-Base-Android.apk.sha256). La [comparación de las dos APK](build/qa335y/comparison.json) verificó los mismos hashes de bibliotecas, DEX y manifiesto, además de 12.988 entradas comunes equivalentes. Las direcciones de conexión difieren.

Las partidas del Samsung se realizaron por USB con reenvío de puertos. Al terminar se reinstaló la versión LAN para el PC actual en `192.168.0.6` y se verificó su huella. La red del servidor habitual mantiene su configuración previa `192.168.0.8`. Para jugar directamente por Wi-Fi se deben hacer coincidir la dirección de la APK, la del PC y la anunciada por el servidor. Esta ronda no prueba la conexión directa por Wi-Fi.
