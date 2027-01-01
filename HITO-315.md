# Hito 315 · Las ocho doctrinas de Yongan

[Galería de 56 capturas](entregas/Jade-1.0.272/doctrinas/galeria.html) · [Resultados](build/qa315/doctrinas.json) · [APK y servidores](HITO-314.md) · [Avance](AVANCE-PORT.md) **87 %** (+0).

## Qué se comprobó

Se mantuvo la versión 1.0.272 (374) para probar las ocho doctrinas con la misma APK. La sesión usó el servidor temporal 192.168.0.3 y un emulador Android 14 a 2280 × 1080. Las dos filas de guerrero proceden del [hito 314](HITO-314.md), incluida la prueba de Fuerza corporal a 1920 × 1080.

Cada personaje se creó en una base aislada. La preparación fija el nivel 5 y una posición cerca del maestro en Yongan. El personaje empieza sin doctrina. Desde **Personaje → Habilidades** se visita al maestro, se aplaza la oferta, se vuelve a hablar con él, se selecciona el entrenamiento y se confirma. Después se gasta uno de los cuatro puntos en la primera habilidad. En cada recorrido se comprobó la doctrina elegida y la habilidad al nivel 1 tras salir y volver a entrar, con tres puntos disponibles.

| Clase | Doctrina | Primera habilidad | Registro |
| --- | --- | --- | --- |
| Guerrero | Fuerza corporal | Corte de tres maneras | [d1b](build/qa314/d1b.json) |
| Guerrero | Lucha mental | Pulso espiritual | [d2b](build/qa314/d2b.json) |
| Ninja | Hoja | Emboscada | [d3](build/qa315/d3.json) |
| Ninja | Arco | Disparo repetido | [d4](build/qa315/d4.json) |
| Sura | Armamento | Golpe de dedo | [d5](build/qa315/d5.json) |
| Sura | Magia negra | Golpe oscuro | [d6](build/qa315/d6.json) |
| Chamán | Dragón | Talismán volador | [d7](build/qa315/d7.json) |
| Chamán | Curación | Tiro relámpago | [d8](build/qa315/d8.json) |

## Cobertura

- [Prueba de doctrina](herramientas/doctrine_live_smoke.py). Las etiquetas d1 a d8 siguen el orden de la tabla. Se admite un sufijo de letras para repetir sin sobrescribir el informe. Se requiere el entorno de ensayo m2qa269 en memoria. La clase la solicita el cliente de creación y las coordenadas se leen del mapa del servidor.
- [Comparación con PC](herramientas/doctrine_parity.py). Coinciden los identificadores y el orden de 36 habilidades de ninja, sura y chamán con las primeras ocho casillas de clase de [playersettingmodule.py](../client/assets/root/playersettingmodule.py), excluyendo huecos y técnicas comunes. Para Hoja se registraron las [casillas observadas](build/qa315/slots-31.json) desde el estado de Android. A partir de Arco el informe también comprueba la lista tras reconectar.
- Pasaron [85 pruebas Python](build/qa315/tests.log), incluidas [cinco de doctrina](herramientas/tests_doctrine.py), y [26 pruebas nativas](build/qa315/native.log). Se verificaron las 56 combinaciones de controles de la galería con Node y se cotejaron los archivos con las capturas originales.
- [Cierre de la sesión](build/qa315/cleanup.log). Se comprobó que no quedaran cuentas, personajes ni índices temporales. Se restauró la dirección de red del entorno de prueba y se retiró el emulador temporal.

La galería usa los nombres Hoja y Arco del cliente de PC. En esta APK los botones de ninja dicen «Asesino» y «A distancia». El ensayo comprueba el aprendizaje de una habilidad por doctrina. Quedan la subida natural hasta el nivel 5, los maestros de Joan y Pyungmoo, las rutas desde lejos, la repetición en el Samsung y otras misiones. Progresión sigue en 3 de 4 puntos.
