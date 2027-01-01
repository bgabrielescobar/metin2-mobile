# Hito 325 · Jade 1.0.279 · Garra del relámpago

[Avance](AVANCE-PORT.md) **92 %** (+0). Incluye el [cambio de rendimiento de la 1.0.278](HITO-324.md).

## Android · código 381

- [APK para el servidor habitual 192.168.0.8](entregas/Jade-1.0.279/Metin2-Base-Android.apk) · [SHA-256](entregas/Jade-1.0.279/Metin2-Base-Android.apk.sha256). Falta probar la conexión a esa dirección.
- [APK de prueba para 192.168.0.3](build/qa325/Metin2-Base-Android.apk) · [SHA-256](build/qa325/Metin2-Base-Android.apk.sha256).

[Compilación ARM64](build/qa325/arm64-v8a.log) · [Compilación x86_64](build/qa325/x86_64.log) · [Verificaciones de firma de depuración, alineación y contenido](build/qa325/package.log).

## Corrección del efecto de vuelo

En el [disparo observado en la 1.0.278](build/qa324e/shots.json), Garra del relámpago partió a una distancia de 193 unidades con 257 de desplazamiento del objetivo al soltarla. Android presentó la estela y el impacto sin llegar a enviar al dibujado la capa de vuelo. La pista de vuelo principal tiene tres fotogramas vacíos a 60 Hz en los cuatro grados. Un disparo breve puede impactar antes de producir la primera partícula.

Al dibujar una [garra de otro jugador](plataformas/android/LightningClawEffects.inc) se usa como mínimo el [primer fotograma con partículas](plataformas/android/FlightLifetime.h) de la pista de vuelo. En estos recursos equivale a 50 ms. Se mantiene el reloj normal a partir de ese instante. No se modificaron la física, los lanzamientos locales, el tiempo del impacto, los saltos de objetivo ni el daño. Un disparo que nace y termina sin que se llegue a dibujar ningún fotograma de vuelo queda fuera del alcance de esta corrección. Se mantiene la [diferencia de trayectoria con PC](HITO-323.md) ante objetivos móviles.

## Comprobaciones en Android

- [Prueba de las cuatro pistas reales](herramientas/android_qa/claw_emitter_test.cpp) con las pistas de 1.0.278 conservadas en 1.0.279. [Pasaron 404 muestras remotas y 404 locales](build/qa325/claw_test.log), de 0 a 100 ms, en el emulador x86_64.
- [Trayectorias](build/qa325/projectile_motion_test.log) con 27 lanzamientos retrasados y 144 impactos sobre objetivos fijos. Frente a un objetivo que cambia lateralmente de posición, la garra recta aislada expiró y el proyectil guiado conectó.
- [Ciclo de vida](build/qa325/flight_lifetime_test.log) con 72 lanzamientos, 72 liberaciones y cero activos al terminar.
- [Ocho pruebas del verificador](build/qa325/unittests.log), entre ellas perder una ronda, dejar de emitir estelas o mezclar dos APK.
- [Auditoría de las dos APK](build/qa325/verified.json). Coincidieron las bibliotecas para ambas arquitecturas entre variantes, las cuatro pistas usadas en la prueba nativa y los hashes de las APK con sus archivos de comprobación. Los dos manifiestos declaran la versión 1.0.279 con código 381. Persisten tres avisos de inicialización en OffensiveUi y AmbushEffects.

## Servidor de pruebas

La partida usó un Android x86_64 en el emulador y cuatro clientes Windows. La [garra](build/qa325a/shots.json) se lanzó a 301 unidades y sin desplazamiento del objetivo durante el lanzamiento. Se registró la [presentación de las tres fases](build/qa325a/combat.json). El contador gráfico registra envíos de dibujo y no comprueba la visibilidad de cada píxel en el mundo. Sigue pendiente reproducir el caso exacto de la versión anterior con el objetivo en movimiento.

La [verificación de las nueve habilidades con una misma APK](build/qa325/coverage.json) pasó sin reserva adicional en los tres perfiles. Cada partida registró cuatro proyectiles remotos simultáneos y un ataque táctil automático desde Android. Se observaron 12 impactos remotos, 12 liberaciones y 15 eventos positivos de daño asociados por tiempo y objetivo, incluidos los tres ataques locales. El protocolo de daño no identifica al atacante.

| Perfil | Habilidades remotas | Fotogramas con estelas | Impactos y liberaciones |
|---|---|---:|---:|
| [Veneno y garra](build/qa325a/result.json) | 35, 50, 108, 76 | 10 | 4/4 |
| [Clásico](build/qa325b/result.json) | 76, 91, 91, 76 | 19 | 4/4 |
| [Magia](build/qa325c/result.json) | 80, 81, 66, 106 | 16 | 4/4 |

## Dos rondas en la misma partida

La [sesión adicional](build/qa325d/result.json) usó el perfil clásico con reserva de vida y maná en las cinco cuentas temporales. Pasó la [verificación de dos rondas](build/qa325/coverage-stress.json) a 35 segundos de separación, con ocho impactos remotos, ocho liberaciones y nueve eventos de daño observados, incluido el ataque táctil inicial. La [memoria PSS](build/qa325d/stability.json) pasó de 261 136 KiB a los 19,97 s a 264 997 KiB a los 54,67 s. La diferencia fue de 3,77 MiB. Dos mediciones no permiten determinar el comportamiento a largo plazo.

Quedan pendientes las cuatro rondas seguidas, validar en el Samsung durante una sesión prolongada y comparar el comportamiento de la garra con PC. Las cifras de rendimiento del [hito 324](HITO-324.md) corresponden a las versiones 1.0.277 y 1.0.278. Las pruebas actuales no acreditan una ganancia de FPS en el teléfono.

Se comprobó la retirada de los personajes y cuentas temporales en las 13 sesiones de ambos hitos. [Cierre del servidor y restauración de la configuración de pruebas](build/qa324/cleanup.log).
