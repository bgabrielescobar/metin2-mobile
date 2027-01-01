# Hito 295 · Pilas parciales, accesorios y desconexiones

[APK 1.0.251, código 353](build/qa296/1.0.251.apk) · [Firmas de desarrollo v2 y v3](build/qa295/apk-verify.log) · [SHA-256 instalado](build/qa295/installed.sha256) · [Avance estimado](AVANCE-PORT.md) **84 %**

## Cómo ofrecer parte de una pila

En Comercio, selecciona la pila y usa los botones − y + para ajustar las unidades. Pulsa **Separar**. El servidor debe confirmar tanto la cantidad restante como la nueva pila antes de que el panel seleccione esta última. Revisa la cantidad y pulsa **Ofrecer**. Se necesita espacio libre. Cancelar después de separar deja las dos pilas en el inventario.

[Selector de cantidad](build/qa295/commit/party-partial-quantity.png) · [Pila separada](build/qa295/commit/party-partial-split.png) · [Oferta](build/qa295/commit/party-partial-staged.png) · [Bonificación](build/qa295/commit/party-partial-bonus.png)

La separación utiliza el campo de cantidad de [TPacketCGItemMove](../server-src/src/game/packet_structs.h) y la operación [MoveItem del servidor](../server-src/src/game/char_item.cpp). Se rechazan pilas no divisibles, cantidades fuera de rango, objetos ya ofrecidos y aquellos con restricciones de intercambio. Las ofertas de equipo individual admiten bonificaciones en escudos, brazaletes, calzado, collares, pendientes y cinturones. El cliente sigue bloqueando valores de refinamiento y temporizadores de accesorios. Los cascos ya estaban incluidos en el rango anterior.

## Resultados tras reconectar los dos personajes

Cada sesión comenzó con 5.000 Yang por personaje. Android tenía cinco pociones rojas y el cliente nativo un brazalete de madera con Fuerza +4. La oferta fue de dos pociones y 125 Yang por el brazalete.

| Sesión | Android | Cliente nativo |
| --- | --- | --- |
| [Confirmación bilateral](build/qa295/commit/resultado-world-live.json) | 4.875 Yang, tres pociones y brazalete | 5.125 Yang y dos pociones |
| [Cierre del cliente nativo antes de aceptar](build/qa295/early/resultado-world-live.json) | 5.000 Yang y pilas de dos y tres | 5.000 Yang y brazalete |
| [Cierre del cliente nativo tras aceptar Android](build/qa295/drop/resultado-world-live.json) | 5.000 Yang y pilas de dos y tres | 5.000 Yang y brazalete |
| [Cierre de Android tras aceptar](build/qa295/mobile/resultado-world-live.json) | 5.000 Yang y pilas de dos y tres | 5.000 Yang y brazalete |

Las interrupciones se produjeron al terminar uno de los procesos de prueba antes de la segunda aceptación. Se comprobaron los saldos, las pilas y los seis huecos y siete atributos del brazalete por protocolo después de volver a entrar. Quedan por probar las pérdidas de red prolongadas y el corte durante la confirmación simultánea.

## Verificación

Las pruebas se ejecutaron en el emulador x86-64 con un servidor local aislado y cuentas temporales. La APK incluye ARM64. El porcentaje se mantiene hasta contrastar el alcance completo con PC y validarlo en un teléfono físico.

Pasaron las [527 pruebas de Python](build/qa295/regression.log) y las [dos pruebas nativas](build/qa295/ctest.log). En una primera ejecución el selector no cambió de cantidad. La automatización vuelve a tocar únicamente el selector local si la pila y la cantidad siguen iguales. La oferta y la aceptación se envían una sola vez.

Los resultados del [intercambio de espada con piedra](build/qa295/gear/resultado-world-live.json) y de [pilas completas, almacén y venta privada](build/qa295/market/resultado-world-live.json) coincidieron con los del hito 294. El brazalete se probó con dos clientes. Las otras cinco familias nuevas se comprobaron mediante pruebas nativas de validación.

[Resumen de las seis sesiones](build/qa295/summary.json) · [Comprobador](build/qa295/check.py) · [Limpieza del entorno](build/qa295/cleanup.txt)
