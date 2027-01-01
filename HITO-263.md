# Hito 263 · Intercambio, almacén y tiendas privadas

[APK 1.0.222](build/qa263/1.0.222.apk) · Código 324 · [Avance estimado](AVANCE-PORT.md) **71 %**.

Se verificaron la [firma del APK](build/qa263/apk-verify.log), la [integridad del paquete](build/qa263/package.txt), las bibliotecas ARM64 y x86_64 y los 8.026 archivos regionales. SHA-256 del APK corregido `792a58f54e8b44a68097740049f2be79cc715d4ebdd1a7f6d3ea6c264cfde348`.

## Cómo usar el comercio

Abre **Chat → Privados → Social → Comercio**.

### Intercambio de objetos y Yang

Selecciona al jugador cercano antes de entrar en Comercio. Pulsa **Intercambiar con la selección**. Las flechas junto al inventario recorren los artículos disponibles. **Ofrecer pila completa** agrega el artículo en la primera posición libre, considerando su altura. Hay 12 casillas por jugador. Introduce una cantidad y pulsa **Ofrecer Yang** para añadir dinero. Solo puedes fijar el importe una vez por intercambio.

Las flechas de **Oferta** muestran los artículos de ambos jugadores y sus cantidades. Revisa todas las páginas, pulsa **Aceptar** y después **Confirmar**. Si cambia la oferta, la revisión vuelve a la primera página. Para sustituir tu oferta cancela y vuelve a empezar. Se mantienen bloqueados los objetos con atributos o piedras que este panel todavía no detalla.

### Almacén

Pulsa **Almacén**. Si todavía no tienes uno, cómpralo al guardián por 500 Yang. Introduce la clave en el campo enmascarado y pulsa **Abrir**. Elige una pila y pulsa dos veces **Depositar pila**. Para recuperarla, cambia a **Ver contenido del almacén** y confirma **Retirar pila**. La aplicación busca espacio libre para la pila completa. Cierra el almacén antes de iniciar otra operación.

### Tiendas privadas

Para vender, quítate la armadura y consigue una bolsa. **Crear tienda privada** permite escribir el nombre, seleccionar una pila y fijar el precio total en Yang. Pulsa **Añadir a la lista** por cada pila. Las flechas superiores permiten repasar la lista y **Quitar de la lista** retira la selección. Comprueba los importes antes de confirmar **Publicar tienda**. El servidor consume la bolsa normal. La bolsa de seda es reutilizable. El catálogo admite hasta 40 casillas, según el tamaño de los artículos.

Para comprar, acércate al puesto, selecciona su letrero en **Tiendas cercanas** y pulsa **Ver tienda**. La compra utiliza la ventana de tienda del cliente. El vendedor puede cerrar su puesto desde **Gestionar mi tienda**.

## Pruebas

El [recorrido final con el APK corregido](build/qa263/live3.json) en el emulador x86_64 reprodujo los saldos e inventarios del segundo recorrido. El cliente nativo compró en la tienda publicada desde Android. Se eliminaron las dos cuentas temporales y se desactivó el acceso de prueba.

Capturas del emulador · [Primera pila](build/qa263/party-market-first.png) · [Segunda pila y Yang](build/qa263/party-market-second.png) · [Almacén reabierto](build/qa263/party-market-storage.png) · [Precio de venta](build/qa263/party-market-listing.png) · [Tienda abierta](build/qa263/party-market-shop.png)

El [segundo recorrido en Android](build/qa263/live2.json) usó el comprador nativo corregido. Ambos jugadores empezaron con 5.000 Yang. Android pagó 125 Yang por dos pilas de pociones, tres rojas y dos azules. Depositó las rojas, cerró el almacén, volvió a abrirlo y retiró la pila. Después publicó las tres rojas por 100 Yang. Al reconectar, Android conservaba dos azules y 4.975 Yang. El comprador tenía tres rojas y 5.025 Yang.

Quedan pendientes la compra desde la interfaz Android, la prueba en teléfono ARM64 y la comparación completa con PC. El intercambio opera con pilas enteras y aún faltan las ofertas con atributos o piedras.

- [Dos clientes nativos](build/qa263/native3.json) completaron el pago, el depósito, la reapertura, la retirada, la publicación y la compra en el servidor local. Se eliminaron las dos cuentas temporales.
- [Cliente, acciones y combate](build/qa263/ctest.log), [460 pruebas de Python](build/qa263/tests.log) y [pruebas de tienda y cliente tras la corrección](build/qa263/ctest2.log). El servidor conserva el precio y la cantidad al vaciar una casilla vendida. El lector reconoce la baja por el identificador de objeto a cero y elimina los datos anteriores.
- El [primer recorrido de Android](build/qa263/live1.json) llegó hasta la visita del comprador. Falló al procesar la venta y motivó la corrección. Las dos cuentas se retiraron. Los dos primeros intentos nativos requirieron recuperación de cuentas. Se verificó su retirada en los [informes del primer intento](build/market-recovery263.json) y [del segundo](build/market-recovery263b.json).

La [prueba de integración](herramientas/market_live_smoke.py) usa exclusivamente cuentas temporales del servidor local. Para repetirla, instala el APK en el emulador, abre la aplicación y ejecuta desde la raíz del proyecto multiplataforma con el servidor activo.

```powershell
cmake --build build/windows --config Release --target m2_game_probe m2_game_client_test m2_npc_interaction_test
python herramientas/market_live_smoke.py --native-report build/qa263/otra-prueba.json
python herramientas/market_live_smoke.py --serial emulator-5584
```

Usa un nombre de informe nativo nuevo para cada ejecución. El protocolo de [intercambio](compartido/src/CommerceClient.inc) y el de [almacén y tiendas](compartido/src/MarketClient.inc) se comparten con el cliente de prueba. Los controles de [Android](plataformas/android/MarketUi.inc) y el [panel](plataformas/android/MarketDraw.inc) se compilan para ARM64 y x86_64.
