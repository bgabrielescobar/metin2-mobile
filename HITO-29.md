# Hito 29 — Colisiones originales, Android 0.29.0

La base compartida C++ lee los atributos MDATR originales y sus alturas. Android los conecta al movimiento con palanca, las rutas por clic y la cámara; PC conserva su renderer y sus colisiones nativas. No se desplegó un cliente PC nuevo ni se modificó el servidor.

## Implementación

- 204 atributos originales del PCK Zone, con paredes finitas, esferas, cilindros y superficies trianguladas. Se conservan puertas y huecos entre primitivas.
- Cuatro modelos de piedras de Chunjo carecen de MDATR tanto en disco como en el PCK. Usan la caja de respaldo del cliente original, calculada desde la misma malla de referencia. Los atributos existentes sin paredes conservan sus superficies transitables.
- Shinsoo: 1334 primitivas y 688 triángulos de altura. Chunjo: 2210 y 400. Jinno: 1438 y 512. Un índice espacial limita las consultas a los objetos cercanos.
- Barrido continuo de una esfera: guerrero con radio 40 y centro Z+100, según su MSM original. Las rutas comprueban cada arista, incluidas las posiciones exactas de inicio y destino; la palanca conserva el deslizamiento por ejes. Una corrección del servidor puede salir de un solapamiento inicial.
- Cámara con radio original 50: acorta la distancia frente a las estructuras sin cambiar el zoom solicitado. Recupera la distancia al liberar la trayectoria. Se conservan el giro, la inclinación y el pellizco.
- Las alturas de los MDATR se combinan con el terreno, como en el cliente original, para puentes y otras superficies.

## Ciclo de vida Android

Durante la primera instalación se observó un cierre en PyImport_AppendInittab: una actividad de reemplazo inició Python antes de terminar el hilo nativo anterior. Ahora un único propietario mantiene el ciclo completo de la actividad, incluida la finalización de Python, y los módulos se registran una sola vez por proceso. Tres recreaciones consecutivas comprobaron las inicializaciones 2, 3 y 4 sin cambiar de proceso. La sonda de recreación solo funciona en compilaciones depurables y no modifica cuentas ni personajes.

## Validación

53 contratos compartidos, incluida la comparación de 36 transformaciones de planos con DirectX original, barridos rápidos, huecos, bordes, alturas, salida de solapamientos y rutas con desvíos. 198 pruebas Python. PC completo y Android ARM64/x86_64 compilados; 116 ELF revisados para páginas de 16 KiB. Se reexportaron las 208 mallas con el SDK y se comprobaron los bytes de los atributos contra el PCK y el APK. Catorce contratos nativos en el teléfono, con todos los atributos y las tres escenas originales.

Prueba LAN y visual completada en el Samsung. La cámara se acercó de 3390.6 a 561.032 unidades ante la tienda y recuperó 3390.6 al liberar la trayectoria; no hubo movimiento del personaje por los gestos. Se conservaron las pruebas de habilidades, daño real y muerte de mobs. Las dos cuentas QA, personajes, índices, cachés y puerta temporal quedaron retirados mediante el protocolo normal y comprobación posterior de la base de datos. Diez capturas revisadas.

## Comandos

Desde esta carpeta, usando los compiladores y SDK ya instalados:

```powershell
python -B herramientas/build.py core
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verificar_recursos_colisiones.py
python -B herramientas/verificar_recursos_objetos.py --preserve-unit-scale-transform
python -B herramientas/verificar_recursos_mobs.py --preserve-pending-npc-append
python -B herramientas/verify_python_artifacts.py
python -B herramientas/activity_recreate_smoke.py --serial R5CY93RPZVD
python -B herramientas/android_smoke.py --exercise --serial R5CY93RPZVD
# El smoke anterior cierra la aplicación; volver a abrirla antes de la prueba LAN.
& "$env:LOCALAPPDATA/Android/Sdk/platform-tools/adb.exe" -s R5CY93RPZVD shell am start -n dev.metin2local.portable/.GameActivity
python -B herramientas/collision_live_smoke.py --serial R5CY93RPZVD
python -B herramientas/collision_native_smoke.py
python -B herramientas/verificar_hito29.py --capturas-revisadas
python -B herramientas/entregar_hito29.py
```

`collision_assets.py` permite regenerar los atributos desde los recursos originales. No es necesario reexportar las mallas del Hito 28.

Se conservaron los cambios concurrentes de PC. El auditor acepta explícitamente la nueva rama de escalado en GrpObjectInstance.cpp únicamente si todo lo demás coincide con la referencia archivada incluida en dependencias/referencias-28 y la transformación de escala unitaria sigue igual. También verifica la ampliación de npclist.txt fuera de los cinco modelos ya convertidos, y registra si esa ampliación está en el PCK. No se modificaron ni repaquetaron esos archivos desde esta fase.

## Límites y siguiente fase

La prueba visual cubre Shinsoo; los datos de las tres ciudades pasan los contratos nativos. Quedan pendientes el fundido de estructuras que ocultan al personaje, la selección de actores con oclusión, las colisiones entre personajes/mobs, otras razas y monturas, árboles, agua, sombras, iluminación completa y otros mapas. Los demás tipos de enemigos y sus animaciones continúan pendientes del port. La base común y el frontend Android siguen siendo un port en desarrollo.
