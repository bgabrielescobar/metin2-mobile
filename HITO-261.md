# Hito 261 · Amigos y gremios en Android

[APK 1.0.220](build/qa261/1.0.220.apk) · Código 322 · [Avance global](AVANCE-PORT.md) **67 %**. El apartado social permanece en 2/4 hasta probar el ingreso en un gremio desde Android con el servidor local.

## Resultados

- [Prueba en Android 14 x86_64](build/qa261/live2.json) a 800 × 450. El teléfono emulado solicitó la amistad, vio al otro personaje en línea, confirmó la baja y aceptó una solicitud en sentido inverso. El segundo jugador eliminó la amistad y se verificó que no quedaran registros de la relación. Se retiraron las dos cuentas temporales y sus personajes. El primer intento se detuvo antes de crear las cuentas porque la aplicación no estaba en primer plano.
- Capturas de [amigo conectado](build/qa261/party-friends-online.png), [solicitud entrante](build/qa261/party-friends-request.png) y [personaje sin gremio](build/qa261/party-friends-guild.png). El botón Añadir sigue visible si el nombre ya figura en la lista. El cliente bloquea la solicitud duplicada.
- Pasaron [460 pruebas de Python](build/qa261/tests.log), [cliente, combate y acciones](build/qa261/ctest2.log), [grupos en red local](build/qa261/groups.json) y la [prueba ampliada](build/qa261/extended.log) con invitación entrante, aceptación, lista de miembros, invitación al personaje seleccionado y desconexiones simuladas.
- [Firmas v2 y v3](build/qa261/apk-verify.log) y [verificación de ambas bibliotecas y de los 8026 recursos](build/qa261/package.txt). SHA-256 del APK `8cb0f91ec738c0fb90e442ec5bb7282e72c5c84eb6423b68ce2b3778cbd8ae94`.

## Controles

1. Abre **Chat → Privados**. Escribe el nombre del personaje, cierra el teclado y toca **Social → Añadir**. El servidor decide si el otro personaje puede recibir la solicitud.
2. En **Social → Amigos**, usa las flechas para consultar la lista. **Escribir** abre la conversación privada. Para borrar una amistad pulsa **Quitar** y después **Confirmar**. La baja afecta a los dos personajes.
3. **Social (!)** avisa de solicitudes pendientes. Pulsa **Aceptar** o **Rechazar**. Si llegan varias solicitudes de amistad se muestran en orden.
4. En **Social → Gremio** se muestran el nombre y el nivel del gremio, los miembros, su rango, su nivel y su conexión. Para invitar, selecciona primero al personaje en el mapa. El servidor comprueba los permisos y las condiciones de ingreso. La invitación caduca a los diez segundos.

## Implementación y límites

El [cliente compartido](compartido/src/SocialClient.inc) procesa listas, conexiones, desconexiones, bajas, solicitudes e invitaciones. El [panel táctil](plataformas/android/SocialUi.inc) comprueba que el destinatario siga siendo el mismo al levantar el dedo. El historial privado y el borrador se mantienen separados de la lista de contactos.

Los [ensayos de protocolo](compartido/tests/game_client_test.cpp) usan una conexión cifrada con un servidor simulado. La prueba de [amistad entre dos personajes](herramientas/friend_live_smoke.py) requiere el servidor local y el APK instalado en el emulador. Para repetirla desde la raíz del proyecto se ejecuta lo siguiente.

```powershell
cmake --build build/windows --config Release --target m2_game_probe m2_game_client_test
python herramientas/friend_live_smoke.py --serial emulator-5584
```

Faltan la creación y la administración de gremios, el recorrido de ingreso con personajes reales y la validación en teléfono ARM64.
