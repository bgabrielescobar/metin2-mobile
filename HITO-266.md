# Hito 266 · Entrenamiento de mascotas

[APK 1.0.225](build/qa266/1.0.225.apk) · Código 327 · [Firma](build/qa266/apk-verify.log) · [Paquete y recursos](build/qa266/package.txt) · [Avance estimado](AVANCE-PORT.md) **73 %**.

SHA-256 `3c6a0b3ff3498dd2868a2326eb5996dcea59a7adee774370261ba8f4ebdb5057`

## Cómo entrenar

Abre **Aventura → Mascotas**, elige un compañero y pulsa **Entrenar**. Las flechas del entrenamiento recorren la pasiva y las tres habilidades activas del compañero seleccionado. El panel muestra el nivel de la mascota, experiencia, rango, puntos disponibles, esencias y Yang del personaje.

Las habilidades se desbloquean a los niveles 1, 5, 20 y 40 de la mascota. Cada mejora consume un punto. El servidor concede un punto por cada cinco niveles. La mejora se solicita fuera de combate.

| Rango | Nivel mínimo de la mascota | Yang | Esencias |
| --- | ---: | ---: | ---: |
| 1 a 2 | 20 | 1.000.000 | 1 |
| 2 a 3 | 40 | 10.000.000 | 2 |
| 3 a 4 | 60 | 50.000.000 | 4 |
| 4 a 5 | 80 | 200.000.000 | 8 |

**Mejorar** aparece si el rango, nivel y recursos son suficientes. Revisa el coste y pulsa **Confirmar gasto** o **Cancelar**. Cambiar de habilidad cancela la confirmación pendiente. El cliente envía el rango que revisaste para que el servidor pueda rechazar una solicitud desactualizada. Comprueba el nuevo rango antes de volver a mejorar.

## Verificación

El [recorrido en el emulador x86_64](build/qa266/live2.json) confirmó que cancelar no consume recursos y que cambiar de habilidad descarta la confirmación. Instinto feroz y Zarpazo subieron de rango 1 a 2. Al reconectar se conservaron los dos rangos, 500.000 Yang, tres esencias y seis puntos. Con ese saldo no se ofreció comprar el rango 3. El [primer intento](build/qa266/live1.json) terminó antes de crear el personaje y [se completó la limpieza](build/recovery266-live1.json). Se eliminaron ambas cuentas temporales.

[Estado inicial](build/qa266/party-training-start.png) · [Confirmación](build/qa266/party-training-confirm.png) · [Instinto feroz](build/qa266/party-training-rank0.png) · [Zarpazo](build/qa266/party-training-rank1.png) · [Reconexión](build/qa266/party-training-relogin.png).

- [465 pruebas de Python](build/qa266/tests.log).

- [Pruebas nativas](build/qa266/ctest.log). El cliente rechaza rangos inválidos, posiciones fuera de la colección, recursos insuficientes y requisitos de nivel incumplidos.
- [Comprobación de precios y habilidades](herramientas/tests_pet_training.py). Contrasta los importes con la configuración del servidor y los nombres con la colección original.
- [Prueba Android](herramientas/training_live_smoke.py). Usa un personaje temporal de nivel 40 con la colección ya desbloqueada, Colmillo de nivel 40, cinco esencias y 2.500.000 Yang. Para repetirla con el servidor de pruebas en marcha y el APK abierto, ejecuta `python herramientas/training_live_smoke.py --serial emulator-5584 --timeout 60`.

El recorrido omite la obtención inicial de los compañeros y la subida de nivel en combate. Aún faltan los modelos y las animaciones de mascotas y monturas, la fabricación de objetos y la validación en teléfono físico.

[Panel táctil](plataformas/android/FieldUi.inc) · [Protocolo](compartido/src/FieldClient.inc) · [Requisitos y costes](compartido/include/m2/net/GameClient.h).
