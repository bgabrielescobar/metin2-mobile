# Hito 38 — Balanceo SpeedTree por viento, Android 0.38.0

La 0.38.0 está implementada, compilada para PC y Android e instalada en el Samsung SM-S731B. Android recupera la ruta GPU original de SpeedTree que el cliente PC tiene desactivada: cuatro matrices de viento deforman ramas y hojas según el peso de cada vértice. La prueba LAN aprobó actualización temporal, cambio de matrices y desplazamiento real de un vértice con cámara y personaje fijos, tanto cerca como con niveles de detalle lejanos.

## Fórmula y recursos originales

`TreeWind` concentra en C++ compartido el cálculo de las cuatro matrices. Se conservan las frecuencias originales `{0.15,0.17}`, `{0.25,0.15}`, `{0.19,0.05}` y `{0.15,0.22}`, el ángulo `strength*35`, la frecuencia `strength*20` y el reescalado de tiempos al cambiar la fuerza. La fuerza inicial es `0.2`, valor predeterminado de `MapUtil.cpp`.

El exportador usa `WIND_GPU`, no `WIND_NONE`, para conservar las coordenadas estáticas y obtener índices y pesos. El nuevo formato `M2TREE03` añade índice de matriz `0..3` y peso por vértice; el lector continúa aceptando `M2TREE01/02`, que permanecen rígidos.

GLES recibe `windMatrices[4]`. El vértice pasa de 36 a 44 bytes. El shader aplica primero el viento al centro y suma después el billboard de hojas, en el orden original. Los límites visuales incorporan una cota conservadora de excursión para no recortar copas en movimiento.

El catálogo `m2trees-v3` conserva 16 modelos, nueve texturas y 981 colocaciones. A1 mantiene 368 árboles, 804 formas de colisión y 2481 entradas de índice; B1, 317/680/2105; C1, 296/634/1938. Los `.mdatr` y las colisiones no cambiaron. PC conserva `WRAPPER_USE_NO_WIND` y su renderer nativo; no se modificó nada bajo `client-src`, ni el balance o el servidor.

## Equivalencia y memoria

Los 16 modelos se reexportaron desde el SDK; cada uno contiene entre 850 y 2840 vértices flexibles. La comparación con la copia `M2TREE02` anterior confirmó mismos vértices estáticos, índices, materiales, niveles LOD, escalares, texturas y colisiones.

Se compararon 30.720 valores de referencia del SDK; el error máximo de hojas fue `0.0015869140625`. La auditoría reexportó todos los árboles y comprobó los bytes incluidos en el APK.

En A1, la geometría de árboles ocupa 1.650.824 bytes, las texturas 11.184.836 y las tablas billboard 648.704: 12.835.660 bytes en total. El aumento respecto de 0.36.0 corresponde a los ocho bytes de viento por vértice y al almacenamiento de LOD ya existente; no se afirma una mejora de FPS.

## Verificación automática observada

- 68 contratos CTest aprobados, incluidos formato, matrices, compatibilidad y límites.
- Cliente PC completo, PackMaker y adaptador de paquetes compilados; adaptador verificado.
- Android ARM64 y x86_64 compilados; APK firmado y firma verificada.
- 116 bibliotecas ELF auditadas: 58 ARM64 y 58 x86_64.
- Auditoría completa de árboles y recursos del APK aprobada.
- Contratos nativos del teléfono aprobados, incluida la retirada de ejecutables temporales y el restablecimiento del estado de la app.

La ejecución completa de Python terminó con 379 pruebas aprobadas y un fallo externo de procedencia de armas. `playersettingmodule.py` tiene actualmente SHA-256 `c2de296fb0e905e53f73c49e277c6e92bf35a0e7401ab10b7c664075377abf9b`, mientras el catálogo de armas registra `ca8458e6a804db52c98b3b171f45c510709565352491da2d498045a19628aa81`. No se modificó ese archivo ni se falsificó su manifiesto; las pruebas específicas de viento y recursos de árboles sí pasaron.

APK: `entregas/Metin2-Base-Android.apk`, 344.241.460 bytes (328,29 MiB), versión 0.38.0 (`versionCode` 40), SHA-256 `34cea0aadb38e464461f21784f99f8e1f37c123a7cae2fff1566b1d02454955a`. Manifiesto de árboles `m2trees-v3`, SHA-256 `a37a3f1c351a6ae5ce472f153974073e3c0cc23cd778b7e3441481591efdb39d`.

## Validación física en Samsung SM-S731B

`wind_live_smoke.py` terminó con `PASS mundo LAN` usando el APK con el hash anterior. La prueba usó gestos táctiles reales para fijar la cámara, no movió al personaje y verificó:

- 24.091 vértices de viento, 22.068 con ponderación efectiva.
- Vértice sonda con matriz 1 y peso 0,232326.
- Desplazamiento cercano de 44,9098 unidades y lejano de 46,6362 unidades entre reposo y la muestra.
- Matrices y tiempo distintos entre muestras, con actualizaciones y cambios acumulados crecientes.
- LOD0 cerca y niveles 0, 1, 3, 4 y 5 en la vista lejana.
- Ausencia de movimiento del personaje durante las muestras de cámara fija.

La regresión `trees_live_smoke.py` también terminó con `PASS mundo LAN`. Conservó 42 árboles/43.065 índices en la vista cercana y 46/44.208 al alejar; los índices por instancia bajaron de 1025,36 a 960,00, un 6,37 %. El viento continuó actualizándose y las colisiones conservaron 804 formas y 2481 entradas.

Se revisaron las capturas de regresión `hito-38-lod-cerca.png` y `hito-38-lod-lejos.png`: el bosque aparece integrado con terreno, edificios, cielo y niebla, sin ausencias evidentes de copas ni artefactos geométricos en esas vistas. En las capturas específicas de viento, el árbol medido quedó oculto por un edificio; por eso no se usan para afirmar observación visual del balanceo. La evidencia de desplazamiento procede de las matrices y coordenadas reales del vértice en el teléfono.

`activity_recreate_smoke.py --serial R5CY93RPZVD` completó tres recreaciones en el mismo proceso con inicializaciones 2, 3 y 4; CPython quedó listo con diez contratos en cada muestra. Estas recreaciones corresponden a arranque/acceso, no al mundo.

Las ejecuciones físicas aprobadas terminaron con `success: true`, `error_code: null`, `server_restarted: false` y retirada de cuentas, personajes, índices, cachés y puerta temporal QA. Un intento posterior de mejorar el encuadre no superó su nuevo criterio de cámara; se revirtió ese criterio y su limpieza debe comprobarse tras reconectar ADB antes de considerar cerrada toda la sesión.

## Comandos

Desde esta carpeta, con Python, JDK 17 y las herramientas nativas instaladas:

~~~bash
python -B herramientas/tree_assets.py
python -B herramientas/build.py core
python -B -m unittest discover -s herramientas -p "test*_*.py"
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
python -B herramientas/verificar_recursos_arboles.py
build/windows/compartido/Release/m2_tree_geometry_test.exe dependencias/arboles-mundo build/hito38-arboles-v2
~~~

Con el teléfono propio conectado, autorizado y desbloqueado, y los servicios LAN activos:

~~~bash
adb install -r entregas/Metin2-Base-Android.apk
python -B herramientas/wind_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/trees_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/trees_native_smoke.py
~~~

Si una ejecución falla después de crear recursos QA, su informe de recuperación se pasa explícitamente con `--recover <informe>` antes de reintentar.

## Alcance y pendientes

Se completa el balanceo GPU ponderado de los árboles originales en Android, con LOD y colisiones conservados. No se activó viento en PC, no se midió FPS y no se afirma cobertura visual de todas las especies o mapas. El fallo de procedencia de armas es externo a este hito y continúa pendiente de reconciliación. Más clases, monturas y contenido adicional del mundo siguen en desarrollo.
