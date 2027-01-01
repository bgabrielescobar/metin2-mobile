# Hito 279 · Nivel 75 y cofres del séptimo piso

[APK 1.0.237](build/qa280/1.0.237.apk) · Código 339 · [Firma](build/qa279/apk-verify.log) · [Instalación](build/qa279/package.txt) · [Avance estimado](AVANCE-PORT.md) **73 %**

SHA-256 `de4a75b0b24230230ede0a3a0bbc6ff4de6ebba841028100ff4c862902270360`

## Cambios del cliente

La guía ofrece recogida directa de llaves válidas en las plantas 5 y 8 y de cofres y mapas en la 7. Solo considera objetos disponibles de la misma sala en un radio de 20 metros. Da prioridad al mapa verdadero y excluye el botín reservado a otros jugadores. La séptima planta muestra las cantidades en la mochila, el objeto en el suelo y las acciones para abrir un cofre o usar el mapa. La recogida utiliza la ruta y la confirmación de inventario habituales.

## Evidencia y límites

Se probó en un emulador x86_64 de 1 GB. El personaje temporal de nivel 75 llevaba equipo reforzado y cinco llaves de ensayo. Los pisos 2 y 3 tenían grupos reducidos. La probabilidad original por cofre se mantuvo en 1 de 10. La APK incluye ARM64, aún sin prueba física.

- [Elección del herrero](build/qa279/objetos/party-tower-ascent-choice.png) y [llegada al séptimo piso](build/qa279/objetos/party-tower-seventh.png). El ensayo distingue las tres opciones del herrero de armas y las dos del joyero o del herrero de armaduras.
- Con la población original de la séptima planta se destruyeron las cuatro piedras, se recogió el cofre y apareció el [mapa verdadero](build/qa279/cofres/party-tower-drop-30302.png). El personaje murió sin completar el traslado. La imagen muestra 165 hostiles visibles.
- Con una patrulla se [abrieron tres cofres](build/qa279/superior.log). En la última prueba se conservó únicamente la piedra 8019 en el archivo de regeneración de esa planta. El servidor registró [14 recogidas](build/qa279/items.txt) y el ensayo [14 aperturas](build/qa279/objetos.log). [Recoger cofre](build/qa279/objetos/party-tower-drop-30300.png) · [Abrir cofre](build/qa279/objetos/party-tower-chest.png).
- El [último ensayo](build/qa279/objetos.json) terminó en UPPER_DEFEAT. Aun sin patrullas adicionales, había enemigos durante el combate con las piedras. Falta completar la recogida y el uso del mapa en una misma partida, confirmar el piso 8 y recorrer el 9. También falta validar oleadas originales y obtención de llaves por bajas.

[9 pruebas nativas](build/qa279/native.log) y [483 de herramientas](build/qa279/regression.log) superadas. Las pruebas de Android se contabilizan por separado. [Limpieza](build/qa279/cleanup.txt) con cero cuentas, personajes y objetos.

## Repetición en entorno desechable

La opción `--upper` de [tower_live_smoke.py](herramientas/tower_live_smoke.py) requiere la base desechable m2qa269, el comprobador recompilado y una caché de prueba independiente que permita retirar al personaje de nivel 75. En esta ejecución se usó qa279db con límite 76 y se dirigieron las señales de apagado a la carpeta de esa caché. La configuración compartida conservó su límite 70. Para revisar la octava planta hay que comprobar el traslado registrado en rooms[7].arrival. El ensayo deja de abrir cofres tras 24 intentos aunque el mapa no aparezca.
