# Hito 36 — LOD SpeedTree por distancia, Android 0.36.0

La 0.36.0 está implementada en fuentes, compilada para PC y Android e instalada en el Samsung SM-S731B. Los árboles originales seleccionan ahora niveles discretos de detalle mediante la distancia a la cámara real. La prueba física LAN aprobó LOD0 cerca, transición a niveles inferiores al alejar y una reducción medida de índices por instancia, sin mover al personaje con los gestos de cámara.

## Geometría y umbrales originales

El exportador `herramientas/tree_converter30/tree_export.cpp` obtiene del SDK los seis niveles discretos de cada uno de los 16 modelos. El nuevo formato `M2TREE02` conserva compatibilidad de lectura con `M2TREE01` y contiene para cada nivel sus índices, hojas, partes, distancia máxima y escalar de hojas.

Las ramas y fronds comparten los vértices de LOD0; los niveles inferiores añaden sus propios índices y hojas. Los umbrales se calculan por búsqueda binaria con `ComputeLodLevel()` y los límites originales `height*2` y `height*9`. No se añadió un corte arbitrario que elimine árboles lejanos.

LOD0 conserva exactamente los vértices, índices, materiales, texturas, tabla billboard y escalar de la versión anterior. Los 16 modelos pasaron la comparación de equivalencia de LOD0. Los archivos de atributos `.mdatr` son byte a byte idénticos, de modo que las colisiones originales no cambian.

Las hojas de todos los niveles utilizan la tabla billboard ya validada de LOD0 con el escalar original de cada nivel. La comprobación del SDK con error máximo menor que 0,1 corresponde a LOD0; no se afirma equivalencia de tablas SDK para los LOD explícitos lejanos. Los nuevos límites son conservadores para todos los niveles y pueden ser mayores que los anteriores.

El catálogo `m2trees-v2` mantiene 16 modelos, nueve texturas y 981 colocaciones: A1 conserva 368 árboles, 804 formas de colisión y 2481 entradas de índice; B1 conserva 317/680/2105 y C1 conserva 296/634/1938. Los modelos `.m2tree` ocupan 2.359.551 bytes en total.

## Integración compartida y Android

`TreeGeometry` valida y decodifica los niveles en C++ compartido. Android agrupa los dibujados por `(property,lod)`, conserva el descarte por celda y frustum, y selecciona el nivel con la posición real `focus+eye`, después de aplicar la obstrucción de cámara. No se modificó el renderer nativo de PC, las colisiones, el balance ni el servidor.

El estado QA registra ocho entradas para instancias e índices por nivel, totales acumulados, cambios de LOD, índices y triángulos dibujados. En A1, la geometría GPU de árboles es 1.458.096 bytes; texturas y tablas billboard conservan 11.184.836 y 648.704 bytes, respectivamente. El aumento de geometría almacenada permite reducir el trabajo de dibujado a distancia; no implica por sí solo una mejora de FPS.

## Verificación automática observada

- 66 contratos CTest aprobados, incluidos los contratos de formato, LOD, hojas, límites y packs.
- 337 pruebas Python aprobadas mediante descubrimiento completo después de los últimos cambios.
- Sonda offline superada: 16 modelos, tres escenas y 16 equivalencias de LOD0.
- Cliente PC completo, PackMaker y adaptador de paquetes compilados; adaptador verificado.
- Android ARM64 y x86_64 compilados; APK firmado y su firma verificada.
- 116 bibliotecas ELF del APK auditadas: 58 ARM64 y 58 x86_64, con bytes del APK comprobados.

APK instalado y validado: `entregas/Metin2-Base-Android.apk`, 344.053.044 bytes, versión 0.36.0 (`versionCode` 38), SHA-256 `0c8ccc47ab189849536d2dba47e51afa76ebcccbf09ce99608cc95ed86fc4bec`. Los resultados se conservan en `verificacion/hito-36-compilacion.json`, `hito-36-pc.json` y `hito-36.json`.

### Validación física en Samsung SM-S731B

`trees_live_smoke.py` terminó con `PASS mundo LAN` usando el APK con el hash anterior. El informe `verificacion/hito-36.json` registra `success: true`, `error_code: null`, `server_restarted: false`, igualdad del manifiesto `m2trees-v2`, colisiones originales y contabilidad `visible + cellCulls + frustumCulls = 368`.

La comparación aprobada produjo estos valores por fotograma:

| Medida | Vista cercana | Vista lejana |
|---|---:|---:|
| Árboles visibles | 42 | 46 |
| Índices dibujados | 43.065 | 44.208 |
| Triángulos dibujados | 14.355 | 14.736 |
| Índices por instancia | 1.025,36 | 960,00 |
| Cambios de LOD acumulados | 82 | 98 |
| Instancias LOD0 | 1 | 0 |
| Instancias LOD5 | 32 | 40 |

Los índices por instancia disminuyeron un 6,37 % y los cambios de LOD aumentaron en 16. El total de índices no disminuyó en esta comparación porque la vista lejana contiene cuatro árboles más; por tanto, el ahorro documentado es por instancia, no una reducción del total del fotograma ni una mejora de FPS no medida.

La prueba también comprobó hojas orientadas a cámara, sombras internas, niebla, sumas coherentes de instancias/índices por nivel y ausencia de movimiento del personaje durante giro y pellizco. Las dos cuentas y personajes QA fueron retirados por protocolo; ambas limpiezas terminaron correctamente, `temporary_accounts_characters_indexes_removed` es `true` y la puerta temporal quedó retirada.

`activity_recreate_smoke.py --serial R5CY93RPZVD` completó tres recreaciones en el mismo proceso; CPython quedó listo con diez contratos en cada muestra. Estas recreaciones se comprobaron en las pantallas de arranque/acceso, no dentro del mundo. El informe está en `verificacion/hito-36-activity.json`.

### Corrección de la propia prueba

Las primeras ejecuciones revelaron que el pellizco estaba acercando la cámara y que la vista elegida quedaba obstruida a 286 unidades de distancia efectiva incluso al solicitar el zoom máximo. Se corrigieron el sentido del gesto y la selección de una vista de bosque sin obstrucción en la prueba. No se cambiaron los umbrales originales ni el renderer para forzar el resultado.

### Revisión visual

Se revisaron `verificacion/hito-36-lod-cerca.png` y `hito-36-lod-lejos.png`. Ambas muestran el bosque integrado con los edificios, terreno, niebla y cielo, sin ausencias evidentes de copas o artefactos geométricos en las vistas capturadas. La revisión visual complementa, pero no sustituye, los contadores anteriores.

## Comandos

Desde esta carpeta, con Python, JDK 17, Docker Compose y las herramientas nativas ya instalados:

~~~bash
python -B herramientas/tree_assets.py
python -B herramientas/build.py core
python -B -m unittest discover -s herramientas -p "tests_*.py"
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
~~~

Si el JDK instalado no está en `PATH`, hay que añadir su carpeta `bin` antes de empaquetar. Después de regenerar recursos hay que recompilar el APK y repetir las comprobaciones.

Para repetir la validación física con el teléfono propio conectado, autorizado y desbloqueado, y los servicios LAN activos:

~~~bash
python -B herramientas/trees_live_smoke.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
~~~

La prueba LAN crea y retira sus recursos QA según el flujo documentado. Si una ejecución falla después de crearlos, hay que usar su informe con `--recover` antes de reintentar.

## Alcance y pendientes

Se completa el LOD discreto SpeedTree por distancia en Android con recursos originales y base C++ compartida. Balanceo por viento, oclusión de edificios, otras clases y familias de enemigos, monturas y más mapas quedan fuera de este hito. No se midió FPS y no se afirma una mejora de rendimiento temporal. El port completo continúa en desarrollo.
