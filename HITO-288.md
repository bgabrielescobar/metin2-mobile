# Hito 288 · Combate de gremios en el mapa de batalla

[APK 1.0.244 sin cambios](build/qa290/1.0.244.apk) · [Avance total](AVANCE-PORT.md) **79 %**

## Qué cambió

Al entrar en el canal 99, el servidor enviaba dos veces el primer identificador de cada pareja de gremios en guerra. Android descartaba la pareja y ofrecía [Duelo](build/qa288/before.png). Se corrigió el segundo identificador en la función SendGuildWar de [guild_manager.cpp](../server-src/src/game/guild_manager.cpp). Se recompiló el servidor local y se actualizó [game.exe](../server/share/bin/game.exe). El cambio requiere el servidor corregido. Se conservaron el [ejecutable anterior](build/qa288/game-before.exe), el [código anterior](build/qa288/guild_manager.cpp.before) y los [hashes nuevo y anterior](build/qa288/server-hashes.txt).

## Resultado con Android

QaAmber entró desde el emulador Android 14 x86_64 y QaAzure desde un cliente nativo. El canal registró a ambos como participantes. El rival recorrió el mapa 110 hasta Android y permaneció quieto durante los ataques. Sin contraataques, cada baja sumó un punto y el rival reapareció tres veces.

| Evidencia | Resultado |
|---|---|
| [Objetivo](build/qa288/party-fight-target-1.png) | Guerra de gremios sin iniciar duelo |
| [Primer punto](build/qa288/party-fight-point-1.png) | 1–0 |
| [Segundo punto](build/qa288/party-fight-point-2.png) | 2–0 |
| [Tercer punto](build/qa288/party-fight-point-3.png) | 3–0 |
| [Última reaparición](build/qa288/party-fight-respawn-3.png) | Rival de nuevo en el mapa |
| [Regreso](build/qa288/party-fight-return.png) | Android vuelve al pueblo |

El rival se desconectó deliberadamente tras la tercera reaparición. Al vencer la espera, el servidor registró una victoria para QaAmber y una derrota para QaAzure por retirada. La prueba no alcanzó los 100 puntos. [Eventos de los clientes](build/qa288/fight.log) · [Registro del canal](build/qa288/channel.log).

## Repetición y límites

El modo fight de [la prueba de arena](herramientas/arena_war_live_smoke.py) utiliza el área visible del rival para seleccionarlo tras cada combo. Un intento anterior entró como espectador porque el canal recibió tarde el permiso de participación. El segundo cliente ahora espera tres segundos antes de entrar y la prueba exige dos participantes en el registro. Esta espera solo mitiga el problema en pruebas. La carrera de carga en el servidor sigue pendiente.

[499 pruebas de regresión](build/qa288/regression.log) · [Pruebas de selección y daño](herramientas/tests_arena_battle.py) · [Limpieza del entorno temporal](build/qa288/cleanup.txt).

PvP conserva 3/4. Faltan las pruebas con oposición activa, la victoria de batalla por puntos y la comparación con PC en teléfono físico.
