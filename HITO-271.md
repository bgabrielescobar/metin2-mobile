# Hito 271 · Memoria y combate montado en Android

[APK 1.0.230](build/qa271/1.0.230.apk) · Código 332 · [Firma](build/qa271/apk-verify.log) · [Paquete](build/qa271/package.txt) · [Avance](AVANCE-PORT.md) **73 %**

SHA-256 `b92c9d8c7409dd816e52e5a3bc2f0fb55a3e7b73899827ae57535187992c41fd`

## Resultados en Android 14 x86_64

Ocho sesiones en el mismo APK. En las cuatro pruebas con dos jugadores se observaron las tres fases locales y las tres remotas, equipo sincronizado y cero cancelaciones locales. En las otras cuatro se seleccionó un enemigo y se mantuvo el ataque durante cinco segundos. Cada prueba exigió al menos un ataque enviado y un paquete de daño recibido para el objetivo. Un paquete no acredita un impacto por golpe.

| Personaje | Poses originales (MiB) | Poses en GPU (MiB) | PSS en pareja (MiB) | Combo | Paquetes de daño | Capturas |
| --- | ---: | ---: | ---: | --- | ---: | --- |
| Ninja con dagas | 57.09 | 38.06 | 233.7 | [3 de 3](build/qa271/dagas-final.json) | [1](build/qa271/dagas-dano.json) | [Local](build/qa271/dagas-final/party-mounted-local.png) · [Remoto](build/qa271/dagas-final/party-mounted-remote.png) · [Enemigo](build/qa271/dagas-dano/party-mounted-enemy.png) |
| Sura con espada | 34.97 | 23.31 | 212.3 | [3 de 3](build/qa271/espada.json) | [1](build/qa271/espada-dano.json) | [Local](build/qa271/espada/party-mounted-local.png) · [Remoto](build/qa271/espada/party-mounted-remote.png) · [Enemigo](build/qa271/espada-dano/party-mounted-enemy.png) |
| Chamán con campana | 21.67 | 14.44 | 201.7 | [3 de 3](build/qa271/campana.json) | [1](build/qa271/campana-dano.json) | [Local](build/qa271/campana/party-mounted-local.png) · [Remoto](build/qa271/campana/party-mounted-remote.png) · [Enemigo](build/qa271/campana-dano/party-mounted-enemy.png) |
| Chamán con abanico | 22.32 | 14.88 | 208.2 | [3 de 3](build/qa271/abanico.json) | [1](build/qa271/abanico-dano.json) | [Local](build/qa271/abanico/party-mounted-local.png) · [Remoto](build/qa271/abanico/party-mounted-remote.png) · [Enemigo](build/qa271/abanico-dano/party-mounted-enemy.png) |

[Las ocho mediciones](build/qa271/summary.json) registraron entre 193.7 y 233.7 MiB de PSS del proceso al finalizar la acción. PSS reparte la memoria compartida entre procesos. Son muestras puntuales, sin medición de pico ni comparativa del proceso completo con el APK anterior.

## Cambios

- Las posiciones se mantienen en tres flotantes. Las normales de los búferes de poses precalculadas usan tres bytes con signo y un byte de relleno. El tamaño reservado por vértice baja de 24 a 16 bytes (33,3 %). Los datos del disco y la animación dinámica conservan el formato de partida. Se usan bloques temporales de hasta 32 KiB y se conservan los límites de admisión anteriores.
- El equipo remoto distingue la variante montada y la de a pie. Antes, el presupuesto de 48 MiB podía descartar el bloque de movimientos completo. En la primera prueba el caballo aparecía pero faltaban los golpes del ninja. Tras separar las variantes se verificaron las tres fases.
- Las dagas del modelo 1 requieren una pulsación de prueba más corta. Con 1450 ms empezaba la segunda cadena. Con 1150 ms se comprueban exactamente tres movimientos. La velocidad de juego no se alteró.
- [Cinco pruebas nativas](build/qa271/native.log) cubren también la precisión de normales y los cortes en medio de un vértice. [470 pruebas de regresión aprobadas](build/qa271/regression-final.log). El paquete incluye ARM64 y x86_64, 84 pistas montadas y 8026 archivos regionales verificados.

## Entorno y límites

Emulador M2_QA236 con `-lowram -memory 1024 -cores 2 -skin 450x800 -no-window -no-audio -no-snapshot -gpu host -feature -Vulkan`, puerto 5584 y densidad 180. Android declaró 990872 KiB de memoria total. Sin `-lowram`, el emulador elevó la petición a 2560 MiB. Solo se inició el mapa de prueba en ch1-core1 junto con autenticación y caché, sin cambiar el servidor habitual.

Un intento preliminar agotó la memoria del equipo y se perdió la base temporal en RAM. Se reconstruyó sin partidas y se confirmó el cierre de la caché. Las ocho sesiones válidas confirmaron la retirada de las cuentas y del acceso de pruebas. [Recuento final](build/qa271/cleanup.txt).

Para repetir en el entorno temporal preparado se usa `herramientas/mounted_live_smoke.py --job N --serial emulator-5584 --timeout 60 --probe build/windows269/compartido/Release/m2_game_probe.exe` con la ruta del ejecutable convertida a absoluta. Los modelos 1, 2, 3 y 7 se prueban con y sin `--enemy`. El APK se validó en emulador. Quedan el teléfono ARM64 físico, las demás combinaciones de equipo y las pruebas prolongadas.
