# Hito 326 · Jade 1.0.280 · Cuatro rondas multijugador

[Avance del port](AVANCE-PORT.md) **92 %** (+0). Se mantienen 25 áreas y 92 puntos. **Cuatro rondas aprobadas con cuatro objetivos fijos**. La prueba con enemigos móviles sigue pendiente. Falta contrastar el resultado con PC y comprobarlo en el Samsung.

## Android · código 382

- [APK para el servidor habitual 192.168.0.8](entregas/Jade-1.0.280/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.280/Metin2-Base-Android.apk.sha256). Sin prueba de conexión a esa dirección.
- [APK probada en la LAN con 192.168.0.3](build/qa326/Metin2-Base-Android.apk) · [SHA-256](build/qa326/Metin2-Base-Android.apk.sha256).

Se compilaron [x86_64](build/qa326/x86_64.log) y [ARM64](build/qa326/arm64-v8a.log). Persisten tres advertencias de inicialización en OffensiveUi y AmbushEffects. Se comprobaron la [firma de depuración v2 y v3, alineación y contenido](build/qa326/package.log) y los [hashes de las dos variantes](build/qa326/verified.json). Las dos APK contienen las mismas bibliotecas. Se conservó el tamaño, CRC y método de compresión de 12 985 archivos de la 1.0.279.

## Cambios en la partida

[El motor](plataformas/android/GameResources.cpp) conserva el grupo de dibujo entre jugadores quietos o en movimiento cuando no hay que dibujar efectos intermedios. Siguen separándose los lanzamientos, las auras, los efectos que sobreviven a su animación y el efecto de disipación. [CharacterView](plataformas/android/CharacterView.cpp) compara el estado de cámara, niebla e iluminación dentro de cada grupo mediante [ActorUniformCache](plataformas/android/ActorUniformCache.h). Al cambiar de programa o comenzar otro grupo se envían nuevamente los valores. La pose, el material y el color siguen siendo individuales.

## Prueba gráfica

[Prueba nativa](herramientas/android_qa/actor_pass_test.cpp) en Android, 32 dibujos, dos programas alternados en grupos de ocho, cambios de cámara, luz y niebla y comprobación de los píxeles contra el dibujo individual y del estado al salir. Los 32 usos explícitos del programa de dibujo se redujeron a 4 al agrupar, con 32 dibujos. Se midieron las dos variantes agrupadas con las mismas opciones de compilación, alternando el orden en seis pares. Cada ejecución usa ocho tiempos por modalidad tras el calentamiento. Se mide hasta glFinish con una superficie de 128 × 128. [Mediciones](build/qa326/actor-comparison.json).

La mediana de las variaciones por par fue una reducción del 15,8 %. Cinco pares mejoraron y uno empeoró un 8,55 %. La mediana de los tiempos de las seis ejecuciones pasó de 6,60 a 5,07 ms. El trabajo simultáneo de empaquetado e instalación varió la carga del PC. La escena aislada no mide el rendimiento global del mundo.

## Comparación en el mundo

En dos partidas cortas del mismo perfil por versión, a 1080 × 2280, la 1.0.279 obtuvo 50,08 y 50,84 dibujos de personaje por segundo y la 1.0.280 obtuvo 50,15 y 50,36. El [intervalo medido](build/qa326/comparison.json) abarca unos 2,7 segundos durante el ataque. No se aprecia una ganancia de velocidad global en esta muestra. El contador de dibujo del personaje es independiente de los fotogramas que realmente presenta la pantalla.

En las [observaciones entre ataques](build/qa326/geometry.json), con los cuatro compañeros visibles, la geometría de actores pasó de cinco grupos a uno en las trece muestras de cada versión entre 21 y 49 segundos. Los contadores del motor registraron 59,6 y 59,7 dibujos por segundo. Se observaron entre 56 y 65 actores visibles. Los intervalos se tomaron de dos sesiones que tuvieron fallos de daño posteriores y se usan únicamente para estudiar el estado gráfico.

## Prueba de resistencia

[El cliente de Windows](compartido/tests/game_probe.cpp) reutiliza las selecciones vigentes confirmadas por el servidor y, a partir de la segunda ronda, prefiere enemigos separados y puede usar objetivos que la partición original reservaba para otro jugador. Las reservas son directorios temporales exclusivos por ronda e identificador de objetivo. Se mantienen las reglas de alcance y los eventos de daño. [La prueba Android](herramientas/volley_live_smoke.py) registra los objetivos y rechaza duplicados. El [verificador](herramientas/verify_volley.py) comprueba una única sesión, los objetivos de cada ronda, la visibilidad de los jugadores, los contadores de impacto y liberación, las estelas y la salida. [Trece pruebas unitarias](build/qa326/unittests.log) incluyen casos con objetivos duplicados, pérdida de jugadores y número de rondas incorrecto.

El perfil clásico emplea dos lanzamientos de Golpe oscuro y dos de Talismán volador cada 35 segundos. Android inicia un ataque mediante un toque automatizado al principio y observa las cuatro rondas de los clientes Windows. Se utilizó la reserva de pruebas de 12 000 de vida y 1 200 de maná por personaje temporal. Las partidas cortas de comparación se hicieron sin esta reserva.

[Ensayo inicial en 1.0.279](build/qa326c/result.json). El jugador 1 no observó daño positivo en la segunda ronda. [Primer intento en 1.0.280](build/qa326d/result.json). Los 16 proyectiles impactaron en pantalla y se liberaron. El cliente 3 no observó daño positivo en la última ronda y la sesión se marcó como fallida. El protocolo asocia el daño por objetivo y tiempo sin identificar al atacante. Los impactos visuales son independientes de ese evento.

### Qué pasó con los objetivos móviles

En el [segundo intento clásico](build/qa326g/result.json) hubo 16 liberaciones pero volvió a faltar un evento de daño del cliente 3 al final. Separar posiciones y elegir objetivos por dirección redujo cruces en algunos disparos, sin garantizar los 16 eventos. Los intentos posteriores fallaron por daño no observado, por la muerte del personaje local o porque Android solo dibujó dos proyectiles durante una descarga. [Muestra con dos vuelos](build/qa326m/combat.json) y [sesión con muerte](build/qa326o/result.json). La causa de todos los eventos ausentes no está establecida. El fallo en movimiento sigue abierto.

En las pruebas cortas sin reserva se [verificaron las nueve habilidades](build/qa326/coverage.json) con la misma APK, con [perfil clásico](build/qa326e/result.json), [veneno](build/qa326h/result.json) y [magia](build/qa326l/result.json). Hubo un [intento de magia fallido](build/qa326i/result.json) antes de repetir el perfil con más separación.

### Prueba con objetivos fijos

Se añadieron cuatro [piedras de nivel 5](build/qa326/stone-fixture.txt) a una copia del mapa de pruebas. Se conservó el monstruo original 8001 con sus parámetros de combate y sus 14 550 puntos de vida. Las cuatro piedras se situaron a 834 unidades de los atacantes. No se tocó el mapa de uso habitual. El cliente recibe objetivos y daño por el protocolo del juego. La reserva de los personajes temporales se amplió a 32 000 de vida y 1 200 de maná para cuatro o más rondas después de perder al observador. Las pruebas de dos rondas mantienen la reserva anterior.

La [primera preparación](build/qa326r/result.json) intentó crear una cuenta antes de que el canal estuviera listo. Se [recuperó y limpió](build/qa326r-recovery.json) y se verificó la base vacía. Para la segunda preparación se esperó la [confirmación de carga del mapa y se restauró el enlace original](build/qa326/ready.log). El primer arranque tras esta preparación se detuvo antes de crear cuentas porque el emulador estaba en el escritorio.

**Resultado aprobado** en [una sola partida de 125,281 s](build/qa326t/result.json), con cinco clientes, sin volver a la selección de personajes. La [verificación independiente del informe](build/qa326/four-rounds.json) identificó las mismas cuatro piedras en cada ronda. Se registraron 16 eventos positivos de daño remoto y uno local. No quedaron proyectiles activos ni expirados. Los cuatro clientes remotos salieron y el emulador continuó dibujando el personaje local.

| Ronda | Tiempo (s) | Activos simultáneos | Liberados acumulados | Fotogramas con estela acumulados | Memoria PSS (KiB) |
|---|---:|---:|---:|---:|---:|
| [1](build/qa326t/combat.json) | 19,625 | 4 | 4 | 11 | 253 203 |
| [2](build/qa326t/combat-2.json) | 54,656 | 4 | 8 | 25 | 259 442 |
| [3](build/qa326t/combat-3.json) | 89,640 | 4 | 12 | 37 | 259 796 |
| [4](build/qa326t/combat-4.json) | 124,859 | 4 | 16 | 51 | 259 896 |

La memoria PSS del proceso subió 6,54 MiB desde la primera muestra y 454 KiB entre la segunda y la cuarta. [Serie de memoria](build/qa326t/stability.json). Cuatro muestras en el emulador no bastan para descartar fugas ni para predecir una sesión de varias horas en el teléfono.

Para volver a auditar esta partida desde la raíz del proyecto se puede ejecutar `python -B herramientas/verify_volley.py --rounds 4 build/qa326/Metin2-Base-Android.apk.sha256 build/qa326t`. El ensayo usó las opciones `--touch --measure --verify-layers --rounds 4 --stress-reserve --stones --preset classic` sobre el servidor temporal con la copia de mapa preparada. Las piedras adicionales no forman parte de la APK ni del servidor habitual.

Se verificó la [limpieza de las 20 sesiones e intentos de arranque](build/qa326/sessions.json). De los 20 registros, siete corresponden a pruebas aprobadas, once a partidas que no alcanzaron todos sus criterios y dos a problemas de preparación. [Base temporal vacía, cierre y restauración de la configuración](build/qa326/cleanup.log).
