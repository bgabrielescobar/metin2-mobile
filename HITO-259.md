# Hito 259 · Grupos y chat de grupo

[APK Android 1.0.218 de prueba, código 320](build/qa259/1.0.218.apk) · 605,6 MiB · ARM64 y x86_64. SHA-256 `d8b73953a38ee3e39959adca67b3ea32c283a79243417d4fa0078b60d61f7a73`. [Firma v2 y v3](build/qa259/apk-verify.log) y [verificación de ambas bibliotecas y 8026 archivos regionales](build/qa259/package.txt).

**[Avance global estimado del 67 %](AVANCE-PORT.md)**. El área de grupos, gremios y mensajería pasa de 0 a 2 sobre 4. El recorrido de grupo funciona en Android. La valoración conjunta queda en 2 mientras falten los recorridos principales de gremios y mensajería privada. Se conservan las 25 áreas y su peso.

## Cómo usarlo

1. En el mapa, abre **Grupo** junto a **Chat**. Usa las flechas para elegir a un [jugador cercano de tu reino](build/qa259/party-nearby.png) y pulsa **Invitar**.
2. El otro jugador verá **¡Invitación!**. Puede [aceptar o rechazar](build/qa259/party-invite.png) antes de que venza la invitación de diez segundos.
3. El [panel del líder](build/qa259/party-leader.png) muestra los nombres, el líder y la salud que informa el servidor. Abre [Chat de grupo](build/qa259/party-chat.png) para escribir al grupo. El historial del mapa identifica esos mensajes con la etiqueta de grupo.
4. El líder puede disolver el grupo. Los demás pueden [salir del grupo](build/qa259/party-member.png). Ambas acciones piden confirmación.

## Comprobaciones

- [Dos clientes nativos](build/qa259/pair2.json). Se formó un grupo de dos personajes, se intercambiaron mensajes, se disolvió el grupo y se repitió la formación con el liderazgo invertido. El primer intento no confirmó el alta de la primera cuenta. Se comprobó su retirada antes de repetir.
- [Android y cliente nativo en el servidor local](build/qa259/live1.json). Android invitó al segundo jugador y recibió su respuesta. Se comprobaron mensajes en ambos sentidos, cancelación de la disolución, disolución confirmada, nueva invitación entrante, aceptación y salida. Se retiraron ambos personajes y cuentas temporales, y se cerró el acceso de prueba. Se usó el emulador Android 14 x86_64 a 800 × 450.
- [Tres pruebas nativas](build/qa259/ctest.log) y [460 pruebas automáticas de Python](build/qa259/tests.log). La prueba de red cubre el rechazo, las respuestas duplicadas, el estado de salud al perder el vínculo, el rechazo de mensajes de grupo sin pertenecer a uno y el cierre al recibir una actualización mal formada.

Quedan pendientes las pruebas con más de dos miembros, reconexiones y cambios de mapa, la gestión avanzada de roles y reparto, y un dispositivo físico ARM64. Gremios y mensajería privada siguen pendientes.

## Código y reproducción

[Cliente de grupo](compartido/src/PartyClient.inc), [panel táctil](plataformas/android/PartyUi.inc), [chat](plataformas/android/ChatUi.inc), [prueba por parejas](herramientas/party_pair_smoke.py) y [prueba móvil](herramientas/party_live_smoke.py). Ejecutar desde el proyecto con el servidor local de pruebas iniciado, el APK instalado y el emulador abierto. Las pruebas usan dos cuentas desechables. La prueba móvil requiere que el otro personaje de prueba sea el único jugador cercano disponible.

```powershell
cmake --build build/windows --config Release --target m2_game_probe m2_game_client_test
python herramientas/party_pair_smoke.py build/otra-pareja.json
python herramientas/party_live_smoke.py --serial emulator-5584
```
