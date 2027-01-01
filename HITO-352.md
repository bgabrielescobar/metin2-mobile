# Hito 352 · Bahía y guerra de banderas en POCO M5

**97 % estimado (+1)** según las [25 áreas del port](AVANCE-PORT.md). Jade 1.0.306 LAN, Android 14 ARM64, 2408 × 1080. Se mantuvo la APK instalada.

## Regreso y estabilidad

Se corrigió la [automatización de portales](herramientas/portal_live_smoke.py). Espera la apertura de Ajustes, comprueba Volver y confirma el menú de salida sin repetir toques. Pasaron las [siete pruebas](herramientas/tests_portal_phone.py) y los dos regresos al acceso. El fallo original del hito 351 no se reprodujo. Su causa en el cliente sigue sin confirmarse.

[Gráficas](build/qa352d/route-301-10101/estabilidad.html) · [Datos](build/qa352d/route-301-10101/session.json)

Bahía se mantuvo conectada durante 1.805,77 s con 61 giros y 9.511 paquetes adicionales entre muestras. Las 61 ventanas sumaron 196,86 s a 57,67 FPS. La más lenta promedió 53,01 FPS. El mayor intervalo observado fue de 50,22 ms. La PSS pasó de 365,67 a 378,76 MiB con un máximo de 389,64 MiB. La batería bajó del 86 % al 80 % y alcanzó 33 °C.

## Multijugador con cliente de prueba de Windows

- [Chat](build/qa352b/crosschat/party-shouts.png). Gritos bidireccionales, aislamiento por mapa y cinco mensajes privados.
- Duelo. La vida de Android pasó de 760 a 595. El rival llegó a cero. El contador de seis ataques no subió tras bloquear el combate.
- Guerra de banderas. Se comprobó el [portador](build/qa352f/hud/party-hud-carrier.png), el [1–0 con 10 % de la barra](build/qa352f/hud/party-hud-point-1.png) y la [retirada del marcador en A1](build/qa352f/hud/party-hud-return.png). [Gremio conservó el tanteo](build/qa352f/hud/party-hud-history.png). El rival salió tras el primer punto. El cierre antes de cinco minutos dio empate según [CWarMap::Timeout](../server-src/src/game/war_map.cpp#L526), igual que en el [hito 344](HITO-344.md).

PvP pasa de 3 a 4 por la validación física del marcador junto al [contraste previo con PC](HITO-335.md) y las [pruebas de batalla](HITO-338.md). Quedan el contraste gráfico, la escucha física de audio y la estabilidad de varias horas.

El primer arranque de gremios se detuvo por canales adicionales. El segundo usó los cuatro procesos esperados. Las cuentas se retiraron y los catorce personajes auxiliares quedaron en la base temporal en memoria hasta apagar el contenedor. Se verificó el registro de procesos vacío y se retiraron la regla temporal y el puente ADB.
