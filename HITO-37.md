# Hito 37 — Oclusión conservadora de edificios, Android 0.37.0

La 0.37.0 está implementada, compilada para PC y Android e instalada en el Samsung SM-S731B. Android ahora evita dibujar edificios opacos cuando una consulta de profundidad real confirma que están completamente ocultos. La vista urbana medida redujo draw calls e instancias de forma estable; la variación de FPS observada no basta para afirmar una mejora concluyente de fluidez.

## Algoritmo y garantías

`ObjectView` mantiene el descarte existente por celda y frustum y añade consultas asíncronas `GL_ANY_SAMPLES_PASSED` de GLES3. Selecciona como máximo 16 oclusores opacos cercanos y los dibuja primero. Después consulta como máximo 16 candidatos por frame y dibuja el resto con la agrupación por `property` ya existente.

La consulta utiliza la caja mundial del candidato, sin escribir color ni profundidad. Como esa caja contiene toda la malla, un resultado de cero muestras también descarta la malla. La profundidad procede del terreno y de los oclusores realmente rasterizados; no se usa el AABB de otro edificio como si fuera geometría sólida. El candidato todavía no se ha dibujado al realizar su consulta, por lo que no puede ocultarse a sí mismo.

Los objetos con cualquier material mezclado quedan fuera de oclusores y candidatos. La pasada transparente conserva su recorrido y ordenamiento original. Los resultados solo se reutilizan con exactamente la misma matriz de cámara; un cambio de resolución elimina las consultas y reinicia la caché. Una cámara distinta nunca hereda un resultado de oclusión.

`ObjectOcclusion`, en C++ compartido, controla presupuesto, turnos, consultas pendientes, cancelación y cámara asociada al resultado. Los contadores cumplen siempre:

`visibles + cellCulls + frustumCulls + occlusionCulls = placements`.

No se modificaron colisiones, balance, servidor ni el renderer nativo de PC.

## Verificación automática observada

- 67 contratos CTest aprobados, incluido el nuevo contrato de caché y planificación de consultas.
- 345 pruebas Python aprobadas mediante ejecución completa de `tests_*.py`.
- Cliente PC completo, PackMaker y adaptador de paquetes compilados; adaptador verificado.
- Android ARM64 y x86_64 compilados; APK firmado y firma verificada.
- 116 bibliotecas ELF auditadas dentro del APK: 58 ARM64 y 58 x86_64.
- Regresión LAN completa de edificios aprobada con el APK final, incluidos gestos de cámara, selección, pasada transparente y limpieza QA.

APK instalado y validado: `entregas/Metin2-Base-Android.apk`, 344.180.020 bytes, versión 0.37.0 (`versionCode` 39), SHA-256 `730326d083ba4c2fc472e47bbbd92b5ed599aceff5542fdda7a7c0a44a366199`.

Los informes se conservan en `verificacion/hito-37-core.json`, `hito-37-pc.json`, `hito-37-compilacion.json`, `hito-37-world.json`, `hito-37-base.json` y `hito-37.json`.

## Medición física antes/después

`occlusion_live_smoke.py` creó un personaje QA propio en A1, entró por LAN y usó un gesto real para fijar la cámara horizontal. La escena quedó en distancia 2200, yaw 6,08853 y pitch 5; el personaje no se movió ni envió paquetes de movimiento. Después de 2 segundos de calentamiento se midieron aproximadamente 10 segundos con contadores de `ObjectView`.

La comparación principal con capturas equivalentes produjo:

| Medida por frame | 0.36.0 base | 0.37.0 oclusión | Variación |
|---|---:|---:|---:|
| FPS | 132,52 | 134,60 | +1,57 % |
| Objetos visibles | 128 | 22 | −106 |
| Descartes por oclusión | 0 | 106 | +106 |
| Draw calls normales de objetos | 151 | 88 | −41,72 % |
| Instancias opacas | 128 | 22 | −82,81 % |
| Draw calls de consulta durante la muestra | 0 | 0 | Sin coste en estado estable |

En ambas versiones hubo 94 descartes por celda y 379 por frustum. La suma final de 0.37.0 fue `22 + 94 + 379 + 106 = 601`. La consulta acumulada quedó en 888 antes y después de la muestra: durante el periodo estable no se emitieron consultas adicionales. Al cambiar la cámara sí se renuevan, por lo que el coste de transición no debe confundirse con el estado fijo medido.

Una ejecución anterior de 0.37.0 mantuvo exactamente 22 visibles, 106 ocluidos, 88 draw calls y 22 instancias por frame. Los FPS varían entre ejecuciones; el +1,57 % de esta pareja no demuestra una mejora temporal general. El resultado sustentado es la reducción de trabajo de dibujado en esta vista, no una promesa de FPS en otras escenas.

La regresión LAN final registró además otra vista de ciudad con 36 visibles, 94 cortes por celda, 357 por frustum y 114 por oclusión, también sumando 601. La escena de enemigos conservó el caso válido sin edificios visibles.

## Revisión visual y ciclo de vida

Se revisaron `verificacion/hito-37-base.png` y `hito-37-oclusion.png`, capturadas a 2340 × 1080 con la misma cámara. Los edificios, tejados, muros, columnas y objetos visibles coinciden sin ausencias evidentes. La diferencia media absoluta RGB fue `[0,4255; 0,4091; 0,3331]` sobre 255, incluyendo animación, nubes y hora del sistema. Esta revisión cubre la vista capturada, no todas las cámaras posibles.

`activity_recreate_smoke.py --serial R5CY93RPZVD` completó tres recreaciones en el mismo proceso con inicializaciones 2, 3 y 4; CPython quedó listo con diez contratos en cada muestra. La primera orden no incrementó el contador y no se aceptó; la repetición desde arranque limpio completó el contrato. Estas recreaciones corresponden a las pantallas de arranque/acceso, no al mundo. El informe está en `verificacion/hito-37-activity.json`.

Las ejecuciones de rendimiento y la regresión LAN terminaron con `success: true`, `error_code: null` y `temporary_accounts_characters_indexes_removed: true`. Las cuentas, personajes, índices, cachés y puerta temporal QA fueron retirados por protocolo. No se reinició ni se modificó el servidor.

## Comandos

Desde esta carpeta, con Python, JDK 17 y las herramientas nativas ya instaladas:

~~~bash
python -B herramientas/build.py core
python -B -m unittest discover -s herramientas -p "tests_*.py"
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
~~~

Con el teléfono propio conectado, autorizado y desbloqueado, y los servicios LAN activos:

~~~bash
adb install -r entregas/Metin2-Base-Android.apk
python -B herramientas/occlusion_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/world_objects_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
~~~

Si el JDK no está en `PATH`, hay que añadir su carpeta `bin`. El banco `--baseline` exige que el APK base instalado y el archivo local de entrega sean exactamente el mismo; no debe mezclarse con el hash de 0.37.0.

## Alcance y pendientes

Se completa la oclusión conservadora de edificios opacos en Android y su medición antes/después en una vista densa de A1. No se afirma una mejora concluyente de FPS ni cobertura visual exhaustiva de todas las cámaras y mapas. Balanceo por viento, más clases, monturas y contenido adicional del mundo continúan pendientes; el port completo sigue en desarrollo.
