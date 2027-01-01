# Hito 265 · Herramientas de pesca y minería

[APK 1.0.224](build/qa265/1.0.224.apk) · Código 326 · [Firma](build/qa265/apk-verify.log) · [Bibliotecas y recursos](build/qa265/package.txt).

SHA-256 `3f127fab3111287ac8187ef9805863b94b015291c5910f1b4bc1ab18938beefd`

## Aventura → Oficios

El panel identifica las cañas, los picos y los tres tipos de cebo del proyecto. Si llevas varias herramientas o cebos, el botón muestra el primero de su tipo en la mochila según el orden de las casillas. Comprueba el nombre antes de tocarlo. Equipar una herramienta puede sustituir el objeto que llevas en la mano. El botón para poner cebo desaparece cuando la caña ya tiene uno.

### Pescar

Acércate al agua y orienta al personaje. Pulsa **Equipar**, **Poner cebo** y **Lanzar caña**. Espera a que aparezca **¡Recoger ahora!**. Al terminar, el servidor comunica la captura o la pérdida del pez. El panel muestra los puntos de práctica de la caña.

### Extraer mineral

Pulsa **Equipar** en la sección de minería. El panel muestra la distancia a la veta más cercana entre los actores que ha enviado el servidor, con un límite de 60 metros. Si estás a más de tres metros, **Acercarse a la veta** busca una ruta y cierra el panel. Al llegar, vuelve a **Aventura → Oficios** y pulsa **Extraer mineral**. Si la ruta está bloqueada, prueba desde otra posición.

El tiempo mostrado es una estimación de dos segundos por golpe según el evento del servidor. Durante el conteo se ocultan los botones de herramientas para evitar cancelar el intento por un segundo toque. Si la extracción tiene éxito, usa **Recoger** para guardar el mineral del suelo. La veta puede desaparecer y los intentos pueden fallar.

## Pruebas

El [avance global](AVANCE-PORT.md) se mantiene en **73 %**. Android se probó en el emulador x86_64 con el servidor local. La biblioteca ARM64 se compiló y se comparó con la incluida en el APK. Quedan pendientes la prueba en teléfono físico y la comparación con PC.

**Pesca**. El [informe del río](build/qa265/river.json) registra una lucioperca (27803) al primer lanzamiento. Se consumió uno de los doce gusanos y el pez seguía en la mochila al reconectar. [Caña](build/qa265/river/party-tools-rod.png) · [Cebo](build/qa265/river/party-tools-bait.png) · [Captura](build/qa265/river/party-tools-catch.png).

**Minería**. En el norte [no se confirmó la creación del primer personaje](build/qa265/north1.json) y [el segundo no encontró vetas](build/qa265/north2.json). Ambas cuentas se retiraron. En el sur, el personaje recorrió la ruta hasta la veta y pasó de 38,11 a 2,11 metros de distancia. Tras once golpes recogió 59 unidades de mineral de oro (50606). Las 59 seguían en la mochila al reconectar. [Ruta](build/qa265/south/party-tools-pick.png) · [Extracción](build/qa265/south/party-tools-dig.png) · [Mineral](build/qa265/south/party-tools-drop.png).

Los dos recorridos de minería tuvieron incidencias después de verificar el inventario. En el [primer recorrido](build/qa265/south.json) Windows bloqueó la sustitución del informe y se retiró la cuenta. El [segundo](build/qa265/south2.json) registró cuatro unidades antes y después de la reconexión. La limpieza se interrumpió después de eliminar el índice y [se completó al reanudarla](build/recovery265-south2.json). El programa ahora reintenta la escritura y comprueba que el archivo del personaje ya se eliminó antes de continuar si falta el índice.

- [Cliente, acciones del mundo e interacción con NPC](build/qa265/ctest.log). Se comprobaron las herramientas equipadas, los límites de la mochila, el cebo, las casillas de otras ventanas y los identificadores de las vetas.
- [462 pruebas de Python](build/qa265/tests-final.log). Después del ajuste de recuperación se repitió la [suite de mundo](build/qa265/world.log) con 69 pruebas, incluida una nueva para el índice ausente.
- [Recorrido de Android](herramientas/professions_live_smoke.py). Crea un personaje temporal de nivel 40, con una caña mejorada, un pico mejorado y doce cebos en la mochila. La adquisición de las herramientas y sus mejoras queda fuera de la prueba. Se usan los resultados del servidor sin cambiar las probabilidades.

Con el servidor local activo y el APK abierto en el emulador, ejecuta desde la raíz del proyecto multiplataforma.

```powershell
python herramientas/professions_live_smoke.py --serial emulator-5584 --site river --timeout 60
python herramientas/professions_live_smoke.py --serial emulator-5584 --site north --timeout 60
```

Las ubicaciones de minería son zonas de aparición aleatoria. Si no hay veta disponible, también se puede probar con south, east, center o west.

[Identificación de herramientas](compartido/include/m2/net/Professions.h) · [Controles táctiles](plataformas/android/FieldUi.inc) · [Protocolo de oficios](compartido/src/FieldClient.inc).
