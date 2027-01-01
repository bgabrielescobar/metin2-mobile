# Hito 337 · Jade 1.0.293 · Reaparición y defensa de bandera

[APK para la LAN del PC](entregas/Jade-1.0.293-LAN-PC/Metin2-Base-Android.apk) · [Galería del emulador](build/qa337/galeria.html) · [Avance](AVANCE-PORT.md)

## Reaparición

La ventana de derrota ahora permite elegir entre **Revivir aquí** y **En la aldea**. En una guerra de arena, la segunda opción se llama **En la base**. **Volver al acceso** queda en una fila separada. El menú admite toque, teclado y mando. Mientras hay una solicitud pendiente, los dos controles de reaparición comparten el bloqueo para evitar el envío de una segunda orden. Si se agota el tiempo, el menú permite reintentar.

El [cliente de PC](../client/assets/root/uirestart.py) utiliza las órdenes `/restart_here` y `/restart_town`. El [cliente compartido](compartido/src/WorldActionsClient.inc) envía la orden elegida por el canal de juego. El [servidor](../server-src/src/game/cmd_general.cpp) decide el momento, la vida y el destino. Android admite tanto el traslado de mapa como la reaparición en la arena.

### Duelo y vuelta al pueblo · 1.0.293

Dos guerreros de nivel 40 iniciaron un duelo en A1. Tras perder, el personaje de Android quedó a 0 de vida en (462600, 953800). Al pulsar **En la aldea**, volvió con 50 de vida a (469300, 964200). La posición coincide con el origen del mapa más el punto de retorno de Shinsoo definido por el servidor. Se confirmó la conexión segura, el terreno, el modelo y el cierre de la ventana de derrota.

[Resultado del duelo](build/qa337b/town/result.json) · [Menú de derrota](build/qa337b/town/party-duel-death.png) · [Llegada a la aldea](build/qa337b/town/party-duel-town.png)

### Defensa sostenida y reaparición en la base · 1.0.293

En una segunda modalidad el defensor sigue atacando mientras el visitante lleva su bandera. La primera ejecución se interrumpió porque el verificador de capturas individuales exigía un solo golpe por lectura. Con ataques consecutivos Android puede haber recibido varios paquetes antes de la muestra. El servidor también registró cómo el defensor recuperaba la bandera en 23 ms tras la caída, antes del siguiente fotograma observado. Se corrigieron ambas comprobaciones y se repitió el recorrido con cuentas nuevas.

En la repetición el cliente de Windows intentó ocho ataques y Android registró siete paquetes de daño. El portador cayó a 0 de vida en (64441, 6925). El servidor dejó la bandera en el suelo y la recogieron 31 ms después. Al pulsar **En la base**, el personaje volvió a (74700, 18200) con 760 de 760 de vida, sin bandera y sin sumar puntos por la baja. El defensor se retiró después de la comprobación. El servidor registró empate 0–0 y el cliente regresó a A1. Esta prueba mide la defensa y el regreso, y se contabiliza por separado de la victoria por capturas.

[Resultado de la defensa](build/qa337d/siege/result.json) · [Registro del canal](build/qa337d/siege/channel99.log) · [Menú en arena](build/qa337d/siege/party-siege-death.png) · [Regreso a la base](build/qa337d/siege/party-siege-base.png)

## Victoria en bandera · 1.0.292

Se probó el marcador de la versión anterior mientras se compilaba la nueva. QaAmber ganó 10–0 contra QaAzure en el mapa 111 del canal 99. Desde la activación hasta la décima entrega pasaron 21 minutos y 22 segundos. El servidor confirmó el final por puntos y Android volvió automáticamente a A1. El otro cliente fue el ejecutable nativo de Windows del proyecto.

El defensor dio un golpe por recogida. Los diez paquetes de daño coincidieron con el registro del servidor. Los golpes fueron de 121 a 124 puntos y hubo regeneración entre algunas muestras. Al recoger la bandera se vio «Vuelve a tu base» y, al alcanzar 9–0, «Una captura más». Se verificó que desapareciera el modelo de la bandera al entregarla y al salir de la arena.

[Recogidas y entregas](build/qa337a/guarded/captures.csv) · [Informe de Android](build/qa337a/guarded/result.json) · [Registro del canal](build/qa337a/guarded/channel99.log) · [Marcador 9–0](build/qa337a/guarded/party-guarded-point-9.png)

## Rendimiento de la arena

En Android 14 x86-64 a 1280 × 720 con SwiftShader, el [perfil](build/qa337/perf-summary.json) reúne 9.614 intervalos entre fotogramas en 723,9 segundos. El promedio fue de 13,28 FPS. Hubo 1.055 intervalos de más de 100 ms y el peor fue de 193,1 ms. El PSS medido en los extremos de las doce muestras osciló entre 215,9 y 217,6 MiB. La primera muestra coincidió con el empaquetado. Los resultados corresponden al emulador por software y no se pueden extrapolar al Samsung.

## Entrega y límites

- [Tres suites nativas](build/qa337/tests.log) y [144 pruebas locales](build/qa337/suite.log). Las pruebas nativas incluyeron los dos comandos de reaparición, solicitudes duplicadas, confirmación del servidor y limpieza de estado.
- Código de versión 395. ARM64 y x86-64. [Firma de depuración v2 y v3](build/qa337/package.log) y [12.988 entradas comunes equivalentes](build/qa337/comparison.json). La APK para pruebas usa 127.0.0.1 y la [APK LAN](entregas/Jade-1.0.293-LAN-PC/Metin2-Base-Android.apk.sha256) apunta al PC en 192.168.0.6.
- La base temporal m2qa269 usó un volumen en memoria. Los informes verifican la retirada de las cuentas y permisos temporales. Los 14 personajes de relleno de los gremios solo existían en esa base desechable. Se detuvieron las instancias, se restauró la configuración de red y se eliminó el emulador temporal.
- El servidor habitual conserva 192.168.0.8. Para una conexión Wi-Fi directa hay que alinear su dirección con la del PC y la APK. ADB no detectó el Samsung en esta sesión.

**Avance total estimado del 96 % (+0)**. Siguen pendientes la batalla a 100 puntos, la comprobación física del marcador, la escucha en el Samsung, la comparación visual del entorno y las caídas de rendimiento.
