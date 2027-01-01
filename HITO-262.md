# Hito 262 · Fundación de gremios e intercambio

[APK 1.0.221](build/qa262/1.0.221.apk) · Código 323 · [Avance estimado](AVANCE-PORT.md) **70 %**. Gremios sube de 2 a 3 por el ingreso desde Android. Comercio sube de 0 a 2 por el intercambio probado. El almacén y las tiendas privadas aún no tienen recorrido móvil.

## Prueba en Android

En la [sesión final con el servidor local](build/qa262/live3.json), el cliente nativo ofreció tres pociones rojas. Android 14 x86_64 a 800 × 450 aceptó el intercambio con dos pulsaciones. El inventario del receptor pasó de cero a tres pociones al comparar dos inicios de sesión independientes. El cliente nativo fundó el gremio, invitó al personaje de Android, le asignó el rango 14 y disolvió el gremio con el guardián. Android aceptó, mostró a los dos miembros y registró la disolución. Se eliminaron los personajes y las cuentas de prueba.

- Capturas de [oferta](build/qa262/party-commerce-offer.png), [confirmación](build/qa262/party-commerce-confirm.png), [invitación](build/qa262/party-commerce-invite.png), [líder](build/qa262/party-commerce-members.png) y [rango 14](build/qa262/party-commerce-grade.png).
- En el [primer intento](build/qa262/live1.json) el informe de diagnóstico no reflejó los miembros al instante. La prueba ahora vuelve a seleccionar la pestaña. En el [segundo](build/qa262/live2.json) la consulta SQL inmediata no confirmó la entrega. La prueba final verifica el inventario que devuelve el servidor al volver a entrar. No se probó la persistencia tras reiniciar el servidor.
- [Prueba de ofertas incompatibles](build/qa262/extended.log), [firmas v2 y v3](build/qa262/apk-verify.log) y [verificación de ARM64, x86_64 y 8026 recursos](build/qa262/package.txt). SHA-256 del APK `6892491915fd511468d931650bfd064581c3aab8e21540d2a0a841f183f27797`.
- Falta probar desde la pantalla de Android el rol del fundador y el del jugador que ofrece objetos, además de validar ambos en un teléfono ARM64.

## Gremios

Habla con el guardián de la plaza y selecciona **Fundar gremio**. La misión local exige nivel 40 y 200 000 Yang. Cuando el servidor autorice la fundación, escribe un nombre de 2 a 12 letras latinas sin acentos o dígitos. Comprueba el coste y confirma. El nombre tiene un campo de teclado propio, separado del chat.

Para invitar a alguien, selecciónalo en el mapa y abre **Chat → Privados → Social → Gremio**. El invitado dispone de diez segundos para responder. El líder puede recorrer la lista con las flechas, pulsar **Rango**, elegir un valor de 2 a 15 y pulsar **Asignar rango**. El rango 1 está reservado al líder. La lista se actualiza con la respuesta del servidor. Para salir o disolver el gremio se usa el diálogo del guardián.

## Intercambio

Selecciona a un jugador cercano y abre **Chat → Privados → Social → Comercio**. Pulsa **Intercambiar con la selección**. Las flechas recorren las pilas del inventario. **Ofrecer pila completa** añade la pila al intercambio. Revisa el nombre del otro personaje, las cantidades y el Yang. Pulsa **Aceptar** y luego **Confirmar**. Cualquier actualización de la oferta invalida la confirmación anterior. Si deseas cambiar los objetos, cancela y empieza otro intercambio.

Se admite una pila sencilla por jugador. La interfaz permite recibir Yang. Falta añadir la entrada de Yang, la división de pilas y la vista detallada para varias pilas, piedras y bonificaciones. El cliente bloquea la aceptación si no puede mostrar la oferta completa. También quedan pendientes el almacén, las tiendas privadas y la administración avanzada de gremios.

## Pruebas reproducibles

Con el servidor local activo, desde la raíz del proyecto multiplataforma y con el APK instalado y visible para la última prueba.

```powershell
cmake --build build/windows --config Release --target m2_game_probe m2_game_client_test
python herramientas/commerce_live_smoke.py --native-report build/qa262/otra-prueba.json
python herramientas/commerce_live_smoke.py --serial emulator-5584
```

La [prueba de integración](herramientas/commerce_live_smoke.py) crea dos personajes temporales en celdas transitables junto al guardián. Solo el fundador de prueba recibe el nivel 40, el coste de fundación y tres pociones. La creación y la disolución del gremio se tramitan mediante el guardián del servidor. Se debe usar una ruta de informe nueva en cada prueba nativa.

- [Dos clientes nativos en el servidor local](build/qa262/native1.json). Se comprobaron la entrega y recepción de las pociones, fundación, invitación, ingreso, cambio de rango, disolución y eliminación de ambas cuentas temporales.
- [Pruebas nativas de cliente, combate y acciones](build/qa262/ctest.log) y [460 pruebas de Python](build/qa262/tests.log).
- [Protocolo de gremios](compartido/src/SocialClient.inc), [protocolo de intercambio](compartido/src/CommerceClient.inc) y [controles de Android](plataformas/android/CommerceUi.inc).
