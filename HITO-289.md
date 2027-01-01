# Hito 289 · Daño en ambos sentidos y entrada a la guerra

[APK 1.0.244 sin cambios](build/qa290/1.0.244.apk) · [Avance estimado](AVANCE-PORT.md) **79 %**

## Combate de gremios

Android 14 en emulador x86_64, 800 × 450. QaAmber usó el botón de ataque mediante gestos automatizados. El segundo cliente nativo controló a QaAzure, caminó hasta el rival y dio un golpe al inicio de cada ronda. Android respondió con ataques cuerpo a cuerpo. Se probaron dos partidas en el mapa 110 del canal 99.

En la [primera partida](build/qa289/counter.log) el rival estaba desarmado. Las dos primeras muestras de vida de Android seguían al máximo. Para la [segunda partida](build/qa289/armed/counter.log) se equipó una espada +9 al rival y se exigió un evento nuevo de daño propio, importe positivo y descenso de vida antes de cada respuesta.

| Ronda | Vida antes | Daño informado | Vida observada | Marcador |
|---|---:|---:|---:|---:|
| [1](build/qa289/armed/party-counter-incoming-1.png) | 760 | 123 | 637 | 1–0 |
| [2](build/qa289/armed/party-counter-incoming-2.png) | 760 | 124 | 658 | 2–0 |
| [3](build/qa289/armed/party-counter-incoming-3.png) | 760 | 124 | 636 | 3–0 |

La segunda muestra registra una pérdida neta de 102 frente a 124 de daño informado. La diferencia es compatible con regeneración entre muestras. No se atribuye a otro golpe.

En las dos partidas se registraron tres bajas y tres reapariciones. La victoria oficial fue por retirada programada de QaAzure tras el 3–0, sin llegar al límite de 100 puntos. [Primer registro](build/qa289/channel.log) · [Segundo registro](build/qa289/armed/channel.log) · [Marcador](build/qa289/armed/party-counter-point-3.png) · [Regreso](build/qa289/armed/party-counter-return.png).

## Entrada al canal 99

El servidor podía clasificar a un participante como espectador si recibía la solicitud antes que los datos de misiones. Ahora [el servidor](../server-src/src/game/input_login.cpp) espera a que estén cargados antes de incorporar al personaje en una instancia de guerra. Conserva la clasificación original de participantes y espectadores. Se descartan solicitudes duplicadas mientras se espera. Si desaparece la instancia o la espera alcanza 15 segundos, se cierra la conexión pendiente.

Se quitó la pausa fija de tres segundos del [cliente de pruebas](compartido/tests/game_probe.cpp). Ambas partidas registraron dos combatientes sin activar la ruta de espera. La carga tardía se verificó con [una prueba aislada](herramientas/check_war_entry.py) que compila el código de entrada del servidor con reloj, sesión y mapa simulados. [Resultados](build/qa289/entry.log).

[Servidor local actualizado](../server/share/bin/game.exe) · [Ejecutable anterior](build/qa289/game-before.exe) · [Código anterior](build/qa289/input_login.cpp.before) · [Hashes](build/qa289/server-hashes.txt) · [502 pruebas de regresión](build/qa289/regression.log) · [Limpieza](build/qa289/cleanup.txt).

Quedan el retraso real de carga en una partida, el combate sostenido frente a un rival que se defienda, los 100 puntos de batalla, la captura de bandera bajo ataque y la comparación con PC en un teléfono físico. PvP mantiene 3/4.
