# Hito 284 · Victoria en guerra de campo desde Android 1.0.241

[Resultado en Android](build/qa284/party-war-result.png) · [Marcador](build/qa284/party-war-score.png) · [Avance estimado](AVANCE-PORT.md) **79 %**

El 20 de diciembre de 2026, de 10:01:14 a 10:31:14, QaAmber venció 40–0 a QaAzure. El servidor de juego ejecutó los 30 minutos completos sin cambiar el temporizador. La [APK del hito 283](build/qa284/1.0.241.apk) se usó sin cambios. SHA-256 66634083b04eca87fb55507fc896a6afe2a90b0c424be1e167e4f91b064215a7.

## Condiciones

Se prepararon dos guerreros de nivel 40, un líder conectado y siete miembros de apoyo desconectados por gremio. Ambos gremios empezaron con 1000 puntos de clasificación. El atacante usó una espada 19 y armadura 11209 en el emulador Android 14 x86_64 con 1 GB. El rival usó el cliente de pruebas nativo sin equipo. Se reiniciaron los procesos de ensayo antes de entrar para cargar los gremios. El indicador genérico server_restarted del informe no registra ese paso del preparador. No hubo reinicios durante la partida.

## Prueba

1. Se confirmó la [declaración táctil](build/qa284/party-war-confirm.png) y el rival aceptó. El [servidor anunció el inicio](build/qa284/party-war-declared.png).
2. Android seleccionó al [jugador rival](build/qa284/party-war-target.png) y envió seis ataques. Los cuatro primeros cambios de vida fueron 760 → 571 → 384 → 194 → 4. Tras recuperarse hasta 26, el rival cayó a 0. El último daño comunicado fue 190. [Captura del combate](build/qa284/party-war-damage.png).
3. La baja otorgó 40 puntos. El rival revivió en el sitio a las 10:01:44 y recuperó toda la vida. El [marcador a mitad de partida](build/qa284/halftime.png) seguía en 40–0.
4. Al cierre el [panel retiró el marcador](build/qa284/party-war-end.png) y el chat anunció la victoria en inglés. El [registro del servidor y los clientes](build/qa284/live.json) confirmó la clasificación.

| Gremio | Victorias | Derrotas | Clasificación final |
|---|---:|---:|---:|
| QaAmber | 1 | 0 | 1050 |
| QaAzure | 0 | 1 | 930 |

En dos partidas previas la vuelta a la ciudad tras morir interrumpió la observación. Se incorporó la reanimación y se eligió una zona sin grupos de monstruos cerca. La prueba mide daño en una dirección dentro de guerra de campo. Quedan el duelo individual, las modalidades batalla y bandera, la traducción del anuncio y la validación física.

[Automatización](herramientas/guild_war_live_smoke.py) · [Cliente rival](compartido/tests/game_probe.cpp) · [Cronología](build/qa284/run.log) · [Retirada de cuentas y base temporal](build/qa284/cleanup.txt)
