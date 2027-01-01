# Hito 13 — inventario y comercio de Android

**Android 0.13.0 está instalado y verificado en el Samsung SM-S731B, ARM64/API 36.** Se revisaron las cinco capturas de compra, mochila, equipo, venta y resultado final. x86_64 está compilado y auditado; la prueba física corresponde a ese teléfono ARM64. El estado auditable está en `verificacion/hito-13.json`: solo `physical_inventory_verified: true` confirma que ese APK pasó la prueba real. No se reutiliza como prueba el recorrido de la versión 0.12.0.

## Implementación

El botón **Inventario** del mundo abre la mochila recibida del servidor. La ventana usa los marcos, botones, imagen de equipo, casillas e iconos originales. Hay seis páginas de 45 casillas y dos vistas de equipo. La capacidad desbloqueada, el rango de ampliación, el precio siguiente y el Yang proceden del servidor; los espacios bloqueados permanecen deshabilitados para las operaciones de objetos.

- **Equipar / Desequipar:** solicita un movimiento a una ranura compatible libre o a la primera posición libre de mochila. La ranura y los atributos recibidos cambian; la apariencia del modelo 3D equipado todavía no está portada.
- **Mover:** selecciona el objeto, pulsa Mover y elige una casilla vacía, también en otra página. Con teclado, las flechas cambian el destino y Enter confirma.
- **Ordenar:** utiliza la orden existente del servidor. Sus reglas de colocación, mezcla de pilas y conservación de objetos continúan en el servidor.
- **Ampliar:** muestra el coste antes de confirmar. Conserva la progresión actual: 90 casillas iniciales, compras de 20 casillas hasta 270 y precios de 5000, 25000, 1M, 5M, 15M, 40M, 100M, 250M y 600M Yang.
- **Comprar:** selecciona un artículo en la tienda y revisa objeto/precio en la confirmación. El cliente espera tanto el objeto como el cambio de Yang; también muestra el rechazo explícito del servidor.
- **Vender:** abre el inventario desde la tienda, selecciona una pila y pulsa Vender. Primero recibe una cotización del servidor, incluido el bono de Yang de la progresión existente. La confirmación utiliza el token de esa oferta; se comprueban de nuevo objeto, cantidad y detalles, y el servidor comprueba su identidad real.

Solo hay una operación de objetos pendiente cada vez. Una escritura al socket no se presenta como aceptación. Los cambios visibles proceden exclusivamente de SET/UPDATE/DEL y POINT_CHANGE recibidos; las piedras, los atributos y las cantidades no se recalculan ni se borran en el cliente. Los rechazos o una falta de respuesta no crean objetos ni descuentan Yang localmente. Atrás cierra primero una confirmación o el inventario antes de abandonar el mundo.

## Protocolo y datos

| Mensaje | Tamaño actual | Uso |
|---|---|---|
| GC_ITEM_SET `0x0511` | 66 bytes | Posición, vnum, cantidad, flags, seis sockets y siete atributos |
| GC_ITEM_UPDATE `0x0514` | 53 bytes | Cantidad, seis sockets y siete atributos |
| GC_ITEM_DEL `0x0510` | 7 bytes | Retirar el objeto de una posición |
| CG_ITEM_MOVE `0x0504` | 11 bytes | Origen/destino de 16 bits; permite equipo por encima de 255 |
| CG_SHOP / BUY `0x0801` | 7 bytes | Cantidad y posición originales del catálogo |
| GC_CHAT / comandos | Variable | InventoryState/Result y SellBatchPreview/Result |

Las ventanas INVENTORY/EQUIPMENT comparten las posiciones principales; el inventario de almas de dragón se conserva separado. Se validan los límites de 270 casillas principales, 32 posiciones de equipo, reservas y cinturón, y 1152 posiciones de almas. Los atributos se leen como valores con signo y se aplican de forma atómica. Una actualización de una posición desconocida no inventa un objeto.

El catálogo `m2item-labels-v2` contiene 5593 nombres españoles, tamaños, iconos y máscaras de equipo obtenidas del prototipo actual. Sus tres fuentes originales conservan su SHA256. Los atlas de tienda e inventario se reutilizan; el inventario tiene un atlas máximo de 2 MiB para los objetos visibles y el equipo. No se generan imágenes nuevas.

## Verificación realizada

Pasaron **24 contratos CTest**, incluidos el lector de inventario y el peer cifrado. El peer prueba que DELETE solo no confirma un movimiento, que descontar Yang sin recibir el objeto no confirma una compra y que una venta espera el resultado del servidor. También cubre rechazo explícito de compra, precio o token incorrecto, posiciones bloqueadas, equipo con posición de 16 bits, ampliación, ordenación y conservación de sockets/atributos no nulos. Pasaron **73 comprobaciones Python**: 61 del helper de mundo, ocho de la nueva prueba de inventario y cuatro del catálogo. Se auditaron las **116 bibliotecas ELF**, doce PCK y 33 clips originales del APK.

La prueba física aprobada está en `herramientas/inventory_live_smoke.py`. Crea personajes normales temporales propios. Solo añade 10000 Yang al personaje NPC recién creado, mediante un UPDATE condicionado a toda su identidad y antes de su primera selección. Compra un brazalete de 500 Yang, lo equipa, desequipa, mueve, cotiza y vende; amplía 20 casillas, ordena y comprueba que no se perdió ni duplicó el contenido inicial. Después desconecta y vuelve a recibir MAIN e ITEM_SET para comprobar Yang, casillas, rango y todos los objetos. Finalmente elimina personajes/cachés/cuentas por el protocolo normal.

El recorrido real terminó con **nueve operaciones confirmadas, cero rechazos y cero tiempos de espera agotados**: una sincronización, tres movimientos (equipar, desequipar y mover), una compra, una cotización, una venta, una ampliación y una ordenación. Los 10000 Yang iniciales pasaron a 9500 tras comprar por 500, a 9975 tras vender por 475 y a **4975** tras ampliar por 5000. La capacidad pasó de 90 a **110 casillas**, rango 1. La nueva sesión recibió exactamente ese saldo, rango, capacidad y todos los objetos esperados. Se conservó el contenido inicial después de retirar el artículo comprado/vendido, con seis sockets y siete atributos por objeto. Las dos cuentas, personajes, objetos, índices y cachés QA quedaron retirados por el protocolo normal, y la marca QA se eliminó.

También se repitió el arranque, teclado, botones, Atrás y reanudación del mismo APK. El flujo probado usa la primera página, un brazalete y la primera ampliación; no demuestra físicamente todos los tipos de equipo ni las nueve ampliaciones. Las flechas del catálogo se comprobaron; la navegación por teclado del inventario/confirmaciones está implementada, pero no recibió una prueba física específica en esta fase.

Desde `metin2-local`, con el servidor activo y el teléfono desbloqueado:

```powershell
python -B proyecto-multiplataforma/herramientas/android_smoke.py --exercise --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
python -B proyecto-multiplataforma/herramientas/inventory_live_smoke.py --sdk C:\Users\Usuario\AppData\Local\Android\Sdk
```

Tras revisar las capturas y reunir las auditorías del mismo APK, el entorno de desarrollo local puede publicar la prueba completa con `herramientas/verificar_inventario_entrega.py --capturas-revisadas`. Sin ese indicador, el verificador conserva el estado pendiente y no declara una prueba física aprobada.

## Límites de esta fase

No se portaron todavía el uso de consumibles, separar pilas, arrastrar/soltar, la venta múltiple ni la ventana de almacén a distancia. No se modificó ni reinició el servidor o el cliente PC instalado.

Hay un problema heredado en el servidor: la venta por lote convierte la posición a BYTE antes de llamar a Sell. Para impedir vender otra casilla por truncado, el cliente Android bloquea la venta desde 256–269; se puede mover el objeto a una de las primeras cinco páginas antes de vender. La posición de movimiento y el equipo sí usan sus 16 bits originales.

También siguen pendientes combate, apariencia equipada, materiales y objetos completos del mapa, y las ventanas móviles de los sistemas personalizados. La guía `entregas/hito-13/LEEME.md` identifica el APK y los cinco ZIP para reconstruir esta compilación, con su estado de verificación y hashes.
