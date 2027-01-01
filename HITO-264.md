# Hito 264 · Monturas, mascotas y oficios

[APK 1.0.223](build/qa264/1.0.223.apk) · Código 325 · [Firma](build/qa264/apk-verify.log) · [Verificación del paquete](build/qa264/package.txt) · [460 pruebas de Python](build/qa264/tests-full.log).

SHA-256 `eff88483747e4032efc1b9a6087a6ad56adbe0e8d5553fe569289ebe4f7d6817`

## Controles

Abre **Aventura** junto a **Grupo** en la parte superior de la pantalla. El panel detiene el movimiento. La X vuelve al mapa.

### Monturas

Con el caballo ya invocado, pulsa **Montar** dos veces. Si no tienes el caballo cerca, la orden del servidor puede usar un sello compatible de tu inventario. **Desmontar** vuelve a dejarte a pie. También puedes alimentar al caballo con la comida correspondiente a su nivel o enviarlo al establo.

### Mascotas

Usa las flechas para recorrer Colmillo, Brisa, Bastión, Aurora y Umbría. A partir del nivel 40 puedes aceptar la misión, entrar a las pruebas y reclamar la colección después de las cinco victorias. **Regresar de las pruebas** solicita el retorno al mapa anterior.

Con la colección desbloqueada, desmonta y pulsa **Invocar**. La pestaña muestra nivel, vida, energía y el compañero activo. Selecciona un enemigo en el mapa antes de ordenar **Atacar**. **Seguir** desactiva el ataque dirigido. Los botones de habilidad corresponden a los tres espacios de la mascota activa. Pulsa **Guardar** para retirarla. El servidor decide si se cumplen los tiempos de espera y las condiciones de combate.

### Oficios

- **Pesca**. Equipa una caña, coloca el cebo desde el inventario y orienta al personaje hacia el agua. Pulsa **Lanzar caña** y espera el aviso **¡Recoger ahora!**. Retirar antes la caña cancela el intento. La captura depende del servidor.
- **Minería**. Equipa el pico y acércate a una veta a 300 unidades o menos. **Extraer mineral** solicita la extracción de la veta más próxima. El contador indica los golpes anunciados por el servidor al iniciar la extracción. La obtención del mineral se comprueba en el inventario y en el mapa.

## Evidencia y alcance

[Avance estimado](AVANCE-PORT.md) **73 %**. El [primer intento](build/qa264/live1.json) leyó un dato de montura anterior al cambio del servidor. La prueba ahora vuelve a pulsar la pestaña para actualizar el informe tras cada cambio. El [recorrido final](build/qa264/live2.json) se completó en el emulador x86_64 con el servidor local. Las dos cuentas temporales se eliminaron y se cerró el acceso de prueba.

1. El personaje pasó de la [montura 20101](build/qa264/party-field-horse.png) a [estar a pie](build/qa264/party-field-foot.png), volvió a [montar](build/qa264/party-field-remount.png) y desmontó de nuevo.
2. Consultó la [colección](build/qa264/party-field-collection.png), invocó a [Colmillo](build/qa264/party-field-active.png) con 1.200 de vida y 100 de energía y lo guardó.
3. [Lanzó la caña](build/qa264/party-field-fishing.png) y respondió a la picada. [El pez escapó](build/qa264/party-field-result.png) y el servidor comunicó un punto de pesca. Queda por verificar la entrega de una captura al inventario.
4. Al [reconectar](build/qa264/party-field-relogin.png), el personaje seguía a pie y sin compañero activo.

Para repetir la prueba con el APK instalado, el emulador abierto y el servidor local activo, ejecuta `python herramientas/field_live_smoke.py --serial emulator-5584 --timeout 60`.

Las [pruebas nativas](build/qa264/ctest2.log) cubren el cliente, la interacción con NPC y las acciones del mundo. El [ensayo de protocolo](compartido/tests/game_client_test.cpp) usa un servidor simulado con conexión cifrada. Comprueba el mensaje de montura, los datos de la colección, una habilidad, la dirección de lanzamiento, la exclusión de señales de pesca de otro jugador y la interacción con una veta.

La [prueba Android](herramientas/field_live_smoke.py) utiliza una cuenta local temporal de nivel 40. Empieza a caballo, con la colección desbloqueada y una caña con cebo equipada. Esta preparación deja fuera de la prueba la adquisición del caballo, la misión de desbloqueo y la preparación de la caña.

El [cliente compartido](compartido/src/FieldClient.inc) y el [panel táctil](plataformas/android/FieldUi.inc) reutilizan el protocolo del servidor del proyecto. Quedan pendientes los modelos y las animaciones específicas de jinete, montura y compañeros, el entrenamiento y las mejoras, el contraste del combate con PC, la minería en el mapa, la elaboración de objetos y las pruebas en teléfono ARM64.
