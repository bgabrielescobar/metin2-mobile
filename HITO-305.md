# Hito 305 · Tres mapas adicionales y ocho cruces

[APK 1.0.264, código 366](entregas/Metin2-Base-Android.apk) · [Firma](build/qa305/apk-verify.log) · [Verificación de la APK y los cruces](build/qa305/summary.json) · [Pruebas de Python](build/qa305/regression.log)

## Cobertura del cliente

El cliente incorpora 69 mapas y 860 celdas. El [lector nativo](build/qa305/verification.json) abrió todas las celdas. El [conversor](herramientas/region_assets.py) comprueba las posiciones y dimensiones del atlas de PC frente a los archivos del servidor y rechaza conflictos de identificador o de superficie. Si el servidor ya registra un mapa con el mismo nombre se respeta su identificador.

| Mapa adicional | ID local | Celdas | Objetos | Árboles |
| --- | ---: | ---: | ---: | ---: |
| metin2_map_n_flame_02 | 74 | 36 | 66 | 0 |
| metin2_map_trent_a | 75 | 4 | 72 | 112 |
| metin2_map_trent02_a | 76 | 9 | 147 | 243 |

El segundo bosque utiliza la iluminación de personaje de respaldo. El componente rojo ambiental de la variante global de PC supera el intervalo admitido por el lector. Queda pendiente el contraste visual en teléfono.

## Pruebas de red

Se conservaron el índice y las coordenadas del servidor habitual. La APK incluye los mapas adicionales, pero el servidor habitual sigue ofreciendo 66 mapas y 57 rutas registradas. Los ocho cruces de la tabla requieren el [perfil de servidor de pruebas](herramientas/portal_qa_profile.py). Se asignaron los identificadores locales 74, 75 y 76 al canal aislado. La base de datos temporal no contenía cuentas reales.

El atlas original contiene 65 rutas al incluir las de las tres regiones adicionales. La llegada de 10061 a 460800, 1049600 está bloqueada tanto en PC como en el servidor. El centro del mapa también está bloqueado. El perfil utiliza el punto noroeste de Town.txt, 469800, 1057400. Se corrigió el destino en las copias de mob_proto y las 16 tablas de nombres del perfil. El [primer intento](build/qa305/lan/extra-flame.json) documenta por qué cambiar solo mob_proto resultaba insuficiente.

Los personajes de prueba empezaron junto a los portales. El cliente nativo confirmó la transferencia y la posición guardada. Android comprobó el mapa de llegada, la posición, la altura, la carga del terreno y el personaje. Cada prueba retiró su cuenta temporal.

| Portal | Sentido | Coordenadas de llegada | Android |
| --- | --- | --- | --- |
| 10061 | 62 → 74 | 469800, 1057400 | [Fuego](build/qa305/phone/extra-flame.png) |
| 10065 | 67 → 75 | 775400, 1055300 | [Bosque](build/qa305/phone/extra-trent.png) |
| 10066 | 68 → 76 | 991500, 1119500 | [Segundo bosque](build/qa305/phone/extra-trent2.png) |
| 10055 | 74 → 62 | 601100, 687400 | [Sur](build/qa305/returns/extra-flameSouth.png), [norte](build/qa305/returns/extra-flameNorth.png) y [este](build/qa305/returns/extra-flameEast.png) |
| 10063 | 75 → 67 | 303100, 26600 | [Regreso del bosque](build/qa305/returns/extra-trentReturn.png) |
| 10064 | 76 → 68 | 1113300, 53400 | [Regreso del segundo bosque](build/qa305/returns/extra-trent2Return.png) |

**Avance total estimado 85 % (+0).** Las ocho rutas se probaron con el cliente nativo y en el emulador. Sigue pendiente comprobarlas en un teléfono físico y decidir la incorporación del perfil al servidor habitual.
