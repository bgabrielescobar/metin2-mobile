# Hito 238 · Mundo y movimiento desde Android

Versión probada 1.0.198, código 300 para arm64-v8a y x86_64. Firma v2 y v3 comprobada. SHA-256 `8759bd852169565706f4e8ac4d5f71732f3ac57d08cb2b310c299d4e3acf65c6`.

## Cambios y pruebas

El fondo acompaña al formulario cuando aparece el teclado. La prueba de imagen para 1280 × 720 compara el título y los campos por separado. En 1.0.196 detectó 37 píxeles de superposición. En 1.0.197 midió [56 píxeles de separación](build/qa238/pan.json) en la [captura con teclado](build/qa238/teclado.png).

En 1.0.197 hubo un error de OpenGL al liberar programas gráficos antes de la vista previa y se agotó el plazo de entrada. En 1.0.198 se comprueba el identificador antes de liberar programas de sombras dinámicas, árboles y agua. La prueba de mundo guarda contadores de carga si se agota el plazo. Pasaron [421 pruebas Python](build/qa238/tests.log).

## Android 14 x86_64 con servidor local

- [Entrada a metin2_map_a1](build/qa238/resultado-world-live-android.json) a 800 × 450. La selección de personaje, el terreno, diez cambios de animación y la salida con Atrás quedaron confirmados. [Captura del mundo](build/qa238/entrada-mundo.png).
- [Movimiento táctil](build/qa238/movement.json) a 1280 × 720. El personaje caminó desde (459717, 954083) hasta (460068, 954082) y volvió al reposo. Se enviaron 16 paquetes de movimiento y uno de parada. En una conexión nueva, la herramienta de Windows leyó exactamente las coordenadas finales del servidor. [Captura al llegar](build/qa238/movimiento-mundo.png).
- Los intentos interrumpidos se recuperaron con la herramienta del proyecto. Se verificó la retirada de los personajes, las cuentas temporales y el acceso de prueba antes de repetir. Se conservan los informes de [recuperación del mundo](build/qa238/recovery.json) y [recuperación del movimiento](build/qa238/movement-recovery.json).
- [Tres escenarios de combate nativo](build/qa238/resultado-combate-nativo-android.json) pasaron en Android con datos de prueba y conexión interna. Esta prueba no incluye el servidor LAN.

El emulador utiliza la GPU del equipo. Siguen pendientes las mediciones de rendimiento y estabilidad en un teléfono ARM64 físico.
