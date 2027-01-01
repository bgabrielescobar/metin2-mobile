# Hito 296 · Teclado, intercambio y multijugador en Samsung

[APK 1.0.253, código 355](build/qa296b/Metin2-Base-Android.apk) · [Firma](build/qa296b/apk-verify.log) · [SHA-256 del teléfono](build/qa296b/installed.sha256)

[Avance estimado](AVANCE-PORT.md) **85 %** (+1). Comercio alcanza 4 de 4 por el contraste con las fuentes de PC y las pruebas físicas del flujo principal. [Resumen del dispositivo](build/qa296b/physical.json).

## Corrección del teclado de Android

En el Samsung SM-S731B con 1.0.251 el teclado se ocultaba sin cerrar el editor de Yang. La [captura del fallo](build/qa296/keyboard251/party-partial-yang.png) muestra el importe y los controles ausentes. Esperar más tiempo después de pulsar Atrás no lo solucionó.

[GameActivity](plataformas/android/java/dev/metin2local/portable/GameActivity.java) comprueba que el teclado siga oculto tras 400 ms antes de liberar el foco. Si se abre otro campo antes, se cancela el cierre pendiente. El cierre conserva el borrador y no confirma operaciones económicas. El botón Listo también cierra los campos de comercio y gremio.

## Barra superior

En la versión 1.0.252 la barra de estado del Samsung podía [cubrir Chat y Grupo](build/qa296/buyer/party-chat-unavailable.png). La versión 1.0.253 reserva el margen superior del sistema y de la cámara incluso cuando la barra está oculta. El teléfono informó de una franja de 84 píxeles. Se reconstruyeron el manifiesto y el código Java. Se verificaron tamaño, CRC y método de compresión de [12.569 recursos y bibliotecas](build/qa296b/build.log) respecto a la 1.0.252 para conservar el acceso directo al audio. La primera compilación de prueba que recomprimía el audio se descartó.

## Intercambios con el servidor local

Dos personajes de prueba comenzaron con 5.000 Yang cada uno. Android ofreció dos de cinco pociones y 125 Yang por un brazalete de madera con Fuerza +4.

| Prueba en el Samsung | Resultado al reconectar |
| --- | --- |
| [Intercambio confirmado](build/qa296b/commit/resultado-world-live.json) | El Samsung recibió el brazalete y conservó tres pociones y 4.875 Yang. El segundo personaje recibió dos pociones y terminó con 5.125 Yang. |
| [Corte antes de aceptar](build/qa296b/early/resultado-world-live.json) | Se conservaron los saldos originales y los propietarios. Las cinco pociones quedaron en dos pilas de dos y tres. |
| [Corte tras la aceptación del Samsung](build/qa296b/drop/resultado-world-live.json) | La aceptación de una parte no transfirió el equipo, las pociones ni el Yang. |

[Selección de unidades](build/qa296b/commit/party-partial-quantity.png) · [Oferta en el Samsung](build/qa296b/commit/party-partial-staged.png) · [Bonificación](build/qa296b/commit/party-partial-bonus.png)

| [Cierre de la aplicación del teléfono tras aceptar](build/qa296/mobile/resultado-world-live.json) | El segundo cliente recibió el cierre. Al reconectar ambos personajes conservaban los objetos y saldos originales. |

En el Samsung, la [espada con piedra y Fuerza +7](build/qa296/gear/resultado-world-live.json) mantuvo sus atributos tras el intercambio. También se verificaron [dos pilas por 125 Yang, depósito, reapertura, retirada y venta privada](build/qa296/market/resultado-world-live.json). Quedaron 4.975 Yang para el vendedor y 5.025 para el comprador.

Estas tres pruebas corresponden a 1.0.252. Las ocho restantes se comprobaron con 1.0.253. El teléfono se desconectó del USB al iniciar la repetición del cierre de la aplicación. La sesión interrumpida no se contabiliza. No se verificó el rol de líder en el teléfono.

## Multijugador y tiendas en el Samsung

- [Compra privada](build/qa296b/buyer/resultado-world-live.json). La primera operación se canceló sin coste. La segunda registró una única compra de tres pociones por 100 Yang. Los saldos fueron 4.900 y 5.100.
- [Grupo](build/qa296b/party/resultado-world-live.json). Invitación, chat, cancelación de salida, disolución, reingreso como miembro y salida.
- [Privados](build/qa296b/whisper/resultado-world-live.json). Envío y recepción sin mezclar los canales. El historial se vació al salir.
- [Amigos](build/qa296b/friend/resultado-world-live.json). Solicitudes en ambas direcciones y eliminación del vínculo.
- [Gremio como invitado](build/qa296b/guild/resultado-world-live.json). El cliente nativo fundó el gremio e invitó al personaje del Samsung. Se verificaron ingreso, cambio de rango y disolución.

## Contraste con PC

Se comprobaron [19 operaciones y 13 identificadores](build/qa296/pc.json) contra [Packet.h](../client-src/src/UserInterface/Packet.h), [mensajes de juego](../client-src/src/UserInterface/PythonNetworkStreamPhaseGame.cpp) y [objetos y almacén](../client-src/src/UserInterface/PythonNetworkStreamPhaseGameItem.cpp). La [comprobación estática](build/qa296/compare_pc.py) cubre identificadores y campos seleccionados. El segundo personaje utiliza el cliente nativo de pruebas. No se ejecutó la interfaz del cliente de PC.

Las [527 pruebas de Python](build/qa296b/regression.log) pasaron tras completar el empaquetado. Una ejecución concurrente con la regeneración de los modelos de la torre falló por la ausencia temporal de un archivo. Se repitió la batería completa por separado.

## Cierre

Se comprobó la retirada de las cuentas de prueba y el [cierre del servidor temporal](build/qa296b/cleanup.txt). El Samsung se desconectó con la opción de mantener la pantalla activa por USB habilitada. Su valor anterior era 0. [Restaurar el ajuste](entregas/Restaurar-pantalla-Samsung.cmd) comprueba el dispositivo y solo cambia el valor temporal 2 a 0.
