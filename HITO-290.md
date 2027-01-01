# Hito 290 · Diez capturas bajo ataque y regreso al pueblo

[APK 1.0.245](build/qa291/1.0.245.apk) · [Firma v2 y v3](build/qa290/apk-verify.log) · [Avance total estimado](AVANCE-PORT.md) **79 %**

QaAmber ganó **10–0 por puntos** en el mapa 111 del canal 99. Desde la activación hasta el décimo punto transcurrieron 21 min 28 s. Android volvió automáticamente a metin2_map_a1. La prueba se ejecutó en un emulador Android 14 x86_64 de 1 GB con gestos automatizados sobre el joystick. QaAzure, controlado desde un segundo cliente nativo, permaneció en su base y atacó una vez con espada +9 en cada recogida al detectar que el rival llevaba la bandera.

Cada entrega se contrastó con el efecto de posesión del servidor, un golpe nuevo con pérdida de vida en Android y la puntuación recibida por el rival. El daño informado fue de 121 a 124 por golpe. La regeneración entre muestras puede reducir la pérdida neta observada. No se registraron bloqueos del joystick.

- [Diez recogidas, golpes y entregas](build/qa290/retest/captures.csv) · [Eventos de los clientes](build/qa290/retest/guarded.log) · [Victoria oficial](build/qa290/retest/channel.log)
- [Décimo golpe con la bandera](build/qa290/retest/party-guarded-hit-10.png) · [Pueblo tras la guerra](build/qa290/retest/party-guarded-return.png)

## Cambio en el cliente

La [versión 1.0.244](build/qa290/1.0.244.apk) también logró [diez capturas](build/qa290/captures.csv) y [ganó por puntos](build/qa290/channel.log). La prueba completa falló al [agotarse el tiempo del traslado](build/qa290/party-guarded-failure.png). El canal de destino ya había aceptado al personaje. El límite de 18 segundos abarcaba también la preparación de recursos.

En [GameClient.cpp](compartido/src/GameClient.cpp), tras la primera confirmación del personaje y sus atributos, el cliente dispone de hasta 60 segundos para preparar los recursos. Los paquetes de atributos posteriores no reinician el plazo. Al pedir la entrada dispone de 15 segundos para la respuesta. El plazo inicial de conexión no cambia. La [prueba nativa](build/qa290/ctest.log) simula 19 segundos de preparación. La repetición completa en Android pasó sin forzar retrasos.

[511 pruebas de regresión](build/qa290/regression.log) · [Verificador de la partida](herramientas/check_guarded_flag.py) · [Limpieza del entorno](build/qa290/cleanup.txt)

El APK incluye arm64-v8a y x86_64. No hubo teléfono físico conectado. Quedan la comparación con PC, la bandera 3D, la cámara de la base, la defensa sostenida y la batalla hasta 100 puntos. PvP mantiene 3/4.

SHA-256 del APK 46b7856e99dc9411766d135232c08631d9a4e801d12af04a1f826bea934cb609
