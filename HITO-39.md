# Hito 39 — Continuidad de enemigos y drops visibles, Android 0.39.0

Esta entrega corrige dos defectos concretos del gameplay Android: el salto de posición de enemigos al recibir ciertos ataques y la ausencia de una pasada visual para los objetos que el servidor sí había anunciado en el suelo. No cambia daño, balance, spawns, recogida, colisiones, servidor ni el renderer nativo de PC.

## Continuidad de enemigos

El procesamiento compartido de `GC_MOVE` conserva ahora el acercamiento de `FUNC_ATTACK` y `FUNC_COMBO` cuando el objetivo visual está a 50 unidades o más. Usa la duración recibida con el ataque; si esta es cero, conserva el tiempo restante de un movimiento todavía válido. Ya no se exige que el nuevo destino sea igual al anterior.

El actor empieza en la posición visual interpolada en el instante de recepción, se dirige únicamente al destino autoritativo y comienza el ataque al terminar ese acercamiento. Si no existe una duración válida, se mantiene el ajuste autoritativo anterior. Las duraciones superiores a 60 segundos conservan su protección.

La muerte y retirada no se alteraron: el cadáver permanece y solo `CHARACTER_DELETE` elimina al actor. Se añadieron los diagnósticos `actor_attack_approaches`, `actors_replaced` y `actors_synced` para distinguir el acercamiento corregido de una sustitución o sincronización recibida del servidor.

## Objetos del suelo

La red ya procesaba ADD/DEL/propiedad y la recogida funcionaba, pero no existía ninguna llamada de dibujo para `GameGroundItems`. `GroundItemsView.inc` incorpora esa pasada usando una instancia independiente de `ActorView` y modelos estáticos `M2MODEL` originales.

- Catálogo `m2ground-items-v1`: 2.128 referencias de objetos y 154 modelos.
- Se reutilizan las conversiones verificadas de armas; los demás modelos se exportan desde los GR2 originales.
- Yang usa `money.gr2`. Las referencias cuyo modelo o textura original no está disponible usan `item_bag.gr2`, documentado en `unavailable_originals`.
- Cada VID se dibuja en las coordenadas recibidas, a la altura del terreno más 10 unidades, con niebla, iluminación y tinte bajo sombra.
- La retirada visual sigue directamente al DEL de red; no se infiere una recogida por desaparecer el modelo.
- Carga perezosa por modelo, hasta 64 instancias visibles y presupuesto GPU existente de 64 MiB. El límite de modelos residentes de `ActorView` se amplía a 256, manteniendo ese presupuesto.
- Contadores nuevos: modelos cargados, visibles, dibujados, descartados, fallos de carga, bytes GPU y hash del manifiesto.

`world_actions_live_smoke.py` ahora exige un drop natural realmente dibujado antes de recogerlo y una reducción del contador visible después de la retirada, además del cambio de inventario/Yang confirmado por el servidor.

## Verificación observada

- 68 contratos CTest aprobados, incluidos ataque con acercamiento previo, combo con nuevo destino y duración propia, continuidad en recepción, llegada, daño, muerte duplicada y DELETE.
- Cliente PC completo, PackMaker y adaptador de paquetes compilados; adaptador verificado.
- Android ARM64 y x86_64 compilados; APK firmado y firma verificada.
- 116 bibliotecas ELF auditadas: 58 ARM64 y 58 x86_64.
- Cuatro pruebas nuevas del catálogo y empaquetado de drops aprobadas.
- Suite Python completa: 388 pruebas aprobadas y un fallo externo ya conocido de procedencia de armas (389 en total).

El fallo restante compara el SHA-256 actual de `client/assets/root/playersettingmodule.py`, `c2de296fb0e905e53f73c49e277c6e92bf35a0e7401ab10b7c664075377abf9b`, con el registrado por el catálogo de armas, `ca8458e6a804db52c98b3b171f45c510709565352491da2d498045a19628aa81`. No se modificó ese archivo ni su manifiesto para ocultar la discrepancia.

APK: `entregas/Metin2-Base-Android.apk`, 345.224.994 bytes, versión 0.39.0 (`versionCode` 41), SHA-256 `4a14f7e4a248240f76e9201603086d91652295f453611e4b1cd8a1889a5783ff`. Manifiesto de drops SHA-256 `dc7f7da3a33683e9a8f4b95929479b7969bd4e13799bf210dea2cb2ee2d7afd9`.

## Validación física en Samsung

El APK 0.39.0 (`versionCode` 41) quedó instalado y confirmado mediante `dumpsys` en el Samsung SM-S731B, serial `R5CY93RPZVD`. El primer pase completo, iniciado el 6 de noviembre de 2026 a las 17:44:11, hora local, terminó con `PASS` a las 17:47:17. Su informe se conserva en `build/hito39-paso-inicial.json`; allí la recogida de `Flores` redujo `ground_visible` de 1 a 0 y aumentó el inventario de 43 a 44 objetos.

El pase físico actualizado comenzó el 6 de noviembre de 2026 a las 19:46:03, hora local, y terminó con `PASS` a las 19:48:58. Su informe íntegro es `build/hito39-samsung-exitoso.json`.

- Combo táctil real: entrada encadenada aceptada, dos ataques y dos motions enviados, dos paquetes de daño al objetivo y clips originales 1 y 2 renderizados/sincronizados.
- Drops naturales recibidos y realmente dibujados antes de abrir la recogida; dos modelos cargados, sin fallos de carga.
- Recogida desde la UI: una petición, una recompensa y un DEL; `ground_visible` bajó de 2 a 1 y el inventario aumentó de 43 a 44 objetos.
- La ventana de objetos bloqueó movimiento, y se verificaron cierre con Atrás y reapertura por teclado. El panel muestra `Uniforme Negro+` y `Fan +0` como objetos cercanos.
- Muerte natural, rechazo de reanudación prematura, reanudación confirmada con 50 HP, curación, reequipado y persistencia tras reingreso aprobados.
- Se revisaron copias ligeras de las seis capturas actuales de suelo, panel, recogida, muerte, reanudación y reingreso en `build/revision-hito39/`, con prefijo `actual-npc-ciclo-`; los PNG originales se conservan en `build/telefono/`.
- Las cuentas QA 260/261 y personajes 252/253 fueron eliminados por protocolo; índices, cachés y puerta QA retirados, sin credenciales persistidas.

Los intentos fallidos posteriores al primer pase se conservan por separado y no se presentan como validación. Sirvieron para corregir únicamente la automatización: toques de combo menos dependientes del muestreo, referencia actualizada cuando aparecen varios drops, espera de un objetivo táctil real sin movimiento del jugador y diagnóstico acotado de combate. Los últimos informes de fallo son `build/hito39-reintento-pantalla-no-visible.json`, `build/hito39-reintento-objetivo-no-visible.json` y `build/hito39-reintento-provocacion.json`.

No se obtuvo una captura que ejercite específicamente la nueva ruta de acercamiento enemigo `FUNC_ATTACK`/`FUNC_COMBO`. Esa corrección concreta está verificada por los contratos CTest; la evidencia física acredita el combate/combo ordinario y el ciclo completo de drops, no esa transición concreta.

## Comandos

Desde esta carpeta, con Python, JDK 21 y las herramientas nativas instaladas:

~~~bash
python -B herramientas/ground_assets.py
python -B herramientas/build.py core
python -B -m unittest discover -s herramientas -p "test*_*.py"
python -B herramientas/build.py pc
python -B herramientas/build.py android --apk
python -B herramientas/verify_python_artifacts.py
~~~

Con el teléfono propio conectado, autorizado y desbloqueado, y los servicios LAN activos:

~~~bash
adb install -r entregas/Metin2-Base-Android.apk
python -B herramientas/world_actions_live_smoke.py --serial R5CY93RPZVD
~~~

Si una ejecución física falla después de crear recursos QA, debe usarse su informe de recuperación antes de reintentar.
