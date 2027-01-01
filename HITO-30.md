# Hito 30 — Árboles originales, Android 0.30.0

La 0.30.0 está instalada y probada en el Samsung. Incluye los árboles originales de las tres ciudades, sus hojas orientadas a la cámara y sus colisiones. El componente C++ de lectura y muestreo se comparte entre PC y Android; PC conserva su renderer nativo. No se desplegó un cliente PC nuevo ni se modificó el servidor.

## Contenido y recursos

16 modelos SPT del juego, nueve texturas originales y 981 colocaciones de AreaData: 368 en Shinsoo, 317 en Chunjo y 296 en Jinno. Se exportan troncos, ramas, frondas, hojas, colores estáticos, UV y textura de sombra interna. Las hojas usan recorte alfa, escritura de profundidad y niebla; no se generan imágenes nuevas.

La exportación usa el SDK SpeedTree que ya utiliza el proyecto PC, con semilla 1, textura vertical invertida, iluminación estática y LOD 0. Area::SetTree transmite posición y altura, sin aplicar la rotación ni TreeSize/TreeVariance del editor; el port conserva ese comportamiento. Los límites del modelo incluyen la copa en todas las orientaciones para evitar recortes al girar.

Las hojas se orientan mediante tablas originales del SDK para 181 inclinaciones, con interpolación y rotación horizontal compartidas. Se compararon 30 combinaciones adicionales de giro e inclinación por modelo: 30720 componentes, con error máximo de 0.0015869140625 unidades. La captura se toma a tiempo cero con WIND_NONE; el balanceo temporal de hojas no está portado.

Las esferas y cilindros de colisión proceden del SPT mediante el SDK. Se omiten las cajas igual que en el cliente original. Se reutiliza WorldCollision para la palanca, las rutas y el barrido de cámara.

| Ciudad | Colocaciones | Primitivas de colisión | Memoria GPU de árboles |
| --- | ---: | ---: | ---: |
| Shinsoo | 368 | 804 | 11912396 bytes |
| Chunjo | 317 | 680 | 12299932 bytes |
| Jinno | 296 | 634 | 12336592 bytes |

Las texturas se comparten entre modelos y las colocaciones se dibujan por instancias. Se descartan por las celdas cargadas y por el volumen de cámara. El presupuesto es de 32 MiB GPU y 4 MiB para tablas de hojas; Shinsoo usa 648704 bytes de tablas. Los colores y la sombra interna conservan los datos originales; las sombras proyectadas sobre el terreno siguen pendientes.

## Validación y entrega

- 55 contratos CTest y 210 pruebas Python.
- Quince contratos nativos en el Samsung: árboles, hojas, límites y colisiones de las tres escenas, además de la regresión previa.
- PC completo y Android ARM64/x86_64 compilados. 116 ELF revisados para páginas de 16 KiB.
- 101 entradas de recursos originales contrastadas con los PCK. Los 16 modelos se reexportaron y los 45 archivos del catálogo se compararon con el APK.
- Arranque, teclado, botones, Atrás, pausa/reanudación y tres recreaciones de actividad en el mismo proceso comprobados.
- Prueba visual en Shinsoo: giro y pellizco reales, hojas actualizadas y 30 árboles dentro del volumen visible en la vista comprobada. Se conservaron cielo, niebla, edificios y recuperación de la cámara ante obstáculos.
- Regresión LAN de habilidades, ataques, daño recibido y muerte de enemigos. Las dos cuentas QA y sus personajes, índices, cachés y puerta temporal quedaron retirados por el protocolo normal y comprobación posterior.
- Trece capturas revisadas. Prueba enlazada a los hashes de APK y fuentes en verificacion/hito-30.json.

La entrega fija queda en entregas/hito-30/. Las fuentes incluyen dependencias/arboles-mundo junto con los catálogos anteriores de edificios y colisiones. Para recompilar se necesita el entorno y los recursos originales descritos en las entregas previas; para reexportar los SPT también se necesita el SDK SpeedTree de Windows ya presente en client-src.

## Comandos

Desde esta carpeta:

~~~powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_arboles.py
python -B herramientas/verificar_recursos_colisiones.py
python -B herramientas/verificar_recursos_objetos.py --preserve-unit-scale-transform
python -B herramientas/verificar_recursos_mobs.py --preserve-pending-npc-append
python -B herramientas/verify_python_artifacts.py
python -B herramientas/android_smoke.py --install --exercise --serial R5CY93RPZVD
# El smoke cierra la aplicación; abrirla antes de la prueba LAN.
& "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe" -s R5CY93RPZVD shell am start -n dev.metin2local.portable/.GameActivity
python -B herramientas/trees_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/trees_native_smoke.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/verificar_hito30.py --capturas-revisadas
python -B herramientas/entregar_hito30.py
~~~

Los demás auditores de recursos (niebla, cielo, efectos, Giro, habilidades y combo) se conservan de los hitos anteriores.

Para regenerar únicamente los árboles desde los recursos originales:

~~~powershell
$m2Cmake = 'C:/BuildTools2022/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
& $m2Cmake -S herramientas/tree_converter30 -B build/tree-export30 -G 'Visual Studio 17 2022' -A x64
& $m2Cmake --build build/tree-export30 --config Release
python -B herramientas/tree_assets.py
~~~

Los cambios PC concurrentes que ya se describen en HITO-29.md se conservaron. Los auditores mantienen las comprobaciones explícitas de compatibilidad para la rama de escala unitaria y la ampliación de npclist.txt.

## Pendientes

LOD y sustitución por imagen del árbol completo a gran distancia, balanceo temporal, sombras sobre el suelo, agua, selección con oclusión y fundido de obstáculos, colisiones entre actores, otras clases/animaciones y otros mapas. Los tres catálogos de árboles se comprobaron en el teléfono; la prueba visual y de juego cubrió Shinsoo. El port completo sigue en desarrollo.
