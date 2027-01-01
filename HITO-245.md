# Hito 245 · Hora de pulsación en los combos

[APK 1.0.205, código 307](build/qa245/1.0.205.apk). SHA-256 `9bb6b67bcbaea89215e3c5d1ccf754d3bd6d08396a74417b4acff86430ec748a`. Se comprobaron las firmas v2 y v3, la integridad del ZIP y la coincidencia de las bibliotecas ARM64 y x86_64, el catálogo y los iconos con los archivos locales.

## Cambio

Android entrega la hora monotónica del evento táctil al cliente. Si ya hay un golpe activo, la hora de pulsación se convierte al tiempo de animación de ese paso con su velocidad original. Se descartan marcas futuras, nulas o anteriores al paso. El teclado y el mando conservan su comportamiento. La transición ya preparada se comprueba al procesar el toque si se resolvieron los contactos. Los plazos de la red, del impacto y de recuperación se siguen midiendo en tiempo real.

Durante las pruebas, M2Strike registra tap_ms y handled_ms en milisegundos de animación. Para estimar la demora real hay que dividir su diferencia por el multiplicador de velocidad. Un valor de tap_ms igual a -1 indica una marca descartada.

## Comprobaciones

Pasaron [430 pruebas de Python](build/qa245/python.log) y [cuatro pruebas nativas en Android](build/qa245/native-android.json). El [caso de entrada diferida](compartido/tests/sword_combo_test.cpp) usa una pulsación a los 400 ms y procesamiento a los 450 ms con velocidad 1,42. El combo acepta la entrada una sola vez. Se verifican también eventos de un paso anterior, nulos y futuros. El compilador sigue avisando de una comparación con tipos de signo distinto en main.cpp y tres inicializaciones parciales en OffensiveUi.inc y AmbushEffects.inc.

Las sesiones de mundo utilizan Android 14 x86_64 emulado a 800 × 450 con GPU del equipo, Vulkan desactivado y servidor local. No se probó esta versión en un teléfono ARM64 físico.

## Sesiones con servidor local

La prueba exige movimientos y ataques enviados en igual cantidad, entradas en espera, animaciones sincronizadas, daño confirmado y reconexión con el equipo intacto. Un contacto de animación permite comprobar si hay un enemigo válido al alcance. El cliente puede terminar un movimiento sin enviar ataque cuando no encuentra uno. Las notificaciones de daño corresponden al objetivo seleccionado.

| Sesión | Movimientos | Ataques enviados | Paquetes de daño al objetivo | Resultado |
| --- | ---: | ---: | ---: | --- |
| [1](build/qa245/combo1.json) | 4 | 4 | 2 | Pasó. [Registro](build/qa245/combo1.log) |
| [2](build/qa245/combo2.json) | 4 | 3 | 2 | Falló la igualdad entre movimientos y ataques. [Registro](build/qa245/combo2.log) |
| [3](build/qa245/combo3.json) | — | — | — | ADB agotó el plazo de transferencia antes del primer toque. |
| [4](build/qa245/combo4.json) | 4 | 4 | 2 | Pasó. [Registro](build/qa245/combo4.log) |
| [5](build/qa245/combo5.json) | 1 | 1 | 1 | Pulsaciones temprana y tardía. [Registro](build/qa245/combo5.log) |
| [6](build/qa245/combo6.json) | 4 | 3 | 2 | Desapareció el objetivo y no hubo cuarto ataque. [Registro](build/qa245/combo6.log) |
| [7](build/qa245/combo7.json) | 4 | 4 | 2 | Dos secuencias 1–2. [Registro](build/qa245/combo7.log) |

De seis sesiones que llegaron a combate, dos completaron los cuatro pasos seguidos. Se confirmó la eliminación de las cuentas y del acceso de prueba en las siete sesiones. Los registros de los intentos 1 y 4 verifican también la reconexión.

En la segunda sesión, el toque del tercer paso se registró a los 581,50 ms de animación y se procesó a los 699,05 ms. Se aceptó porque se pulsó antes del límite de 664,62 ms. Los cuatro pasos alcanzaron su ventana de contacto. No se pudo confirmar si había un enemigo al alcance del cuarto golpe. En la quinta sesión las entradas llegaron a los 18,23 y 650,13 ms, fuera del intervalo de 37,09 a 602,56 ms. A partir del sexto intento el auxiliar espera 45 ms cuando acaba de observar el primer movimiento sin contacto en cola. No se amplió la ventana del juego.

En la última sesión el cliente de red rechazó la transición al tercer movimiento. Los contadores sumaron cuatro ataques en dos cadenas separadas. El informe original de esa sesión marca éxito. La [revisión de los resultados positivos](build/qa245/checked.json) con la comprobación de pasos distintos descarta ese falso positivo. Esta comprobación se aplicó a los registros y a pruebas unitarias después de las sesiones en vivo. La herramienta de prueba también registra pérdida del objetivo y reintenta una vez la transferencia del auxiliar si ADB agota el plazo antes de tocar la pantalla.

Con los cambios en la herramienta de prueba pasaron [433 pruebas Python](build/qa245/final-python.log). A 1280 × 720 pasaron [arranque, botones, Atrás y reanudación](build/qa245/smoke.json) y la [prueba del teclado](build/qa245/pan.json), con 56 píxeles de separación.

## Avance del port

[Estimación global](AVANCE-PORT.md) **61 % → 61 %**, sin cambio. Combos conserva 2 de 4 puntos. Sigue pendiente estabilizar las transiciones con fotogramas largos y verificar una secuencia completa sobre un objetivo que permanezca al alcance. Para el próximo diagnóstico conviene medir cuánto tiempo queda antes del límite de red al aceptar la pulsación.
