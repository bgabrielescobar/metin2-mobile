# Hito 10 — primeros NPC y enemigos del servidor

Versión **0.10.0 instalada y verificada el 31 de octubre de 2026**, en SM-S731B, ARM64/API 36. Android ya muestra los primeros NPC y enemigos anunciados por el servidor con sus modelos originales. Se comprobaron visualmente comerciantes y perros en reposo, Volver y la limpieza completa de dos personajes temporales. El movimiento natural de los enemigos no quedó demostrado en el teléfono; walk/run siguen disponibles y comprobados por datos/contratos.

## Implementación

`GameClient` mantiene una tabla de hasta 4.096 actores por VID. Conserva los datos de ADD, une la información adicional por VID y procesa actualizaciones, movimientos, retirada, modo caminar, velocidad, stun y muerte. Los mensajes de VID desconocidos no crean personajes. La tabla y sus contadores se limpian al terminar la sesión. La posición recibida del protagonista y su predicción siguen separadas de los actores remotos.

El movimiento remoto interpola desde la posición actual hasta el destino durante la duración recibida del servidor. Un WAIT detiene ese desplazamiento. El renderer convierte las coordenadas globales a coordenadas del mapa y consulta la altura original del terreno. Cada actor conserva un reloj de animación; cambiar de clip en uno no reinicia el reloj de los demás.

El catálogo inicial solo dibuja NPC y enemigos cuyos vnum tienen un modelo original incluido. Los demás se omiten y cuentan en el diagnóstico; no se sustituyen por un guerrero ni se inventan entidades. El renderer considera actores a un máximo de 5.500 unidades y dibuja hasta 96 por frame, priorizando los más cercanos que entran en pantalla. La visibilidad usa una prueba de proyección; no es una prueba completa de oclusión.

Las instancias comparten mallas, poses y texturas por modelo. `ActorView` limita su conjunto GPU a 64 MiB y valida las nuevas cargas antes de incorporarlas. El terreno, los modelos del protagonista y los actores tienen sus propios presupuestos; ese límite no representa toda la memoria del proceso.

## Catálogo original

| Modelo | Uso inicial | Clips exportados |
|---|---|---|
| `goods` | Vendedora y aliases originales | idle |
| `arms` | Vendedor de armas y aliases premium | idle |
| `defence` | Vendedor de armaduras | idle |
| `wolf` | Lobos y aliases que usan ese modelo | idle, walk, run |
| `stray_dog` | Perro salvaje y aliases que usan ese modelo | idle, walk, run |

Son **cinco modelos, 26 aliases y nueve clips**. Los vnum se extraen de `npclist.txt` respetando la primera declaración por vnum, igual que `CRaceManager::RegisterRaceName`. Algunos aliases corresponden a vendedores personalizados o a mascotas que ya usan el mismo cuerpo; su presencia en este catálogo no incorpora todavía su interfaz o reglas de juego.

Los comerciantes solo declaran WAIT en sus listas originales. Se conserva ese reposo y no se inventan animaciones para caminar. Lobo y perro utilizan sus WAIT/WALK/RUN originales. No se exportan ataques, muerte, equipo, efectos o variantes de color en este catálogo inicial.

La conversión Windows usa el SDK Granny incluido y el conversor existente, con cuerpo y movimiento originales sin cabello añadido. Android reproduce M2MODEL v1 y no ejecuta Granny. Los originales permanecen intactos. El manifiesto separado `m2actors-v1` contiene 19 archivos: un manifiesto y nueve pares modelo/metadata. Se comprobaron 41 recursos fuente y siete texturas únicas contra `root.pck`, `NPC.pck` y `Monster.pck`.

El APK añade `NPC.pck` y `Monster.pck` a los diez paquetes anteriores: **doce PCK**. El paquete de recursos para reconstrucción contiene esos doce archivos y once muestras originales, 23 archivos en total. Los modelos de jugadores del hito 08 se conservan en su dependencia separada.

## Código y herramientas

| Ruta relativa al proyecto | Función |
|---|---|
| `compartido/include/m2/net/GameClient.h` y `compartido/src/GameClient.cpp` | Tabla, paquetes y muestreo de actores remotos |
| `plataformas/android/ActorView.cpp` | Modelos compartidos y contadores por clip |
| `plataformas/android/CharacterView.cpp` | Dibujo de un clip con reloj independiente |
| `plataformas/android/GameResources.cpp` | Resolución de vnum, alturas, culling y dibujo |
| `herramientas/actor_converter10/export_actors.py` | Conversión de los cinco modelos originales |
| `herramientas/actor_models.py` | Validación y empaquetado del catálogo separado |
| `herramientas/export_actor_bundle.py` | ZIP portable de actores con hashes |
| `herramientas/world_live_smoke.py` | Prueba de dos ubicaciones QA y limpieza normal |

## Validación completada

Pasaron **20 contratos CTest**, incluidos los nueve clips de actores originales, y **47 comprobaciones QA con mocks**. El helper de modelos pasó otras seis pruebas: rutas, hashes, aliases, metadata y empaquetado desde una copia nueva. El lector nativo aceptó los 24 clips de jugadores y los nueve de actores. Además, se revisaron las dos capturas del teléfono y se consolidó la evidencia del mismo APK.

La prueba `--verify-actors` usa dos cuentas y personajes ordinarios temporales distintos. Antes de seleccionar por primera vez cada personaje fresco, prepara una posición de observación fija y comprobada sobre el terreno: una junto a los comerciantes y otra junto a perros del mapa original. Esa escritura está ligada al ID, cuenta, nombre, marker único, credenciales verificadas mediante huellas, índice, nivel 1/job 0, tiempo de juego cero y posición anterior. No cambia cuentas personales, nivel, equipo, GM, regens ni NPC. Una cuenta recuperada o un personaje ya seleccionado no puede volver a prepararse como fixture fresco.

Se inspecciona que la creación de personaje del DB no cargue la caché del jugador y que el probe de creación no seleccione ni entre al mundo. El helper comprueba la posición MAIN realmente recibida antes de aceptar la ubicación, y falla si no coincide. Las credenciales no se escriben en el informe; viajan por memoria/stdin y por el FIFO privado de nuestra app.

La comprobación visual espera actores anunciados, dibujos y cambios de muestra de clips concretos. No considera suficiente recibir paquetes. Para enemigos observa también movimiento natural del servidor: si llega MOVE y se dibuja walk/run se puede registrar movimiento físico verificado. Si solo observa reposo después del intervalo de espera, debe conservar `physical_movement_verified:false` y limitar la conclusión a reposo. El helper no envía ataques ni movimiento del protagonista para forzar ese resultado.

Se guardaron capturas separadas de NPC y enemigos y estados privados por escenario. Después de cada captura se pulsó Volver y se comprobó que tabla y contadores de actores quedaran vacíos. Los dos personajes se borraron por el protocolo normal para retirar también sus cachés antes de eliminar sus cuentas e índices. La marca QA se retiró y el informe terminó con `success:true` y dos comprobaciones de limpieza correctas.

En el escenario de comerciantes se observaron **tres NPC**, con `arms/idle` y `goods/idle`: 273 dibujos y 24 cambios de muestra durante la ventana de comprobación. En el de enemigos se observaron **once perros**, con `stray_dog/idle`: 28.464 dibujos y 3.010 cambios de muestra durante 20,203 segundos. Estos contadores agregan varias instancias; no son el número de entidades distintas. Los cinco modelos y nueve clips estaban cargados, pero `defence`, `wolf` y los clips walk/run no se verificaron visualmente en estas capturas.

Aunque llegaron movimientos de actores del servidor, no se observaron dibujos walk/run de enemigos tipo 0 en el intervalo. Por ello ambos escenarios mantienen `physical_movement_verified:false`; no se declara que los enemigos caminaran físicamente en esta prueba. El protagonista no envió MOVE ni STOP ni ataques. El conjunto de actores GPU ocupó 15.074.252 bytes.

La evidencia está en `verificacion/hito-10.json`, `verificacion/hito-10-npc.png` y `verificacion/hito-10-enemigos.png`. El SHA256 del APK probado es `5e573651bf24b6d697c9b8990343302e7d17e367ccc84b0e41abb437c0852ed1`. Solo se probaron físicamente estas dos ubicaciones de Shinsoo y un teléfono ARM64; las otras ciudades y x86_64 tienen cobertura de compilación/contratos, no de observación física.

## Reconstruir y probar

Desde `metin2-local`, con los compiladores instalados y las dependencias extraídas conservando sus rutas:

```powershell
python -B proyecto-multiplataforma/herramientas/build.py core
python -B proyecto-multiplataforma/herramientas/build.py android --apk --server-host 192.168.0.7 --auth-port 11000 --game-port 11011
python -B proyecto-multiplataforma/herramientas/verify_python_artifacts.py
python -B proyecto-multiplataforma/herramientas/android_smoke.py --install --exercise
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --android-only --verify-actors --timeout 60
```

Usa la IPv4 LAN real de tu servidor y deja el teléfono autorizado, desbloqueado y con la app visible. La prueba de actores requiere `--android-only` y no se combina con `--verify-movement` o `--verify-streaming`; no envía MOVE/STOP del protagonista. `herramientas/Verificar Android 10.cmd` agrupa los dos últimos pasos. Ese CMD es una comodidad; no implica que ya se haya ejecutado.

Para regenerar y exportar los actores desde los recursos originales completos y el SDK Windows:

```powershell
python -B proyecto-multiplataforma/herramientas/actor_converter10/export_actors.py
python -B proyecto-multiplataforma/herramientas/export_actor_bundle.py
```

La salida es `build/actor-assets-hito10`. Una copia nueva utiliza `dependencias/actores-android`; `--actor-root RUTA` permite elegir otra carpeta al compilar. No hace falta repetir la conversión para reconstruir el APK desde el ZIP de actores. Se mantienen Java 21, SDK android-34, NDK r27d, build-tools 34.0.0 y D8 36.1.0. Las herramientas no descargan estas dependencias.

La entrega del hito 10 se organiza en **cinco ZIP**: fuentes actualizados, recursos Android actualizados, actores del hito 10, modelos de jugadores del hito 08 y CPython del hito 03. `entregas/hito-10/LEEME.md`, `entrega.json` y `ENTREGA.sha256` identifican los archivos exactos al cerrar la exportación. Las muestras pequeñas no sustituyen todos los originales sueltos para reconvertir modelos o regenerar paquetes. El contenido histórico sigue siendo una captura anterior.

Si una prueba se interrumpe con limpieza pendiente, conserva su informe y recupera exclusivamente sus cuentas temporales:

```powershell
python -B proyecto-multiplataforma/herramientas/world_live_smoke.py --recover proyecto-multiplataforma/build/resultado-world-live-android.json
```

El servidor y el cliente jugable de PC no se reinician ni se despliegan al compilar esta base. Los diagnósticos de actores exportan contadores, claves de modelo, clips y hashes; no publican VID ni nombres de personajes.

## Límites

Todavía no hay conversaciones, tiendas utilizables, selección/ataque, daño, habilidades o combate. Los otros jugadores, bots con apariencia de jugador, equipo y peinados equipados, efectos, colisiones dinámicas y el resto del catálogo siguen pendientes. Una entidad desconocida se omite; los comerciantes sin clips de movimiento conservan reposo aunque reciban una posición nueva.

El terreno sigue usando el minimapa como textura provisional y cargando vecinos de forma síncrona. Faltan materiales por capas, edificios, vegetación, agua y otros mapas. Los contadores por clip agregan varias instancias: la revisión de las capturas sigue siendo necesaria para confirmar el resultado visible. La carrera del protagonista, las otras siete clases, `defence`, `wolf` y el desplazamiento natural walk/run de los enemigos aún necesitan pruebas físicas adicionales. Esta fase incorpora presencia y soporte de movimiento remoto básico; no equivale al cliente PC completo.
