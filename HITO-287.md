# Hito 287 · Victoria por puntos y marcador de bandera

[APK 1.0.244](build/qa290/1.0.244.apk) · [Firma](build/qa287/apk-verify.log) · [Avance total estimado](AVANCE-PORT.md) **79 %**

## Victoria 10–0 con la versión 1.0.243

Android dirigió a QaAmber mediante gestos automatizados sobre el joystick del cliente. QaAzure participó desde un segundo cliente nativo conectado al mismo servidor y permaneció en su base sin atacar. El servidor local utilizó el límite de diez puntos y las colisiones habituales. Cada gremio incluía siete miembros de prueba desconectados.

El primer intento se detuvo ante una [empalizada](build/qa287/party-touch-blocked.png). Para atravesar ambas puertas, la prueba corrige la dirección según la cámara y reduce la velocidad cerca de los giros. El recorrido completo no registró bloqueos del joystick. Entre la activación y el punto decisivo transcurrieron 21 minutos. El servidor anotó una victoria para QaAmber y una derrota para QaAzure. Android regresó al pueblo.

[APK de la partida](build/qa286/1.0.243.apk) · [Diez puntos recibidos por el rival](build/qa287/touch.log) · [Resolución del servidor](build/qa287/touch-channel.log) · [Regreso](build/qa287/party-touch-return.png)

## Marcador en la versión 1.0.244

Durante una guerra activa de batalla o bandera, el panel de la brújula muestra el modo y el marcador propio a la izquierda. Solo aparece cuando hay una única guerra activa del tipo correspondiente al mapa. El aviso de posesión utiliza los estados de bandera del servidor. El resto de mapas conserva la brújula.

En esta versión se repitió una captura en el emulador Android 14 x86_64. Al primer punto el rival se retiró deliberadamente y el servidor resolvió un empate por salida temprana. La prueba corta verifica el marcador y el regreso, sin repetir los diez puntos.

[Inicio 0–0](build/qa287/party-hud-map.png) · [Llevas la bandera](build/qa287/party-hud-carrier.png) · [Entrega 1–0](build/qa287/party-hud-point-1.png) · [Regreso al pueblo](build/qa287/party-hud-return.png) · [Registro](build/qa287/hud.log)

## Verificación y pendientes

- [494 pruebas de regresión](build/qa287/regression.log) y [prueba nativa](build/qa287/ctest.log) superadas. El APK incluye x86_64 y arm64-v8a. [Versión instalada](build/qa287/package.txt).
- [Prueba de arena](herramientas/arena_war_live_smoke.py) con modos `touch` y `hud` en la base temporal de QA. [Control del joystick](herramientas/flag_touch.py) y [pruebas de la ruta](herramientas/tests_flag_touch.py). [Limpieza](build/qa287/cleanup.txt).
- No se distingue el modelo 3D de la bandera y la cámara queda demasiado cerca en la base. Faltan captura bajo ataque, combate y marcador de batalla en Android, comparación con PC y validación en un teléfono físico. PvP mantiene 3/4.

SHA-256 del APK de entrega 1f1e006d990c2b66ac7cc8a95708b2f757cd2d8d7fa96cb2781b47d8b5beea3f
