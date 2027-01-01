# Hito 307 · Memoria, terreno y colisiones en el Samsung

[APK 1.0.265](build/qa307/Metin2-Base-Android.apk) · código 367 · ARM64 y x86_64 · [Firma](build/qa307/apk-verify.log) · [SHA-256](build/qa307/Metin2-Base-Android.apk.sha256)

## Cambios

Las celdas regulares comparten una tabla inmutable de 98 304 índices de 16 bits. Con nueve celdas, las ocho copias eliminadas suman 1 572 864 bytes de CPU. Se conserva la diagonal de PC y cada celda mantiene su geometría en GPU. La interfaz entrega los píxeles RGBA directamente a GLES sin crear dos copias para convertirlos a ARGB y de vuelta a RGBA.

El barrido de colisión permite avanzar paralelo a una pared desde el contacto, por ambas caras. Las pruebas nativas verifican que una diagonal hacia dentro y un movimiento hacia la otra cara sigan bloqueados. Pasaron [103 de 103 pruebas](build/qa307/alltests.log), incluidas las de geometría original, navegación, atributos y transformaciones de PC.

## Recorrido en el SM-S731B

[1.0.264](build/stream307-264.json) y [1.0.265](build/stream307-265.json) cruzaron de (1, 2) a (2, 2) en A1. Ambas conservaron seis celdas, cargaron tres y retiraron tres, con posición final confirmada por el servidor. El punto inicial varió ligeramente. [Captura anterior](build/qa307/cross264.png) y [captura nueva](build/qa307/cross265.png).

Se contrastaron los extremos de la ruta nueva con attr.atr y height.raw de OutdoorA1, siguiendo la interpolación de [CTerrain::GetHeight](../client-src/src/GameLib/AreaTerrain.cpp#L369). Ambos puntos permiten el paso. Se cargaron 1 334 formas. El recorrido libre no registró bloqueos.

| Punto | X, Y | Altura PC | Altura Android |
| --- | --- | ---: | ---: |
| Salida | 459733, 953940 | 18141,445 | 18141,4 |
| Llegada | 461050, 953941 | 18241,5625 | 18241,5 |

## Memoria y estabilidad

Una sesión por versión en el mismo teléfono y mapa inicial. La tabla toma las muestras anteriores al segundo 90 y excluye los primeros diez segundos de la mediana. El contador de dibujos del personaje no mide los fotogramas presentados en pantalla.

| Versión | Mediana PSS | Máximo observado | Dibujos por segundo |
| --- | ---: | ---: | ---: |
| [1.0.264](build/qa306/samples-264.jsonl) | 410,2 MiB | 450,5 MiB | 59,92 |
| [1.0.265](build/qa307/samples-265.jsonl) | 381,5 MiB | 464,0 MiB | 59,79 |

La mediana bajó 28,7 MiB (7,0 %). La muestra inicial subió 13,4 MiB según los datos sin redondear. Esta comparación no permite atribuir todo el cambio a las optimizaciones ni establecer el pico real entre muestras.

La [sesión nueva](build/comparison-265.json) duró 330,51 s, con 33 muestras, mismo proceso, sin desconexión, apertura y reanudación del menú y salida al acceso. La mediana posterior a los diez primeros segundos fue 378,3 MiB. [Resumen](build/qa307/summary.json) verificable con `python herramientas/check_terrain_phone.py`. [Cierre del entorno temporal](build/qa307/cleanup.log).

**Avance estimado del 86 % al 87 %.** Terreno, colisiones y celdas vecinas pasa a 4 por el recorrido físico y el contraste funcional con PC. El deslizamiento en contacto se comprobó en pruebas nativas. Sigue pendiente probar ese contacto directamente en el teléfono y comparar visualmente más zonas con PC. Rendimiento continúa en 3 hasta validar sesiones prolongadas y el problema de desconexión simultánea.
