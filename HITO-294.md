# Hito 294 · Intercambio de equipo y pruebas multijugador

[APK 1.0.250, código 352](build/qa295/1.0.250.apk) · [Firma de desarrollo v2 y v3](build/qa294/apk-verify.log) · [SHA-256 instalado](build/qa294/installed.sha256) · [Avance total estimado](AVANCE-PORT.md) **84 %**

## Cambios jugables

El panel de intercambio muestra la casilla, la cantidad, el nombre y el identificador del objeto. En las páginas siguientes aparecen los huecos, las piedras y los valores de los atributos de cada lado. Hay que recorrer todas las páginas y confirmar en dos pasos. Si la oferta cambia, la revisión vuelve al inicio.

La [validación compartida](compartido/include/m2/net/Inventory.h) admite equipo individual de las familias de armas y armaduras contempladas. Los datos de huecos o atributos que quedan fuera de los rangos admitidos bloquean el intercambio. Quedan pendientes las pilas parciales y otras familias de equipo.

[Espada +9](build/qa294/gear/party-gear-item.png) · [Piedra de Penetración +0](build/qa294/gear/party-gear-stone.png) · [Fuerza +7](build/qa294/gear/party-gear-bonus.png)

## Pruebas en el emulador x86-64

Cada prueba utiliza dos personajes temporales en el servidor local aislado. Un cliente recibe toques en Android y el otro ejecuta el cliente nativo de pruebas. La APK también incluye ARM64. Esta ronda se ejecutó exclusivamente en el emulador.

| Prueba | Resultado |
| --- | --- |
| [Equipo](build/qa294/gear/resultado-world-live.json) | Android bloqueó dos intentos prematuros. Al reconectar, solo el receptor tenía la espada con la piedra 28030 y Fuerza +7. |
| [Intercambio, almacén y venta](build/qa294/market/resultado-world-live.json) | Android pagó 125 Yang por dos pilas, depositó, reabrió el almacén y retiró. Vendió tres pociones rojas por 100 Yang. Conservó dos azules y 4.975 Yang. El otro personaje terminó con 5.025 Yang. |
| [Compra táctil](build/qa294/buyer/resultado-world-live.json) | Una cancelación y una compra confirmada por 100 Yang. Tras reconectar, el comprador tenía tres pociones y 4.900 Yang. El vendedor tenía 5.100 Yang. |
| [Grupos](build/qa294/party/resultado-world-live.json) | Invitación, chat, cancelación de salida, disolución, reingreso y salida como miembro. |
| [Gremio como invitado](build/qa294/guild/resultado-world-live.json) | El cliente nativo fundó el gremio. Android aceptó la invitación, recibió el cambio de rango y vio la disolución. Las tres pociones intercambiadas persistieron al reconectar. |
| [Gremio como líder](build/qa294/leader/resultado-world-live.json) | Con el gremio preparado en la base temporal, Android cambió el rango del miembro de 15 a 14 y de vuelta a 15. El otro cliente y la base de datos confirmaron cada cambio. |

[Resumen verificado de las seis pruebas](build/qa294/summary.json) · [Limpieza](build/qa294/cleanup.txt)

La primera prueba de liderazgo en 1.0.249 falló al iniciar la segunda sesión. Se añadió la espera de sincronización de los canales y se repitió con éxito. El resumen solo incluye las seis pruebas de 1.0.250.

## Cobertura y límites

La comparación de [Packet.h de PC](../client-src/src/UserInterface/Packet.h) con los mensajes del port cubre nueve identificadores. Son intercambio `0x0508`, grupo `0x0701–0x0703`, gremio `0x0720–0x0721`, tienda `0x0802` y almacén `0x0820–0x0821`. Queda por contrastar el comportamiento completo en PC y teléfono físico.

Pasaron las [522 pruebas de Python](build/qa294/regression.log) y las [dos pruebas nativas de inventario y cliente](build/qa294/ctest.log). El [verificador](herramientas/verify_multiplayer.py) comprueba la versión por SHA-256, los eventos, los saldos, el equipo, los rangos y la limpieza de las sesiones.

