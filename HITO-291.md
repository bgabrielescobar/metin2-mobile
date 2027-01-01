# Hito 291 · Banderas de gremio animadas y cámara

[APK 1.0.246, código 348](build/qa292/1.0.246.apk) · [Firma v2 y v3](build/qa291/apk-verify.log) · [Avance estimado](AVANCE-PORT.md) **79 %**

![Bandera roja recogida en la base rival](build/qa291/party-hud-carrier.png)

El conversor empaqueta las tres mallas originales con dos piezas, 81 fotogramas a 20 ms y una textura compartida. Android carga cada color cuando se necesita en el mapa t4 y libera los recursos al salir. El servidor indica la presencia en el suelo y el color del portador local o remoto. La cámara compara ángulos al entrar y mantiene los controles manuales.

## Prueba de campo

En un emulador Android 14 x86_64 de 1 GB y un segundo cliente nativo se verificaron [entrada](build/qa291/party-hud-map.png), recogida roja, [entrega](build/qa291/party-hud-point-1.png) y [regreso al pueblo](build/qa291/party-hud-return.png). El servidor confirmó un punto. El rival se retiró tras ese punto y la partida quedó en empate. [Registro](build/qa291/hud.log).

El encuadre seleccionado de 51,09° mantuvo la distancia de 2418,9 unidades en las tres muestras. Descartamos [la variante a 135°](build/qa291b/party-hud-carrier.png) porque redujo la distancia a 175,8 al recoger la bandera. La comprobación de cámara añadida después de ambas sesiones aceptó el primer registro y rechazó el segundo. Se reinstaló y verificó [el APK seleccionado](build/qa291/installed.sha256).

La bandera de suelo se dibuja, pero jugador y bandera comparten punto de aparición y no se distinguen bien en la captura inicial. Faltan comprobaciones visuales del portador remoto y de los otros colores. ARM64 compilado, pendiente de teléfono físico y comparación con PC.

[513 pruebas Python](build/qa291b/regression.log), [dos pruebas nativas](build/qa291/ctest.log), [decodificación de las tres animaciones](build/qa291/decoder.log) y [limpieza de QA](build/qa291/cleanup.txt). La puntuación de PvP permanece en 3/4.
