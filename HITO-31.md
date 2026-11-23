# Hito 31 — Agua original, Android 0.31.0

Agua original de Shinsoo, Chunjo y Jinno: alturas de los ríos, transparencia de las orillas, treinta texturas animadas y movimiento vertical. La lectura WTR, la geometría, las coordenadas de textura y el reloj son C++ compartido para PC y Android. El cliente PC conserva su renderer nativo.

## Recursos y representación

Se conservan los 60 water.wtr y sus 60 height.raw originales, incluidos los bordes de altura de 131 × 131 muestras. Cada ciudad aporta veinte celdas. El catálogo añade las treinta texturas DDS originales y su manifiesto: 151 archivos. Las 153 entradas de procedencia incluyen también los tres setting.txt; se contrastan con los PCK originales.

Los parches tienen 16 × 16 cuadrados. Cada cuadrado usa la altura de su capa WTR, HeightScale del mapa y las cuatro alturas del terreno para calcular el alfa; los cuadrados completamente secos se omiten. La conversión conserva el orden de operaciones float y el truncado de PC, incluido el máximo efectivo de 203/255 con profundidad opaca 400. También conserva el orden de los triángulos y el color azul del primer vértice del código original.

La textura se repite cada 800 unidades, sin desplazarse al girar la cámara. Se reproduce un fotograma cada 70 ms, treinta en total. El movimiento vertical mantiene el intervalo original de 0 a −15 unidades y las transiciones de 1000–3000 ms, con interpolación continua. El port usa un generador seudoaleatorio local reproducible, en lugar del generador global de PC; conserva los rangos, pero no reproduce la misma secuencia de alturas aleatorias.

El agua se dibuja tras los cuerpos y armas, con prueba de profundidad, sin escribir profundidad ni descartar caras. Los parches cercanos mezclan el color de textura con el fondo usando el alfa de los vértices. Los lejanos conservan el color difuso y desactivan la mezcla, como el paso nativo sin textura. En Direct3D9, una etapa con argumento TEXTURE y textura nula queda desactivada; esta interpretación sigue la [documentación de Microsoft](https://learn.microsoft.com/en-us/windows/win32/direct3d9/texture-blending). La distancia original es 19200 unidades en estas ciudades y usa la distancia máxima entre ejes desde el centro del parche a la cámara.

Los treinta fotogramas comparten una textura en capas con mipmaps y filtrado anisótropo de hasta 4×. Suman 10485720 bytes en GPU. La geometría sigue la ventana de terreno cargada, se reutiliza entre actualizaciones y se descarta por el volumen visible. El presupuesto de agua es 32 MiB GPU; durante el reemplazo de celdas se admite un máximo temporal de 48 MiB.

| Ciudad | Vértices de agua en el mapa | Máxima geometría de ventana | Texturas GPU |
| --- | ---: | ---: | ---: |
| Shinsoo | 343626 | 3546624 bytes | 10485720 bytes |
| Chunjo | 454908 | 4737792 bytes | 10485720 bytes |
| Jinno | 534828 | 5370240 bytes | 10485720 bytes |

## Comprobaciones

58 contratos CTest y 222 pruebas Python. Incluyen WTR de alturas de 16/32 bits, entradas truncadas o inválidas, geometría de las sesenta celdas, transparencia frente al cálculo nativo, matrices de textura D3DX, reloj, límites de memoria, procedencia y exportación completa de recursos.

PC completo y Android ARM64/x86_64 compilados. 116 ELF comprobados para páginas de 16 KiB. Se mantienen los auditores de cielo, niebla, edificios, colisiones, árboles, enemigos, habilidades, efectos y combo.

La prueba física comprende arranque, teclado, Atrás, pausa/reanudación y tres recreaciones de actividad en el mismo proceso. La regresión LAN utiliza dos personajes QA para ciudad y combate, y un tercero junto a una orilla original transitable. Solo se preparan personajes nuevos propios antes de su primera selección; no se desplazan personajes existentes. Se comprueban el ciclo de treinta texturas, la variación vertical y los gestos reales de cámara sin enviar movimiento del personaje. Los dieciséis contratos nativos incluyen las sesenta celdas de agua. Las tres cuentas, personajes, índices, cachés, archivos temporales y puerta QA se retiran al terminar.

La prueba visual cubre Shinsoo; los recursos de las tres ciudades se comprueban en PC y en el teléfono. La entrega fija y su recibo quedan en entregas/hito-31/, con evidencia y hashes en verificacion/hito-31.json. Las fuentes incluyen los 151 recursos de agua y los catálogos anteriores de edificios, colisiones y árboles.

## Comandos

Desde esta carpeta:

~~~powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_agua.py
python -B herramientas/verificar_recursos_arboles.py
python -B herramientas/verificar_recursos_colisiones.py
python -B herramientas/verificar_recursos_objetos.py --preserve-unit-scale-transform
python -B herramientas/verificar_recursos_niebla.py
python -B herramientas/verificar_recursos_cielo.py
python -B herramientas/verificar_recursos_mobs.py --preserve-pending-npc-append
python -B herramientas/verificar_recursos_efectos.py
python -B herramientas/verificar_recursos_giro.py
python -B herramientas/verificar_recursos_habilidades.py
python -B herramientas/verificar_recursos_combo.py
python -B herramientas/verify_python_artifacts.py
python -B herramientas/android_smoke.py --install --exercise --serial R5CY93RPZVD
# Abrir de nuevo la aplicación antes de la prueba LAN.
& "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe" -s R5CY93RPZVD shell am start -n dev.metin2local.portable/.GameActivity
python -B herramientas/water_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/water_native_smoke.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/verificar_hito31.py --capturas-revisadas
python -B herramientas/entregar_hito31.py
~~~

Para regenerar el catálogo desde los recursos originales: python -B herramientas/water_assets.py. Después hay que recompilar el APK y repetir sus comprobaciones. Se necesitan los recursos, dependencias y herramientas descritos en las entregas anteriores; esta fase no instala SDK nuevos.

## Alcance y pendientes

Se conserva la navegación del terreno original. No se incorporan natación, reflejos nuevos ni cambios de balance. No se despliega un cliente PC o servidor nuevo. Los cambios concurrentes de PC descritos en HITO-29.md se preservan mediante los mismos controles explícitos de compatibilidad.

Siguen pendientes sombras sobre el terreno, iluminación completa, LOD de árboles distantes y balanceo temporal de hojas, oclusión y fundido de obstáculos, colisiones entre actores, otras clases y familias de enemigos, y más mapas. El port completo sigue en desarrollo.
