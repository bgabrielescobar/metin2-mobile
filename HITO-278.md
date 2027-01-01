# Hito 278 · El Rey Orgulloso y el Taller de la Torre

[APK 1.0.236](build/qa278/1.0.236.apk) · Código 338 · [Firma](build/qa278/apk-verify.log) · [Instalación](build/qa278/package.txt) · [Avance estimado](AVANCE-PORT.md) **73 %**

SHA-256 `62dbac2862b16eb5fdc33b82c7cad9ca4acb2ed6b928e2adfad0fa288694e31d`

## Cambios en Android

- En el piso 5, Buscar recorre los cinco sellos. Se añadió el destino 421, 452. Sin llave, la guía prioriza al enemigo 1062 que cuenta para la misión. Con llave da prioridad a la entrega.
- Al cambiar de planta con la pestaña Torre abierta, se actualiza el registro de controles y se descarta la confirmación anterior.
- Tras vencer al jefe del sexto piso, la guía indica la especialidad del herrero y ofrece acceso directo al Taller. Por debajo de nivel 75, Hablar y salir requiere un segundo toque. A partir del nivel 75 se ofrece Hablar para consultar el ascenso.

## Recorrido verificado

El [ensayo de Android](build/qa278/rey.json) utilizó la opción `--king` de [tower_live_smoke.py](herramientas/tower_live_smoke.py). El servidor aceptó las cinco entregas y trasladó al personaje al piso 6. Se derrotó al [Rey Orgulloso](build/qa278/rey/party-tower-proud.png) y apareció el [herrero de armas](build/qa278/rey/party-tower-smith.png), 20074.

El primer toque mostró la [advertencia](build/qa278/rey/party-tower-warning.png). Se abrió el [Taller](build/qa278/rey/party-tower-workshop.png) con el mismo herrero. No había equipo mejorable en la mochila. Tras volver a Torre y confirmar el [diálogo](build/qa278/rey/party-tower-smith-dialog.png), el personaje de nivel 40 [regresó al templo](build/qa278/rey/party-tower-return.png) en 590500, 110500.

[9 pruebas nativas](build/qa278/native.log) y [480 pruebas de herramientas](build/qa278/regression.log) superadas. La [limpieza](build/qa278/cleanup.txt) dejó cero cuentas, personajes y objetos.

## Alcance pendiente

Se usó el emulador x86_64 de 1 GB con el equipo reforzado, los grupos reducidos de los pisos 2 y 3 y las cinco llaves de una hora descritas en el [hito 277](HITO-277.md). El archivo de enemigos del sexto piso coincidió con el original. Se mantiene pendiente conseguir las llaves por bajas, mejorar equipo tras el combate, validar la rama de nivel 75 en vivo, recorrer las plantas 7 a 9 y probar en un teléfono ARM64. La cámara aún puede quedar tapada junto a las paredes.
