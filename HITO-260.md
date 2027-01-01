# Hito 260 · Mensajes privados en Android

[APK 1.0.219](build/qa260/1.0.219.apk) · Código 321 · [Avance global](AVANCE-PORT.md) **67 %**. El área social conserva 2 de 4 puntos. Quedan amigos y gremios.

## Uso

Abre **Chat → Privados**, escribe el nombre del personaje y el mensaje y pulsa **Enviar**. Las flechas recorren las conversaciones. **Nuevo** permite escribir a otro personaje cuando el borrador está vacío. El botón de chat muestra el número de privados sin leer.

La sesión conserva hasta 100 mensajes privados en memoria entre todas las conversaciones. Cerrar sesión borra el historial, el destinatario y el borrador. La línea «Tú» muestra el envío local. El servidor no confirma la entrega y puede responder con un aviso de desconexión.

## Comprobaciones

- [Sesión con dos personajes](build/qa260/live1.json) en el servidor local. Android 14 x86_64 a 800 × 450 y un cliente nativo intercambiaron mensajes. Se comprobó la protección del borrador, el cambio de conversación y un segundo envío. Los privados no aparecieron en mapa ni grupo. Tras desconectar al segundo personaje se recibió el aviso del servidor. Al salir se verificó el borrado de los tres campos y se eliminaron ambas cuentas de prueba y sus personajes.
- Capturas de [conversación](build/qa260/party-private-dialog.png), [chat de mapa](build/qa260/party-private-map.png) y [destinatario desconectado](build/qa260/party-private-offline.png).
- Pasaron [460 pruebas de Python](build/qa260/tests.log), [3 pruebas nativas](build/qa260/ctest.log) y la [prueba de grupos con dos clientes nativos](build/qa260/pair2.json). En el primer intento de grupos no se confirmó la creación del personaje. Se limpiaron los datos temporales antes de repetirlo.
- [Firmas del APK](build/qa260/apk-verify.log) y [verificación de ambas arquitecturas y 8026 recursos regionales](build/qa260/package.txt). Falta probar ARM64 en un teléfono físico.

SHA-256 del APK `97e8d1e149e755dd91f0e82c7982fa17712062094645c2306298553f071b690c`

## Repetir la prueba

Con el servidor local activo y el APK instalado en el emulador de prueba, ejecutar desde la raíz del proyecto multiplataforma.

```powershell
cmake --build build/windows --config Release --target m2_game_probe m2_game_client_test
python herramientas/whisper_live_smoke.py --serial emulator-5584
```
