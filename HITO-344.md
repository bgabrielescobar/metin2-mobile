# Hito 344 · Guerra de campo y marcador de bandera

[Partida en Android](build/qa344c/hud/result.json) · [Capturas y tiempos](build/qa347/informe.html) · [Revisión de fluidez](HITO-345.md) · [Avance](AVANCE-PORT.md)

## Puntos de los dos gremios

El [marcador](plataformas/android/PlayerHudUi.inc) se integra en el espacio de la brújula. El equipo propio ocupa el lado izquierdo. Dos barras representan la fracción de la meta de 100 puntos en batalla y de 10 capturas en bandera. Se conservan las cifras del servidor aunque estén fuera de escala. En una guerra de campo se ve el tanteo sin atribuirle un objetivo fijo. Si hay varias guerras activas del mismo tipo, la brújula evita mostrar los puntos de un rival incorrecto.

El [cliente](compartido/src/SocialClient.inc) conserva el último tanteo de campo igual que los de batalla y bandera. El [panel de Gremio](plataformas/android/SocialUi.inc) lo presenta tras el cierre en la misma sesión. Una revancha contra el mismo rival o la salida del gremio lo descartan. Se comprobó en Windows el caso de un 40–80 seguido de una actualización tardía a 120, que el cliente ignoró. Los [ensayos del marcador](compartido/tests/player_hud_test.cpp) incluyen empates, cambios de modo, límites de los indicadores y avisos al portador.

## Partida de bandera en el emulador

Se usó Jade 1.0.301 a 1280 × 720 y un rival de prueba de Windows en el canal 99. La revisión 1.0.303 mantiene el mismo código del marcador.

1. [Al entrar](build/qa344c/hud/party-hud-map.png), el marcador mostró 0–0 y la meta de diez capturas.
2. [Al recoger la bandera](build/qa344c/hud/party-hud-carrier.png), apareció «Vuelve a tu base». La cámara mantuvo su distancia y se dibujó la bandera sobre el personaje.
3. [Al entregar la bandera](build/qa344c/hud/party-hud-point-1.png), el servidor y ambos clientes registraron el primer punto. Las barras mostraron 10 % y 0 %.
4. El rival automatizado salió al conseguirse el primer punto. La clasificación del servidor registró un empate para ambos gremios. El [historial en A1](build/qa344c/hud/party-hud-history.png) mantuvo el tanteo 1–0 sin anunciar victoria. El marcador sobre el mapa desapareció.

La victoria a diez capturas se probó en el [hito 337](HITO-337.md). Sigue pendiente verificar el marcador nuevo en el Samsung. Las cuentas y los permisos de prueba se retiraron. Los 14 miembros auxiliares sin cuenta pertenecían solo a la base temporal en memoria que se descartó al cerrar el contenedor.

**Avance del port · 96 % (+0).** La primera prueba de sincronización de pantalla en la 1.0.301 bajó la media a 56 FPS. Se descartó ese método para la entrega.
