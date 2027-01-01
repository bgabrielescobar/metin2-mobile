# Hito 277 · De las siete piedras al Rey Orgulloso

[APK 1.0.235](build/qa277/1.0.235.apk) · [Informe de Android](build/qa277/torre.json) · [Avance total](AVANCE-PORT.md) **73 %**

Se amplió el ensayo de Android de la versión 1.0.235 sin modificar el cliente ni las misiones del servidor. El recorrido se ejecutó en un emulador x86_64 de 1 GB.

## Recorrido confirmado

1. En la [cuarta planta](build/qa277/torre/party-tower-seven.png) la guía enfocó siete piedras distintas. El [registro](build/qa277/torre.log) muestra cómo disminuyó la cantidad visible de siete a una. Tras destruir la verdadera, el servidor trasladó al personaje a 241700, 705700.
2. El personaje entregó una llave en cada uno de cinco sellos distintos mediante la doble confirmación del panel. La [última entrega](build/qa277/torre/party-tower-key-5.png) muestra una llave restante. El [servidor](build/qa277/key-events.txt) registró cinco consumos.
3. En el [piso 6](build/qa277/torre/party-tower-sixth.png), posición 242200, 682300, la guía identificó al Rey Orgulloso a 57 metros entre 136 hostiles visibles. La prueba terminó antes del combate.

## Condiciones y límites

Se mantuvo el personaje de nivel 40 reforzado y los grupos reducidos de las plantas 2 y 3 del [hito 276](HITO-276.md). El archivo de enemigos de la planta 5 coincide con el original. El ensayo utiliza la base temporal m2qa269 y el canal qa276.

En [tower_live_smoke.py](herramientas/tower_live_smoke.py), `--stones` comprueba el paso a la quinta planta. La opción `--seals` añade cinco llaves 50084 en casillas separadas del personaje recién creado y exige cinco destinos distintos y el traslado al piso 6. El primer intento registró [cinco caducidades](build/qa277/expired.txt). Para cubrir toda la subida se inicializó el vencimiento de las llaves de ensayo a una hora. En el juego duran 300 segundos desde la caída. La prueba refresca la pestaña cuando el panel conserva datos de la planta anterior.

[Ocho pruebas locales superadas](build/qa277/tests.log). La [limpieza](build/qa277/cleanup.txt) dejó cero cuentas, personajes y objetos.

Quedan por probar la obtención de llaves cada 50 bajas válidas del enemigo 1062, su recogida y entrega con caducidad normal, el combate del sexto piso, el herrero tras el jefe y el acceso al séptimo con nivel suficiente. También falta investigar los rechazos de movimiento observados en el primer ensayo, repetir con oleadas completas y validar en un teléfono ARM64.
