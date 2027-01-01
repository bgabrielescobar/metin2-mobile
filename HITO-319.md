# Hito 319 · Auras de apoyo multijugador y rendimiento

[Comparar capturas](entregas/Jade-1.0.273/auras.html) · [Avance estimado](AVANCE-PORT.md) **92 %** (+0).

## Jade 1.0.273 · código 375

- [APK para 192.168.0.3](build/qa319/Metin2-Base-Android.apk) · [Huella](build/qa319/Metin2-Base-Android.apk.sha256). Probada con el servidor temporal de esta sesión.
- [APK para 192.168.0.8](entregas/Jade-1.0.273/Metin2-Base-Android.apk) · [Huella](entregas/Jade-1.0.273/Metin2-Base-Android.apk.sha256). Mantiene la configuración habitual del proyecto. La conexión con esa dirección queda sin probar.

Se compilaron las bibliotecas de [ARM64](build/qa319/arm64-v8a.log) y [x86_64](build/qa319/x86_64.log). Se verificaron las [firmas y el contenido](build/qa319/package.log) de ambas APK. Se conservaron el tamaño sin comprimir, el CRC y el método de compresión de 12.985 archivos de cada versión anterior. Se mantienen tres avisos de inicialización de campos en el código de ataque y emboscada.

## Habilidades

En [la versión anterior](entregas/Jade-1.0.273/antes.png), tener una animación de lanzamiento impedía mostrar el aura de apoyo que recibe otro jugador. En [la nueva versión](entregas/Jade-1.0.273/grupo.png), el estado de red del receptor controla el brillo y su duración. El pulso de aplicación se reserva para un efecto recién adquirido. Al [desconectar a los ocho jugadores](entregas/Jade-1.0.273/salida.png), desaparecieron sus auras y el personaje local siguió animado.

| Apoyo | Color | Habilidad | Indicador en el servidor |
| --- | --- | ---: | ---: |
| Bendición | Dorado | 94 | 23 |
| Reflejar | Azul | 95 | 24 |
| Ayuda del Dragón | Lima | 96 | 30 |
| Rapidez | Verde | 110 | 25 |
| Ataque | Coral | 111 | 31 |

El [cliente](plataformas/android/SkillUi.inc) reutiliza la lista de personajes dibujados y la pose resuelta al preparar el ataque. El [renderizador](plataformas/android/GameResources.cpp) comparte estado gráfico entre guerreros que no requieren otra pasada de efectos. El [dibujo de las auras](plataformas/android/SkillAuraBatch.h) reutiliza los puntos del círculo y agrupa las bandas en una sola llamada. Si un anillo queda recortado, se descarta completo sin alterar los anteriores.

## Mediciones en Yongan

[Escena automatizada](herramientas/crowd_live_smoke.py) en Android 14 x86_64 a 2280 × 1080 con GPU del equipo. Se conectaron ocho clientes nativos y un jugador en el emulador. Cada acompañante tenía un estado de guerrero y uno de los cinco apoyos. Se prepararon los estados en la base temporal antes de entrar. El ensayo cubre la recepción y el dibujo de efectos persistentes. Aún falta una partida con varios chamanes lanzando las habilidades por controles táctiles.

| APK | Sesión | Actores visibles | FPS medios | P95 del fotograma (ms) | Mediana de habilidades (µs) | Registro |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| 1.0.272 | [A](build/qa319a/result.json) | 11–19 | 57,99 | 30,24 | 2743 | [Datos](build/qa319a/frames.log) |
| 1.0.272 | [B](build/qa319b/result.json) | 17–25 | 48,83 | 33,75 | 4824 | [Datos](build/qa319b/frames.log) |
| 1.0.273 | [C](build/qa319c/result.json) | 30–41 | 59,79 | 19,36 | 733 | [Datos](build/qa319c/frames.log) |
| 1.0.273 | [D](build/qa319d/result.json) | 36–38 | 60,29 | 18,38 | 636 | [Datos](build/qa319d/frames.log) |

[Antes](build/qa319/before.json) y [después](build/qa319/after.json), calculados con el [comparador](herramientas/compare_crowd.py). La media de los FPS de las dos sesiones pasó de 53,41 a 60,04. El promedio de las medianas de tiempo de la etapa de habilidades pasó de 3783,50 a 684,50 µs. Esa etapa incluye los efectos de habilidades y los tiempos de espera del controlador gráfico. El promedio del percentil 95 de duración de fotograma pasó de 31,99 a 18,87 ms.

Para los FPS se contaron dibujos locales durante más de 22 segundos tras la carga. Los tiempos internos se tomaron entre los segundos 8 y 22 de cada registro. Los actores visibles incluyen NPC y enemigos que se desplazan por el mapa. La carga del PC varió y durante B se compilaba la biblioteca ARM64. Estas cifras describen las cuatro partidas en el emulador y no permiten predecir el rendimiento en el Samsung.

En las dos sesiones nuevas, las 24 muestras confirmaron ocho jugadores remotos, los cinco tipos de apoyo, 16 efectos activos y una llamada de dibujo para las auras. Se verificaron [107 pruebas locales](build/qa319/tests.log) y cinco pruebas nativas en Android sobre [anillos](build/qa319/aura_test.log), [habilidades](build/qa319/m2_skills_client_test.log), [movimiento](build/qa319/m2_actor_motion_test.log), [selección](build/qa319/m2_actor_picking_test.log) y [combos](build/qa319/m2_combo_client_test.log).

Se retiraron las 36 cuentas de las cuatro partidas. El [cierre](build/qa319/cleanup.log) confirmó cero cuentas, índices, personajes y objetos temporales, y se restauró la configuración. Quedan la prueba física y la estabilidad prolongada.
